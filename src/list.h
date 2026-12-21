#ifndef LIST_H
#define LIST_H

#include <stdbool.h>

/* A doubly linked ring. The list itself is a node that holds no data, so
   adding and removing never need a special case for the ends. The links live
   inside the listed objects, so no memory has to be allocated. */
typedef struct list_node {
    struct list_node *next;
    struct list_node *prev;
} list_node_t;

static inline void list_init(list_node_t *list)
{
    list->next = list;
    list->prev = list;
}

static inline bool list_is_empty(const list_node_t *list)
{
    return list->next == list;
}

/* With the list itself as the position, this adds to the end. */
static inline void list_insert_before(list_node_t *position, list_node_t *node)
{
    node->next = position;
    node->prev = position->prev;
    position->prev->next = node;
    position->prev = node;
}

static inline void list_remove(list_node_t *node)
{
    node->prev->next = node->next;
    node->next->prev = node->prev;
}

#endif
