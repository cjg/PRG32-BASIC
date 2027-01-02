//
// Created by Giuseppe Coviello on 11/17/26.
//

#include "parser.h"

#include <assert.h>
#include <emscripten/em_js.h>
#include <prg32.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "arena.h"
#include "ast.h"
#include "basic_rt.h"
#include "builtin.h"
#include "error.h"
#include "fp.h"
#include "lexer.h"
#include "symbol_table.h"
#include "types.h"

// parser context tracking lexer state and lookahead token
typedef struct {
    lexer_t lexer;
    token_t current;
    token_t peek_token;
    symbol_table_t* symbol_table;
    symbol_table_t* local_table;
    symbol_table_t* shared_table;
    func_table_t* func_table;
    bool has_error;
} parser_ctx_t;

static error_t resolve_var_slot(parser_ctx_t* parser, uint8_t* out_slot, const char* name, size_t len) {
    if (parser->local_table == NULL) {
        return symbol_table_get_or_create(out_slot, parser->symbol_table, name, len);
    }
    if (parser->shared_table && symbol_exists(parser->shared_table, name, len)) {
        return symbol_table_get_or_create(out_slot, parser->symbol_table, name, len);
    }
    error_t err = symbol_table_get_or_create(out_slot, parser->local_table, name, len);
    if (!err.is_error) {
        *out_slot |= VAR_LOCAL_FLAG;
    }
    return err;
}

static bool var_exists(parser_ctx_t* parser, const char* name, size_t len) {
    if (parser->local_table == NULL) {
        return symbol_exists(parser->symbol_table, name, len);
    }
    if (parser->shared_table && symbol_exists(parser->shared_table, name, len)) {
        return symbol_exists(parser->symbol_table, name, len);
    }
    return symbol_exists(parser->local_table, name, len);
}

static int find_user_func(const func_table_t* ft, const char* name, size_t len) {
    if (!ft || !ft->items) return -1;
    for (uint16_t i = 0; i < ft->count; i++) {
        if (strlen(ft->items[i].name) == len && strncasecmp(ft->items[i].name, name, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

typedef enum {
    PREC_NONE = 0,
    PREC_OR,         /* OR */
    PREC_AND,        /* AND */
    PREC_NOT,        /* NOT */
    PREC_COMPARISON, /* =, <>, <, >, <=, >= */
    PREC_TERM,       /* +, - */
    PREC_FACTOR,     /* *, /, % */
    PREC_UNARY       /* unary -, + */
} precedence_t;

static error_t parse_call(parser_ctx_t* parser, expr_node_t* node, token_t ident);
static error_t parse_array_deref(parser_ctx_t* parser, expr_node_t* node, token_t ident);

static error_t parse_expression(parser_ctx_t* parser, expr_node_t* expr);

static error_t parse_expression_bp(parser_ctx_t* parser, expr_node_t* node, precedence_t min_prec);

static precedence_t get_infix_precedence(token_type_t type) {
    switch (type) {
        case TOKEN_OR:
            return PREC_OR;
        case TOKEN_AND:
            return PREC_AND;
        case TOKEN_ASSIGN:
        case TOKEN_LT:
        case TOKEN_GT:
        case TOKEN_LTE:
        case TOKEN_GTE:
        case TOKEN_NEQ:
            return PREC_COMPARISON;
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            return PREC_TERM;
        case TOKEN_ASTERISK:
        case TOKEN_SLASH:
        case TOKEN_MOD:
            return PREC_FACTOR;
        default:
            return PREC_NONE;
    }
}

//
// @brief Advances parser lookahead tokens.
//
static void parser_advance(parser_ctx_t* parser) {
    parser->current = parser->peek_token;
    parser->peek_token = lexer_next(&parser->lexer);
}

//
// @brief Checks if current token matches expected type.
//
static bool parser_match(parser_ctx_t* parser, token_type_t type) {
    if (parser->current.type == type) {
        parser_advance(parser);
        return true;
    }
    return false;
}

//
// @brief Parses a prefix expression: literals, variables, parentheses, unary ops, calls
//
static error_t parse_prefix(parser_ctx_t* parser, expr_node_t* node) {
    token_t tok = parser->current;

    if (tok.type == TOKEN_LPAREN) {
        parser_advance(parser);
        CHECK_ERR(parse_expression_bp(parser, node, PREC_NONE));
        if (!parser_match(parser, TOKEN_RPAREN)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED )");
        }
        return SUCCESS();
    }

    if (tok.type == TOKEN_NOT || tok.type == TOKEN_MINUS || tok.type == TOKEN_PLUS) {
        precedence_t prec = (tok.type == TOKEN_NOT) ? PREC_NOT : PREC_UNARY;
        parser_advance(parser);
        expr_node_t* operand = arena_alloc(sizeof(expr_node_t));
        if (operand == NULL) {
            return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
        }
        CHECK_ERR(parse_expression_bp(parser, operand, prec));
        node->type = EXPR_UNARY;
        node->line_number = tok.line_number;
        node->data.unary.op = tok.type;
        node->data.unary.expr = operand;
        return SUCCESS();
    }

    if (tok.type == TOKEN_INT_LITERAL) {
        node->type = EXPR_INT_LITERAL;
        node->line_number = tok.line_number;
        node->data.int_val = (int32_t)atoi(tok.start);
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_REAL_LITERAL) {
        node->type = EXPR_REAL_LITERAL;
        node->line_number = tok.line_number;
        node->data.real_val = parse_float(tok.start);
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_STR_LITERAL) {
        node->type = EXPR_STR_LITERAL;
        node->line_number = tok.line_number;
        node->data.str_val = arena_alloc(tok.length + 1);
        if (node->data.str_val == NULL) {
            return ERROR_AT_LINE(tok.line_number, "OUT OF MEMORY");
        }
        memset(node->data.str_val, 0, tok.length + 1);
        memcpy(node->data.str_val, tok.start, tok.length);
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_KW_INKEY) {
        node->type = EXPR_INKEY;
        node->line_number = tok.line_number;
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_IDENTIFIER) {
        if (parser->peek_token.type == TOKEN_LPAREN) {
            if (var_exists(parser, parser->current.start, parser->current.length)) {
                // array dereference
                parser_advance(parser);
                return parse_array_deref(parser, node, tok);
            }
            // function call
            parser_advance(parser);
            return parse_call(parser, node, tok);
        }
        node->type = EXPR_VARIABLE;
        node->line_number = tok.line_number;
        CHECK_ERR_WITH(resolve_var_slot(parser, &node->data.var_slot, tok.start, tok.length), &tok);
        parser_advance(parser);
        return SUCCESS();
    }

    return ERROR_AT_LINE(parser->current.line_number, "EXPECTED EXPRESSION");
}

/**
 * @brief Pratt parsing expression precedence router
 */
static error_t parse_expression_bp(parser_ctx_t* parser, expr_node_t* node, precedence_t min_prec) {
    CHECK_ERR(parse_prefix(parser, node));

    for (;;) {
        precedence_t prec = get_infix_precedence(parser->current.type);
        if (prec <= min_prec) {
            break;
        }

        token_t op_token = parser->current;
        parser_advance(parser);

        expr_node_t* right = arena_alloc(sizeof(expr_node_t));
        if (right == NULL) {
            return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
        }
        CHECK_ERR(parse_expression_bp(parser, right, prec));

        expr_node_t* left = arena_alloc(sizeof(expr_node_t));
        if (left == NULL) {
            return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
        }
        *left = *node;

        node->type = EXPR_BINARY;
        node->data.binary.op = op_token.type;
        node->data.binary.left = left;
        node->data.binary.right = right;
    }

    return SUCCESS();
}

static error_t parse_expression(parser_ctx_t* parser, expr_node_t* expr) {
    return parse_expression_bp(parser, expr, PREC_NONE);
}

static error_t parse_array_deref(parser_ctx_t* parser, expr_node_t* deref, token_t ident) {
    // Consume '('
    parser_advance(parser);

    // error if no index
    if (parser->current.type == TOKEN_RPAREN) {
        return ERROR_AT_LINE(parser->current.line_number, "NO INDEX");
    }

    uint8_t var_slot;
    CHECK_ERR_WITH(resolve_var_slot(parser, &var_slot, ident.start, ident.length), &parser->current);

    expr_node_t* index = arena_alloc(sizeof(expr_node_t));
    CHECK_OOM_ERROR(index, &parser->current);
    CHECK_ERR(parse_expression(parser, index));

    if (!parser_match(parser, TOKEN_RPAREN)) {
        return ERROR_AT_LINE(parser->current.line_number, "EXPECTED )");
    }

    deref->type = EXPR_ARRAY_DEREF;
    deref->line_number = ident.line_number;
    deref->data.deref.var_slot = var_slot;
    deref->data.deref.index = index;
    return SUCCESS();
}

static error_t parse_call(parser_ctx_t* parser, expr_node_t* call, token_t ident) {
    // Consume '('
    parser_advance(parser);

    char* fn = arena_alloc(ident.length + 1);
    memset(fn, 0, ident.length + 1);
    memcpy(fn, ident.start, ident.length);

    enum builtin_fn_id id;
    int user_fn_id = -1;
    bool is_builtin = builtin_function_id(&id, fn);
    arena_free(fn);

    if (!is_builtin) {
        user_fn_id = find_user_func(parser->func_table, ident.start, ident.length);
        if (user_fn_id < 0) {
            return ERROR(&ident, "FUNCTION NOT FOUND");
        }
    }

    call->type = is_builtin ? EXPR_CALL : EXPR_USER_CALL;
    call->line_number = ident.line_number;
    call->data.call.fn_id = is_builtin ? (int)id : user_fn_id;
    call->data.call.arg_count = 0;
    call->data.call.args = NULL;

    if (parser->current.type != TOKEN_RPAREN) {
        expr_node_t args = {0};
        args.next = NULL;
        expr_node_t* curr = &args;
        call->data.call.arg_count = 0;

        do {
            expr_node_t* arg = arena_alloc(sizeof(expr_node_t));
            CHECK_OOM_ERROR(arg, &parser->current);
            CHECK_ERR(parse_expression(parser, arg));
            arg->next = NULL;
            curr->next = arg;
            curr = curr->next;
            call->data.call.arg_count += 1;
        } while (parser_match(parser, TOKEN_COMMA));
        call->data.call.args = args.next;
    }

    if (!parser_match(parser, TOKEN_RPAREN)) {
        return ERROR_AT_LINE(parser->current.line_number, "EXPECTED )");
    }

    if (call->type == EXPR_USER_CALL &&
        call->data.call.arg_count != parser->func_table->items[call->data.call.fn_id].arity) {
        return ERROR(&ident, "ARG COUNT MISMATCH");
    }

    return SUCCESS();
}

static error_t parse_statement(ast_node_t** node, parser_ctx_t* parser, ast_node_t* parent);

static error_t parse_if_block(parser_ctx_t* parser, ast_node_t* if_node, ast_node_t** out_body, bool stop_on_else) {
    ast_node_t head_dummy = {0};
    ast_node_t* curr = &head_dummy;

    for (;;) {
        while (parser->current.type == TOKEN_NEWLINE) {
            parser_advance(parser);
        }
        if (parser->current.type == TOKEN_KW_END || parser->current.type == TOKEN_EOF) {
            break;
        }
        if (stop_on_else && parser->current.type == TOKEN_KW_ELSE) {
            break;
        }
        ast_node_t* next = NULL;
        error_t err = parse_statement(&next, parser, if_node);
        if (err.is_error) {
            return err;
        }
        if (next == NULL) {
            break;
        }
        curr->next = next;
        curr = curr->next;
    }

    *out_body = head_dummy.next;
    return SUCCESS();
}

static error_t alloc_ast_node_data(void** data, ast_node_t* node, statement_type_t type, size_t size) {
    node->type = type;
    node->data = arena_alloc(size);
    if (node->data == NULL) {
        return ERROR(node, "OUT OF MEMORY");
    }
    *data = node->data;
    return SUCCESS();
}

static error_t parse_if_statement(ast_node_t* node, parser_ctx_t* parser) {
    if_stmt_t* if_stmt;
    CHECK_ERR(alloc_ast_node_data((void**)&if_stmt, node, NODE_IF, sizeof(if_stmt_t)));

    if_stmt->then_body = NULL;
    if_stmt->else_body = NULL;

    parser_advance(parser);  // consume IF
    error_t err = parse_expression(parser, &if_stmt->cond);
    if (err.is_error) {
        return err;
    }

    if (!parser_match(parser, TOKEN_KW_THEN)) {
        return ERROR_AT_LINE(parser->current.line_number, "EXPECTED 'THEN'");
    }

    // Single-line IF: IF cond THEN stmt [ELSE stmt]
    if (parser->current.type != TOKEN_NEWLINE && parser->current.type != TOKEN_EOF) {
        err = parse_statement(&if_stmt->then_body, parser, node);
        if (err.is_error) {
            return err;
        }
        if (parser_match(parser, TOKEN_KW_ELSE)) {
            if (parser->current.type == TOKEN_NEWLINE || parser->current.type == TOKEN_EOF) {
                return ERROR_AT_LINE(parser->current.line_number, "EXPECTED STATEMENT AFTER 'ELSE'");
            }
            err = parse_statement(&if_stmt->else_body, parser, node);
            if (err.is_error) {
                return err;
            }
        }
        return SUCCESS();
    }

    // Multi-line IF block
    err = parse_if_block(parser, node, &if_stmt->then_body, true);
    if (err.is_error) {
        return err;
    }

    if (parser_match(parser, TOKEN_KW_ELSE)) {
        if (parser->current.type == TOKEN_KW_IF) {
            // Chained ELSE IF ... END IF
            ast_node_t* else_if = (ast_node_t*)arena_alloc(sizeof(ast_node_t));
            if (!else_if) {
                return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
            }
            else_if->parent = node;
            else_if->line_number = parser->current.line_number;
            else_if->next = NULL;
            if_stmt->else_body = else_if;
            return parse_if_statement(else_if, parser);
        }

        if (parser->current.type != TOKEN_NEWLINE && parser->current.type != TOKEN_EOF) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED NEWLINE AFTER 'ELSE'");
        }

        CHECK_ERR(parse_if_block(parser, node, &if_stmt->else_body, false));
    }

    if (!parser_match(parser, TOKEN_KW_END) || !parser_match(parser, TOKEN_KW_IF)) {
        return ERROR_AT_LINE(parser->current.line_number, "EXPECTED 'END IF'");
    }

    return SUCCESS();
}

static error_t parser_match_comma(parser_ctx_t* parser) {
    if (!parser_match(parser, TOKEN_COMMA)) {
        return ERROR_AT_LINE(parser->current.line_number, "EXPECTED ,");
    }
    return SUCCESS();
}

//
// @brief Parses an individual statement node.
//
static error_t parse_statement(ast_node_t** node, parser_ctx_t* parser, ast_node_t* parent) {
parse_statement_next:
    // skip newlines
    while (parser->current.type == TOKEN_NEWLINE) {
        parser_advance(parser);
    }

    // reached end of file
    if (parser->current.type == TOKEN_EOF) {
        *node = NULL;
        return SUCCESS();
    }

    *node = (ast_node_t*)arena_alloc(sizeof(ast_node_t));
    if (!*node) {
        return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
    }

    (*node)->parent = parent;
    (*node)->line_number = parser->current.line_number;
    (*node)->next = NULL;

    if (parser->current.type == TOKEN_KW_FUNCTION) {
        return ERROR_AT_LINE(parser->current.line_number, "FUNCTION MUST BE TOP-LEVEL");
    }

    if (parser->current.type == TOKEN_KW_RETURN) {
        parser_advance(parser);
        return_stmt_t* ret;
        CHECK_ERR(alloc_ast_node_data((void**)&ret, *node, NODE_RETURN, sizeof(return_stmt_t)));
        if (parser->current.type == TOKEN_NEWLINE || parser->current.type == TOKEN_EOF) {
            ret->has_expr = false;
            return SUCCESS();
        }
        ret->has_expr = true;
        return parse_expression(parser, &ret->expr);
    }

    // Assignment: var = expr
    if (parser->current.type == TOKEN_IDENTIFIER && parser->peek_token.type == TOKEN_ASSIGN) {
        token_t id_token = parser->current;
        parser_advance(parser);
        if (parser->current.type == TOKEN_ASSIGN) {
            parser_advance(parser);
            assign_stmt_t* assign;
            CHECK_ERR(alloc_ast_node_data((void**)&assign, *node, NODE_ASSIGN, sizeof(assign_stmt_t)));
            assign->index = NULL;
            error_t err = resolve_var_slot(parser, &assign->var_slot, id_token.start, id_token.length);
            if (err.is_error) {
                arena_free(*node);
                return err;
            }
            return parse_expression(parser, &assign->expr);
        }
    }

    // assignment: var(expr) = expr
    // first we check IDENT LPAREN and existence if IDENT
    if (parser->current.type == TOKEN_IDENTIFIER && parser->peek_token.type == TOKEN_LPAREN &&
        var_exists(parser, parser->current.start, parser->current.length)) {
        uint8_t var_slot;
        error_t err = resolve_var_slot(parser, &var_slot, parser->current.start, parser->current.length);
        if (err.is_error) {
            return err;
        }
        parser_advance(parser);

        parser_advance(parser);  // LPAREN

        assign_stmt_t* assign;
        CHECK_ERR(alloc_ast_node_data((void**)&assign, *node, NODE_ASSIGN, sizeof(assign_stmt_t)));
        assign->var_slot = var_slot;
        assign->index = arena_alloc(sizeof(expr_node_t));
        CHECK_OOM_ERROR(assign->index, &parser->current);

        CHECK_ERR(parse_expression(parser, assign->index));

        if (!parser_match(parser, TOKEN_RPAREN)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED )");
        }

        if (!parser_match(parser, TOKEN_ASSIGN)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED =");
        }

        CHECK_ERR(parse_expression(parser, &assign->expr));
        return SUCCESS();
    }

    // PRINT statement
    if (parser->current.type == TOKEN_KW_PRINT) {
        parser_advance(parser);

        expr_node_t head = {0};
        expr_node_t* current = &head;
        do {
            expr_node_t* expr = arena_alloc(sizeof(expr_node_t));
            CHECK_OOM_ERROR(expr, &parser->current);
            CHECK_ERR(parse_expression(parser, expr));
            current->next = expr;
            expr->next = NULL;
            current = current->next;
        } while (parser_match(parser, TOKEN_COMMA));

        print_stmt_t* print_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&print_stmt, *node, NODE_PRINT, sizeof(print_stmt_t)));
        print_stmt->expr = head.next;
        prg32_debug("PRINT first expr: %p", print_stmt->expr);
        return SUCCESS();
    }

    /* WHILE Loop */
    if (parser->current.type == TOKEN_KW_WHILE) {
        while_stmt_t* while_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&while_stmt, *node, NODE_WHILE, sizeof(while_stmt_t)));

        parser_advance(parser);
        CHECK_ERR(parse_expression(parser, &while_stmt->cond));

        ast_node_t head_dummy = {0};
        ast_node_t* curr = &head_dummy;
        bool end_found = false;
        for (;;) {
            while (parser->current.type == TOKEN_NEWLINE) {
                parser_advance(parser);
            }
            if (parser->current.type == TOKEN_KW_WEND || parser->current.type == TOKEN_EOF) {
                break;
            }
            ast_node_t* next;
            // FIXME: check for END
            CHECK_ERR(parse_statement(&next, parser, *node));
            curr->next = next;
            curr = curr->next;
        }
        // go back to evaluate condition
        curr->next = *node;
        while_stmt->body = head_dummy.next;

        if ((!end_found && !parser_match(parser, TOKEN_KW_WEND))) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED 'WEND'");
        }
        return SUCCESS();
    }

    /* IF / ELSE Statement */
    if (parser->current.type == TOKEN_KW_IF) {
        return parse_if_statement(*node, parser);
    }

    // INPUT prompt<expr> comma identifier
    if (parser->current.type == TOKEN_KW_INPUT) {
        parser_advance(parser);

        expr_node_t* prompt = arena_alloc(sizeof(expr_node_t));
        CHECK_OOM_ERROR(prompt, &parser->current);
        CHECK_ERR(parse_expression(parser, prompt));
        if (!parser_match(parser, TOKEN_COMMA)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED COMMA");
        }
        if (parser->current.type != TOKEN_IDENTIFIER) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED IDENTIFIER");
        }
        uint8_t var_slot;
        CHECK_ERR_WITH(resolve_var_slot(parser, &var_slot, parser->current.start, parser->current.length),
                       &parser->current);
        input_stmt_t* input_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&input_stmt, *node, NODE_INPUT, sizeof(input_stmt_t)));
        input_stmt->var_slot = var_slot;
        input_stmt->prompt = prompt;
        parser_advance(parser);
        return SUCCESS();
    }

    if (parser->current.type == TOKEN_KW_CLS) {
        parser_advance(parser);
        cls_stmt_t* cls;
        CHECK_ERR(alloc_ast_node_data((void**)&cls, *node, NODE_CLS, sizeof(cls_stmt_t)));
        cls->color = NULL;
        // CLS might have a color next
        if (parser->current.type != TOKEN_NEWLINE && parser->current.type != TOKEN_EOF) {
            cls->color = arena_alloc(sizeof(expr_node_t));
            CHECK_OOM_ERROR(cls->color, &parser->current);
            CHECK_ERR(parse_expression(parser, cls->color));
        }
        return SUCCESS();
    }

    if (parser->current.type == TOKEN_KW_INKEY) {
        eval_stmt_t* eval;
        CHECK_ERR(alloc_ast_node_data((void**)&eval, *node, NODE_EVAL, sizeof(eval_stmt_t)));
        eval->expr.type = EXPR_INKEY;
        parser_advance(parser);
        return SUCCESS();
    }

    // function call: identifier followed by left parenthesis
    if (parser->current.type == TOKEN_IDENTIFIER && parser->peek_token.type == TOKEN_LPAREN) {
        token_t fn_ident = parser->current;
        parser_advance(parser);

        eval_stmt_t* eval;
        CHECK_ERR(alloc_ast_node_data((void**)&eval, *node, NODE_EVAL, sizeof(eval_stmt_t)));
        CHECK_ERR(parse_call(parser, &eval->expr, fn_ident));
        return SUCCESS();
    }

    // array initialization, expected: DIM x(2) <-> TOKEN_KW_DIM TOKEN_IDENT TOKEN_LPAREN TOKEN_INT_LITERAL TOKEN_RPAREN

    if (parser->current.type == TOKEN_KW_DIM) {
        if (parser->local_table != NULL) {
            return ERROR_AT_LINE(parser->current.line_number, "DIM NOT ALLOWED IN FUNCTION");
        }
        parser_advance(parser);
        // after DIM there should be an identifier
        if (parser->current.type != TOKEN_IDENTIFIER) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED IDENTIFIER");
        }

        // variable name
        if (symbol_exists(parser->symbol_table, parser->current.start, parser->current.length)) {
            return ERROR_AT_LINE(parser->current.line_number, "VARIABLE ALREADY DEFINED");
        }
        uint8_t var_slot;
        error_t err = symbol_table_get_or_create(&var_slot, parser->symbol_table, parser->current.start,
                                                 parser->current.length);
        if (err.is_error) {
            return err;
        }
        parser_advance(parser);

        if (!parser_match(parser, TOKEN_LPAREN)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED (");
        }

        // size, for now we accept only int literals
        if (parser->current.type != TOKEN_INT_LITERAL) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED ARRAY SIZE");
        }

        int size = atoi(parser->current.start);
        if (size <= 0) {
            return ERROR_AT_LINE(parser->current.line_number, "ARRAY LENGTH LESS THAN 0");
        }
        parser_advance(parser);

        if (!parser_match(parser, TOKEN_RPAREN)) {
            return ERROR_AT_LINE(parser->current.line_number, "EXPECTED )");
        }

        parser->symbol_table->symbols[var_slot].val.type = VAL_ARRAY;
        runtime_val_t* val = &parser->symbol_table->symbols[var_slot].val;
        val->type = VAL_ARRAY;

        // initializing the array here ... at some point i will add a function
        val->data.array_val.size = size;
        val->data.array_val.items = arena_alloc(sizeof(runtime_val_t) * size);
        if (val->data.array_val.items == NULL) {
            return ERROR_AT_LINE(parser->current.line_number, "OUT OF MEMORY");
        }

        for (int i = 0; i < size; i++) {
            val->data.array_val.items[i].type = VAL_INT;
            val->data.array_val.items[i].data.int_val = 0;
        }

        // we just move to next statement since DIM is handled at parsing time
        goto parse_statement_next;
    }

    // TEXT x_expr, y_expr, text_expr, color_expr
    if (parser->current.type == TOKEN_KW_TEXT) {
        parser_advance(parser);

        text_stmt_t* text_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&text_stmt, *node, NODE_TEXT, sizeof(text_stmt_t)));

        CHECK_ERR(parse_expression(parser, &text_stmt->x));
        CHECK_ERR(parser_match_comma(parser));
        CHECK_ERR(parse_expression(parser, &text_stmt->y));
        CHECK_ERR(parser_match_comma(parser));
        CHECK_ERR(parse_expression(parser, &text_stmt->text));
        CHECK_ERR(parser_match_comma(parser));
        CHECK_ERR(parse_expression(parser, &text_stmt->color));
        // optional background
        if (parser->current.type == TOKEN_COMMA) {
            text_stmt->with_background = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &text_stmt->background));
        } else {
            text_stmt->with_background = false;
        }

        return SUCCESS();
    }

    // CIRCLE x, y, radius, stroke, fill; fill is optional
    if (parser->current.type == TOKEN_KW_CIRCLE) {
        parser_advance(parser);

        circle_stmt_t* circle_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&circle_stmt, *node, NODE_CIRCLE, sizeof(circle_stmt_t)));

        CHECK_ERR(parse_expression(parser, &circle_stmt->x));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &circle_stmt->y));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &circle_stmt->radius));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &circle_stmt->stroke));

        // optional fill
        if (parser->current.type == TOKEN_COMMA) {
            circle_stmt->filled = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &circle_stmt->fill));
        } else {
            circle_stmt->filled = false;
        }
        return SUCCESS();
    }

    // PSET x, y, color
    if (parser->current.type == TOKEN_KW_PSET) {
        parser_advance(parser);

        pset_stmt_t* pset_stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&pset_stmt, *node, NODE_PSET, sizeof(pset_stmt_t)));

        CHECK_ERR(parse_expression(parser, &pset_stmt->x));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &pset_stmt->y));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &pset_stmt->color));
        return SUCCESS();
    }

    // TRI x1, y1, x2, y2, x3, y3, stroke[, fill]
    if (parser->current.type == TOKEN_KW_TRI) {
        parser_advance(parser);

        tri_stmt_t* stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_TRI, sizeof(tri_stmt_t)));

        CHECK_ERR(parse_expression(parser, &stmt->x1));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y1));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->x2));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y2));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->x3));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y3));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->stroke));

        // optional fill
        if (parser->current.type == TOKEN_COMMA) {
            stmt->filled = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->fill));
        } else {
            stmt->filled = false;
        }

        return SUCCESS();
    }

    // ELLIPSE x, y, rx, ry, stroke[, fill]
    if (parser->current.type == TOKEN_KW_ELLIPSE) {
        parser_advance(parser);

        ellipse_stmt_t* stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_ELLIPSE, sizeof(ellipse_stmt_t)));

        CHECK_ERR(parse_expression(parser, &stmt->x));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->rx));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->ry));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->stroke));

        // optional fill
        if (parser->current.type == TOKEN_COMMA) {
            stmt->filled = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->fill));
        } else {
            stmt->filled = false;
        }

        return SUCCESS();
    }

    // REXT x, y, width, height, stroke[, fill]
    if (parser->current.type == TOKEN_KW_RECT) {
        parser_advance(parser);

        rect_stmt_t* stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_RECT, sizeof(rect_stmt_t)));

        CHECK_ERR(parse_expression(parser, &stmt->x));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->width));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->height));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->stroke));

        // optional fill
        if (parser->current.type == TOKEN_COMMA) {
            stmt->filled = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->fill));
        } else {
            stmt->filled = false;
        }

        return SUCCESS();
    }

    // LINE x1, y1, x2, y2, stroke
    if (parser->current.type == TOKEN_KW_LINE) {
        parser_advance(parser);

        line_stmt_t* stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_LINE, sizeof(line_stmt_t)));

        CHECK_ERR(parse_expression(parser, &stmt->x1));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y1));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->x2));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->y2));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->stroke));

        return SUCCESS();
    }

    // ARC x, y, radius, start, end, stroke, fill; fill is optional
    if (parser->current.type == TOKEN_KW_ARC) {
        parser_advance(parser);

        arc_stmt_t* stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_ARC, sizeof(arc_stmt_t)));

        CHECK_ERR(parse_expression(parser, &stmt->cx));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->cy));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->radius));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->start));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->end));
        CHECK_ERR(parser_match_comma(parser));

        CHECK_ERR(parse_expression(parser, &stmt->stroke));

        // optional fill
        if (parser->current.type == TOKEN_COMMA) {
            stmt->filled = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->fill));
        } else {
            stmt->filled = false;
        }
        return SUCCESS();
    }

    // PLAY note [, duration_ms [, volume [, instrument [, channel]]]]
    if (parser->current.type == TOKEN_KW_PLAY) {
        parser_advance(parser);

        play_stmt_t *stmt;
        CHECK_ERR(alloc_ast_node_data((void**)&stmt, *node, NODE_PLAY, sizeof(play_stmt_t)));

        stmt->with_duration = false;
        stmt->with_volume = false;
        stmt->with_instrument = false;
        stmt->with_channel = false;

        CHECK_ERR(parse_expression(parser, &stmt->note));

        if (parser->current.type == TOKEN_COMMA) {
            stmt->with_duration = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->duration));
        }

        if (parser->current.type == TOKEN_COMMA) {
            stmt->with_volume = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->volume));
        }

        if (parser->current.type == TOKEN_COMMA) {
            stmt->with_instrument = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->instrument));
        }

        if (parser->current.type == TOKEN_COMMA) {
            stmt->with_channel = true;
            parser_advance(parser);
            CHECK_ERR(parse_expression(parser, &stmt->channel));
        }

        return SUCCESS();
    }
    
    prg32_debug("Unexpected token, type: %d", parser->current.type);

    return ERROR_AT_LINE(parser->current.line_number, "UNEXPECTED TOKEN");
}

static error_t prescan_functions(const char* src, size_t len, func_table_t* func_table) {
    func_table->items = NULL;
    func_table->count = 0;

    lexer_t lex;
    lexer_init(&lex, src, len);
    uint16_t count = 0;
    token_type_t prev_type = TOKEN_EOF;
    for (token_t tok = lexer_next(&lex); tok.type != TOKEN_EOF; tok = lexer_next(&lex)) {
        if (tok.type == TOKEN_KW_FUNCTION && prev_type != TOKEN_KW_END) {
            count++;
        }
        prev_type = tok.type;
    }
    if (count == 0) {
        return SUCCESS();
    }

    func_table->items = arena_alloc(sizeof(user_func_t) * count);
    if (!func_table->items) {
        return ERROR_AT_LINE(1, "OUT OF MEMORY");
    }
    memset(func_table->items, 0, sizeof(user_func_t) * count);

    lexer_init(&lex, src, len);
    prev_type = TOKEN_EOF;
    for (token_t tok = lexer_next(&lex); tok.type != TOKEN_EOF; tok = lexer_next(&lex)) {
        if (tok.type == TOKEN_KW_FUNCTION && prev_type != TOKEN_KW_END) {
            token_t ident = lexer_next(&lex);
            if (ident.type != TOKEN_IDENTIFIER) {
                return ERROR_AT_LINE(ident.line_number, "EXPECTED FUNCTION NAME");
            }
            char* name = arena_alloc(ident.length + 1);
            if (!name) return ERROR_AT_LINE(ident.line_number, "OUT OF MEMORY");
            memcpy(name, ident.start, ident.length);
            name[ident.length] = '\0';

            enum builtin_fn_id dummy_id;
            if (builtin_function_id(&dummy_id, name) || find_user_func(func_table, name, ident.length) >= 0) {
                return ERROR(&ident, "FUNCTION ALREADY DEFINED");
            }

            token_t lparen = lexer_next(&lex);
            if (lparen.type != TOKEN_LPAREN) {
                return ERROR_AT_LINE(lparen.line_number, "EXPECTED (");
            }

            uint8_t arity = 0;
            token_t p = lexer_next(&lex);
            if (p.type != TOKEN_RPAREN) {
                for (;;) {
                    if (p.type != TOKEN_IDENTIFIER) {
                        return ERROR_AT_LINE(p.line_number, "EXPECTED PARAMETER");
                    }
                    arity++;
                    if (arity > BASIC_MAX_CALL_ARGS) {
                        return ERROR_AT_LINE(p.line_number, "TOO MANY PARAMETERS");
                    }
                    p = lexer_next(&lex);
                    if (p.type == TOKEN_COMMA) {
                        p = lexer_next(&lex);
                        continue;
                    }
                    if (p.type == TOKEN_RPAREN) {
                        break;
                    }
                    return ERROR_AT_LINE(p.line_number, "EXPECTED )");
                }
            }

            user_func_t* fn = &func_table->items[func_table->count++];
            fn->name = name;
            fn->arity = arity;
            fn->local_count = arity;
            fn->body = NULL;
            prev_type = TOKEN_RPAREN;
            continue;
        }
        prev_type = tok.type;
    }
    return SUCCESS();
}

static error_t parse_function_def(parser_ctx_t* parser) {
    parser_advance(parser);  // FUNCTION
    token_t ident = parser->current;
    int fn_id = find_user_func(parser->func_table, ident.start, ident.length);
    if (fn_id < 0) {
        return ERROR(&ident, "FUNCTION NOT FOUND");
    }
    user_func_t* fn = &parser->func_table->items[fn_id];
    parser_advance(parser);  // ident
    parser_advance(parser);  // '('

    symbol_table_t* local_table = arena_alloc(sizeof(symbol_table_t));
    symbol_table_t* shared_table = arena_alloc(sizeof(symbol_table_t));
    if (!local_table || !shared_table) {
        arena_free(local_table);
        arena_free(shared_table);
        return ERROR_AT_LINE(ident.line_number, "OUT OF MEMORY");
    }
    symbol_table_init(local_table);
    symbol_table_init(shared_table);

    error_t err = SUCCESS();
    if (parser->current.type != TOKEN_RPAREN) {
        do {
            uint8_t slot;
            err = symbol_table_get_or_create(&slot, local_table, parser->current.start, parser->current.length);
            if (err.is_error) goto cleanup;
            parser_advance(parser);
        } while (parser_match(parser, TOKEN_COMMA));
    }
    parser_advance(parser);  // ')'

    while (parser->current.type == TOKEN_NEWLINE) {
        parser_advance(parser);
    }

    while (parser->current.type == TOKEN_KW_SHARED) {
        parser_advance(parser);
        do {
            if (parser->current.type != TOKEN_IDENTIFIER) {
                err = ERROR_AT_LINE(parser->current.line_number, "EXPECTED IDENTIFIER");
                goto cleanup;
            }
            if (symbol_exists(local_table, parser->current.start, parser->current.length)) {
                err = ERROR_AT_LINE(parser->current.line_number, "SHARED CONFLICTS WITH PARAMETER");
                goto cleanup;
            }
            uint8_t dummy;
            err = symbol_table_get_or_create(&dummy, shared_table, parser->current.start, parser->current.length);
            if (err.is_error) goto cleanup;
            parser_advance(parser);
        } while (parser_match(parser, TOKEN_COMMA));

        while (parser->current.type == TOKEN_NEWLINE) {
            parser_advance(parser);
        }
    }

    parser->local_table = local_table;
    parser->shared_table = shared_table;

    ast_node_t head_dummy = {0};
    ast_node_t* curr = &head_dummy;
    for (;;) {
        while (parser->current.type == TOKEN_NEWLINE) {
            parser_advance(parser);
        }
        if (parser->current.type == TOKEN_KW_END || parser->current.type == TOKEN_EOF) {
            break;
        }
        ast_node_t* stmt;
        err = parse_statement(&stmt, parser, NULL);
        if (err.is_error) goto cleanup;
        curr->next = stmt;
        curr = curr->next;
    }

    if (!parser_match(parser, TOKEN_KW_END) || !parser_match(parser, TOKEN_KW_FUNCTION)) {
        err = ERROR_AT_LINE(parser->current.line_number, "EXPECTED 'END FUNCTION'");
        goto cleanup;
    }

    fn->body = head_dummy.next;
    fn->local_count = local_table->symbol_count;

cleanup:
    parser->local_table = NULL;
    parser->shared_table = NULL;
    arena_free(local_table);
    arena_free(shared_table);
    return err;
}

error_t parser_parse(ast_node_t** program, const char* src, size_t len, symbol_table_t* symbol_table,
                     func_table_t* func_table) {
    CHECK_ERR(prescan_functions(src, len, func_table));

    parser_ctx_t parser;
    parser.symbol_table = symbol_table;
    parser.local_table = NULL;
    parser.shared_table = NULL;
    parser.func_table = func_table;
    lexer_init(&parser.lexer, src, len);
    parser.has_error = false;

    // calling advance twice to initialize current and next (peek_token)
    parser_advance(&parser);
    parser_advance(&parser);

    ast_node_t head_dummy = {0};
    ast_node_t* curr = &head_dummy;

    while (parser.current.type != TOKEN_EOF && !parser.has_error) {
        while (parser.current.type == TOKEN_NEWLINE) {
            parser_advance(&parser);
        }
        if (parser.current.type == TOKEN_EOF || parser.current.type == TOKEN_KW_FUNCTION) {
            break;
        }
        ast_node_t* statement;
        error_t err = parse_statement(&statement, &parser, NULL);
        if (err.is_error) {
            return err;
        }
        if (statement == NULL) {
            break;
        }
        curr->next = statement;
        curr = statement;
        curr->next = NULL;
    }

    while (parser.current.type != TOKEN_EOF && !parser.has_error) {
        while (parser.current.type == TOKEN_NEWLINE) {
            parser_advance(&parser);
        }
        if (parser.current.type == TOKEN_EOF) {
            break;
        }
        if (parser.current.type != TOKEN_KW_FUNCTION) {
            return ERROR_AT_LINE(parser.current.line_number, "STATEMENTS NOT ALLOWED AFTER FUNCTION");
        }
        CHECK_ERR(parse_function_def(&parser));
    }

    // TODO: validate AST

    if (head_dummy.next) {
        head_dummy.next->parent = NULL;
    }
    *program = head_dummy.next;
    return SUCCESS();
}
