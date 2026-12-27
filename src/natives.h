#ifndef NATIVES_H
#define NATIVES_H

#include <stdint.h>

#include "classfile.h"
#include "value.h"

/* The parts of Java's library that we provide, written in C. */

typedef struct Native Native;

struct Native {
    const char *owner;
    const char *name;
    const char *descriptor;
    /* `sp` points just past the last argument. Returns the new `sp`, after
     * taking off the arguments and putting on the result. */
    int32_t *(*run)(int32_t *sp, const Native *self);
};

extern const Native natives[];

void natives_reset(void);

/* Returns an index into `natives`, or -1 if we don't have it. */
int16_t native_find(Utf8 owner, Utf8 name, Utf8 descriptor);

/* These follow Java's rules for numbers that don't fit. */
int32_t double_to_int(f64 value);
int64_t double_to_long(f64 value);

#endif
