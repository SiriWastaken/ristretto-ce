#include "heap.h"

#include <stdbool.h>
#include <string.h>

#include "vm.h"

#define HEAP_BYTES 32000
#define MAX_OBJECTS 768

/* Comes right before each object's data. */
typedef struct {
    uint16_t ref; /* 0 if the object has moved away */
    uint16_t size;
} Block;

enum { UNSEEN, SEEN, SCANNED };

static _Alignas(Block) uint8_t heap[HEAP_BYTES];
static uint16_t used;
static Object objects[MAX_OBJECTS]; /* 0 is null, so it's never used */

void heap_reset(void) {
    used = 0;
    memset(objects, 0, sizeof objects);
}

Object *heap_object(int32_t ref) {
    return &objects[ref];
}

uint8_t type_size(Type type) {
    switch (type) {
    case TYPE_CHAR:
    case TYPE_SHORT:
        return 2;
    case TYPE_INT:
    case TYPE_REFERENCE:
        return 4;
    case TYPE_LONG:
    case TYPE_DOUBLE:
        return 8;
    default:
        return 1;
    }
}

/* ---- garbage collection ---- */

static bool found_new;

void heap_mark(int32_t slot) {
    if (slot <= 0 || slot >= MAX_OBJECTS) return;
    Object *object = &objects[slot];
    if (object->type == TYPE_FREE || object->mark != UNSEEN) return;
    object->mark = SEEN;
    found_new = true;
}

static void mark_elements(const Object *array) {
    for (uint16_t i = 0; i < array->length; i++) {
        int32_t ref;
        memcpy(&ref, array->data + (size_t)i * sizeof ref, sizeof ref);
        heap_mark(ref);
    }
}

/* Slides everything still alive to the bottom of the heap, in order. */
static void compact(void) {
    uint8_t *from = heap;
    uint8_t *to = heap;
    uint8_t *end = heap + used;

    while (from < end) {
        const Block block = *(Block *)from;
        size_t total = sizeof block + block.size;

        if (block.ref) {
            Object *object = &objects[block.ref];
            if (object->mark == UNSEEN) {
                object->type = TYPE_FREE;
            } else {
                object->mark = UNSEEN;
                memmove(to, from, total);
                object->data = to + sizeof block;
                to += total;
            }
        }
        from += total;
    }
    used = (uint16_t)(to - heap);
}

static void collect(void) {
    vm_mark_roots();
    /* Keep going until a full pass finds nothing new. */
    do {
        found_new = false;
        for (uint16_t i = 1; i < MAX_OBJECTS; i++) {
            if (objects[i].mark != SEEN) continue;
            objects[i].mark = SCANNED;
            if (objects[i].type == TYPE_REFERENCE) mark_elements(&objects[i]);
        }
    } while (found_new);
    compact();
}

/* ---- allocation ---- */

/* Sizes stay even so that every Block is aligned. */
static uint16_t round_up(uint16_t size) {
    return (uint16_t)((size + 1) & ~1);
}

static bool has_room(uint16_t bytes) {
    return bytes <= HEAP_BYTES - used;
}

/* The caller has checked that there is room. */
static void add_block(int32_t ref, uint16_t size) {
    *(Block *)(heap + used) = (Block){(uint16_t)ref, size};
    objects[ref].data = heap + used + sizeof(Block);
    used += (uint16_t)sizeof(Block) + size;
}

static int32_t find_free_object(void) {
    for (uint16_t i = 1; i < MAX_OBJECTS; i++) {
        if (objects[i].type == TYPE_FREE) return i;
    }
    return 0;
}

int32_t heap_new(Type type, int32_t length) {
    if (length < 0) {
        vm_error("negative array size");
        return 0;
    }
    if (length > (HEAP_BYTES - (int32_t)sizeof(Block)) / type_size(type)) {
        vm_error("out of memory");
        return 0;
    }
    uint16_t size = round_up((uint16_t)(length * type_size(type)));
    int32_t ref = find_free_object();

    if (!ref || !has_room(size + sizeof(Block))) {
        collect();
        ref = find_free_object();
        if (!ref || !has_room(size + sizeof(Block))) {
            vm_error("out of memory");
            return 0;
        }
    }
    add_block(ref, size);
    objects[ref].type = type;
    objects[ref].length = (uint16_t)length;
    memset(objects[ref].data, 0, size);
    return ref;
}

uint8_t *heap_extend(int32_t ref, uint16_t extra) {
    Object *object = &objects[ref];
    uint16_t length = object->length;

    if (extra > HEAP_BYTES - length) {
        vm_error("out of memory");
        return NULL;
    }
    uint16_t size = round_up(length + extra);

    for (uint8_t attempt = 0; attempt < 2; attempt++) {
        uint8_t *old = object->data;
        Block *block = (Block *)(old - sizeof(Block));
        bool is_last = old + block->size == heap + used;

        if (size <= block->size) {
            /* already fits */
        } else if (is_last && has_room(size - block->size)) {
            used += size - block->size;
            block->size = size;
        } else if (size <= HEAP_BYTES - sizeof(Block) && has_room(size + sizeof(Block))) {
            block->ref = 0;
            add_block(ref, size);
            memcpy(object->data, old, length);
        } else {
            collect();
            continue;
        }
        object->length = length + extra;
        return object->data + length;
    }
    vm_error("out of memory");
    return NULL;
}
