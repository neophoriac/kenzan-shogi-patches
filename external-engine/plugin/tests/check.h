// A minimal test registry: TEST(name) { CHECK(...); } and RunTests() in main.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace check {

struct Case {
  const char* name;
  std::function<void()> body;
};

inline std::vector<Case>& Cases() {
  static std::vector<Case> cases;
  return cases;
}

inline int& Failures() {
  static int failures = 0;
  return failures;
}

struct Register {
  Register(const char* name, std::function<void()> body) { Cases().push_back({name, std::move(body)}); }
};

inline void Fail(const char* file, int line, const std::string& what) {
  Failures()++;
  std::printf("  FAIL %s:%d: %s\n", file, line, what.c_str());
}

inline int RunTests(const char* filter = nullptr) {
  int ran = 0, failed = 0;
  for (const Case& test : Cases()) {
    if (filter && std::string(test.name).find(filter) == std::string::npos) continue;
    const int before = Failures();
    test.body();
    ran++;
    const bool ok = Failures() == before;
    if (!ok) failed++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", test.name);
  }
  std::printf("%d tests, %d failed\n", ran, failed);
  return failed ? 1 : 0;
}

}  // namespace check

#define CHECK_CONCAT2(a, b) a##b
#define CHECK_CONCAT(a, b) CHECK_CONCAT2(a, b)
#define TEST(name)                                                              \
  static void CHECK_CONCAT(test_, __LINE__)();                                  \
  static check::Register CHECK_CONCAT(reg_, __LINE__)(name, CHECK_CONCAT(test_, __LINE__)); \
  static void CHECK_CONCAT(test_, __LINE__)()
#define CHECK(condition) \
  do { if (!(condition)) check::Fail(__FILE__, __LINE__, #condition); } while (0)
#define CHECK_EQ(actual, expected)                                                         \
  do {                                                                                     \
    const auto& check_a = (actual);                                                        \
    const auto& check_e = (expected);                                                      \
    if (!(check_a == check_e)) check::Fail(__FILE__, __LINE__, std::string(#actual " == " #expected)); \
  } while (0)
#define CHECK_STR(actual, expected)                                                                    \
  do {                                                                                                 \
    const std::string check_a = (actual);                                                              \
    const std::string check_e = (expected);                                                            \
    if (check_a != check_e) check::Fail(__FILE__, __LINE__, "got \"" + check_a + "\", expected \"" + check_e + "\""); \
  } while (0)
