// Minimal host test framework shared by the test files. All tests build into
// one program; tools/run_tests.py runs each test in its own process, so module
// state starts fresh every time.
//
//   tests.exe --list     print test names
//   tests.exe <name>     run one test; exit code 0 = pass
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

void test_register(const char* name, void (*run)());
void test_fail(const char* file, int line, const char* condition);

// A test can set this to print extra context when a check fails.
extern void (*test_failureContext)();

struct TestRegistration {
    TestRegistration(const char* name, void (*run)()) { test_register(name, run); }
};

#define TEST(name) \
    static void name(); \
    static TestRegistration register_##name(#name, name); \
    static void name()

#define CHECK(cond) do { if (!(cond)) test_fail(__FILE__, __LINE__, #cond); } while (0)

#endif
