//
// Created by Giuseppe Coviello on 12/07/26.
//
// AST definitions
//

#ifndef PRG32_BASIC_AST_H
#define PRG32_BASIC_AST_H

#include <stdint.h>

#include "qnum.h"
#include "types.h"

//
// @brief Expression AST node structure
//
typedef struct expr_node expr_node_t;
typedef struct expr_node {
    enum {
        EXPR_INT_LITERAL,
        EXPR_REAL_LITERAL,
        EXPR_STR_LITERAL,
        EXPR_VARIABLE,
        EXPR_BINARY,
        EXPR_UNARY,
        EXPR_CALL,
        EXPR_INKEY
    } type;
    uint32_t line_number;
    expr_node_t* next;  // single-linked list of expressions, for print and args
    union {
        int32_t int_val;
        qnum_t real_val;
        string_val_t str_val;
        uint8_t var_slot;
        struct {
            int op;
            struct expr_node* left;
            struct expr_node* right;
        } binary;
        struct {
            int op;
            struct expr_node* expr;
        } unary;
        struct {
            const char* fn_name;
            uint16_t fn_name_len;
            struct expr_node* args;
            uint8_t arg_count;
        } call;
    } data;
} expr_node_t;

//
// @brief AST node type classifications
//
typedef enum { NODE_ASSIGN = 0, NODE_CLS, NODE_PRINT, NODE_WHILE, NODE_IF, NODE_INPUT, NODE_EVAL } node_type_t;

/* Statement AST node structures extending base ast_node_t */
typedef struct ast_node ast_node_t;
struct ast_node {
    node_type_t type;
    ast_node_t* next;
    ast_node_t* parent;
    uint32_t line_number;

    union {
        struct {
            uint8_t var_slot;
            expr_node_t* expr;
        } assign;
        struct {
            expr_node_t* expr;
        } print_stmt;
        struct {
            expr_node_t* prompt;
            uint8_t var_slot;
        } input_stmt;
        struct {
            expr_node_t* cond;
            ast_node_t* body;
        } while_stmt;
        struct {
            expr_node_t* cond;
            ast_node_t* then_body;
            ast_node_t* else_body;
        } if_stmt;
        struct {
            expr_node_t* expr;
        } eval;
    } data;
};

#endif  // PRG32_BASIC_AST_H
