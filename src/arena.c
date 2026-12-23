//
// Created by Giuseppe Coviello on 11/17/26.
//

#include "arena.h"

#include <prg32.h>
#include <stdint.h>
#include <time.h>

#define RESTORE_DEBUG 0

#ifdef DEBUG
#undef DEBUG
#endif

// #define DEBUG

#define EASY_MEMORY_IMPLEMENTATION

// Bare metal / no libc heap
#define EM_NO_MALLOC
#define EM_FORCE_GENERIC

// Prefer fail-fast contract checks (optional)
#define EM_SAFETY_POLICY EM_POLICY_CONTRACT

#include <string.h>

#include "basic_rt.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Warray-bounds"
#include "easy_memory.h"
#pragma GCC diagnostic pop
#pragma GCC diagnostic pop
#pragma GCC diagnostic pop

// static `BASIC_ARENA_SIZE` AST allocation arena residing strictly in .bss
static uint8_t ast_arena[BASIC_ARENA_SIZE];
static EM* em = NULL;

void arena_init() {
    memset(ast_arena, 0, BASIC_ARENA_SIZE);
    em = em_create_static_aligned(ast_arena, BASIC_ARENA_SIZE, 4);
}

void arena_reset(void) { em_reset(em); }

void* arena_alloc(const size_t size) {
    void* ptr = em_alloc(em, size);
    return ptr;
}

void* arena_alloc_temp(const size_t size) {
    void* ptr = em_alloc_scratch(em, size);
    return ptr;
}

void arena_free(void* ptr) { em_free(ptr); }

void arena_info(uint32_t* available) {
    size_t occupied = 0;
    Block* block = em_get_first_block(em);
    while (block != NULL) {
        if (!((uintptr_t)block->prev & EMIS_FREE_FLAG)) {
            occupied += get_size(block);
        }
        occupied += sizeof(Block);
        block = next_block(em, block);
    }
    size_t capacity = em_get_capacity(em);
    *available = (uint32_t)(capacity - occupied);
}

char* arena_strdup(const char* s) {
    uint16_t len = strlen(s);
    char* copy = arena_alloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, len);
    copy[len] = 0;
    return copy;
}
