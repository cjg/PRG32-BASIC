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

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Warray-bounds"
#include "easy_memory.h"
#pragma GCC diagnostic pop

#if defined(PRG32_HOST_SIM) || defined(PRG32_WASM)
#include <stdlib.h>
static uint8_t* s_host_block = NULL;
#else
// Top 4 MB of a 16 MB ESP32-P4 PSRAM chip (0x48000000 - 0x48FFFFFF)
#define P4_PSRAM_WINDOW_BASE ((uintptr_t)0x48C00000)
#endif

#define GUARD_MAGIC 0xCAFEBABEu
static volatile uint32_t* s_guard_words = NULL;

// static `BASIC_ARENA_SIZE` AST allocation arena residing strictly in .bss
static uint8_t* ast_arena;
static EM* em = NULL;
static uint16_t* fb;

#define PRG32_BULK_TOTAL_SIZE (4 * 1024 * 1024)

#define PRG32_GUARD_OFFSET (0)
#define PRG32_GUARD_SIZE (4 * 1024)

#define PRG32_FRAMEBUFFER_OFFSET (PRG32_GUARD_OFFSET + PRG32_GUARD_SIZE)
#define PRG32_FRAMEBUFFER_SIZE (PRG32_GAME_W * PRG32_GAME_H * sizeof(uint16_t))

#define PRG32_ARENA_OFFSET (PRG32_FRAMEBUFFER_OFFSET + PRG32_FRAMEBUFFER_SIZE)
#define PRG32_ARENA_SIZE (PRG32_BULK_TOTAL_SIZE - PRG32_ARENA_OFFSET)

void mem_init() {
    uint8_t* base = NULL;
#if defined(PRG32_HOST_SIM) || defined(PRG32_WASM)
    if (!s_host_block) {
        s_host_block = (uint8_t*)calloc(1, PRG32_BULK_TOTAL_SIZE);
    }
    base = s_host_block;
#else
    base = (uint8_t*)P4_PSRAM_WINDOW_BASE;
#endif

    fb = (uint16_t*)(base + PRG32_FRAMEBUFFER_OFFSET);

    s_guard_words = (uint32_t*)(base + PRG32_GUARD_OFFSET);
    ast_arena = base + PRG32_ARENA_OFFSET;

    for (size_t i = 0; i < (PRG32_GUARD_SIZE / sizeof(uint32_t)); i++) {
        s_guard_words[i] = GUARD_MAGIC;
    }
}

uint16_t* mem_get_fb() { return fb; }

bool mem_check_guard(void) {
    if (!s_guard_words) return false;
    for (size_t i = 0; i < (PRG32_GUARD_SIZE / sizeof(uint32_t)); i++) {
        if (s_guard_words[i] != GUARD_MAGIC) return false;
    }
    return true;
}

void arena_init() { em = em_create_static_aligned(ast_arena, PRG32_ARENA_SIZE, 4); }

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
