#include <cassert>
#include <cstdio>
#include <string>

#include "../components/westerstrand_tc/dcf77.h"

using namespace esphome::westerstrand_tc;

static std::string bits(uint64_t frame) {
  std::string out;
  for (int i = 0; i < 59; i++)
    out += ((frame >> i) & 1) ? '1' : '0';
  return out;
}

int main() {
  // Monday 28 December 2026, 12:34, standard time.
  DcfTime winter{2026, 12, 28, 1, 12, 34, false, false};
  std::string expected = "0000000000000000"  // 0-15
                         "0"                 // 16 A1
                         "01"                // 17-18 standard time
                         "0"                 // 19 A2
                         "1"                 // 20 start
                         "0010110"           // minute 34
                         "1"                 // P1
                         "010010"            // hour 12
                         "0"                 // P2
                         "000101"            // day 28
                         "100"               // Monday
                         "01001"             // month 12
                         "01100100"          // year 26
                         "0";                // P3
  std::string actual = bits(encode_dcf77(winter));
  if (actual != expected) {
    std::printf("expected %s\nactual   %s\n", expected.c_str(), actual.c_str());
    return 1;
  }

  // Sunday 5 July 2026, 09:07, daylight saving time, change announced.
  DcfTime summer{2026, 7, 5, 7, 9, 7, true, true};
  uint64_t frame = encode_dcf77(summer);
  assert((frame >> 16) & 1);
  assert((frame >> 17) & 1);
  assert(!((frame >> 18) & 1));
  assert(((frame >> 21) & 0x7F) == 0x07);
  assert(((frame >> 29) & 0x3F) == 0x09);
  assert(((frame >> 36) & 0x3F) == 0x05);
  assert(((frame >> 42) & 0x07) == 7);
  assert(((frame >> 45) & 0x1F) == 0x07);
  assert(((frame >> 50) & 0xFF) == 0x26);

  std::puts("DCF77 encoder tests passed");
  return 0;
}
