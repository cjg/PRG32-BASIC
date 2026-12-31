//
// Created by Giuseppe Coviello on 11/24/26.
//

#ifndef PRG32_BASIC_EXPRESSION_H
#define PRG32_BASIC_EXPRESSION_H

#include "ast.h"
#include "basic_rt.h"
#include "error.h"
#include "list.h"
#include "symbol_table.h"

typedef enum {
    EVAL_DONE = 0,
    EVAL_YIELD_CALL,
} eval_status_t;

typedef struct {
    int fn_id;
    uint8_t argc;
    runtime_val_t args[BASIC_MAX_CALL_ARGS];
} user_call_req_t;

typedef struct {
    symbol_entry_t* symbols;
    runtime_val_t* locals;
    list_t* stack;
    uint16_t base;
} eval_ctx_t;

//
// @brief Evaluates an expression iteratively, yielding on user FUNCTION calls.
//
error_t eval_expression_step(eval_ctx_t* ctx, expr_node_t* expr, runtime_val_t* out_val, eval_status_t* status,
                             user_call_req_t* out_call);

void eval_ctx_clear_to_base(eval_ctx_t* ctx);
void eval_ctx_deliver_return(list_t* stack, runtime_val_t val);

error_t eval_expression_ctx(eval_ctx_t* ctx, expr_node_t* expr, runtime_val_t* out_val);
error_t eval_expression_to_int_ctx(eval_ctx_t* ctx, int32_t* out_val, expr_node_t* expr);

//
// @brief Evaluates an expression node with safety checks.
//
error_t eval_expression(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]);

error_t eval_expression_to_int(int32_t* out_val, expr_node_t* expr, symbol_entry_t symbols[BASIC_MAX_VARS]);

#endif  // PRG32_BASIC_EXPRESSION_H
