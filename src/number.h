#ifndef NUMBER_H
#define NUMBER_H

#include <stdint.h>

#include "value.h"

#define NUMBER_SIZE 25 /* the longest is a double like -2.2250738585072014E-308 */

/* These write what Java would print and return its length.
 * There is no null at the end. */
uint8_t format_long(char *out, int64_t value);
uint8_t format_double(char *out, f64 value);

#endif
