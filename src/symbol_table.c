//
// Created by Giuseppe Coviello on 11/17/26.
//

#include "symbol_table.h"

#include <stdbool.h>
#include <string.h>
#include "prg32.h"

void symbol_table_init(symbol_table_t* table) {
    table->symbol_count = 0;
    for (uint8_t i = 0; i < table->symbol_count; i++) {
        memset(table->symbols[i].name, 0, sizeof(table->symbols[i].name));
        table->symbols[i].slot = 0;
        table->symbols[i].active = false;
    }
}

bool symbol_exists(symbol_table_t* symbol_table, const char* name, size_t len) {
    if (len > BASIC_MAX_VAR_NAME_LEN) {
        return false;
    }

    for (uint8_t i = 0; i < symbol_table->symbol_count; i++) {
        if (strncasecmp(symbol_table->symbols[i].name, name, len) == 0 && symbol_table->symbols[i].name[len] == '\0') {
            return true;
        }
    }

    return false;
}

error_t symbol_table_get_or_create(uint8_t* out_slot, symbol_table_t* symbol_table, const char* name, size_t len) {
    if (len > BASIC_MAX_VAR_NAME_LEN) {
        return ERROR_AT_LINE(0, "NAME TOO LONG");
    }

    for (uint8_t i = 0; i < symbol_table->symbol_count; i++) {
        if (strncasecmp(symbol_table->symbols[i].name, name, len) == 0 && symbol_table->symbols[i].name[len] == '\0') {
            // found variable already registered
            *out_slot = symbol_table->symbols[i].slot;
            return SUCCESS();
        }
    }

    if (symbol_table->symbol_count < BASIC_MAX_VARS) {
        uint8_t slot = symbol_table->symbol_count++;
        memcpy(symbol_table->symbols[slot].name, name, len);
        symbol_table->symbols[slot].name[len] = '\0';
        symbol_table->symbols[slot].slot = slot;
        symbol_table->symbols[slot].active = true;

        // initialize variable type based on trailing $
        if (name[len - 1] == '$') {
            symbol_table->symbols[slot].val.type = VAL_STR;
            symbol_table->symbols[slot].val.data.str_val = (string_val_t){.ptr = "", .len = 0, .is_literal = true};
        } else {
            symbol_table->symbols[slot].val.type = VAL_INT;
            symbol_table->symbols[slot].val.data.int_val = 0;
        }
        *out_slot = slot;
        return SUCCESS();
    }

    return ERROR_AT_LINE(0, "TOO MANY VARIABLES");
}
