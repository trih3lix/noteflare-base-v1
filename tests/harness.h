// Minimal test harness for the PC-side tests: TEST(name) { CHECK(cond); CHECK_EQ(a, b); }
#pragma once
#include <cstdio>
#include <functional>
#include <vector>

namespace th {
struct Case { const char *name; std::function<void()> fn; };
inline std::vector<Case> &cases() { static std::vector<Case> c; return c; }
inline int &failures() { static int f = 0; return f; }
struct Reg { Reg(const char *n, std::function<void()> f) { cases().push_back({n, f}); } };
}  // namespace th

#define TH_CAT2(a, b) a##b
#define TH_CAT(a, b) TH_CAT2(a, b)
#define TEST(name) \
  static void name(); \
  static th::Reg TH_CAT(reg_, name)(#name, name); \
  static void name()
#define CHECK(c) do { if (!(c)) { th::failures()++; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { th::failures()++; \
  std::printf("FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
