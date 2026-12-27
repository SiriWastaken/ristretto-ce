#include "number.h"

#include <stdbool.h>
#include <string.h>

static uint8_t copy(char *out, const char *text) {
    uint8_t length = (uint8_t)strlen(text);
    memcpy(out, text, length);
    return length;
}

uint8_t format_long(char *out, int64_t value) {
    char digits[20];
    uint8_t at = sizeof digits;
    uint64_t left = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;

    /* 64-bit division is slow on the calculator, so drop to 32 bits early. */
    while (left > UINT32_MAX) {
        digits[--at] = (char)('0' + (uint8_t)(left % 10));
        left /= 10;
    }
    uint32_t small = (uint32_t)left;
    do {
        digits[--at] = (char)('0' + (uint8_t)(small % 10));
        small /= 10;
    } while (small);
    if (value < 0) digits[--at] = '-';

    memcpy(out, digits + at, sizeof digits - at);
    return sizeof digits - at;
}

/* ---- big integers ----
 * Printing a double exactly needs whole numbers of over 1000 bits. */

#define BIG_WORDS 72

typedef struct {
    uint16_t words[BIG_WORDS]; /* smallest first */
    uint8_t count;             /* the words above this are 0 */
} Big;

static uint16_t big_word(const Big *big, uint8_t i) {
    return i < big->count ? big->words[i] : 0;
}

static void big_set(Big *big, uint64_t value, uint16_t shift) {
    memset(big, 0, sizeof *big);
    uint8_t at = (uint8_t)(shift / 16);
    uint32_t carry = 0;

    while (value || carry) {
        carry |= (uint32_t)(uint16_t)value << (shift % 16);
        big->words[at++] = (uint16_t)carry;
        carry >>= 16;
        value >>= 16;
    }
    big->count = at;
}

static void big_times_10(Big *big) {
    uint32_t carry = 0;
    for (uint8_t i = 0; i < big->count; i++) {
        carry += (uint32_t)big->words[i] * 10;
        big->words[i] = (uint16_t)carry;
        carry >>= 16;
    }
    if (carry) big->words[big->count++] = (uint16_t)carry;
}

/* Compares a + b with c: negative, zero or positive. */
static int8_t big_compare_sum(const Big *a, const Big *b, const Big *c) {
    static Big sum;
    uint32_t carry = 0;
    uint8_t count = a->count > b->count ? a->count : b->count;

    for (uint8_t i = 0; i < count; i++) {
        carry += (uint32_t)big_word(a, i) + big_word(b, i);
        sum.words[i] = (uint16_t)carry;
        carry >>= 16;
    }
    if (carry) sum.words[count++] = (uint16_t)carry;
    sum.count = count;

    if (c->count > count) count = c->count;
    while (count--) {
        uint16_t left = big_word(&sum, count);
        uint16_t right = big_word(c, count);
        if (left != right) return left < right ? -1 : 1;
    }
    return 0;
}

static void big_subtract(Big *a, const Big *b) {
    int32_t borrow = 0;
    for (uint8_t i = 0; i < a->count; i++) {
        borrow += (int32_t)a->words[i] - big_word(b, i);
        a->words[i] = (uint16_t)borrow;
        borrow >>= 16;
    }
    while (a->count && a->words[a->count - 1] == 0) a->count--;
}

/* ---- doubles ---- */

typedef struct {
    char digits[18];
    uint8_t count;
    int16_t point; /* the value is 0.DIGITS times 10 to this power */
} Decimal;

/* Finds the fewest digits that still read back as the same double, using the
 * method of Steele and White. `rest / unit` is the part left to print, and any
 * number within `below` or `above` of it reads back the same. */
static void shortest_decimal(uint64_t bits, Decimal *out) {
    static Big rest, unit, above, below;
    static const Big zero;

    uint64_t fraction = bits & 0xFFFFFFFFFFFFFULL;
    int16_t exponent = (int16_t)((bits >> 52) & 0x7FF);
    /* Just under a power of two, doubles are twice as close together. */
    uint8_t uneven = fraction == 0 && exponent > 1;

    if (exponent) {
        fraction |= 0x10000000000000ULL;
        exponent -= 1075;
    } else {
        exponent = -1074;
    }
    uint16_t up = exponent > 0 ? (uint16_t)exponent : 0;
    uint16_t down = exponent < 0 ? (uint16_t)-exponent : 0;
    big_set(&rest, fraction, up + 1 + uneven);
    big_set(&unit, 1, down + 1 + uneven);
    big_set(&above, 1, up + uneven);
    big_set(&below, 1, up);

    /* Halfway cases round to even, so an even double owns its limits. */
    int8_t limit = fraction & 1 ? 1 : 0;

    /* The very smallest doubles are so far apart that rounding one up to a power
     * of ten loses a digit Java would print. */
    const Big *margin = fraction < 100 ? &zero : &above;

    out->point = 0;
    while (big_compare_sum(&rest, margin, &unit) >= limit) {
        big_times_10(&unit);
        out->point++;
    }
    for (;;) {
        big_times_10(&rest);
        big_times_10(&above);
        big_times_10(&below);
        if (big_compare_sum(&rest, margin, &unit) >= limit) break;
        out->point--;
    }

    out->count = 0;
    for (;;) {
        uint8_t digit = 0;
        while (big_compare_sum(&rest, &zero, &unit) >= 0) {
            big_subtract(&rest, &unit);
            digit++;
        }
        bool low = -big_compare_sum(&rest, &zero, &below) >= limit;
        bool high = big_compare_sum(&rest, &above, &unit) >= limit;
        /* Java always works out a second digit unless the first is exact. */
        bool done = (low || high) && (out->count > 0 || rest.count == 0);

        if (done) {
            int8_t half = big_compare_sum(&rest, &rest, &unit);
            bool round_up = high && (!low || half > 0 || (half == 0 && (digit & 1)));
            digit += round_up;
        }
        out->digits[out->count++] = (char)digit;
        if (done) break;
        big_times_10(&rest);
        big_times_10(&above);
        big_times_10(&below);
    }

    /* Rounding up can leave a 10 at the end: carry it. */
    for (uint8_t i = out->count - 1; i > 0 && out->digits[i] == 10; i--) {
        out->digits[i] = 0;
        out->digits[i - 1]++;
    }
    if (out->digits[0] == 10) {
        out->digits[0] = 1;
        out->point++;
    }
    while (out->count > 1 && out->digits[out->count - 1] == 0) out->count--;
}

uint8_t format_double(char *out, f64 value) {
    Decimal decimal;
    uint64_t bits;
    uint8_t at = 0;

    if (is_nan(value)) return copy(out, "NaN");
    memcpy(&bits, &value, sizeof bits);
    if (bits >> 63) {
        out[at++] = '-';
        bits &= INT64_MAX;
    }
    if (bits == 0) return at + copy(out + at, "0.0");
    if (bits >> 52 == 0x7FF) return at + copy(out + at, "Infinity");

    shortest_decimal(bits, &decimal);

    /* Java switches to E notation below 0.001 and from 10 million up. */
    bool scientific = decimal.point < -2 || decimal.point > 7;
    int16_t point = scientific ? 1 : decimal.point;

    if (point <= 0) {
        at += copy(out + at, "0.");
        for (int16_t i = point; i < 0; i++) out[at++] = '0';
    }
    for (uint8_t i = 0; i < decimal.count || i <= point; i++) {
        if (i == point && point > 0) out[at++] = '.';
        if (i < decimal.count) {
            out[at++] = (char)('0' + decimal.digits[i]);
        } else if (point > 0) {
            out[at++] = '0';
        }
    }
    if (scientific) {
        out[at++] = 'E';
        at += format_long(out + at, decimal.point - 1);
    }
    return at;
}
