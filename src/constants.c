//
// Created by Giuseppe Coviello on 12/15/26.
//

#include "constants.h"

#include <prg32.h>

#include "error.h"

const uint16_t kw_offsets[KW_COUNT] = {
#define KW_OFFSET_INIT(id, str, offset) offset,
        KW_LIST(KW_OFFSET_INIT)
#undef KW_OFFSET_INIT
};

const char kw_pool[] =
#define KW_POOL_STR(id, str, off) str "\0"
        KW_LIST(KW_POOL_STR);
#undef KW_POOL_STR

error_t fs_error(int error_code) {
    if (error_code >= 0) {
        return SUCCESS();
    }
    switch (error_code) {
        case PRG32_SD_ERR_UNAVAILABLE:
            return ERROR_AT_LINE(0, "NO SD CARD");
        case PRG32_SD_ERR_NAME:
            return ERROR_AT_LINE(0, "INVALID FILE NAME");
        case PRG32_SD_ERR_NOT_FOUND:
            return ERROR_AT_LINE(0, "FILE NOT FOUND");
        case PRG32_SD_ERR_HANDLE:
            return ERROR_AT_LINE(0, "INVALID FILE HANDLE");
        case PRG32_SD_ERR_TOO_MANY:
            return ERROR_AT_LINE(0, "TOO MANY OPEN FILES");
        case PRG32_SD_ERR_IO:
            return ERROR_AT_LINE(0, "I/O ERROR");
        case PRG32_SD_ERR_FULL:
            return ERROR_AT_LINE(0, "SD CARD FULL");
        case PRG32_SD_ERR_INVALID:
            return ERROR_AT_LINE(0, "INVALID FILE I/O OP");
    }
    return ERROR_AT_LINE(0, "I/O");
}
