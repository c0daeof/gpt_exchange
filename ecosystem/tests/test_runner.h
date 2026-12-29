#pragma once
#include <cstdio>
static int g_tests_failed = 0;
static int g_tests_total = 0;
#define CHECK(cond) do { \
  ++g_tests_total; \
  if (!(cond)) { \
    ++g_tests_failed; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
  } \
} while (0)
#define CHECK_EQ(a,b) do { \
  ++g_tests_total; \
  auto _a = (a); auto _b = (b); \
  if (!(_a == _b)) { \
    ++g_tests_failed; \
    std::printf("FAIL %s:%d: %s == %s (got %lld vs %lld)\n", \
      __FILE__, __LINE__, #a, #b, (long long)_a, (long long)_b); \
  } \
} while (0)
#define TEST_SUMMARY() do { \
  std::printf("%d/%d tests passed\n", \
    g_tests_total - g_tests_failed, g_tests_total); \
  return g_tests_failed == 0 ? 0 : 1; \
} while (0)
