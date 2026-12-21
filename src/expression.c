//
// Created by Giuseppe Coviello on 11/24/26.
//

#include "expression.h"

#include <assert.h>
#include <prg32.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "arena.h"
#include "ast.h"
#include "basic_rt.h"
#include "builtin.h"
#include "error.h"
#include "lexer.h"
#include "mini_ctype.h"
#include "symbol_table.h"
#include "types.h"

//
// Evaluate a logical AND / OR expression with short-circuiting
//
static error_t eval_logical(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    runtime_val_t left;
    CHECK_ERR(eval_expression(expr->data.binary.left, &left, symbols));

    if (left.type != VAL_INT) {
        return RUNTIME_ERR(expr, "LOGICAL OPERAND MUST BE AN INTEGER");
    }

    if (expr->data.binary.op == TOKEN_AND && left.data.int_val == 0) {
        out_val->type = VAL_INT;
        out_val->data.int_val = 0;
        return SUCCESS();
    }

    if (expr->data.binary.op == TOKEN_OR && left.data.int_val != 0) {
        out_val->type = VAL_INT;
        out_val->data.int_val = 1;
        return SUCCESS();
    }

    runtime_val_t right;
    CHECK_ERR(eval_expression(expr->data.binary.right, &right, symbols));

    if (right.type != VAL_INT) {
        return RUNTIME_ERR(expr, "LOGICAL OPERAND MUST BE AN INTEGER");
    }

    out_val->type = VAL_INT;
    out_val->data.int_val = (right.data.int_val != 0) ? 1 : 0;
    return SUCCESS();
}

//
// Evaluate a binary expression
//
static error_t eval_binary(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    if (expr->data.binary.op == TOKEN_AND || expr->data.binary.op == TOKEN_OR) {
        return eval_logical(expr, out_val, symbols);
    }

    runtime_val_t left, right;
    CHECK_ERR(eval_expression(expr->data.binary.left, &left, symbols));

    CHECK_ERR(eval_expression(expr->data.binary.right, &right, symbols));

    // string concatenation
    if (expr->data.binary.op == TOKEN_PLUS && left.type == VAL_STR && right.type == VAL_STR) {
        uint16_t left_len = strlen(left.data.str_val);
        uint16_t right_len = strlen(right.data.str_val);
        uint16_t total_len = left_len + right_len + 1;
        char* p = arena_alloc(total_len);
        if (!p) {
            prg32_debug("out of memory concatenating strings");
            return RUNTIME_ERR(expr, "OUT OF MEMORY");
        }
        /* Safe concatenation into pool buffer */
        memset(p, 0, total_len);
        memcpy(p, left.data.str_val, left_len);
        memcpy(p + left_len, right.data.str_val, right_len);

        arena_free(left.data.str_val);
        arena_free(right.data.str_val);

        out_val->type = VAL_STR;
        out_val->data.str_val = p;
        return SUCCESS();
    }

    // promoting to REAL if one of the two is a REAL
    if (left.type == VAL_REAL && right.type == VAL_INT) {
        right.type = VAL_REAL;
        right.data.real_val = int_to_qnum(right.data.int_val);
    }

    if (left.type == VAL_INT && right.type == VAL_REAL) {
        left.type = VAL_REAL;
        left.data.real_val = int_to_qnum(left.data.int_val);
    }

    if (left.type == VAL_REAL && right.type == VAL_REAL) {
        qnum_t l = left.data.real_val;
        qnum_t r = right.data.real_val;
        out_val->type = VAL_REAL;
        switch (expr->data.binary.op) {
            case TOKEN_PLUS:
                out_val->data.real_val = qnum_add(l, r);
                break;
            case TOKEN_MINUS:
                out_val->data.real_val = qnum_sub(l, r);
                break;
            case TOKEN_ASTERISK:
                out_val->data.real_val = qnum_mul(l, r);
                break;
            case TOKEN_SLASH:
                if (qnum_eq(r, QNUM_ZERO)) return RUNTIME_ERR(expr, "DIVISION BY 0");
                out_val->data.real_val = qnum_div(l, r);
                break;
            case TOKEN_ASSIGN:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_eq(l, r) ? 1 : 0;
                break;
            case TOKEN_NEQ:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_eq(l, r) ? 0 : 1;
                break;
            case TOKEN_LT:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_lt(l, r) ? 1 : 0;
                break;
            case TOKEN_GT:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_gt(l, r) ? 1 : 0;
                break;
            case TOKEN_LTE:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_le(l, r) ? 1 : 0;
                break;
            case TOKEN_GTE:
                out_val->type = VAL_INT;
                out_val->data.int_val = qnum_ge(l, r) ? 1 : 0;
                break;
            default:
                return RUNTIME_ERR(expr, "UNEXPECTED BINARY EXPRESSION");
        }
        return SUCCESS();
    }

    // standard integer binary operations
    if (left.type == VAL_INT && right.type == VAL_INT) {
        int32_t l = left.data.int_val;
        int32_t r = right.data.int_val;
        out_val->type = VAL_INT;
        switch (expr->data.binary.op) {
            case TOKEN_PLUS:
                out_val->data.int_val = l + r;
                break;
            case TOKEN_MINUS:
                out_val->data.int_val = l - r;
                break;
            case TOKEN_ASTERISK:
                out_val->data.int_val = l * r;
                break;
            case TOKEN_SLASH:
                if (r == 0) return RUNTIME_ERR(expr, "DIVISION BY 0");
                out_val->data.int_val = l / r;
                break;
            case TOKEN_MOD:
                if (r == 0) return RUNTIME_ERR(expr, "DIVISION BY 0");
                out_val->data.int_val = l % r;
                break;
            case TOKEN_ASSIGN:
                out_val->data.int_val = (l == r) ? 1 : 0;
                break;
            case TOKEN_NEQ:
                out_val->data.int_val = (l != r) ? 1 : 0;
                break;
            case TOKEN_LT:
                out_val->data.int_val = (l < r) ? 1 : 0;
                break;
            case TOKEN_GT:
                out_val->data.int_val = (l > r) ? 1 : 0;
                break;
            case TOKEN_LTE:
                out_val->data.int_val = (l <= r) ? 1 : 0;
                break;
            case TOKEN_GTE:
                out_val->data.int_val = (l >= r) ? 1 : 0;
                break;
            default:
                return RUNTIME_ERR(expr, "UNEXPECTED BINARY EXPRESSION");
        }
        return SUCCESS();
    }

    if (left.type == VAL_STR && right.type == VAL_STR) {
        const char* l = left.data.str_val;
        uint16_t l_len = strlen(l);
        const char* r = right.data.str_val;
        uint16_t r_len = strlen(r);
        switch (expr->data.binary.op) {
            case TOKEN_ASSIGN:
                out_val->type = VAL_INT;
                out_val->data.int_val = (l_len == r_len && strncmp(l, r, l_len) == 0) ? 1 : 0;
                break;
            case TOKEN_NEQ:
                out_val->type = VAL_INT;
                out_val->data.int_val = (l_len != r_len || strncmp(l, r, l_len) != 0) ? 1 : 0;
                break;
            default:
                return RUNTIME_ERR(expr, "UNEXPECTED BINARY EXPRESSION");
        }
        arena_free(left.data.str_val);
        arena_free(right.data.str_val);
        return SUCCESS();
    }

    return RUNTIME_ERR(expr, "UNEXPECTED EXPRESSION");
}

static error_t eval_call(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t* symbols) {
    builtin_spec_t spec;
    if (!builtin_lookup_function(&spec, expr->data.call.fn_name)) {
        return RUNTIME_ERR(expr, "FUNCTION NOT FOUND");
    }
    if (expr->data.call.arg_count != spec.num_args) {
        return RUNTIME_ERR(expr, "FUNCTION ARGUMENTS COUNT MISMATCH");
    }
    if (spec.num_args != expr->data.call.arg_count) {
        return RUNTIME_ERR(expr, "ARG COUNT MISMATCH");
    }
    runtime_val_t args[BASIC_MAX_CALL_ARGS];
    int argc = 0;
    for (expr_node_t* arg = expr->data.call.args; arg != NULL; arg = arg->next) {
        CHECK_ERR(eval_expression(arg, &args[argc++], symbols));
    }
    error_t err = spec.execute(out_val, args);
    if (err.is_error) {
        return RUNTIME_ERR(expr, err.message);
    }

    // free all the arguments evaluated strings
    for (int i = 0; i < argc; i++) {
        if (args[i].type == VAL_STR) {
            arena_free(args[i].data.str_val);
        }
    }

    return SUCCESS();
}

static error_t eval_unary(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t* symbols) {
    runtime_val_t operand;
    CHECK_ERR(eval_expression(expr->data.unary.expr, &operand, symbols));

    switch (expr->data.unary.op) {
        case TOKEN_PLUS:
            if (operand.type != VAL_INT && operand.type != VAL_REAL) {
                return RUNTIME_ERR(expr, "INVALID VALUE TYPE FOR UNARY OPERATOR");
            }
            *out_val = operand;
            return SUCCESS();
        case TOKEN_MINUS:
            out_val->type = operand.type;
            if (operand.type == VAL_INT) {
                out_val->data.int_val = -operand.data.int_val;
            } else if (operand.type == VAL_REAL) {
                out_val->data.real_val = qnum_neg(operand.data.real_val);
            } else {
                return RUNTIME_ERR(expr, "INVALID VALUE TYPE FOR UNARY OPERATOR");
            }
            return SUCCESS();
        case TOKEN_NOT:
            if (operand.type != VAL_INT) {
                return RUNTIME_ERR(expr, "LOGICAL OPERAND MUST BE AN INTEGER");
            }
            out_val->type = VAL_INT;
            out_val->data.int_val = (operand.data.int_val == 0) ? 1 : 0;
            return SUCCESS();
        default:
            return RUNTIME_ERR(expr, "UNEXPECTED UNARY OPERATOR");
    }
}

static error_t eval_inkey(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t* symbols) {
    out_val->type = VAL_STR;
    uint16_t k = prg32_read_key();

    if (k == 0) {
        out_val->type = VAL_STR;
        out_val->data.str_val = arena_strdup("");
        if (out_val->data.str_val == NULL) {
            return ERROR(expr, "OUT OF MEMORY");
        }
        return SUCCESS();
    }

    if (isprint(k)) {
        char ch = (char)k;
        char* ptr = arena_alloc(2);
        if (ptr == NULL) {
            return RUNTIME_ERR(expr, "OUT OF MEMORY");
        }
        ptr[0] = ch;
        ptr[1] = 0;
        out_val->data.str_val = ptr;
    } else {
        out_val->data.str_val = arena_strdup("???");
    }

    return SUCCESS();
}

static error_t eval_array_deref(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t* symbols) {
    if (symbols[expr->data.deref.var_slot].val.type != VAL_ARRAY) {
        return ERROR_AT_LINE(expr->line_number, "NOT AN ARRAY");
    }
    runtime_val_t index;
    error_t err = eval_expression(expr->data.deref.index, &index, symbols);
    if (err.is_error) {
        return err;
    }
    if (index.type != VAL_INT) {
        return ERROR_AT_LINE(expr->line_number, "INVALID TYPE FOR INDEX");
    }
    if (index.data.int_val >= symbols[expr->data.deref.var_slot].val.data.array_val.size) {
        return ERROR_AT_LINE(expr->line_number, "INDEX OUT OF BOUND");
    }
    runtime_val_t* it = &(symbols[expr->data.deref.var_slot].val.data.array_val.items[index.data.int_val]);
    if (it->type == VAL_STR) {
        out_val->type = VAL_STR;
        out_val->data.str_val = arena_strdup(it->data.str_val);
        if (out_val->data.str_val == NULL) {
            return ERROR(expr, "OUT OF MEMORY");
        }
    } else {
        *out_val = *it;
    }
    return SUCCESS();
}

error_t eval_expression(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    assert(expr != NULL);
    
    switch (expr->type) {
        case EXPR_INT_LITERAL:
            out_val->type = VAL_INT;
            out_val->data.int_val = expr->data.int_val;
            return SUCCESS();

        case EXPR_REAL_LITERAL:
            out_val->type = VAL_REAL;
            out_val->data.real_val = expr->data.real_val;
            return SUCCESS();

        case EXPR_STR_LITERAL:
            out_val->type = VAL_STR;
            out_val->data.str_val = arena_strdup(expr->data.str_val);
            if (out_val->data.str_val == NULL) {
                return ERROR(expr, "OUT OF MEMORY");
            }
            return SUCCESS();

        case EXPR_VARIABLE: {
            runtime_val_t val = symbols[expr->data.var_slot].val;
            out_val->type = val.type;
            if (val.type == VAL_STR) {
                // always a copy
                out_val->data.str_val = arena_strdup(val.data.str_val);
                if (out_val->data.str_val == NULL) {
                    return ERROR(expr, "OUT OF MEMORY");
                }
                return SUCCESS();
            }
            if (val.type == VAL_ARRAY) {
                return ERROR(expr, "COPYING ARRAY");
            }
            *out_val = symbols[expr->data.var_slot].val;
            return SUCCESS();
        }
        case EXPR_UNARY:
            return eval_unary(expr, out_val, symbols);

        case EXPR_BINARY:
            return eval_binary(expr, out_val, symbols);

        case EXPR_CALL:
            return eval_call(expr, out_val, symbols);

        case EXPR_INKEY:
            return eval_inkey(expr, out_val, symbols);

        case EXPR_ARRAY_DEREF:
            return eval_array_deref(expr, out_val, symbols);

        default:
            return (error_t){true, expr->line_number, "UNEXPECTED EXPRESSION"};
    }
}

static error_t val_to_int(int32_t* int_val, runtime_val_t* val, uint16_t line_number) {
    if (val->type == VAL_INT) {
        *int_val = val->data.int_val;
        return SUCCESS();
    }

    if (val->type == VAL_REAL) {
        *int_val = qnum_to_int(val->data.real_val);
        return SUCCESS();
    }

    return ERROR_AT_LINE(line_number, "EXPECTED NUMBER");
}

error_t eval_expression_to_int(int32_t* out_val, expr_node_t* expr, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    runtime_val_t val;
    CHECK_ERR(eval_expression(expr, &val, symbols));
    CHECK_ERR(val_to_int(out_val, &val, expr->line_number));
    return SUCCESS();
}
