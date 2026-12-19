#include "harness.h"

int main() {
  int before;
  for (auto &c : th::cases()) {
    before = th::failures();
    c.fn();
    if (th::failures() != before) std::printf("  in %s\n", c.name);
  }
  std::printf("%zu tests, %d failed checks\n", th::cases().size(), th::failures());
  return th::failures() ? 1 : 0;
}
