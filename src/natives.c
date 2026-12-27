#include "natives.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "heap.h"
#include "number.h"
#include "platform.h"
#include "vm.h"

/* ---- helpers ---- */

static Utf8 text_of(const char *text) {
    return (Utf8){text, (uint16_t)strlen(text)};
}

/* The text of the value on top of the stack. `kind` is its type letter from a
 * descriptor. Numbers are written into `buffer`. */
static Utf8 top_text(const int32_t *sp, char kind, char *buffer) {
    switch (kind) {
    case 'I': return (Utf8){buffer, format_long(buffer, sp[-1])};
    case 'J': return (Utf8){buffer, format_long(buffer, get_long(sp - 2))};
    case 'D': return (Utf8){buffer, format_double(buffer, get_double(sp - 2))};
    case 'Z': return text_of(sp[-1] ? "true" : "false");
    case 'C':
        buffer[0] = (char)sp[-1];
        return (Utf8){buffer, 1};
    case 'L': return sp[-1] ? vm_text(sp[-1]) : text_of("null");
    default: return text_of(""); /* no argument */
    }
}

static uint8_t kind_slots(char kind) {
    return kind == ')' ? 0 : type_slots(kind);
}

/* Only for text that isn't on the heap, because allocating moves the heap. */
static int32_t new_string(const char *text, uint16_t length) {
    int32_t ref = heap_new(TYPE_STRING, length);
    if (ref) memcpy(heap_object(ref)->data, text, length);
    return ref;
}

static int32_t new_substring(int32_t source, int32_t start, int32_t end) {
    if (start < 0 || end > vm_text(source).length || start > end) {
        vm_error("index out of bounds");
        return 0;
    }
    int32_t ref = heap_new(TYPE_STRING, end - start);
    if (ref) memcpy(heap_object(ref)->data, vm_text(source).text + start, (size_t)(end - start));
    return ref;
}

static bool is_space(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

static bool is_digit(int32_t c) {
    return c >= '0' && c <= '9';
}

static int32_t to_upper(int32_t c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

static int32_t to_lower(int32_t c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static int32_t parse_int(Utf8 text) {
    int64_t value = 0;
    uint16_t i = 0;
    bool negative = text.length && text.text[0] == '-';

    if (negative || (text.length && text.text[0] == '+')) i++;
    bool valid = i < text.length;
    for (; valid && i < text.length; i++) {
        valid = is_digit(text.text[i]) && value <= INT32_MAX;
        value = value * 10 + (text.text[i] - '0');
    }
    if (negative) value = -value;
    if (!valid || value > INT32_MAX || value < INT32_MIN) {
        vm_error("not a valid int");
        return 0;
    }
    return (int32_t)value;
}

static f64 parse_double(Utf8 text) {
    char buffer[32];
    char *end = buffer;
    f64 value = 0;

    if (text.length < sizeof buffer) {
        memcpy(buffer, text.text, text.length);
        buffer[text.length] = '\0';
        value = string_to_f64(buffer, &end);
    }
    if (end == buffer || *end) vm_error("not a valid double");
    return value;
}

int32_t double_to_int(f64 value) {
    if (is_nan(value)) return 0;
    if (value >= 2147483647) return INT32_MAX;
    if (value <= -2147483648.0) return INT32_MIN;
    return (int32_t)value;
}

int64_t double_to_long(f64 value) {
    if (is_nan(value)) return 0;
    if (value >= (f64)INT64_MAX) return INT64_MAX;
    if (value <= (f64)INT64_MIN) return INT64_MIN;
    return (int64_t)value;
}

/* ---- System ---- */

/* print and println, for every type */
static int32_t *print(int32_t *sp, const Native *self) {
    char buffer[NUMBER_SIZE];
    char kind = self->descriptor[1];
    Utf8 text = top_text(sp, kind, buffer);

    platform_print(text.text, text.length);
    if (strcmp(self->name, "println") == 0) platform_print("\n", 1);
    return sp - kind_slots(kind) - 1; /* 1 more for System.out */
}

static int32_t *current_millis(int32_t *sp, const Native *self) {
    (void)self;
    set_long(sp, platform_millis());
    return sp + 2;
}

/* ---- StringBuilder ----
 * javac also uses this for joining strings with +. */

static int32_t *append(int32_t *sp, const Native *self) {
    char buffer[NUMBER_SIZE];
    char kind = self->descriptor[1];
    int32_t *end = sp - kind_slots(kind);
    int32_t builder = end[-1];

    if (!builder) {
        vm_error("null string");
        return sp;
    }
    uint16_t length = top_text(sp, kind, buffer).length;
    uint8_t *space = heap_extend(builder, length);
    /* Growing may have moved the text, so look it up again. */
    if (space) memcpy(space, top_text(sp, kind, buffer).text, length);
    return end; /* the builder is also the result */
}

static int32_t *builder_init(int32_t *sp, const Native *self) {
    if (self->descriptor[1] == ')') return sp - 1;
    return append(sp, self) - 1;
}

/* ---- String ---- */

/* String.valueOf, Integer.toString and so on. Never used for text that is
 * already on the heap. */
static int32_t *to_string(int32_t *sp, const Native *self) {
    char buffer[NUMBER_SIZE];
    char kind = self->descriptor[1];
    int32_t *result = sp - kind_slots(kind);

    Utf8 text = top_text(sp, kind, buffer);

    *result = new_string(text.text, text.length);
    return result + 1;
}

static int32_t *builder_to_string(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = new_substring(sp[-1], 0, vm_text(sp[-1]).length);
    return sp;
}

static int32_t *length(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = vm_text(sp[-1]).length;
    return sp;
}

static int32_t *is_empty(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = vm_text(sp[-1]).length == 0;
    return sp;
}

static int32_t *char_at(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 text = vm_text(sp[-2]);
    int32_t index = sp[-1];

    if (index < 0 || index >= text.length) {
        vm_error("index out of bounds");
    } else {
        sp[-2] = (uint8_t)text.text[index];
    }
    return sp - 1;
}

static int32_t *equals(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 a = vm_text(sp[-2]);
    bool equal = false;

    if (sp[-1]) {
        Utf8 b = vm_text(sp[-1]);
        equal = a.length == b.length && memcmp(a.text, b.text, a.length) == 0;
    }
    sp[-2] = equal;
    return sp - 1;
}

static int32_t *compare_to(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 a = vm_text(sp[-2]);
    Utf8 b = vm_text(sp[-1]);
    int32_t result = (int32_t)a.length - b.length;

    for (uint16_t i = 0; i < a.length && i < b.length; i++) {
        if (a.text[i] != b.text[i]) {
            result = (int32_t)(uint8_t)a.text[i] - (uint8_t)b.text[i];
            break;
        }
    }
    sp[-2] = result;
    return sp - 1;
}

static int32_t find_text(Utf8 text, Utf8 part) {
    for (uint16_t i = 0; i + part.length <= text.length; i++) {
        if (memcmp(text.text + i, part.text, part.length) == 0) return i;
    }
    return -1;
}

static int32_t *index_of(int32_t *sp, const Native *self) {
    char c = (char)sp[-1];
    Utf8 part = self->descriptor[1] == 'I' ? (Utf8){&c, 1} : vm_text(sp[-1]);

    sp[-2] = find_text(vm_text(sp[-2]), part);
    return sp - 1;
}

static int32_t *contains(int32_t *sp, const Native *self) {
    sp = index_of(sp, self);
    sp[-1] = sp[-1] >= 0;
    return sp;
}

static int32_t *substring_from(int32_t *sp, const Native *self) {
    (void)self;
    sp[-2] = new_substring(sp[-2], sp[-1], vm_text(sp[-2]).length);
    return sp - 1;
}

static int32_t *substring(int32_t *sp, const Native *self) {
    (void)self;
    sp[-3] = new_substring(sp[-3], sp[-2], sp[-1]);
    return sp - 2;
}

static int32_t *trim(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 text = vm_text(sp[-1]);
    uint16_t start = 0;
    uint16_t end = text.length;

    while (start < end && (uint8_t)text.text[start] <= ' ') start++;
    while (end > start && (uint8_t)text.text[end - 1] <= ' ') end--;
    sp[-1] = new_substring(sp[-1], start, end);
    return sp;
}

static int32_t *change_case(int32_t *sp, const Native *self) {
    int32_t (*change)(int32_t) = self->name[2] == 'U' ? to_upper : to_lower;

    sp[-1] = new_substring(sp[-1], 0, vm_text(sp[-1]).length);
    if (sp[-1]) {
        Object *string = heap_object(sp[-1]);
        for (uint16_t i = 0; i < string->length; i++) {
            string->data[i] = (uint8_t)change(string->data[i]);
        }
    }
    return sp;
}

/* javac uses this for switch on strings. */
static int32_t *hash_code(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 text = vm_text(sp[-1]);
    uint32_t hash = 0;

    for (uint16_t i = 0; i < text.length; i++) hash = hash * 31 + (uint8_t)text.text[i];
    sp[-1] = (int32_t)hash;
    return sp;
}

static int32_t *to_char_array(int32_t *sp, const Native *self) {
    (void)self;
    uint16_t count = vm_text(sp[-1]).length;
    int32_t array = heap_new(TYPE_CHAR, count);

    if (array) {
        const char *text = vm_text(sp[-1]).text;
        uint8_t *data = heap_object(array)->data;
        for (uint16_t i = 0; i < count; i++) {
            uint16_t c = (uint8_t)text[i];
            memcpy(data + (size_t)i * 2, &c, 2);
        }
    }
    sp[-1] = array;
    return sp;
}

static int32_t *from_char_array(int32_t *sp, const Native *self) {
    (void)self;
    if (!sp[-1]) {
        vm_error("null array");
        return sp;
    }
    int32_t string = heap_new(TYPE_STRING, heap_object(sp[-1])->length);
    if (string) {
        const Object *array = heap_object(sp[-1]);
        uint8_t *data = heap_object(string)->data;
        for (uint16_t i = 0; i < array->length; i++) data[i] = array->data[(size_t)i * 2];
    }
    sp[-1] = string;
    return sp;
}

/* ---- Integer, Double, Character ---- */

static int32_t *integer_parse(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = parse_int(vm_text(sp[-1]));
    return sp;
}

static int32_t *double_parse(int32_t *sp, const Native *self) {
    (void)self;
    set_double(sp - 1, parse_double(vm_text(sp[-1])));
    return sp + 1;
}

static int32_t *char_is_digit(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = is_digit(sp[-1]);
    return sp;
}

static int32_t *char_is_letter(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = to_upper(sp[-1]) >= 'A' && to_upper(sp[-1]) <= 'Z';
    return sp;
}

static int32_t *char_to_upper(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = to_upper(sp[-1]);
    return sp;
}

static int32_t *char_to_lower(int32_t *sp, const Native *self) {
    (void)self;
    sp[-1] = to_lower(sp[-1]);
    return sp;
}

/* ---- Math ---- */

static uint32_t random_state;

static uint32_t next_random(void) {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static int32_t *math_random(int32_t *sp, const Native *self) {
    (void)self;
    set_double(sp, (f64)(next_random() - 1) / 4294967296.0);
    return sp + 2;
}

static int32_t *abs_int(int32_t *sp, const Native *self) {
    (void)self;
    if (sp[-1] < 0) sp[-1] = (int32_t)(0 - (uint32_t)sp[-1]);
    return sp;
}

static int32_t *abs_long(int32_t *sp, const Native *self) {
    (void)self;
    int64_t value = get_long(sp - 2);
    if (value < 0) set_long(sp - 2, (int64_t)(0 - (uint64_t)value));
    return sp;
}

static bool wants_max(const Native *self) {
    return self->name[1] == 'a';
}

static int32_t *pick_int(int32_t *sp, const Native *self) {
    if ((sp[-1] > sp[-2]) == wants_max(self)) sp[-2] = sp[-1];
    return sp - 1;
}

static int32_t *pick_long(int32_t *sp, const Native *self) {
    int64_t b = get_long(sp - 2);
    if ((b > get_long(sp - 4)) == wants_max(self)) set_long(sp - 4, b);
    return sp - 2;
}

static int32_t *pick_double(int32_t *sp, const Native *self) {
    f64 b = get_double(sp - 2);
    f64 a = get_double(sp - 4);
    if (is_nan(b) || (!is_nan(a) && (b > a) == wants_max(self))) set_double(sp - 4, b);
    return sp - 2;
}

/* Repeated squaring. The calculator's pow is slightly off even for whole
 * powers, which would make (int) Math.pow(2, 10) come out as 1023. */
static f64 whole_power(f64 base, int32_t exponent) {
    uint32_t left = exponent < 0 ? 0 - (uint32_t)exponent : (uint32_t)exponent;
    f64 result = 1;

    while (left) {
        if (left & 1) result *= base;
        left >>= 1;
        if (left) base *= base;
    }
    return exponent < 0 ? 1 / result : result;
}

static int32_t *math_pow(int32_t *sp, const Native *self) {
    (void)self;
    f64 base = get_double(sp - 4);
    f64 exponent = get_double(sp - 2);
    int32_t whole = double_to_int(exponent);
    bool is_whole = !is_nan(exponent) && whole == exponent;

    set_double(sp - 4, is_whole ? whole_power(base, whole) : F64(pow)(base, exponent));
    return sp - 2;
}

/* Halves go up, so -2.5 becomes -2. */
static int32_t *math_round(int32_t *sp, const Native *self) {
    (void)self;
    f64 value = get_double(sp - 2);
    f64 down = F64(floor)(value);
    set_long(sp - 2, double_to_long(value - down >= 0.5 ? down + 1 : down));
    return sp;
}

/* Math functions that take a double and return a double */
#define DOUBLE_FUNCTION(name, function)                          \
    static int32_t *name(int32_t *sp, const Native *self) {      \
        (void)self;                                              \
        set_double(sp - 2, F64(function)(get_double(sp - 2)));   \
        return sp;                                               \
    }

DOUBLE_FUNCTION(math_abs, fabs)
DOUBLE_FUNCTION(math_sqrt, sqrt)
DOUBLE_FUNCTION(math_floor, floor)
DOUBLE_FUNCTION(math_ceil, ceil)
DOUBLE_FUNCTION(math_sin, sin)
DOUBLE_FUNCTION(math_cos, cos)
DOUBLE_FUNCTION(math_tan, tan)

/* ---- Scanner ----
 * There is only one keyboard, so every Scanner shares this line. */

static char line[64];
static uint8_t line_at;
static bool have_line;

static bool need_line(void) {
    if (have_line) return true;
    if (!platform_read_line(line, sizeof line)) {
        vm_error("no more input");
        return false;
    }
    line_at = 0;
    have_line = true;
    return true;
}

static Utf8 next_token(void) {
    for (;;) {
        if (!need_line()) return text_of("");
        while (is_space(line[line_at])) line_at++;
        if (line[line_at]) break;
        have_line = false;
    }
    const char *start = line + line_at;
    while (line[line_at] && !is_space(line[line_at])) line_at++;
    return (Utf8){start, (uint16_t)(line + line_at - start)};
}

static int32_t *scanner_init(int32_t *sp, const Native *self) {
    (void)self;
    return sp - 2;
}

static int32_t *scanner_line(int32_t *sp, const Native *self) {
    (void)self;
    if (!need_line()) return sp;
    sp[-1] = new_string(line + line_at, (uint16_t)strlen(line + line_at));
    have_line = false;
    return sp;
}

static int32_t *scanner_next(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 token = next_token();
    sp[-1] = new_string(token.text, token.length);
    return sp;
}

static int32_t *scanner_int(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 token = next_token();
    if (token.length) sp[-1] = parse_int(token);
    return sp;
}

static int32_t *scanner_double(int32_t *sp, const Native *self) {
    (void)self;
    Utf8 token = next_token();
    if (token.length) set_double(sp - 1, parse_double(token));
    return sp + 1;
}

/* ---- arrays ---- */

static int32_t *array_clone(int32_t *sp, const Native *self) {
    (void)self;
    if (!sp[-1]) {
        vm_error("null array");
        return sp;
    }
    const Object *source = heap_object(sp[-1]);
    int32_t copy = heap_new(source->type, source->length);
    if (copy) {
        memcpy(heap_object(copy)->data, source->data,
               (size_t)source->length * type_size(source->type));
    }
    sp[-1] = copy;
    return sp;
}

/* ---- the table ----
 * To add a method, write its C function above and a line here. */

#define OUT "java/io/PrintStream"
#define STRING "java/lang/String"
#define BUILDER "java/lang/StringBuilder"
#define MATH "java/lang/Math"
#define CHARACTER "java/lang/Character"
#define SCANNER "java/util/Scanner"

#define RETURNS_BUILDER ")Ljava/lang/StringBuilder;"
#define RETURNS_STRING ")Ljava/lang/String;"

const Native natives[] = {
    {OUT, "println", "()V", print},
    {OUT, "println", "(I)V", print},
    {OUT, "println", "(J)V", print},
    {OUT, "println", "(D)V", print},
    {OUT, "println", "(Z)V", print},
    {OUT, "println", "(C)V", print},
    {OUT, "println", "(Ljava/lang/String;)V", print},
    {OUT, "println", "(Ljava/lang/Object;)V", print},
    {OUT, "print", "(I)V", print},
    {OUT, "print", "(J)V", print},
    {OUT, "print", "(D)V", print},
    {OUT, "print", "(Z)V", print},
    {OUT, "print", "(C)V", print},
    {OUT, "print", "(Ljava/lang/String;)V", print},
    {OUT, "print", "(Ljava/lang/Object;)V", print},

    {BUILDER, "<init>", "()V", builder_init},
    {BUILDER, "<init>", "(Ljava/lang/String;)V", builder_init},
    {BUILDER, "append", "(I" RETURNS_BUILDER, append},
    {BUILDER, "append", "(J" RETURNS_BUILDER, append},
    {BUILDER, "append", "(D" RETURNS_BUILDER, append},
    {BUILDER, "append", "(Z" RETURNS_BUILDER, append},
    {BUILDER, "append", "(C" RETURNS_BUILDER, append},
    {BUILDER, "append", "(Ljava/lang/String;" RETURNS_BUILDER, append},
    {BUILDER, "append", "(Ljava/lang/Object;" RETURNS_BUILDER, append},
    {BUILDER, "append", "(Ljava/lang/CharSequence;" RETURNS_BUILDER, append},
    {BUILDER, "toString", "(" RETURNS_STRING, builder_to_string},
    {BUILDER, "length", "()I", length},
    {BUILDER, "charAt", "(I)C", char_at},

    {STRING, "length", "()I", length},
    {STRING, "isEmpty", "()Z", is_empty},
    {STRING, "charAt", "(I)C", char_at},
    {STRING, "equals", "(Ljava/lang/Object;)Z", equals},
    {STRING, "compareTo", "(Ljava/lang/String;)I", compare_to},
    {STRING, "indexOf", "(I)I", index_of},
    {STRING, "indexOf", "(Ljava/lang/String;)I", index_of},
    {STRING, "contains", "(Ljava/lang/CharSequence;)Z", contains},
    {STRING, "substring", "(I" RETURNS_STRING, substring_from},
    {STRING, "substring", "(II" RETURNS_STRING, substring},
    {STRING, "trim", "(" RETURNS_STRING, trim},
    {STRING, "toUpperCase", "(" RETURNS_STRING, change_case},
    {STRING, "toLowerCase", "(" RETURNS_STRING, change_case},
    {STRING, "hashCode", "()I", hash_code},
    {STRING, "toCharArray", "()[C", to_char_array},
    {STRING, "valueOf", "([C" RETURNS_STRING, from_char_array},
    {STRING, "valueOf", "(I" RETURNS_STRING, to_string},
    {STRING, "valueOf", "(J" RETURNS_STRING, to_string},
    {STRING, "valueOf", "(D" RETURNS_STRING, to_string},
    {STRING, "valueOf", "(Z" RETURNS_STRING, to_string},
    {STRING, "valueOf", "(C" RETURNS_STRING, to_string},

    {"java/lang/Integer", "parseInt", "(Ljava/lang/String;)I", integer_parse},
    {"java/lang/Integer", "toString", "(I" RETURNS_STRING, to_string},
    {"java/lang/Long", "toString", "(J" RETURNS_STRING, to_string},
    {"java/lang/Double", "parseDouble", "(Ljava/lang/String;)D", double_parse},
    {"java/lang/Double", "toString", "(D" RETURNS_STRING, to_string},

    {CHARACTER, "isDigit", "(C)Z", char_is_digit},
    {CHARACTER, "isLetter", "(C)Z", char_is_letter},
    {CHARACTER, "toUpperCase", "(C)C", char_to_upper},
    {CHARACTER, "toLowerCase", "(C)C", char_to_lower},

    {MATH, "abs", "(I)I", abs_int},
    {MATH, "abs", "(J)J", abs_long},
    {MATH, "abs", "(D)D", math_abs},
    {MATH, "min", "(II)I", pick_int},
    {MATH, "min", "(JJ)J", pick_long},
    {MATH, "min", "(DD)D", pick_double},
    {MATH, "max", "(II)I", pick_int},
    {MATH, "max", "(JJ)J", pick_long},
    {MATH, "max", "(DD)D", pick_double},
    {MATH, "sqrt", "(D)D", math_sqrt},
    {MATH, "pow", "(DD)D", math_pow},
    {MATH, "floor", "(D)D", math_floor},
    {MATH, "ceil", "(D)D", math_ceil},
    {MATH, "round", "(D)J", math_round},
    {MATH, "sin", "(D)D", math_sin},
    {MATH, "cos", "(D)D", math_cos},
    {MATH, "tan", "(D)D", math_tan},
    {MATH, "random", "()D", math_random},

    {SCANNER, "<init>", "(Ljava/io/InputStream;)V", scanner_init},
    {SCANNER, "nextLine", "(" RETURNS_STRING, scanner_line},
    {SCANNER, "next", "(" RETURNS_STRING, scanner_next},
    {SCANNER, "nextInt", "()I", scanner_int},
    {SCANNER, "nextDouble", "()D", scanner_double},

    {"java/lang/System", "currentTimeMillis", "()J", current_millis},

    /* An array's clone method belongs to a class named after its type. */
    {"[", "clone", "()Ljava/lang/Object;", array_clone},
};

int16_t native_find(Utf8 owner, Utf8 name, Utf8 descriptor) {
    if (owner.text[0] == '[') owner.length = 1;

    for (uint8_t i = 0; i < sizeof natives / sizeof natives[0]; i++) {
        if (utf8_equals(name, natives[i].name) && utf8_equals(owner, natives[i].owner) &&
            utf8_equals(descriptor, natives[i].descriptor)) {
            return i;
        }
    }
    return -1;
}

void natives_reset(void) {
    have_line = false;
    random_state = platform_seed();
    if (random_state == 0) random_state = 1; /* 0 would stay 0 forever */
}
