// A very small test runner: self-registering tests, two checks, no dependencies. It has no
// fixtures, filtering or death tests; switch TEST_FRAMEWORK when you need those.
#pragma once

#include <exception>
#include <iostream>
#include <vector>

namespace minitest {

struct Case {
    const char *name;
    void (*run)();
};

// Function-local statics exist before the first registration, whatever the file order.
inline std::vector<Case> &cases() {
    static std::vector<Case> all;
    return all;
}

inline int &failure_count() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char *name, void (*run)()) {
        cases().push_back({name, run});
    }
};

inline void fail(const char *file, int line, const char *what) {
    ++failure_count();
    std::cerr << file << ':' << line << ": failed: " << what << '\n';
}

// Note: two `const char *` arguments compare addresses, not text. Compare string_views.
template <typename Left, typename Right>
void check_equal(const Left &left, const Right &right, const char *what, const char *file,
                 int line) {
    if (left == right) {
        return;
    }
    fail(file, line, what);
    if constexpr (requires { std::cerr << left << right; }) {
        std::cerr << "  left:  " << left << "\n  right: " << right << '\n';
    }
}

inline int run_all() {
    int failed = 0;
    for (const Case &test : cases()) {
        const int before = failure_count();
        try {
            test.run();
        } catch (const std::exception &error) {
            fail(test.name, 0, error.what());
        } catch (...) {
            fail(test.name, 0, "unknown exception");
        }
        const bool passed = failure_count() == before;
        failed += passed ? 0 : 1;
        std::cout << (passed ? "[  ok  ] " : "[ FAIL ] ") << test.name << '\n';
    }
    std::cout << cases().size() << " tests, " << failed << " failed\n";
    // No tests at all is a build mistake, not a success.
    return (failed == 0 && !cases().empty()) ? 0 : 1;
}

} // namespace minitest

#define TEST(suite, name)                                                                          \
    static void suite##_##name(); /* NOLINT(misc-use-anonymous-namespace) */                       \
    static const ::minitest::Registrar suite##_##name##_registrar{/* NOLINT(cert-err58-cpp) */     \
                                                                  #suite "." #name,                \
                                                                  &suite##_##name};                \
    static void suite##_##name() /* NOLINT(misc-use-anonymous-namespace) */

#define EXPECT_TRUE(condition)                                                                     \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ::minitest::fail(__FILE__, __LINE__, #condition);                                      \
        }                                                                                          \
    } while (false)

#define EXPECT_EQ(left, right)                                                                     \
    ::minitest::check_equal((left), (right), #left " == " #right, __FILE__, __LINE__)
