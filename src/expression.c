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
#include "list.h"
#include "mini_ctype.h"
#include "symbol_table.h"
#include "types.h"

typedef struct {
    expr_node_t* node;
    uint8_t state;
    runtime_val_t vals[BASIC_MAX_CALL_ARGS];
    expr_node_t* next_arg;
    uint8_t argc;
} expr_frame_t;

static void expr_frame_free(void* ptr) {
    expr_frame_t* f = (expr_frame_t*)ptr;
    if (!f) return;
    for (uint8_t i = 0; i < f->argc; i++) {
        if (f->vals[i].type == VAL_STR) {
            arena_free(f->vals[i].data.str_val);
        }
    }
    arena_free(f);
}

void eval_ctx_clear_to_base(eval_ctx_t* ctx) {
    if (!ctx || !ctx->stack) return;
    while (ctx->stack->count > ctx->base) {
        expr_frame_free(list_pop_back(ctx->stack));
    }
}

void eval_ctx_deliver_return(list_t* stack, runtime_val_t val) {
    if (!stack || !stack->tail) return;
    expr_frame_t* f = (expr_frame_t*)stack->tail->value;
    f->vals[0] = val;
}

static runtime_val_t* resolve_runtime_val(eval_ctx_t* ctx, uint8_t var_slot) {
    uint8_t idx = VAR_SLOT_INDEX(var_slot);
    if (VAR_IS_LOCAL(var_slot)) {
        return &ctx->locals[idx];
    }
    return &ctx->symbols[idx].val;
}

static error_t apply_binary(expr_node_t* expr, runtime_val_t left, runtime_val_t right, runtime_val_t* out_val) {

    // string concatenation
    if (expr->data.binary.op == TOKEN_PLUS && left.type == VAL_STR && right.type == VAL_STR) {
        uint16_t left_len = strlen(left.data.str_val);
        uint16_t right_len = strlen(right.data.str_val);
        uint16_t total_len = left_len + right_len + 1;
        char* p = arena_alloc(total_len);
        CHECK_OOM_ERROR(p, expr);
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
        right.data.real_val = (float)right.data.int_val;
    }

    if (left.type == VAL_INT && right.type == VAL_REAL) {
        left.type = VAL_REAL;
        left.data.real_val = (float)left.data.int_val;
    }

    if (left.type == VAL_REAL && right.type == VAL_REAL) {
        float l = left.data.real_val;
        float r = right.data.real_val;
        out_val->type = VAL_REAL;
        switch (expr->data.binary.op) {
            case TOKEN_PLUS:
                out_val->data.real_val = l + r;
                break;
            case TOKEN_MINUS:
                out_val->data.real_val = l - r;
                break;
            case TOKEN_ASTERISK:
                out_val->data.real_val = l * r;
                break;
            case TOKEN_SLASH:
                if (r == 0) return ERROR(expr, "DIVISION BY 0");
                out_val->data.real_val = l / r;
                break;
            case TOKEN_ASSIGN:
                out_val->type = VAL_INT;
                out_val->data.int_val = l == r ? 1 : 0;
                break;
            case TOKEN_NEQ:
                out_val->type = VAL_INT;
                out_val->data.int_val = l == r ? 0 : 1;
                break;
            case TOKEN_LT:
                out_val->type = VAL_INT;
                out_val->data.int_val = l < r ? 1 : 0;
                break;
            case TOKEN_GT:
                out_val->type = VAL_INT;
                out_val->data.int_val = l > r ? 1 : 0;
                break;
            case TOKEN_LTE:
                out_val->type = VAL_INT;
                out_val->data.int_val = l <= r ? 1 : 0;
                break;
            case TOKEN_GTE:
                out_val->type = VAL_INT;
                out_val->data.int_val = l >= r ? 1 : 0;
                break;
            default:
                return ERROR_UNEXPECTED(expr, "BINARY EXPRESSION");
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
                if (r == 0) return ERROR(expr, "DIVISION BY 0");
                out_val->data.int_val = l / r;
                break;
            case TOKEN_MOD:
                if (r == 0) return ERROR(expr, "DIVISION BY 0");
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
                return ERROR_UNEXPECTED(expr, "BINARY EXPRESSION");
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
                return ERROR_UNEXPECTED(expr, "BINARY EXPRESSION");
        }
        arena_free(left.data.str_val);
        arena_free(right.data.str_val);
        return SUCCESS();
    }

    return ERROR_UNEXPECTED(expr, "EXPRESSION");
}

static error_t apply_unary(expr_node_t* expr, runtime_val_t operand, runtime_val_t* out_val) {

    switch (expr->data.unary.op) {
        case TOKEN_PLUS:
            if (operand.type != VAL_INT && operand.type != VAL_REAL) {
                return ERROR_INVALID_VALUE(expr, "TYPE FOR UNARY OPERATOR");
            }
            *out_val = operand;
            return SUCCESS();
        case TOKEN_MINUS:
            out_val->type = operand.type;
            if (operand.type == VAL_INT) {
                out_val->data.int_val = -operand.data.int_val;
            } else if (operand.type == VAL_REAL) {
                out_val->data.real_val = -operand.data.real_val;
            } else {
                return ERROR_INVALID_VALUE(expr, "TYPE FOR UNARY OPERATOR");
            }
            return SUCCESS();
        case TOKEN_NOT:
            if (operand.type != VAL_INT) {
                return ERROR(expr, "LOGICAL OPERAND MUST BE AN INTEGER");
            }
            out_val->type = VAL_INT;
            out_val->data.int_val = (operand.data.int_val == 0) ? 1 : 0;
            return SUCCESS();
        default:
            return ERROR_UNEXPECTED(expr, "UNARY OPERATOR");
    }
}

static error_t eval_inkey(expr_node_t* expr, runtime_val_t* out_val) {
    out_val->type = VAL_STR;
    uint16_t k = basic_read_key();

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
            return ERROR(expr, "OUT OF MEMORY");
        }
        ptr[0] = ch;
        ptr[1] = 0;
        out_val->data.str_val = ptr;
    } else {
        out_val->data.str_val = arena_strdup("???");
    }

    return SUCCESS();
}

static error_t push_expr_frame(eval_ctx_t* ctx, expr_node_t* node) {
    expr_frame_t* f = arena_alloc(sizeof(expr_frame_t));
    if (!f) {
        return ERROR(node, "OUT OF MEMORY");
    }
    f->node = node;
    f->state = 0;
    f->next_arg = NULL;
    f->argc = 0;
    if (!list_push_back(ctx->stack, f)) {
        arena_free(f);
        return ERROR(node, "OUT OF MEMORY");
    }
    return SUCCESS();
}

error_t eval_expression_step(eval_ctx_t* ctx, expr_node_t* expr, runtime_val_t* out_val, eval_status_t* status,
                             user_call_req_t* out_call) {
    *status = EVAL_DONE;
    if (ctx->stack->count == ctx->base) {
        error_t err = push_expr_frame(ctx, expr);
        if (err.is_error) return err;
    }

    while (ctx->stack->count > ctx->base) {
        expr_frame_t* f = (expr_frame_t*)ctx->stack->tail->value;
        expr_node_t* e = f->node;
        runtime_val_t result = {0};
        error_t err = SUCCESS();

        switch (e->type) {
            case EXPR_INT_LITERAL:
                result.type = VAL_INT;
                result.data.int_val = e->data.int_val;
                break;

            case EXPR_REAL_LITERAL:
                result.type = VAL_REAL;
                result.data.real_val = e->data.real_val;
                break;

            case EXPR_STR_LITERAL:
                result.type = VAL_STR;
                result.data.str_val = arena_strdup(e->data.str_val);
                if (result.data.str_val == NULL) {
                    err = ERROR(e, "OUT OF MEMORY");
                }
                break;

            case EXPR_VARIABLE: {
                runtime_val_t* slot_val = resolve_runtime_val(ctx, e->data.var_slot);
                if (slot_val->type == VAL_STR) {
                    result.type = VAL_STR;
                    result.data.str_val = arena_strdup(slot_val->data.str_val);
                    if (result.data.str_val == NULL) {
                        err = ERROR(e, "OUT OF MEMORY");
                    }
                } else if (slot_val->type == VAL_ARRAY) {
                    err = ERROR(e, "COPYING ARRAY");
                } else {
                    result = *slot_val;
                }
                break;
            }

            case EXPR_INKEY:
                err = eval_inkey(e, &result);
                break;

            case EXPR_UNARY:
                if (f->state == 0) {
                    f->state = 1;
                    err = push_expr_frame(ctx, e->data.unary.expr);
                    if (err.is_error) goto fail;
                    continue;
                }
                err = apply_unary(e, f->vals[0], &result);
                if (f->vals[0].type == VAL_STR) {
                    arena_free(f->vals[0].data.str_val);
                }
                f->argc = 0;
                break;

            case EXPR_BINARY:
                if (f->state == 0) {
                    f->state = 1;
                    err = push_expr_frame(ctx, e->data.binary.left);
                    if (err.is_error) goto fail;
                    continue;
                }
                if (f->state == 1) {
                    if (e->data.binary.op == TOKEN_AND || e->data.binary.op == TOKEN_OR) {
                        if (f->vals[0].type != VAL_INT) {
                            err = ERROR(e, "LOGICAL OPERAND MUST BE AN INTEGER");
                            goto fail;
                        }
                        if ((e->data.binary.op == TOKEN_AND && f->vals[0].data.int_val == 0) ||
                            (e->data.binary.op == TOKEN_OR && f->vals[0].data.int_val != 0)) {
                            result.type = VAL_INT;
                            result.data.int_val = (e->data.binary.op == TOKEN_OR) ? 1 : 0;
                            f->argc = 0;
                            break;
                        }
                    }
                    f->state = 2;
                    err = push_expr_frame(ctx, e->data.binary.right);
                    if (err.is_error) goto fail;
                    continue;
                }
                if (e->data.binary.op == TOKEN_AND || e->data.binary.op == TOKEN_OR) {
                    if (f->vals[1].type != VAL_INT) {
                        err = ERROR(e, "LOGICAL OPERAND MUST BE AN INTEGER");
                        goto fail;
                    }
                    result.type = VAL_INT;
                    result.data.int_val = (f->vals[1].data.int_val != 0) ? 1 : 0;
                    f->argc = 0;
                    break;
                }
                err = apply_binary(e, f->vals[0], f->vals[1], &result);
                if (!err.is_error) {
                    f->argc = 0;  // apply_binary already freed string operands
                }
                break;

            case EXPR_ARRAY_DEREF: {
                runtime_val_t* arr_val = resolve_runtime_val(ctx, e->data.deref.var_slot);
                if (f->state == 0) {
                    if (arr_val->type != VAL_ARRAY) {
                        err = ERROR_AT_LINE(e->line_number, "NOT AN ARRAY");
                        goto fail;
                    }
                    f->state = 1;
                    err = push_expr_frame(ctx, e->data.deref.index);
                    if (err.is_error) goto fail;
                    continue;
                }
                runtime_val_t index = f->vals[0];
                f->argc = 0;
                if (index.type != VAL_INT) {
                    err = ERROR_AT_LINE(e->line_number, "INVALID TYPE FOR INDEX");
                    goto fail;
                }
                if (index.data.int_val < 0 || (uint32_t)index.data.int_val >= arr_val->data.array_val.size) {
                    err = ERROR_AT_LINE(e->line_number, "INDEX OUT OF BOUND");
                    goto fail;
                }
                runtime_val_t* it = &arr_val->data.array_val.items[index.data.int_val];
                if (it->type == VAL_STR) {
                    result.type = VAL_STR;
                    result.data.str_val = arena_strdup(it->data.str_val);
                    if (result.data.str_val == NULL) {
                        err = ERROR(e, "OUT OF MEMORY");
                    }
                } else {
                    result = *it;
                }
                break;
            }

            case EXPR_CALL: {
                builtin_spec_t spec;
                if (f->state == 0) {
                    if (!builtin_function_spec(&spec, e->data.call.fn_id)) {
                        err = ERROR(e, "FUNCTION NOT FOUND");
                        goto fail;
                    }
                    if (e->data.call.arg_count != spec.num_args) {
                        err = ERROR(e, "ARG COUNT MISMATCH");
                        goto fail;
                    }
                    f->state = 1;
                    f->next_arg = e->data.call.args;
                    f->argc = 0;
                }
                if (f->next_arg != NULL) {
                    expr_node_t* arg = f->next_arg;
                    f->next_arg = arg->next;
                    err = push_expr_frame(ctx, arg);
                    if (err.is_error) goto fail;
                    continue;
                }
                builtin_function_spec(&spec, e->data.call.fn_id);
                err = spec.execute(&result, f->vals);
                for (uint8_t i = 0; i < f->argc; i++) {
                    if (f->vals[i].type == VAL_STR) {
                        arena_free(f->vals[i].data.str_val);
                    }
                }
                f->argc = 0;
                break;
            }

            case EXPR_USER_CALL:
                if (f->state == 0) {
                    f->state = 1;
                    f->next_arg = e->data.call.args;
                    f->argc = 0;
                }
                if (f->state == 1) {
                    if (f->next_arg != NULL) {
                        expr_node_t* arg = f->next_arg;
                        f->next_arg = arg->next;
                        err = push_expr_frame(ctx, arg);
                        if (err.is_error) goto fail;
                        continue;
                    }
                    f->state = 2;
                    if (out_call) {
                        out_call->fn_id = e->data.call.fn_id;
                        out_call->argc = f->argc;
                        memcpy(out_call->args, f->vals, sizeof(runtime_val_t) * f->argc);
                    }
                    f->argc = 0;  // string ownership moves to callee frame
                    *status = EVAL_YIELD_CALL;
                    return SUCCESS();
                }
                result = f->vals[0];
                f->vals[0].type = VAL_INT;
                f->argc = 0;
                break;

            default:
                err = (error_t){true, e->line_number, NULL, "UNEXPECTED EXPRESSION"};
                break;
        }

        if (err.is_error) {
        fail:
            eval_ctx_clear_to_base(ctx);
            return err;
        }

        arena_free(list_pop_back(ctx->stack));
        if (ctx->stack->count == ctx->base) {
            *out_val = result;
            *status = EVAL_DONE;
            return SUCCESS();
        }

        expr_frame_t* parent = (expr_frame_t*)ctx->stack->tail->value;
        parent->vals[parent->argc++] = result;
    }

    return SUCCESS();
}

error_t eval_expression_ctx(eval_ctx_t* ctx, expr_node_t* expr, runtime_val_t* out_val) {
    list_t* stack = list_create();
    if (!stack) {
        return ERROR(expr, "OUT OF MEMORY");
    }
    eval_ctx_t local_ctx = {.symbols = ctx->symbols, .locals = ctx->locals, .stack = stack, .base = 0};
    eval_status_t status = EVAL_DONE;
    error_t err = eval_expression_step(&local_ctx, expr, out_val, &status, NULL);
    list_destroy(stack, expr_frame_free);
    if (!err.is_error && status == EVAL_YIELD_CALL) {
        return ERROR(expr, "USER FUNCTION CALL NOT SUPPORTED HERE");
    }
    return err;
}

error_t eval_expression(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    eval_ctx_t ctx = {.symbols = symbols, .locals = NULL, .stack = NULL, .base = 0};
    return eval_expression_ctx(&ctx, expr, out_val);
}

static error_t val_to_int(int32_t* int_val, runtime_val_t* val, uint16_t line_number) {
    if (val->type == VAL_INT) {
        *int_val = val->data.int_val;
        return SUCCESS();
    }

    if (val->type == VAL_REAL) {
        *int_val = (int32_t)val->data.real_val;
        return SUCCESS();
    }

    return ERROR_AT_LINE(line_number, "EXPECTED NUMBER");
}

error_t eval_expression_to_int_ctx(eval_ctx_t* ctx, int32_t* out_val, expr_node_t* expr) {
    runtime_val_t val;
    CHECK_ERR(eval_expression_ctx(ctx, expr, &val));
    CHECK_ERR(val_to_int(out_val, &val, expr->line_number));
    return SUCCESS();
}

error_t eval_expression_to_int(int32_t* out_val, expr_node_t* expr, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    eval_ctx_t ctx = {.symbols = symbols, .locals = NULL, .stack = NULL, .base = 0};
    return eval_expression_to_int_ctx(&ctx, out_val, expr);
}
