#ifndef VALUE_H
#define VALUE_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Every Java value lives in 32-bit slots. int32_t matters: the calculator's
 * int is only 24 bits. long and double take two slots.
 *
 * References take one slot:
 *   0         null
 *   positive  an object on the heap (see heap.h)
 *   negative  a string literal: -ref is the constant pool index of its text
 */

/* A 64-bit double. On the calculator, C's plain double is only 32 bits. */
#ifdef __ez80__
typedef long double f64;
#define F64(function) function##l
#define string_to_f64 strtold
#else
typedef double f64;
#define F64(function) function
#define string_to_f64 strtod
#endif

_Static_assert(sizeof(f64) == 8, "f64 must be 64 bits");

static inline int64_t get_long(const int32_t *slot) {
    int64_t value;
    memcpy(&value, slot, sizeof value);
    return value;
}

static inline void set_long(int32_t *slot, int64_t value) {
    memcpy(slot, &value, sizeof value);
}

static inline f64 get_double(const int32_t *slot) {
    f64 value;
    memcpy(&value, slot, sizeof value);
    return value;
}

static inline void set_double(int32_t *slot, f64 value) {
    memcpy(slot, &value, sizeof value);
}

/* The usual test, value != value, doesn't work on the calculator, where
 * comparing long doubles treats NaN like a number. */
static inline bool is_nan(f64 value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    return (bits & INT64_MAX) > 0x7FF0000000000000ULL;
}

#endif
