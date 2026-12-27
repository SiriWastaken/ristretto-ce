#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Everything the VM needs from the machine it runs on.
 * Implemented by src/main.c (calculator) and host/main.c (Mac/Linux). */

void platform_print(const char *text, size_t length);

/* Reads one line, without its newline. Returns false if input has ended. */
bool platform_read_line(char *buffer, size_t size);

/* True if the user wants to stop the program. */
bool platform_interrupted(void);

/* Milliseconds since some fixed moment. */
int64_t platform_millis(void);

/* A number that differs between runs, to seed Math.random. */
uint32_t platform_seed(void);

#endif
