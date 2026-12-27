/* Mac/Linux side: run a class file from the terminal. */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "platform.h"
#include "vm.h"

#define MAX_FILE_SIZE 65505 /* roughly the most an AppVar can hold */

void platform_print(const char *text, size_t length) {
    fwrite(text, 1, length, stdout);
}

bool platform_read_line(char *buffer, size_t size) {
    fflush(stdout);
    if (!fgets(buffer, (int)size, stdin)) return false;
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return true;
}

bool platform_interrupted(void) {
    return false; /* Ctrl+C already works */
}

int64_t platform_millis(void) {
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

uint32_t platform_seed(void) {
    return (uint32_t)time(NULL);
}

int main(int argc, char **argv) {
    static uint8_t data[MAX_FILE_SIZE + 1];

    if (argc != 2) {
        fprintf(stderr, "usage: %s Program.class\n", argv[0]);
        return 2;
    }
    FILE *file = fopen(argv[1], "rb");
    if (!file) {
        perror(argv[1]);
        return 2;
    }
    size_t size = fread(data, 1, sizeof data, file);
    fclose(file);
    if (size > MAX_FILE_SIZE) {
        fprintf(stderr, "%s: too big for an AppVar\n", argv[1]);
        return 2;
    }
    return vm_run(data, size) ? 0 : 1;
}
