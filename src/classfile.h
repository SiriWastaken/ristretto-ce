#ifndef CLASSFILE_H
#define CLASSFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_CONSTANTS 1024
#define MAX_METHODS 64
#define MAX_FIELDS 64

enum {
    CONST_UTF8 = 1,
    CONST_INTEGER = 3,
    CONST_FLOAT = 4,
    CONST_LONG = 5,
    CONST_DOUBLE = 6,
    CONST_CLASS = 7,
    CONST_STRING = 8,
    CONST_FIELD = 9,
    CONST_METHOD = 10,
    CONST_INTERFACE_METHOD = 11,
    CONST_NAME_AND_TYPE = 12,
    CONST_METHOD_HANDLE = 15,
    CONST_METHOD_TYPE = 16,
    CONST_DYNAMIC = 17,
    CONST_INVOKE_DYNAMIC = 18,
    CONST_MODULE = 19,
    CONST_PACKAGE = 20,
};

/* A static field. Its value is kept by the VM, in slots starting at `slot`. */
typedef struct {
    uint16_t name;
    uint16_t descriptor;
    uint8_t slot;
    uint8_t slot_count;
} Field;

typedef struct {
    uint16_t name;
    uint16_t descriptor;
    uint16_t max_stack;
    uint16_t max_locals;
    uint8_t arg_slots;
    const uint8_t *code;  /* NULL if the method has no bytecode */
    const uint8_t *lines; /* maps bytecode to source lines; can be NULL */
} Method;

typedef struct {
    const char *text; /* not null-terminated */
    uint16_t length;
} Utf8;

/* Pointers here point into the original file, so it must stay in memory. */
typedef struct {
    const uint8_t *constants[MAX_CONSTANTS]; /* each points at its tag byte */
    uint16_t constant_count;
    uint16_t this_class;
    Field fields[MAX_FIELDS];
    uint8_t field_count;
    Method methods[MAX_METHODS];
    uint16_t method_count;
} ClassFile;

/* Class files are big-endian; the calculator is little-endian. */
uint16_t read_u16(const uint8_t *p);
int32_t read_i32(const uint8_t *p);
int64_t read_i64(const uint8_t *p);

/* Returns NULL on success, or an error message. */
const char *class_load(ClassFile *class, const uint8_t *data, size_t size);

/* Returns NULL if the constant doesn't exist or has a different tag. */
const uint8_t *class_constant(const ClassFile *class, uint16_t index, uint8_t tag);
Utf8 class_utf8(const ClassFile *class, uint16_t index);
bool utf8_equals(Utf8 utf8, const char *text);

/* `letter` is how a type's descriptor starts, such as 'I' or '['. */
uint8_t type_slots(char letter);

/* Returns 0 if the class doesn't say. */
uint16_t method_line(const Method *method, const uint8_t *pc);

#endif
