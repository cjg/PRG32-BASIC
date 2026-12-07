//
// Created by Giuseppe Coviello on 11/17/26.
//

#include "parser.h"

#include <assert.h>
#include <prg32.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#include "ast.h"
#include "fp.h"
#include "lexer.h"

// parser context tracking lexer state and lookahead token
typedef struct {
    lexer_t lexer;
    token_t current;
    token_t peek_token;
    symbol_table_t* symbol_table;
    bool has_error;
} parser_ctx_t;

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

static error_t parse_call(parser_ctx_t* parser, expr_node_t** node, token_t ident);

static error_t parse_expression(parser_ctx_t* parser, expr_node_t** expr);

static error_t parse_expression_bp(parser_ctx_t* parser, expr_node_t** node, precedence_t min_prec);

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
// @brief Allocates and initializes an expression AST node from the static arena.
//
static expr_node_t* alloc_expr_node(parser_ctx_t* parser, int type, uint32_t line_number) {
    expr_node_t* node = (expr_node_t*)arena_alloc(sizeof(expr_node_t));
    if (!node) {
        parser->has_error = true;
        return NULL;
    }
    node->type = type;
    node->line_number = line_number;
    return node;
}

//
// @brief Advances parser lookahead tokens.
//
static void parser_advance(parser_ctx_t* parser) {
    parser->current = parser->peek_token;
    parser->peek_token = lexer_next(&parser->lexer);
    prg32_debug("Current lexer token type: %d", parser->current.type);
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
static error_t parse_prefix(parser_ctx_t* parser, expr_node_t** node) {
    token_t tok = parser->current;
    prg32_debug("parse_prefix() token type: %d", tok.type);

    if (tok.type == TOKEN_LPAREN) {
        parser_advance(parser);
        expr_node_t* inner = NULL;
        error_t err = parse_expression_bp(parser, &inner, PREC_NONE);
        if (err.is_error) {
            return err;
        }
        if (!parser_match(parser, TOKEN_RPAREN)) {
            arena_free(inner);
            return ERROR_AT_LINE(parser->current.line, "EXPECTED )");
        }
        *node = inner;
        return SUCCESS();
    }

    if (tok.type == TOKEN_NOT || tok.type == TOKEN_MINUS || tok.type == TOKEN_PLUS) {
        precedence_t prec = (tok.type == TOKEN_NOT) ? PREC_NOT : PREC_UNARY;
        prg32_debug("parse_prefix() UNARY %d", tok.type);
        parser_advance(parser);
        expr_node_t* operand;
        error_t err = parse_expression_bp(parser, &operand, prec);
        if (err.is_error) {
            return err;
        }
        *node = alloc_expr_node(parser, EXPR_UNARY, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        (*node)->data.unary.op = tok.type;
        (*node)->data.unary.expr = operand;
        return SUCCESS();
    }

    if (tok.type == TOKEN_INT_LITERAL) {
        *node = alloc_expr_node(parser, EXPR_INT_LITERAL, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        (*node)->data.int_val = (int32_t)atoi(tok.start);
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_REAL_LITERAL) {
        *node = alloc_expr_node(parser, EXPR_REAL_LITERAL, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        (*node)->data.real_val = fp_parse_qnum(tok.start);
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_STR_LITERAL) {
        *node = alloc_expr_node(parser, EXPR_STR_LITERAL, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        char* ptr = arena_alloc(tok.length + 1);
        memset(ptr, 0, tok.length + 1);
        memcpy(ptr, tok.start, tok.length);
        (*node)->data.str_val = (string_val_t){.ptr = ptr, .len = (uint16_t)tok.length, .is_literal = true};
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_KW_INKEY) {
        *node = alloc_expr_node(parser, EXPR_INKEY, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        parser_advance(parser);
        return SUCCESS();
    }

    if (tok.type == TOKEN_IDENTIFIER) {
        if (parser->peek_token.type == TOKEN_LPAREN) {
            // function call
            parser_advance(parser);
            return parse_call(parser, node, tok);
        }
        *node = alloc_expr_node(parser, EXPR_VARIABLE, tok.line);
        if (!*node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        error_t err = symbol_table_get_or_create(&(*node)->data.var_slot, parser->symbol_table, tok.start, tok.length);
        if (err.is_error) {
            arena_free(*node);
            return err;
        }
        parser_advance(parser);
        return SUCCESS();
    }

    return ERROR_AT_LINE(parser->current.line, "EXPECTED EXPRESSION");
}

/**
 * @brief Pratt parsing expression precedence router
 */
static error_t parse_expression_bp(parser_ctx_t* parser, expr_node_t** node, precedence_t min_prec) {
    prg32_debug("parse_expression_bp(min_prec=%d)", min_prec);

    expr_node_t* left;
    error_t err = parse_prefix(parser, &left);
    if (err.is_error) {
        return err;
    }

    prg32_debug("parse_expression_bp(): left->type = %d", left->type);

    for (;;) {
        precedence_t prec = get_infix_precedence(parser->current.type);
        if (prec <= min_prec) {
            break;
        }

        token_t op_token = parser->current;
        parser_advance(parser);

        expr_node_t* right;
        err = parse_expression_bp(parser, &right, prec);
        if (err.is_error) {
            return err;
        }

        expr_node_t* bin_node = alloc_expr_node(parser, EXPR_BINARY, op_token.line);
        if (!bin_node) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        bin_node->data.binary.op = op_token.type;
        bin_node->data.binary.left = left;
        bin_node->data.binary.right = right;
        left = bin_node;
    }

    *node = left;
    return SUCCESS();
}

static error_t parse_expression(parser_ctx_t* parser, expr_node_t** expr) {
    return parse_expression_bp(parser, expr, PREC_NONE);
}

static error_t parse_call(parser_ctx_t* parser, expr_node_t** call, token_t ident) {
    prg32_debug("parse_call()");
    // Consume '('
    parser_advance(parser);

    *call = alloc_expr_node(parser, EXPR_CALL, ident.line);
    if (!call) {
        return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
    }

    char* fn = arena_alloc(ident.length + 1);
    memset(fn, 0, ident.length + 1);
    memcpy(fn, ident.start, ident.length);

    (*call)->data.call.fn_name = fn;
    (*call)->data.call.arg_count = 0;
    (*call)->data.call.args = NULL;

    if (parser->current.type != TOKEN_RPAREN) {
        expr_node_t args = {0};
        args.next = NULL;
        expr_node_t* curr = &args;
        (*call)->data.call.arg_count = 0;
        prg32_debug("parsing call args");
        
        do {
            expr_node_t* arg;
            error_t err = parse_expression(parser, &arg);
            if (err.is_error) {
                return err;
            }
            arg->next = NULL;
            curr->next = arg;
            curr = curr->next;
            (*call)->data.call.arg_count += 1;
        } while (parser_match(parser, TOKEN_COMMA));
        (*call)->data.call.args = args.next;
        prg32_debug("done parsing call args");
    }

    if (!parser_match(parser, TOKEN_RPAREN)) {
        return ERROR_AT_LINE(parser->current.line, "EXPECTED )");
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

static error_t parse_if_statement(ast_node_t* node, parser_ctx_t* parser) {
    node->type = NODE_IF;
    node->data.if_stmt.then_body = NULL;
    node->data.if_stmt.else_body = NULL;

    parser_advance(parser);  // consume IF
    error_t err = parse_expression(parser, &node->data.if_stmt.cond);
    if (err.is_error) {
        return err;
    }

    if (!parser_match(parser, TOKEN_KW_THEN)) {
        return ERROR_AT_LINE(parser->current.line, "EXPECTED 'THEN'");
    }

    // Single-line IF: IF cond THEN stmt [ELSE stmt]
    if (parser->current.type != TOKEN_NEWLINE && parser->current.type != TOKEN_EOF) {
        err = parse_statement(&node->data.if_stmt.then_body, parser, node);
        if (err.is_error) {
            return err;
        }
        if (parser_match(parser, TOKEN_KW_ELSE)) {
            if (parser->current.type == TOKEN_NEWLINE || parser->current.type == TOKEN_EOF) {
                return ERROR_AT_LINE(parser->current.line, "EXPECTED STATEMENT AFTER 'ELSE'");
            }
            err = parse_statement(&node->data.if_stmt.else_body, parser, node);
            if (err.is_error) {
                return err;
            }
        }
        return SUCCESS();
    }

    // Multi-line IF block
    err = parse_if_block(parser, node, &node->data.if_stmt.then_body, true);
    if (err.is_error) {
        return err;
    }

    if (parser_match(parser, TOKEN_KW_ELSE)) {
        if (parser->current.type == TOKEN_KW_IF) {
            // Chained ELSE IF ... END IF
            ast_node_t* else_if = (ast_node_t*)arena_alloc(sizeof(ast_node_t));
            if (!else_if) {
                return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
            }
            else_if->parent = node;
            else_if->line_number = parser->current.line;
            else_if->next = NULL;
            node->data.if_stmt.else_body = else_if;
            return parse_if_statement(else_if, parser);
        }

        if (parser->current.type != TOKEN_NEWLINE && parser->current.type != TOKEN_EOF) {
            return ERROR_AT_LINE(parser->current.line, "EXPECTED NEWLINE AFTER 'ELSE'");
        }

        err = parse_if_block(parser, node, &node->data.if_stmt.else_body, false);
        if (err.is_error) {
            return err;
        }
    }

    if (!parser_match(parser, TOKEN_KW_END) || !parser_match(parser, TOKEN_KW_IF)) {
        return ERROR_AT_LINE(parser->current.line, "EXPECTED 'END IF'");
    }

    return SUCCESS();
}

//
// @brief Parses an individual statement node.
//
static error_t parse_statement(ast_node_t** node, parser_ctx_t* parser, ast_node_t* parent) {
    prg32_debug("Current token type: %d\n", parser->current.type);
    // skip newlines
    while (parser->current.type == TOKEN_NEWLINE) {
        prg32_debug("Advancing NL");
        parser_advance(parser);
    }

    // reached end of file
    if (parser->current.type == TOKEN_EOF) {
        *node = NULL;
        return SUCCESS();
    }

    prg32_debug("Parsing statement %d at '%s'", parser->current.type, parser->current.start);

    *node = (ast_node_t*)arena_alloc(sizeof(ast_node_t));
    if (!*node) {
        return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
    }

    (*node)->parent = parent;
    (*node)->line_number = parser->current.line;
    (*node)->next = NULL;

    // Assignment: var = expr
    if (parser->current.type == TOKEN_IDENTIFIER && parser->peek_token.type == TOKEN_ASSIGN) {
        token_t id_token = parser->current;
        parser_advance(parser);
        if (parser->current.type == TOKEN_ASSIGN) {
            parser_advance(parser);
            (*node)->type = NODE_ASSIGN;
            error_t err = symbol_table_get_or_create(&(*node)->data.assign.var_slot, parser->symbol_table,
                                                     id_token.start, id_token.length);
            if (err.is_error) {
                arena_free(*node);
                return err;
            }
            return parse_expression(parser, &(*node)->data.assign.expr);
        }
    }

    // PRINT statement
    if (parser->current.type == TOKEN_KW_PRINT) {
        (*node)->type = NODE_PRINT;
        parser_advance(parser);

        expr_node_t head = {0};
        expr_node_t* current = &head;
        do {
            expr_node_t* expr;
            error_t err = parse_expression(parser, &expr);
            if (err.is_error) {
                return err;
            }
            current->next = expr;
            expr->next = NULL;
            current = current->next;
        } while (parser_match(parser, TOKEN_COMMA));

        (*node)->data.print_stmt.expr = head.next;
        return SUCCESS();
    }

    /* WHILE Loop */
    if (parser->current.type == TOKEN_KW_WHILE) {
        prg32_debug("WHILE loop");
        (*node)->type = NODE_WHILE;
        parser_advance(parser);
        error_t err = parse_expression(parser, &(*node)->data.while_stmt.cond);
        if (err.is_error) {
            return err;
        }
        prg32_debug("Parsed loop condition %p", (*node)->data.while_stmt.cond);

        ast_node_t head_dummy = {0};
        ast_node_t* curr = &head_dummy;
        bool end_found = false;
        for (;;) {
            while (parser->current.type == TOKEN_NEWLINE) {
                parser_advance(parser);
            }
            if (parser->current.type == TOKEN_KW_END || parser->current.type == TOKEN_EOF) {
                break;
            }
            prg32_debug("Parsing WHILE body, current type: %d", parser->current.type);
            ast_node_t* next;
            // FIXME: check for END
            err = parse_statement(&next, parser, *node);
            if (err.is_error) {
                return err;
            }
            curr->next = next;
            curr = curr->next;
        }
        // go back to evaluate condition
        curr->next = *node;
        (*node)->data.while_stmt.body = head_dummy.next;

        if ((!end_found && !parser_match(parser, TOKEN_KW_END)) || !parser_match(parser, TOKEN_KW_WHILE)) {
            return ERROR_AT_LINE(parser->current.line, "EXPECTED 'END WHILE'");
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

        expr_node_t* prompt;
        error_t err = parse_expression(parser, &prompt);
        if (err.is_error) {
            return err;
        }
        if (!parser_match(parser, TOKEN_COMMA)) {
            return ERROR_AT_LINE(parser->current.line, "EXPECTED COMMA");
        }
        if (parser->current.type != TOKEN_IDENTIFIER) {
            return ERROR_AT_LINE(parser->current.line, "EXPECTED IDENTIFIER");
        }
        uint8_t var_slot;
        err = symbol_table_get_or_create(&var_slot, parser->symbol_table, parser->current.start,
                                         parser->current.length);
        if (err.is_error) {
            return err;
        }
        (*node)->type = NODE_INPUT;
        (*node)->data.input_stmt.var_slot = var_slot;
        (*node)->data.input_stmt.prompt = prompt;
        parser_advance(parser);
        prg32_debug("Parsed INPUT statement");
        return SUCCESS();
    }

    if (parser->current.type == TOKEN_KW_CLS) {
        parser_advance(parser);
        (*node)->type = NODE_CLS;
        return SUCCESS();
    }

    if (parser->current.type == TOKEN_KW_INKEY) {
        expr_node_t* expr = arena_alloc(sizeof(expr_node_t));
        if (!expr) {
            return ERROR_AT_LINE(parser->current.line, "OUT OF MEMORY");
        }
        expr->type = EXPR_INKEY;
        (*node)->type = NODE_EVAL;
        (*node)->data.eval.expr = expr;
        parser_advance(parser);
        return SUCCESS();
    }

    // function call: identifier followed by left parenthesis
    if (parser->current.type == TOKEN_IDENTIFIER && parser->peek_token.type == TOKEN_LPAREN) {
        token_t fn_ident = parser->current;
        parser_advance(parser);

        expr_node_t* call_expr;
        error_t err = parse_call(parser, &call_expr, fn_ident);
        if (err.is_error) {
            return err;
        }
        (*node)->type = NODE_EVAL;
        (*node)->data.eval.expr = call_expr;
        return SUCCESS();
    }

    return ERROR_AT_LINE(parser->current.line, "UNEXPECTED TOKEN");
}

error_t parser_parse(ast_node_t** program, const char* src, size_t len, symbol_table_t* symbol_table) {
    parser_ctx_t parser;
    parser.symbol_table = symbol_table;
    lexer_init(&parser.lexer, src, len);
    parser.has_error = false;

    // calling advance twice to initialize current and next (peek_token)
    parser_advance(&parser);
    parser_advance(&parser);

    ast_node_t head_dummy = {0};
    ast_node_t* curr = &head_dummy;

    while (parser.current.type != TOKEN_EOF && !parser.has_error) {
        prg32_debug("Parsing statement |%s|\n", parser.current.start);
        ast_node_t* statement;
        error_t err = parse_statement(&statement, &parser, NULL);
        if (err.is_error) {
            return err;
        }
        // reached EOF
        if (statement == NULL) {
            break;
        }
        prg32_debug("Parsed statement type %d\n", statement->type);
        curr->next = statement;
        curr = statement;
        curr->next = NULL;
    }

    // TODO: validate AST

    if (head_dummy.next) {
        head_dummy.next->parent = NULL;
    }
    *program = head_dummy.next;
    return SUCCESS();
}
