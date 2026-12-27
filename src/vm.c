#include "vm.h"

#include <math.h>
#include <string.h>

#include "heap.h"
#include "natives.h"
#include "number.h"
#include "opcodes.h"
#include "platform.h"
#include "value.h"

#define STACK_SLOTS 2048
#define MAX_FRAMES 256
#define MAX_DIMENSIONS 4

typedef struct {
    const Method *method;
    const uint8_t *pc;
    int32_t *locals;
    int32_t *sp; /* next free slot */
} Frame;

static ClassFile class;
static int32_t stack[STACK_SLOTS];
static int32_t statics[MAX_FIELDS * 2]; /* long and double fields take two */
static Frame frames[MAX_FRAMES]; /* the first is never run: it means main has returned */
static Frame *top;
static const char *error;

/* What each field and method constant turned out to be, so it's only looked up
 * once. 0 is unknown. For a field it's the index in class.fields, plus 1. For
 * a method, 1 to MAX_METHODS are ours and higher ones are natives. */
static uint8_t resolved[MAX_CONSTANTS];

/* The arrays multianewarray is in the middle of filling in. */
static int32_t unfinished[MAX_DIMENSIONS];

/* ---- shared with the rest of the VM ---- */

void vm_error(const char *message) {
    if (!error) error = message;
}

Utf8 vm_text(int32_t ref) {
    if (ref < 0) return class_utf8(&class, (uint16_t)-ref);

    const Object *object = heap_object(ref);
    if (ref == 0) {
        vm_error("null string");
    } else if (object->type != TYPE_STRING && object->type != TYPE_BUILDER) {
        vm_error("can only print strings");
    } else {
        return (Utf8){(const char *)object->data, object->length};
    }
    return (Utf8){"", 0};
}

void vm_mark_roots(void) {
    for (const int32_t *slot = stack; slot < top->sp; slot++) heap_mark(*slot);
    for (uint8_t i = 0; i < MAX_FIELDS * 2; i++) heap_mark(statics[i]);
    for (uint8_t i = 0; i < MAX_DIMENSIONS; i++) heap_mark(unfinished[i]);
}

static void print(const char *text) {
    platform_print(text, strlen(text));
}

static void print_utf8(Utf8 utf8) {
    platform_print(utf8.text, utf8.length);
}

static void print_number(int32_t value) {
    char digits[NUMBER_SIZE];
    platform_print(digits, format_long(digits, value));
}

/* ---- calls ---- */

/* The caller's top slots become the callee's first locals. */
static void push_frame(const Method *method, int32_t *locals) {
    if (top == &frames[MAX_FRAMES - 1] ||
        locals + method->max_locals + method->max_stack > stack + STACK_SLOTS) {
        vm_error("stack overflow");
        return;
    }
    *++top = (Frame){method, method->code, locals, locals + method->max_locals};
}

typedef struct {
    uint16_t owner_index;
    uint16_t name_index;
    uint16_t descriptor_index;
    Utf8 owner;
    Utf8 name;
    Utf8 descriptor;
} Member;

/* Follows a field or method constant to its class, name and type. */
static bool find_member(uint16_t index, uint8_t tag, Member *member) {
    const uint8_t *ref = class_constant(&class, index, tag);
    if (!ref) return false;

    member->owner_index = read_u16(ref + 1);
    const uint8_t *owner = class_constant(&class, member->owner_index, CONST_CLASS);
    const uint8_t *type = class_constant(&class, read_u16(ref + 3), CONST_NAME_AND_TYPE);
    if (!owner || !type) return false;

    member->name_index = read_u16(type + 1);
    member->descriptor_index = read_u16(type + 3);
    member->owner = class_utf8(&class, read_u16(owner + 1));
    member->name = class_utf8(&class, member->name_index);
    member->descriptor = class_utf8(&class, member->descriptor_index);
    return true;
}

static void unsupported_member(const Member *member) {
    print("\nUnsupported: ");
    print_utf8(member->owner);
    print(".");
    print_utf8(member->name);
    print_utf8(member->descriptor);
    vm_error("not in this version");
}

/* Returns a value for `resolved`, or 0 after reporting an error. */
static uint8_t resolve_method(uint16_t index) {
    Member member;
    if (!find_member(index, CONST_METHOD, &member)) {
        vm_error("bad method reference");
        return 0;
    }
    if (member.owner_index == class.this_class) {
        for (uint8_t i = 0; i < class.method_count; i++) {
            const Method *method = &class.methods[i];
            if (method->code && method->name == member.name_index &&
                method->descriptor == member.descriptor_index) {
                return i + 1;
            }
        }
    }
    int16_t native = native_find(member.owner, member.name, member.descriptor);
    if (native < 0) {
        unsupported_member(&member);
        return 0;
    }
    return (uint8_t)(native + MAX_METHODS + 1);
}

static void invoke(Frame *frame, uint16_t index) {
    uint8_t target = resolved[index];
    if (!target) {
        target = resolve_method(index);
        if (!target) return;
        resolved[index] = target;
    }

    if (target <= MAX_METHODS) {
        const Method *method = &class.methods[target - 1];
        int32_t *locals = frame->sp - method->arg_slots;
        frame->sp = locals;
        push_frame(method, locals);
    } else {
        /* frame->sp only changes afterwards, so if this collects garbage the
         * arguments are still safe. */
        const Native *native = &natives[target - MAX_METHODS - 1];
        frame->sp = native->run(frame->sp, native);
    }
}

/* ---- static fields ---- */

/* Returns NULL after reporting an error. */
static const Field *find_field(uint16_t index) {
    if (resolved[index]) return &class.fields[resolved[index] - 1];

    Member member;
    if (!find_member(index, CONST_FIELD, &member)) {
        vm_error("bad field reference");
        return NULL;
    }
    if (member.owner_index == class.this_class) {
        for (uint8_t i = 0; i < class.field_count; i++) {
            const Field *field = &class.fields[i];
            if (field->name == member.name_index && field->descriptor == member.descriptor_index) {
                resolved[index] = i + 1;
                return field;
            }
        }
    }
    unsupported_member(&member);
    return NULL;
}

/* System.out and System.in: their values don't matter, because nothing ever
 * looks at them. */
static bool is_system_stream(uint16_t index) {
    Member member;
    return !resolved[index] && find_member(index, CONST_FIELD, &member) &&
           utf8_equals(member.owner, "java/lang/System");
}

static void get_static(Frame *frame, uint16_t index) {
    if (is_system_stream(index)) {
        *frame->sp++ = 0;
        return;
    }
    const Field *field = find_field(index);
    if (!field) return;
    memcpy(frame->sp, &statics[field->slot], field->slot_count * sizeof *statics);
    frame->sp += field->slot_count;
}

static void put_static(Frame *frame, uint16_t index) {
    const Field *field = find_field(index);
    if (!field) return;
    frame->sp -= field->slot_count;
    memcpy(&statics[field->slot], frame->sp, field->slot_count * sizeof *statics);
}

/* ---- constants and objects ---- */

static void load_constant(Frame *frame, uint16_t index) {
    const uint8_t *constant = class_constant(&class, index, CONST_INTEGER);
    if (constant) {
        *frame->sp++ = read_i32(constant + 1);
        return;
    }
    constant = class_constant(&class, index, CONST_STRING);
    if (constant) {
        *frame->sp++ = -(int32_t)read_u16(constant + 1);
        return;
    }
    vm_error("float isn't supported, use double");
}

/* Both types are stored as the same 8 bytes we want in the slots. */
static void load_wide_constant(Frame *frame, uint16_t index) {
    set_long(frame->sp, read_i64(class.constants[index] + 1));
    frame->sp += 2;
}

static Utf8 class_name(uint16_t index) {
    const uint8_t *constant = class_constant(&class, index, CONST_CLASS);
    return class_utf8(&class, constant ? read_u16(constant + 1) : 0);
}

static int32_t new_object(uint16_t index) {
    Utf8 name = class_name(index);

    if (utf8_equals(name, "java/lang/StringBuilder")) return heap_new(TYPE_BUILDER, 0);
    if (utf8_equals(name, "java/util/Scanner")) return heap_new(TYPE_SCANNER, 0);
    print("\nUnsupported: new ");
    print_utf8(name);
    vm_error("not in this version");
    return 0;
}

/* ---- arrays ---- */

static Object *get_array(int32_t ref) {
    if (ref > 0) return heap_object(ref);
    vm_error("null array");
    return NULL;
}

/* Returns the element's address, or NULL after reporting an error. */
static uint8_t *get_element(const Object *array, int32_t index) {
    if (!array) return NULL;
    if (index < 0 || index >= array->length) {
        vm_error("index out of bounds");
        return NULL;
    }
    return array->data + (size_t)index * type_size(array->type);
}

/* array, index -> value */
static void load_element(Frame *frame) {
    int32_t *sp = frame->sp;
    const Object *array = get_array(sp[-2]);
    const uint8_t *element = get_element(array, sp[-1]);
    if (!element) return;

    switch (type_size(array->type)) {
    case 1:
        sp[-2] = (int8_t)*element;
        break;
    case 2: {
        uint16_t value;
        memcpy(&value, element, sizeof value);
        sp[-2] = array->type == TYPE_CHAR ? (int32_t)value : (int16_t)value;
        break;
    }
    case 4:
        memcpy(&sp[-2], element, 4);
        break;
    default:
        memcpy(&sp[-2], element, 8);
        return; /* two slots replace two slots */
    }
    frame->sp--;
}

/* array, index, value -> nothing */
static void store_element(Frame *frame, uint8_t value_slots) {
    const int32_t *value = frame->sp - value_slots;
    const Object *array = get_array(value[-2]);
    uint8_t *element = get_element(array, value[-1]);
    if (!element) return;

    /* The low bytes come first on every machine we run on, so copying fewer
     * of them shortens the number the way Java wants. */
    memcpy(element, value, type_size(array->type));
    frame->sp -= value_slots + 2;
}

static Type type_from_letter(char letter) {
    switch (letter) {
    case 'Z': return TYPE_BOOLEAN;
    case 'C': return TYPE_CHAR;
    case 'D': return TYPE_DOUBLE;
    case 'B': return TYPE_BYTE;
    case 'S': return TYPE_SHORT;
    case 'I': return TYPE_INT;
    case 'J': return TYPE_LONG;
    case 'F': return TYPE_FLOAT;
    default: return TYPE_REFERENCE;
    }
}

/* Makes an array of arrays. `type` starts at the element type. */
static int32_t new_nested(const int32_t *lengths, uint8_t dimensions, const char *type,
                          uint8_t level) {
    int32_t outer = heap_new(type_from_letter(*type), lengths[0]);
    if (dimensions == 1 || !outer) return outer;

    unfinished[level] = outer;
    for (int32_t i = 0; i < lengths[0] && !error; i++) {
        int32_t inner = new_nested(lengths + 1, dimensions - 1, type + 1, level + 1);
        memcpy(heap_object(outer)->data + (size_t)i * sizeof inner, &inner, sizeof inner);
    }
    unfinished[level] = 0;
    return outer;
}

static void new_multi_array(Frame *frame, uint16_t index, uint8_t dimensions) {
    int32_t *lengths = frame->sp - dimensions;

    if (dimensions > MAX_DIMENSIONS) {
        vm_error("too many dimensions");
        return;
    }
    for (uint8_t i = 0; i < dimensions; i++) {
        if (lengths[i] < 0) vm_error("negative array size");
    }
    if (error) return;
    lengths[0] = new_nested(lengths, dimensions, class_name(index).text + 1, 0);
    frame->sp = lengths + 1;
}

/* ---- math ----
 * Java wraps on overflow. In C that is only defined for unsigned types. */

static int32_t int_math(uint8_t op, int32_t a, int32_t b) {
    uint32_t ua = (uint32_t)a;
    uint32_t ub = (uint32_t)b;

    switch (op) {
    case OP_IADD: return (int32_t)(ua + ub);
    case OP_ISUB: return (int32_t)(ua - ub);
    case OP_IMUL: return (int32_t)(ua * ub);
    case OP_ISHL: return (int32_t)(ua << (ub & 31));
    case OP_ISHR: return a >> (ub & 31);
    case OP_IUSHR: return (int32_t)(ua >> (ub & 31));
    case OP_IAND: return a & b;
    case OP_IOR: return a | b;
    case OP_IXOR: return a ^ b;
    }

    if (b == 0) {
        vm_error("divide by zero");
        return 0;
    }
    /* The smallest int / -1 doesn't fit in an int, so C leaves it undefined. */
    if (b == -1) return op == OP_IDIV ? (int32_t)(0 - ua) : 0;
    return op == OP_IDIV ? a / b : a % b;
}

static int64_t long_math(uint8_t op, int64_t a, int64_t b) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;

    switch (op) {
    case OP_LADD: return (int64_t)(ua + ub);
    case OP_LSUB: return (int64_t)(ua - ub);
    case OP_LMUL: return (int64_t)(ua * ub);
    case OP_LAND: return a & b;
    case OP_LOR: return a | b;
    case OP_LXOR: return a ^ b;
    }

    if (b == 0) {
        vm_error("divide by zero");
        return 0;
    }
    if (b == -1) return op == OP_LDIV ? (int64_t)(0 - ua) : 0;
    return op == OP_LDIV ? a / b : a % b;
}

static int64_t long_shift(uint8_t op, int64_t value, uint8_t by) {
    by &= 63;
    switch (op) {
    case OP_LSHL: return (int64_t)((uint64_t)value << by);
    case OP_LSHR: return value >> by;
    default: return (int64_t)((uint64_t)value >> by);
    }
}

/* a % b, which takes the sign of a. The calculator's fmod rounds to the nearest
 * multiple of b instead of toward 0, so its answer can be one b too far. */
static f64 double_remainder(f64 a, f64 b) {
    f64 rest = F64(fmod)(a, b);

    if (rest == 0 || is_nan(rest) || (rest < 0) == (a < 0)) return rest;
    return a < 0 ? rest - F64(fabs)(b) : rest + F64(fabs)(b);
}

static f64 double_math(uint8_t op, f64 a, f64 b) {
    switch (op) {
    case OP_DADD: return a + b;
    case OP_DSUB: return a - b;
    case OP_DMUL: return a * b;
    case OP_DDIV: return a / b;
    default: return double_remainder(a, b);
    }
}

/* ---- branches ---- */

/* `test` is 0 to 5, in the order the opcodes use: == != < >= > <= */
static bool compare(uint8_t test, int32_t a, int32_t b) {
    switch (test) {
    case 0: return a == b;
    case 1: return a != b;
    case 2: return a < b;
    case 3: return a >= b;
    case 4: return a > b;
    default: return a <= b;
    }
}

/* Offsets count from the start of the instruction. */
static void jump(Frame *frame, const uint8_t *instruction, int32_t offset) {
    static uint8_t until_check;

    frame->pc = instruction + offset;
    /* Loops always jump backward, so checking here can stop any of them. */
    if (offset <= 0 && ++until_check == 0 && platform_interrupted()) {
        vm_error("stopped");
    }
}

static void branch_if(bool condition, Frame *frame, const uint8_t *instruction) {
    if (condition) {
        jump(frame, instruction, (int16_t)read_u16(instruction + 1));
    } else {
        frame->pc = instruction + 3;
    }
}

/* A switch's numbers start at the next multiple of 4 from the method's start. */
static const uint8_t *switch_data(const Frame *frame, const uint8_t *instruction) {
    size_t offset = (size_t)(instruction - frame->method->code);
    return frame->method->code + ((offset + 4) & ~(size_t)3);
}

/* default, lowest, highest, then one offset per value */
static void table_switch(Frame *frame, const uint8_t *instruction) {
    const uint8_t *data = switch_data(frame, instruction);
    int32_t value = *--frame->sp;
    int32_t low = read_i32(data + 4);

    if (value >= low && value <= read_i32(data + 8)) {
        data += 12 + (size_t)(value - low) * 4;
    }
    jump(frame, instruction, read_i32(data));
}

/* default, count, then sorted pairs of value and offset */
static void lookup_switch(Frame *frame, const uint8_t *instruction) {
    const uint8_t *data = switch_data(frame, instruction);
    const uint8_t *pair = data + 8;
    int32_t value = *--frame->sp;

    for (int32_t left = read_i32(data + 4); left > 0; left--, pair += 8) {
        if (read_i32(pair) == value) {
            data = pair + 4;
            break;
        }
    }
    jump(frame, instruction, read_i32(data));
}

/* ---- interpreter ---- */

static void load_local(Frame *frame, uint16_t index) {
    *frame->sp++ = frame->locals[index];
}

static void load_wide_local(Frame *frame, uint16_t index) {
    load_local(frame, index);
    load_local(frame, index + 1);
}

static void store_local(Frame *frame, uint16_t index) {
    frame->locals[index] = *--frame->sp;
}

static void store_wide_local(Frame *frame, uint16_t index) {
    store_local(frame, index + 1);
    store_local(frame, index);
}

/* The instructions that name a local variable, whose index is 8 or 16 bits. */
static void local_instruction(Frame *frame, uint8_t op, uint16_t index) {
    switch (op) {
    case OP_ILOAD:
    case OP_ALOAD:
        load_local(frame, index);
        break;
    case OP_LLOAD:
    case OP_DLOAD:
        load_wide_local(frame, index);
        break;
    case OP_ISTORE:
    case OP_ASTORE:
        store_local(frame, index);
        break;
    default:
        store_wide_local(frame, index);
    }
}

static void increment(Frame *frame, uint16_t index, int16_t amount) {
    frame->locals[index] = int_math(OP_IADD, frame->locals[index], amount);
}

/* Copies the top `count` slots to below the `skip` slots under them. */
static void duplicate(Frame *frame, uint8_t count, uint8_t skip) {
    int32_t *sp = frame->sp;
    uint8_t moved = count + skip;

    memmove(sp - moved + count, sp - moved, moved * sizeof *sp);
    memcpy(sp - moved, sp, count * sizeof *sp);
    frame->sp += count;
}

/* Goes back to the caller with the top `slots` slots. */
static void return_value(uint8_t slots) {
    const int32_t *value = top->sp - slots;

    top--;
    while (slots--) *top->sp++ = *value++;
}

static void interpret(void) {
    while (!error) {
        Frame *frame = top;
        const uint8_t *at = frame->pc;
        uint8_t op = *frame->pc++;
        int32_t *sp = frame->sp;

        switch (op) {
        case OP_NOP:
            break;

        /* constants */
        case OP_ACONST_NULL:
            *frame->sp++ = 0;
            break;
        case OP_ICONST_M1 ... OP_ICONST_5:
            *frame->sp++ = (int32_t)op - OP_ICONST_0;
            break;
        case OP_LCONST_0 ... OP_LCONST_1:
            set_long(sp, op - OP_LCONST_0);
            frame->sp += 2;
            break;
        case OP_DCONST_0 ... OP_DCONST_1:
            set_double(sp, op - OP_DCONST_0);
            frame->sp += 2;
            break;
        case OP_BIPUSH:
            *frame->sp++ = (int8_t)*frame->pc++;
            break;
        case OP_SIPUSH:
            *frame->sp++ = (int16_t)read_u16(at + 1);
            frame->pc += 2;
            break;
        case OP_LDC:
            load_constant(frame, *frame->pc++);
            break;
        case OP_LDC_W:
            load_constant(frame, read_u16(at + 1));
            frame->pc += 2;
            break;
        case OP_LDC2_W:
            load_wide_constant(frame, read_u16(at + 1));
            frame->pc += 2;
            break;

        /* local variables */
        case OP_ILOAD:
        case OP_LLOAD:
        case OP_DLOAD:
        case OP_ALOAD:
        case OP_ISTORE:
        case OP_LSTORE:
        case OP_DSTORE:
        case OP_ASTORE:
            local_instruction(frame, op, *frame->pc++);
            break;
        case OP_ILOAD_0 ... OP_ILOAD_3:
            load_local(frame, op - OP_ILOAD_0);
            break;
        case OP_LLOAD_0 ... OP_LLOAD_3:
            load_wide_local(frame, op - OP_LLOAD_0);
            break;
        case OP_DLOAD_0 ... OP_DLOAD_3:
            load_wide_local(frame, op - OP_DLOAD_0);
            break;
        case OP_ALOAD_0 ... OP_ALOAD_3:
            load_local(frame, op - OP_ALOAD_0);
            break;
        case OP_ISTORE_0 ... OP_ISTORE_3:
            store_local(frame, op - OP_ISTORE_0);
            break;
        case OP_LSTORE_0 ... OP_LSTORE_3:
            store_wide_local(frame, op - OP_LSTORE_0);
            break;
        case OP_DSTORE_0 ... OP_DSTORE_3:
            store_wide_local(frame, op - OP_DSTORE_0);
            break;
        case OP_ASTORE_0 ... OP_ASTORE_3:
            store_local(frame, op - OP_ASTORE_0);
            break;
        case OP_IINC:
            increment(frame, at[1], (int8_t)at[2]);
            frame->pc += 2;
            break;
        case OP_WIDE: /* the same instructions with 16-bit numbers */
            if (at[1] == OP_IINC) {
                increment(frame, read_u16(at + 2), (int16_t)read_u16(at + 4));
                frame->pc += 5;
            } else {
                local_instruction(frame, at[1], read_u16(at + 2));
                frame->pc += 3;
            }
            break;

        /* stack */
        case OP_POP:
            frame->sp--;
            break;
        case OP_POP2:
            frame->sp -= 2;
            break;
        case OP_DUP:
            *frame->sp++ = sp[-1];
            break;
        case OP_DUP_X1:
            duplicate(frame, 1, 1);
            break;
        case OP_DUP_X2:
            duplicate(frame, 1, 2);
            break;
        case OP_DUP2:
            duplicate(frame, 2, 0);
            break;
        case OP_DUP2_X1:
            duplicate(frame, 2, 1);
            break;
        case OP_DUP2_X2:
            duplicate(frame, 2, 2);
            break;
        case OP_SWAP: {
            int32_t top = sp[-1];
            sp[-1] = sp[-2];
            sp[-2] = top;
            break;
        }

        /* math */
        case OP_IADD:
        case OP_ISUB:
        case OP_IMUL:
        case OP_IDIV:
        case OP_IREM:
        case OP_ISHL:
        case OP_ISHR:
        case OP_IUSHR:
        case OP_IAND:
        case OP_IOR:
        case OP_IXOR:
            sp[-2] = int_math(op, sp[-2], sp[-1]);
            frame->sp--;
            break;
        case OP_LADD:
        case OP_LSUB:
        case OP_LMUL:
        case OP_LDIV:
        case OP_LREM:
        case OP_LAND:
        case OP_LOR:
        case OP_LXOR:
            set_long(sp - 4, long_math(op, get_long(sp - 4), get_long(sp - 2)));
            frame->sp -= 2;
            break;
        case OP_LSHL:
        case OP_LSHR:
        case OP_LUSHR:
            set_long(sp - 3, long_shift(op, get_long(sp - 3), (uint8_t)sp[-1]));
            frame->sp--;
            break;
        case OP_DADD:
        case OP_DSUB:
        case OP_DMUL:
        case OP_DDIV:
        case OP_DREM:
            set_double(sp - 4, double_math(op, get_double(sp - 4), get_double(sp - 2)));
            frame->sp -= 2;
            break;
        case OP_INEG:
            sp[-1] = int_math(OP_ISUB, 0, sp[-1]);
            break;
        case OP_LNEG:
            set_long(sp - 2, long_math(OP_LSUB, 0, get_long(sp - 2)));
            break;
        case OP_DNEG:
            set_double(sp - 2, -get_double(sp - 2));
            break;

        /* conversions */
        case OP_I2L:
            set_long(sp - 1, sp[-1]);
            frame->sp++;
            break;
        case OP_I2D:
            set_double(sp - 1, sp[-1]);
            frame->sp++;
            break;
        case OP_L2I:
            sp[-2] = (int32_t)(uint32_t)get_long(sp - 2);
            frame->sp--;
            break;
        case OP_L2D:
            set_double(sp - 2, (f64)get_long(sp - 2));
            break;
        case OP_D2I:
            sp[-2] = double_to_int(get_double(sp - 2));
            frame->sp--;
            break;
        case OP_D2L:
            set_long(sp - 2, double_to_long(get_double(sp - 2)));
            break;
        case OP_I2B:
            sp[-1] = (int8_t)sp[-1];
            break;
        case OP_I2C:
            sp[-1] = (uint16_t)sp[-1];
            break;
        case OP_I2S:
            sp[-1] = (int16_t)sp[-1];
            break;

        /* comparisons: -1, 0 or 1 */
        case OP_LCMP: {
            int64_t a = get_long(sp - 4);
            int64_t b = get_long(sp - 2);
            sp[-4] = (a > b) - (a < b);
            frame->sp -= 3;
            break;
        }
        case OP_DCMPL:
        case OP_DCMPG: {
            f64 a = get_double(sp - 4);
            f64 b = get_double(sp - 2);
            if (is_nan(a) || is_nan(b)) {
                sp[-4] = op == OP_DCMPL ? -1 : 1; /* NaN makes any test fail */
            } else {
                sp[-4] = (a > b) - (a < b);
            }
            frame->sp -= 3;
            break;
        }

        /* branches */
        case OP_IFEQ ... OP_IFLE:
            frame->sp--;
            branch_if(compare(op - OP_IFEQ, sp[-1], 0), frame, at);
            break;
        case OP_IF_ICMPEQ ... OP_IF_ICMPLE:
            frame->sp -= 2;
            branch_if(compare(op - OP_IF_ICMPEQ, sp[-2], sp[-1]), frame, at);
            break;
        case OP_IF_ACMPEQ ... OP_IF_ACMPNE:
            frame->sp -= 2;
            branch_if(compare(op - OP_IF_ACMPEQ, sp[-2], sp[-1]), frame, at);
            break;
        case OP_IFNULL ... OP_IFNONNULL:
            frame->sp--;
            branch_if(compare(op - OP_IFNULL, sp[-1], 0), frame, at);
            break;
        case OP_GOTO:
            branch_if(true, frame, at);
            break;
        case OP_TABLESWITCH:
            table_switch(frame, at);
            break;
        case OP_LOOKUPSWITCH:
            lookup_switch(frame, at);
            break;

        /* objects and arrays */
        case OP_NEW:
            *sp = new_object(read_u16(at + 1));
            frame->sp++;
            frame->pc += 2;
            break;
        case OP_NEWARRAY:
            sp[-1] = heap_new(*frame->pc++, sp[-1]);
            break;
        case OP_ANEWARRAY:
            sp[-1] = heap_new(TYPE_REFERENCE, sp[-1]);
            frame->pc += 2;
            break;
        case OP_MULTIANEWARRAY:
            new_multi_array(frame, read_u16(at + 1), at[3]);
            frame->pc += 3;
            break;
        case OP_ARRAYLENGTH: {
            const Object *array = get_array(sp[-1]);
            if (array) sp[-1] = array->length;
            break;
        }
        case OP_IALOAD ... OP_SALOAD:
            load_element(frame);
            break;
        case OP_IASTORE ... OP_SASTORE:
            store_element(frame, op == OP_IASTORE + 1 || op == OP_IASTORE + 3 ? 2 : 1);
            break;
        case OP_CHECKCAST: /* without our own classes, javac has already checked */
            frame->pc += 2;
            break;

        /* calls */
        case OP_GETSTATIC:
            frame->pc += 2;
            get_static(frame, read_u16(at + 1));
            break;
        case OP_PUTSTATIC:
            frame->pc += 2;
            put_static(frame, read_u16(at + 1));
            break;
        case OP_INVOKEVIRTUAL:
        case OP_INVOKESPECIAL:
        case OP_INVOKESTATIC:
            frame->pc += 2;
            invoke(frame, read_u16(at + 1));
            break;
        case OP_IRETURN:
        case OP_ARETURN:
            return_value(1);
            break;
        case OP_LRETURN:
        case OP_DRETURN:
            return_value(2);
            break;
        case OP_RETURN:
            if (--top == frames) return;
            break;

        case OP_INVOKEDYNAMIC:
            vm_error("compile with --release 8");
            break;
        case OP_FCONST_0 ... OP_FCONST_2:
        case OP_I2F:
        case OP_L2F:
        case OP_D2F:
            vm_error("float isn't supported, use double");
            break;
        default:
            print("\nUnsupported opcode ");
            print_number(op);
            vm_error("not in this version");
        }
    }
}

/* ---- running a program ---- */

static const Method *find_method(const char *name, const char *descriptor) {
    for (uint8_t i = 0; i < class.method_count; i++) {
        const Method *method = &class.methods[i];
        if (method->code && utf8_equals(class_utf8(&class, method->name), name) &&
            utf8_equals(class_utf8(&class, method->descriptor), descriptor)) {
            return method;
        }
    }
    return NULL;
}

static void print_error(void) {
    print("\nError: ");
    print(error);
    if (top != frames) {
        uint16_t line = method_line(top->method, top->pc - 1);

        print("\nin ");
        print_utf8(class_utf8(&class, top->method->name));
        if (line) {
            print(", line ");
            print_number(line);
        }
    }
    print("\n");
}

bool vm_run(const uint8_t *data, size_t size) {
    top = frames;
    top->sp = stack;
    memset(resolved, 0, sizeof resolved);
    memset(unfinished, 0, sizeof unfinished);
    memset(statics, 0, sizeof statics);
    heap_reset();
    natives_reset();
    error = class_load(&class, data, size);

    if (!error) {
        const Method *main_method = find_method("main", "([Ljava/lang/String;)V");
        /* javac puts the starting values of static fields in here */
        const Method *setup = find_method("<clinit>", "()V");
        if (main_method) {
            stack[0] = heap_new(TYPE_REFERENCE, 0); /* String[] args */
            push_frame(main_method, stack);
            /* On top of main, so it runs first and then returns into it. */
            if (setup && !error) push_frame(setup, top->sp);
            interpret();
        } else {
            error = "no main method";
        }
    }
    if (error) print_error();
    return !error;
}
