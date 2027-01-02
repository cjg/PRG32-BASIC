//
// Created by Giuseppe Coviello on 12/07/26.
//
// AST definitions
//

#ifndef PRG32_BASIC_AST_H
#define PRG32_BASIC_AST_H

#include <stdbool.h>
#include <stdint.h>

#define VAR_LOCAL_FLAG 0x80
#define VAR_IS_LOCAL(slot) (((slot) & VAR_LOCAL_FLAG) != 0)
#define VAR_SLOT_INDEX(slot) ((uint8_t)((slot) & ~VAR_LOCAL_FLAG))

//
// Statement type classifications
//
typedef enum {
    NODE_ASSIGN = 0,
    NODE_CLS,
    NODE_PRINT,
    NODE_WHILE,
    NODE_IF,
    NODE_INPUT,
    NODE_EVAL,
    NODE_TEXT,
    NODE_CIRCLE,
    NODE_PSET,
    NODE_TRI,
    NODE_ELLIPSE,
    NODE_RECT,
    NODE_LINE,
    NODE_ARC,
    NODE_RETURN,
    NODE_PLAY
} statement_type_t;

//
// Expression type classification
//
typedef enum {
    EXPR_INT_LITERAL = 666,
    EXPR_REAL_LITERAL,
    EXPR_STR_LITERAL,
    EXPR_VARIABLE,
    EXPR_BINARY,
    EXPR_UNARY,
    EXPR_CALL,
    EXPR_USER_CALL,
    EXPR_INKEY,
    EXPR_ARRAY_DEREF
} expression_type_t;

//
// Expression AST node structure
//
typedef struct expr_node expr_node_t;
typedef struct expr_node {
    uint16_t line_number;
    expr_node_t* next;  // single-linked list of expressions, for print and args
    expression_type_t type;
    union {
        int32_t int_val;
        float real_val;
        char* str_val;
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
            int fn_id;
            struct expr_node* args;
            uint8_t arg_count;
        } call;
        struct {
            uint8_t var_slot;
            struct expr_node* index;
        } deref;
    } data;
} expr_node_t;

struct ast_node;
typedef struct ast_node ast_node_t;

typedef struct {
    uint8_t var_slot;
    expr_node_t expr;
    // index is used when the variable is an array x(i) =
    expr_node_t* index;
} assign_stmt_t;

typedef struct {
    expr_node_t* expr;
} print_stmt_t;

typedef struct {
    expr_node_t* prompt;
    uint8_t var_slot;
} input_stmt_t;

typedef struct {
    expr_node_t cond;
    ast_node_t* body;
} while_stmt_t;

typedef struct {
    expr_node_t cond;
    ast_node_t* then_body;
    ast_node_t* else_body;
} if_stmt_t;

typedef struct {
    expr_node_t expr;
} eval_stmt_t;

typedef struct {
    expr_node_t x;
    expr_node_t y;
    expr_node_t text;
    expr_node_t color;
    expr_node_t background;
    bool with_background;
} text_stmt_t;

typedef struct {
    expr_node_t x;
    expr_node_t y;
    expr_node_t radius;
    expr_node_t stroke;
    expr_node_t fill;
    bool filled;
} circle_stmt_t;

typedef struct {
    expr_node_t* color;
} cls_stmt_t;

typedef struct {
    expr_node_t x;
    expr_node_t y;
    expr_node_t color;
} pset_stmt_t;

typedef struct {
    expr_node_t x1;
    expr_node_t y1;
    expr_node_t x2;
    expr_node_t y2;
    expr_node_t x3;
    expr_node_t y3;
    expr_node_t stroke;
    expr_node_t fill;
    bool filled;
} tri_stmt_t;

typedef struct {
    expr_node_t x;
    expr_node_t y;
    expr_node_t rx;
    expr_node_t ry;
    expr_node_t stroke;
    expr_node_t fill;
    bool filled;
} ellipse_stmt_t;

typedef struct {
    expr_node_t x;
    expr_node_t y;
    expr_node_t width;
    expr_node_t height;
    expr_node_t stroke;
    expr_node_t fill;
    bool filled;
} rect_stmt_t;

typedef struct {
    expr_node_t x1;
    expr_node_t y1;
    expr_node_t x2;
    expr_node_t y2;
    expr_node_t stroke;
} line_stmt_t;

typedef struct {
    expr_node_t cx;
    expr_node_t cy;
    expr_node_t radius;
    expr_node_t start;
    expr_node_t end;
    expr_node_t stroke;
    expr_node_t fill;
    bool filled;
} arc_stmt_t;

typedef struct {
    expr_node_t expr;
    bool has_expr;
} return_stmt_t;

typedef struct {
    expr_node_t note;
    expr_node_t duration;
    expr_node_t volume;
    expr_node_t instrument;
    expr_node_t channel;
    bool with_duration;
    bool with_volume;
    bool with_instrument;
    bool with_channel;
} play_stmt_t;

typedef struct {
    char* name;
    uint8_t arity;
    uint8_t local_count;
    ast_node_t* body;
} user_func_t;

typedef struct {
    user_func_t* items;
    uint16_t count;
} func_table_t;

//
//  Statement AST node structures
//
typedef struct ast_node ast_node_t;
struct ast_node {
    void* data;
    statement_type_t type;
    ast_node_t* next;
    ast_node_t* parent;
    uint16_t line_number;
};

#endif  // PRG32_BASIC_AST_H
