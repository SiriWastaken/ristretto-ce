#include "classfile.h"

#include <string.h>

#define ACCESS_STATIC 0x0008

typedef struct {
    const uint8_t *at;
    const uint8_t *end;
    bool truncated;
} Reader;

uint16_t read_u16(const uint8_t *p) {
    return (uint16_t)(((unsigned)p[0] << 8) | p[1]);
}

int32_t read_i32(const uint8_t *p) {
    /* Much faster than shifting on the calculator, where 32 bits don't fit in a
     * register. Every machine we run on is little-endian. */
    const uint8_t bytes[4] = {p[3], p[2], p[1], p[0]};
    int32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

int64_t read_i64(const uint8_t *p) {
    return (int64_t)(((uint64_t)(uint32_t)read_i32(p) << 32) | (uint32_t)read_i32(p + 4));
}

/* Steps over `count` bytes and returns where they started. Past the end of the
 * file it returns zeros, so callers can check `truncated` once per loop. */
static const uint8_t *take(Reader *reader, uint32_t count) {
    static const uint8_t zeros[8];

    if (reader->truncated || count > (size_t)(reader->end - reader->at)) {
        reader->truncated = true;
        return zeros;
    }
    const uint8_t *start = reader->at;
    reader->at += count;
    return start;
}

static uint16_t take_u16(Reader *reader) {
    return read_u16(take(reader, 2));
}

static uint32_t take_u32(Reader *reader) {
    return (uint32_t)read_i32(take(reader, 4));
}

const uint8_t *class_constant(const ClassFile *class, uint16_t index, uint8_t tag) {
    if (index >= class->constant_count) return NULL;
    const uint8_t *constant = class->constants[index];
    return constant && constant[0] == tag ? constant : NULL;
}

Utf8 class_utf8(const ClassFile *class, uint16_t index) {
    const uint8_t *constant = class_constant(class, index, CONST_UTF8);
    if (!constant) return (Utf8){"?", 1};
    return (Utf8){(const char *)constant + 3, read_u16(constant + 1)};
}

bool utf8_equals(Utf8 utf8, const char *text) {
    return utf8.length == strlen(text) && memcmp(utf8.text, text, utf8.length) == 0;
}

uint8_t type_slots(char letter) {
    return letter == 'J' || letter == 'D' ? 2 : 1;
}

static const char *load_constants(ClassFile *class, Reader *reader) {
    class->constant_count = take_u16(reader);
    if (class->constant_count > MAX_CONSTANTS) return "too many constants";
    memset(class->constants, 0, sizeof class->constants);

    for (uint16_t i = 1; i < class->constant_count; i++) {
        const uint8_t *start = take(reader, 1);
        class->constants[i] = start;

        switch (start[0]) {
        case CONST_UTF8:
            take(reader, take_u16(reader));
            break;
        case CONST_CLASS:
        case CONST_STRING:
        case CONST_METHOD_TYPE:
        case CONST_MODULE:
        case CONST_PACKAGE:
            take(reader, 2);
            break;
        case CONST_METHOD_HANDLE:
            take(reader, 3);
            break;
        case CONST_INTEGER:
        case CONST_FLOAT:
        case CONST_FIELD:
        case CONST_METHOD:
        case CONST_INTERFACE_METHOD:
        case CONST_NAME_AND_TYPE:
        case CONST_DYNAMIC:
        case CONST_INVOKE_DYNAMIC:
            take(reader, 4);
            break;
        case CONST_LONG:
        case CONST_DOUBLE:
            take(reader, 8);
            i++; /* these take up two indexes */
            break;
        default:
            return reader->truncated ? "file is cut off" : "bad constant";
        }
        if (reader->truncated) return "file is cut off";
    }
    return NULL;
}

/* "(I[JLjava/lang/String;D)V" takes 5 slots: long and double take two each,
 * but an array of them is still one reference. */
static uint8_t count_arg_slots(Utf8 descriptor) {
    uint8_t slots = 0;
    uint16_t i = 1;

    while (i < descriptor.length && descriptor.text[i] != ')') {
        bool is_array = descriptor.text[i] == '[';
        while (i < descriptor.length && descriptor.text[i] == '[') i++;
        if (i == descriptor.length) break;

        char type = descriptor.text[i];
        if (type == 'L') {
            while (i < descriptor.length && descriptor.text[i] != ';') i++;
        }
        i++;
        slots += is_array ? 1 : type_slots(type);
    }
    return slots;
}

static void skip_attributes(Reader *reader) {
    for (uint16_t left = take_u16(reader); left && !reader->truncated; left--) {
        take(reader, 2);
        take(reader, take_u32(reader));
    }
}

static const char *load_fields(ClassFile *class, Reader *reader) {
    uint8_t slot = 0;

    class->field_count = 0;
    for (uint16_t left = take_u16(reader); left && !reader->truncated; left--) {
        bool is_static = take_u16(reader) & ACCESS_STATIC;
        uint16_t name = take_u16(reader);
        uint16_t descriptor = take_u16(reader);
        skip_attributes(reader);

        if (!is_static) continue;
        if (class->field_count == MAX_FIELDS) return "too many fields";
        uint8_t slot_count = type_slots(class_utf8(class, descriptor).text[0]);
        class->fields[class->field_count++] = (Field){name, descriptor, slot, slot_count};
        slot += slot_count;
    }
    return NULL;
}

static void load_code(const ClassFile *class, Method *method, Reader *reader) {
    method->max_stack = take_u16(reader);
    method->max_locals = take_u16(reader);
    method->code = take(reader, take_u32(reader));
    take(reader, (uint32_t)take_u16(reader) * 8); /* exception table */

    for (uint16_t left = take_u16(reader); left && !reader->truncated; left--) {
        Utf8 name = class_utf8(class, take_u16(reader));
        const uint8_t *body = take(reader, take_u32(reader));
        if (utf8_equals(name, "LineNumberTable")) method->lines = body;
    }
}

static void load_method(ClassFile *class, Method *method, Reader *reader) {
    memset(method, 0, sizeof *method);
    take(reader, 2);
    method->name = take_u16(reader);
    method->descriptor = take_u16(reader);
    method->arg_slots = count_arg_slots(class_utf8(class, method->descriptor));

    for (uint16_t left = take_u16(reader); left && !reader->truncated; left--) {
        Utf8 name = class_utf8(class, take_u16(reader));
        uint32_t length = take_u32(reader);

        if (utf8_equals(name, "Code")) {
            load_code(class, method, reader);
        } else {
            take(reader, length);
        }
    }
}

uint16_t method_line(const Method *method, const uint8_t *pc) {
    if (!method->lines) return 0;
    uint16_t offset = (uint16_t)(pc - method->code);
    uint16_t line = 0;

    /* Each entry is a bytecode offset and the line that starts there. */
    const uint8_t *entry = method->lines + 2;
    for (uint16_t left = read_u16(method->lines); left; left--, entry += 4) {
        if (read_u16(entry) <= offset) line = read_u16(entry + 2);
    }
    return line;
}

const char *class_load(ClassFile *class, const uint8_t *data, size_t size) {
    Reader reader = {data, data + size, false};

    if (take_u32(&reader) != 0xCAFEBABE) return "not a class file";
    take(&reader, 4); /* version */

    const char *error = load_constants(class, &reader);
    if (error) return error;

    take(&reader, 2); /* access flags */
    class->this_class = take_u16(&reader);
    take(&reader, 2); /* superclass */
    take(&reader, (uint32_t)take_u16(&reader) * 2); /* interfaces */
    error = load_fields(class, &reader);
    if (error) return error;

    class->method_count = take_u16(&reader);
    if (class->method_count > MAX_METHODS) return "too many methods";
    for (uint16_t i = 0; i < class->method_count; i++) {
        load_method(class, &class->methods[i], &reader);
    }
    return reader.truncated ? "file is cut off" : NULL;
}
