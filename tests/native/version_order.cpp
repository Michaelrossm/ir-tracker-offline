#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>

struct String : std::string {
  using std::string::string;
  String() = default;
  String(const std::string &value) : std::string(value) {}
  bool startsWith(const char *prefix) const { return rfind(prefix, 0) == 0; }
  void remove(size_t at, size_t count) { erase(at, count); }
};
#include "version_selected.inc"

int main() {
  const char *ascending[] = {"2.1.1", "2.1.2-beta.6", "2.1.2-beta.31",
                             "v2.1.2-rc.1", "2.1.2-rc.2", "v2.1.2",
                             "2.1.3-beta.1"};
  uint64_t previous = 0;
  for (const char *version : ascending) {
    const uint64_t number = firmwareVersionNumber(version);
    assert(number > previous);
    previous = number;
  }
  assert(!firmwareVersionNumber("latest"));
  puts("PASS: beta < release candidate < final");
}
