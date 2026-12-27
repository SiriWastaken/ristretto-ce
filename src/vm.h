#ifndef VM_H
#define VM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "classfile.h"

/* Loads a class file and runs its main method. Prints any error itself.
 * Trusts that the bytecode came from javac: it is not verified. */
bool vm_run(const uint8_t *data, size_t size);

/* For the rest of the VM: */

/* Stops the program. `message` must stay valid. */
void vm_error(const char *message);

/* The text of a string or string builder. Reports an error if it's null. */
Utf8 vm_text(int32_t ref);

/* Calls heap_mark on everything the program can still reach directly. */
void vm_mark_roots(void);

#endif
