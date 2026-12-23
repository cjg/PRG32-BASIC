//
// Created by Giuseppe Coviello on 11/27/26.
//

#pragma once

#include <stdint.h>

float parse_float(const char* str);
uint32_t fmt_float(char* buf, uint32_t max_len, float val, int decimals);
