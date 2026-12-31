//
// Created by Giuseppe Coviello on 11/17/26.
//
// @brief Pratt and recursive-descent parser for PRG32 BASIC.
//
// Parses token streams into hierarchical AST node structures allocated within
// the static memory arena. Performs post-parse validation of control flow links.
//

#ifndef PRG32_BASIC_PARSER_H
#define PRG32_BASIC_PARSER_H

#include <stdlib.h>

#include "ast.h"
#include "error.h"
#include "symbol_table.h"

//
// @brief Parses a token stream into an AST root node linked list.
//
error_t parser_parse(ast_node_t** program, const char* src, size_t len, symbol_table_t* symbol_table,
                     func_table_t* func_table);

#endif  // PRG32_BASIC_PARSER_H
