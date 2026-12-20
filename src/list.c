//
// Created by Giuseppe Coviello on 12/20/26.
//

#include "list.h"

#include <stdint.h>

#include "arena.h"

static list_node_t* list_make_node(void* value) {
    list_node_t* node = (list_node_t*)arena_alloc(sizeof(list_node_t));
    if (!node) {
        return NULL;
    }
    node->prev = NULL;
    node->next = NULL;
    node->value = value;
    return node;
}

list_t* list_create(void) {
    list_t* list = (list_t*)arena_alloc(sizeof(list_t));
    if (!list) {
        return NULL;
    }
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
    return list;
}

bool list_push_back(list_t* list, void* value) {
    if (!list) return false;
    list_node_t* node = list_make_node(value);
    if (!node) return false;

    node->prev = list->tail;
    if (list->tail) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->count++;
    return true;
}

bool list_push_front(list_t* list, void* value) {
    if (!list) return false;
    list_node_t* node = list_make_node(value);
    if (!node) return false;

    node->next = list->head;
    if (list->head) {
        list->head->prev = node;
    } else {
        list->tail = node;
    }
    list->head = node;
    list->count++;
    return true;
}

bool list_insert_after(list_t* list, list_node_t* target, void* value) {
    if (!list || !target) return false;
    if (target == list->tail) {
        return list_push_back(list, value);
    }

    list_node_t* node = list_make_node(value);
    if (!node) return false;

    node->prev = target;
    node->next = target->next;
    target->next->prev = node;
    target->next = node;
    list->count++;
    return true;
}

void* list_remove(list_t* list, list_node_t* node) {
    if (!list || !node) return NULL;

    void* value = node->value;

    if (node->prev) {
        node->prev->next = node->next;
    } else {
        list->head = node->next;
    }

    if (node->next) {
        node->next->prev = node->prev;
    } else {
        list->tail = node->prev;
    }

    node->prev = NULL;
    node->next = NULL;
    list->count--;

    arena_free(node);

    return value;
}

void* list_pop_front(list_t* list) {
    if (!list || !list->head) return NULL;
    return list_remove(list, list->head);
}

void* list_pop_back(list_t* list) {
    if (!list || !list->tail) return NULL;
    return list_remove(list, list->tail);
}

void list_clear(list_t* list, list_value_finalizer_fn finalizer) {
    if (!list) return;

    list_node_t* cur = list->head;
    while (cur != NULL) {
        list_node_t* next = cur->next;
        if (finalizer && cur->value != NULL) {
            finalizer(cur->value);
        }
        cur->prev = NULL;
        cur->next = NULL;
        cur->value = NULL;
        cur = next;
    }

    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
}

void list_destroy(list_t* list, list_value_finalizer_fn finalizer) {
    if (!list) return;
    list_clear(list, finalizer);
    arena_free(list);
}

list_node_t** list_snapshot_temp(const list_t* list, uint16_t* out_count) {
    if (!list || list->count == 0) {
        if (out_count) *out_count = 0;
        return NULL;
    }

    list_node_t** buf = (list_node_t**)arena_alloc_temp(sizeof(list_node_t*) * list->count);
    if (!buf) {
        if (out_count) *out_count = 0;
        return NULL;
    }

    size_t i = 0;
    for (list_node_t* cur = list->head; cur != NULL; cur = cur->next) {
        buf[i++] = cur;
    }
    if (out_count) *out_count = i;
    return buf;
}
