// Test registry and entry point. See TestFramework.h.
#include "TestFramework.h"

#include <stdio.h>
#include <string.h>

struct TestCase { const char* name; void (*run)(); };
static TestCase registry[128];
static int registered = 0;
static int failures = 0;

void (*test_failureContext)() = nullptr;

void test_register(const char* name, void (*run)()) {
    if (registered < (int)(sizeof(registry) / sizeof(registry[0]))) registry[registered++] = {name, run};
}

void test_fail(const char* file, int line, const char* condition) {
    const char* base = strrchr(file, '/');
    const char* back = strrchr(file, '\\');
    if (back && (!base || back > base)) base = back;
    printf("  FAIL %s:%d: %s\n", base ? base + 1 : file, line, condition);
    if (test_failureContext) test_failureContext();
    ++failures;
}

int main(int argc, char** argv) {
    if (argc == 2 && strcmp(argv[1], "--list") == 0) {
        for (int i = 0; i < registered; ++i) printf("%s\n", registry[i].name);
        return 0;
    }
    if (argc == 2) {
        for (int i = 0; i < registered; ++i) {
            if (strcmp(argv[1], registry[i].name) == 0) {
                registry[i].run();
                return failures ? 1 : 0;
            }
        }
        printf("unknown test: %s\n", argv[1]);
        return 2;
    }
    printf("usage: %s --list | <test name>\n", argv[0]);
    return 2;
}
