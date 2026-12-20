//
// Created by Giuseppe Coviello on 11/24/26.
//

#ifndef PRG32_BASIC_EXPRESSION_H
#define PRG32_BASIC_EXPRESSION_H

#include "ast.h"
#include "error.h"
#include "symbol_table.h"

//
// @brief Evaluates an expression node recursively with safety checks.
//
error_t eval_expression(expr_node_t* expr, runtime_val_t* out_val, symbol_entry_t symbols[BASIC_MAX_VARS]);

error_t eval_expression_to_int(int32_t* out_val, expr_node_t* expr, symbol_entry_t symbols[BASIC_MAX_VARS]);

#endif  // PRG32_BASIC_EXPRESSION_H
