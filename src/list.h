//
// Created by Giuseppe Coviello on 12/20/26.
//

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct list_node {
    struct list_node* prev;
    struct list_node* next;
    void* value;
} list_node_t;

typedef struct list {
    list_node_t* head;
    list_node_t* tail;
    uint16_t count;
} list_t;

typedef void (*list_value_finalizer_fn)(void* value);

list_t* list_create(void);
bool list_push_back(list_t* list, void* value);
bool list_push_front(list_t* list, void* value);
bool list_insert_after(list_t* list, list_node_t* target, void* value);
void* list_remove(list_t* list, list_node_t* node);
void* list_pop_front(list_t* list);
void* list_pop_back(list_t* list);
void list_clear(list_t* list, list_value_finalizer_fn finalizer);
void list_destroy(list_t* list, list_value_finalizer_fn finalizer);
list_node_t** list_snapshot_temp(const list_t* list, uint16_t* out_count);
