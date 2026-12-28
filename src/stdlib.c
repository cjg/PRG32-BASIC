//
// Created by Giuseppe Coviello on 11/18/26.
//

#include <stdint.h>
#include <stdio.h>
#include <string.h>

void* memcpy(void* dest, const void* src, size_t n) {
    size_t i = 0;
    char* d = dest;
    const char* s = src;
    while (i < n) {
        *d++ = *s++;
        i++;
    }
    return dest;
}

void* memset(void* dest, int c, size_t n) {
    size_t i = 0;
    char* d = dest;
    while (i < n) {
        *d++ = c;
        i++;
    }
    return dest;
}

size_t strlen(const char* s) {
    size_t i = 0;
    while (s[i] != '\0') {
        i++;
    }
    return i;
}

int strcmp(const char* s1, const char* s2) {
    while (*s1 != '\0' && *s1 == *s2) {
        s1++;
        s2++;
    }
    return (int)(unsigned char)*s1 - (int)(unsigned char)*s2;
}

char* strncpy(char* dest, const char* src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = '\0';
    }
    return dest;
}

int strncmp(const char* s1, const char* s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char c1 = (unsigned char)s1[i];
        unsigned char c2 = (unsigned char)s2[i];

        if (c1 != c2) {
            return (int)c1 - (int)c2;
        }

        if (c1 == '\0') {
            return 0;
        }
    }

    return 0;
}

int strncasecmp(const char* s1, const char* s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char c1 = (unsigned char)s1[i];
        unsigned char c2 = (unsigned char)s2[i];

        if (c1 >= 'a' && c1 <= 'z') {
            c1 = (unsigned char)(c1 - 'a' + 'A');
        }
        if (c2 >= 'a' && c2 <= 'z') {
            c2 = (unsigned char)(c2 - 'a' + 'A');
        }

        if (c1 != c2) {
            return (int)c1 - (int)c2;
        }

        if (c1 == '\0') {
            return 0;
        }
    }

    return 0;
}

int atoi(const char* str) {
    int result = 0;
    int sign = 1;

    // skip leading whitespace (spaces, tabs, newlines)
    while (*str == ' ' || (*str >= '\t' && *str <= '\r')) {
        str++;
    }

    // parse optional sign
    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }

    // accumulate digits until first non-digit or '\0'
    while (*str >= '0' && *str <= '9') {
        result = result * 10 + (*str - '0');
        str++;
    }

    return sign * result;
}

void* memmove(void* dest, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dest;
    const uint8_t* s = (const uint8_t*)src;

    if (n == 0 || d == s) {
        return dest;
    }

    if (d < s) {
        /* Forward copy: safe when destination starts before source */
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else {
        /* Backward copy: prevents overwriting unread source bytes on overlap */
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }

    return dest;
}

int *__errno(void) {
    static int local_errno = 0;
    return &local_errno;
}