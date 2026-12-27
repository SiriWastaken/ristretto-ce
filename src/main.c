/* Calculator side: pick a class file, run it, print to the home screen. */

#include <fileioc.h>
#include <string.h>
#include <sys/rtc.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <time.h>

#include "platform.h"
#include "vm.h"

#define MAX_PROGRAMS 8
#define NAME_SIZE 9

void platform_print(const char *text, size_t length) {
    char glyph[2] = {0, 0};

    for (size_t i = 0; i < length; i++) {
        if (text[i] == '\n') {
            os_NewLine();
            continue;
        }
        /* TI's font has theta where ASCII has '[' */
        glyph[0] = text[i] == '[' ? (char)0xC1 : text[i];
        os_PutStrFull(glyph);
    }
}

bool platform_read_line(char *buffer, size_t size) {
    os_GetStringInput("", buffer, size);
    return true;
}

bool platform_interrupted(void) {
    return boot_CheckOnPressed();
}

int64_t platform_millis(void) {
    return (int64_t)clock() * 1000 / CLOCKS_PER_SEC;
}

uint32_t platform_seed(void) {
    return rtc_Time();
}

static void print_line(const char *text) {
    platform_print(text, strlen(text));
    platform_print("\n", 1);
}

static uint8_t wait_key(void) {
    uint8_t key;
    while (!(key = os_GetCSC())) {
    }
    return key;
}

/* Class files all start with the same four bytes, so AppVars can be found by content. */
static uint8_t find_programs(char names[][NAME_SIZE]) {
    void *position = NULL;
    uint8_t count = 0;
    char *name;

    while (count < MAX_PROGRAMS && (name = ti_Detect(&position, "\xCA\xFE\xBA\xBE"))) {
        strncpy(names[count], name, NAME_SIZE - 1);
        names[count++][NAME_SIZE - 1] = '\0';
    }
    return count;
}

/* Returns `count` if the user backs out. */
static uint8_t choose(char names[][NAME_SIZE], uint8_t count) {
    static const uint8_t number_keys[MAX_PROGRAMS] = {
        sk_1, sk_2, sk_3, sk_4, sk_5, sk_6, sk_7, sk_8,
    };

    print_line("Ristretto CE");
    for (uint8_t i = 0; i < count; i++) {
        char label[] = {(char)('1' + i), ':', '\0'};
        platform_print(label, 2);
        print_line(names[i]);
    }
    for (;;) {
        uint8_t key = wait_key();
        if (key == sk_Clear) return count;
        for (uint8_t i = 0; i < count; i++) {
            if (key == number_keys[i]) return i;
        }
    }
}

static void run(const char *name) {
    uint8_t file = ti_Open(name, "r");
    if (!file) {
        print_line("Could not open file");
        return;
    }
    vm_run(ti_GetDataPtr(file), ti_GetSize(file));
    ti_Close(file);
}

int main(void) {
    static char names[MAX_PROGRAMS][NAME_SIZE];

    os_ClrHome();
    uint8_t count = find_programs(names);
    if (count == 0) {
        print_line("No Java programs found");
        wait_key();
    } else {
        uint8_t choice = choose(names, count);
        if (choice < count) {
            os_ClrHome();
            run(names[choice]);
            wait_key();
        }
    }
    os_ClrHome();
    return 0;
}
