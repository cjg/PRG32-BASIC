//
// Created by Giuseppe Coviello on 11/17/26.
//

#include "lexer.h"

#include <stdbool.h>
#include <string.h>
#include <strings.h>

#include "constants.h"
#include "mini_ctype.h"

//
// @brief Helper to check if character is alphanumeric or underscore for identifiers.
//
static bool is_ident_char(char c) { return isalnum((unsigned char)c) || c == '_' || c == '$'; }

//
// @brief Matches keyword strings case-insensitively against an identifier token.
//
static token_type_t get_keyword_type(const char* str, size_t len) {
    if (len == 2) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_IF), 2) == 0) return TOKEN_KW_IF;
        if (strncasecmp(str, KEYWORD_TEXT(KW_OR), 2) == 0) return TOKEN_OR;
    } else if (len == 3) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_AND), 3) == 0) return TOKEN_AND;
        if (strncasecmp(str, KEYWORD_TEXT(KW_NOT), 3) == 0) return TOKEN_NOT;
        if (strncasecmp(str, KEYWORD_TEXT(KW_CLS), 3) == 0) return TOKEN_KW_CLS;
        if (strncasecmp(str, KEYWORD_TEXT(KW_END), 3) == 0) return TOKEN_KW_END;
        if (strncasecmp(str, KEYWORD_TEXT(KW_DIM), 3) == 0) return TOKEN_KW_DIM;
        if (strncasecmp(str, KEYWORD_TEXT(KW_MOD), 3) == 0) return TOKEN_MOD;
        if (strncasecmp(str, KEYWORD_TEXT(KW_TRI), 3) == 0) return TOKEN_KW_TRI;
        if (strncasecmp(str, KEYWORD_TEXT(KW_ARC), 3) == 0) return TOKEN_KW_ARC;
    } else if (len == 4) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_THEN), 4) == 0) return TOKEN_KW_THEN;
        if (strncasecmp(str, KEYWORD_TEXT(KW_ELSE), 4) == 0) return TOKEN_KW_ELSE;
        if (strncasecmp(str, KEYWORD_TEXT(KW_TEXT), 4) == 0) return TOKEN_KW_TEXT;
        if (strncasecmp(str, KEYWORD_TEXT(KW_LINE), 4) == 0) return TOKEN_KW_LINE;
        if (strncasecmp(str, KEYWORD_TEXT(KW_RECT), 4) == 0) return TOKEN_KW_RECT;
        if (strncasecmp(str, KEYWORD_TEXT(KW_PSET), 4) == 0) return TOKEN_KW_PSET;
        if (strncasecmp(str, KEYWORD_TEXT(KW_WEND), 4) == 0) return TOKEN_KW_WEND;
        if (strncasecmp(str, KEYWORD_TEXT(KW_PLAY), 4) == 0) return TOKEN_KW_PLAY;
    } else if (len == 5) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_INPUT), 5) == 0) return TOKEN_KW_INPUT;
        if (strncasecmp(str, KEYWORD_TEXT(KW_PRINT), 5) == 0) return TOKEN_KW_PRINT;
        if (strncasecmp(str, KEYWORD_TEXT(KW_WHILE), 5) == 0) return TOKEN_KW_WHILE;
        if (strncasecmp(str, KEYWORD_TEXT(KW_INKEY), 5) == 0) return TOKEN_KW_INKEY;
    } else if (len == 6) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_CIRCLE), 6) == 0) return TOKEN_KW_CIRCLE;
        if (strncasecmp(str, KEYWORD_TEXT(KW_RETURN), 6) == 0) return TOKEN_KW_RETURN;
        if (strncasecmp(str, KEYWORD_TEXT(KW_SHARED), 6) == 0) return TOKEN_KW_SHARED;
    } else if (len == 7) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_ELLIPSE), 7) == 0) return TOKEN_KW_ELLIPSE;
    } else if (len == 8) {
        if (strncasecmp(str, KEYWORD_TEXT(KW_FUNCTION), 8) == 0) return TOKEN_KW_FUNCTION;
    }

    return TOKEN_IDENTIFIER;
}

void lexer_init(lexer_t* l, const char* src, size_t len) {
    l->src = src;
    l->len = len;
    l->pos = 0;
    l->line_number = 1;
}

token_t lexer_next(lexer_t* l) {
    while (l->pos < l->len) {
        char c = l->src[l->pos];

        // skip horizontal whitespace and carriage returns
        if (c == ' ' || c == '\r' || c == '\t') {
            l->pos++;
            continue;
        }

        // track line numbers on newlines
        if (c == '\n') {
            l->pos++;
            l->line_number++;
            return (token_t){.type = TOKEN_NEWLINE,
                             .start = &l->src[l->pos - 1],
                             .length = 1,
                             .line_number = l->line_number - 1};
        }

        // skip single-quote comments until end of line
        if (c == '\'') {
            while (l->pos < l->len && l->src[l->pos] != '\n') {
                l->pos++;
            }
            continue;
        }

        const char* start_ptr = &l->src[l->pos];
        uint32_t current_line = l->line_number;

        // string literals enclosed in double quotes
        if (c == '"') {
            l->pos++;  // skip opening quote
            const char* content_start = &l->src[l->pos];
            size_t str_len = 0;
            while (l->pos < l->len && l->src[l->pos] != '"' && l->src[l->pos] != '\n') {
                l->pos++;
                str_len++;
            }
            if (l->pos < l->len && l->src[l->pos] == '"') {
                l->pos++;  // skip closing quote
            }
            return (token_t){
                    .type = TOKEN_STR_LITERAL, .start = content_start, .length = str_len, .line_number = current_line};
        }

        // numeric integer or real literals
        if (isdigit((unsigned char)c)) {
            token_type_t token_type = TOKEN_INT_LITERAL;
            size_t len = 0;
            while (l->pos < l->len && isdigit((unsigned char)l->src[l->pos])) {
                l->pos++;
                len++;
            }
            if (l->pos < l->len && l->src[l->pos] == '.') {
                // a number with decimal, move forward and capture next digits
                l->pos++;
                len++;
                while (l->pos < l->len && isdigit((unsigned char)l->src[l->pos])) {
                    l->pos++;
                    len++;
                }
                token_type = TOKEN_REAL_LITERAL;
            }
            return (token_t){.type = token_type, .start = start_ptr, .length = len, .line_number = current_line};
        }

        // Two-character operators and symbols
        if (c == '<') {
            l->pos++;
            if (l->pos < l->len && l->src[l->pos] == '>') {
                l->pos++;
                return (token_t){.type = TOKEN_NEQ, .start = start_ptr, .length = 2, .line_number = current_line};
            }
            if (l->pos < l->len && l->src[l->pos] == '=') {
                l->pos++;
                return (token_t){.type = TOKEN_LTE, .start = start_ptr, .length = 2, .line_number = current_line};
            }
            return (token_t){.type = TOKEN_LT, .start = start_ptr, .length = 1, .line_number = current_line};
        }

        if (c == '>') {
            l->pos++;
            if (l->pos < l->len && l->src[l->pos] == '=') {
                l->pos++;
                return (token_t){.type = TOKEN_GTE, .start = start_ptr, .length = 2, .line_number = current_line};
            }
            return (token_t){.type = TOKEN_GT, .start = start_ptr, .length = 1, .line_number = current_line};
        }

        /* Identifiers and Keywords */
        if (isalpha((unsigned char)c) || c == '_') {
            size_t len = 0;
            while (l->pos < l->len && is_ident_char(l->src[l->pos])) {
                l->pos++;
                len++;
            }

            token_type_t ttype = get_keyword_type(start_ptr, len);
            return (token_t){.type = ttype, .start = start_ptr, .length = len, .line_number = current_line};
        }

        /* Single-character operators & punctuation */
        l->pos++;
        switch (c) {
            case '=':
                return (token_t){.type = TOKEN_ASSIGN, .start = start_ptr, .length = 1, .line_number = current_line};
            case '+':
                return (token_t){.type = TOKEN_PLUS, .start = start_ptr, .length = 1, .line_number = current_line};
            case '-':
                return (token_t){.type = TOKEN_MINUS, .start = start_ptr, .length = 1, .line_number = current_line};
            case '*':
                return (token_t){.type = TOKEN_ASTERISK, .start = start_ptr, .length = 1, .line_number = current_line};
            case '/':
                return (token_t){.type = TOKEN_SLASH, .start = start_ptr, .length = 1, .line_number = current_line};
            case '%':
                return (token_t){.type = TOKEN_MOD, .start = start_ptr, .length = 1, .line_number = current_line};
            case '(':
                return (token_t){.type = TOKEN_LPAREN, .start = start_ptr, .length = 1, .line_number = current_line};
            case ')':
                return (token_t){.type = TOKEN_RPAREN, .start = start_ptr, .length = 1, .line_number = current_line};
            case ',':
                return (token_t){.type = TOKEN_COMMA, .start = start_ptr, .length = 1, .line_number = current_line};
            default:
                return (token_t){.type = TOKEN_UNKNOWN, .start = start_ptr, .length = 1, .line_number = current_line};
        }
    }

    return (token_t){.type = TOKEN_EOF, .start = &l->src[l->len], .length = 0, .line_number = l->line_number};
}
