#ifndef HEAP_H
#define HEAP_H

#include <stdint.h>

/* Arrays, strings and string builders.
 *
 * A reference is an index into a table of objects, and the table points at the
 * data. So the collector can move data around without changing any reference.
 *
 * Anything that allocates may move data: fetch pointers again afterwards. */

typedef enum {
    TYPE_FREE = 0,
    /* the numbers newarray uses */
    TYPE_BOOLEAN = 4,
    TYPE_CHAR = 5,
    TYPE_FLOAT = 6,
    TYPE_DOUBLE = 7,
    TYPE_BYTE = 8,
    TYPE_SHORT = 9,
    TYPE_INT = 10,
    TYPE_LONG = 11,
    /* our own */
    TYPE_REFERENCE,
    TYPE_STRING,
    TYPE_BUILDER,
    TYPE_SCANNER,
} Type;

typedef struct {
    uint8_t *data; /* not aligned: use memcpy for anything over 2 bytes */
    uint16_t length;
    uint8_t type;
    uint8_t mark;
} Object;

void heap_reset(void);

/* Returns a zeroed object, or 0 after reporting an error. */
int32_t heap_new(Type type, int32_t length);

/* Makes a string or builder longer and returns where the new part starts,
 * or NULL after reporting an error. */
uint8_t *heap_extend(int32_t ref, uint16_t extra);

Object *heap_object(int32_t ref);
uint8_t type_size(Type type);

/* Keeps an object alive. Slots that aren't references are fine: the worst that
 * happens is that an int looks like a reference and something lives longer. */
void heap_mark(int32_t slot);

#endif
