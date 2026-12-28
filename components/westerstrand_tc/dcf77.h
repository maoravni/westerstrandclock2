#pragma once

#include <cstdint>

namespace esphome::westerstrand_tc {

struct DcfTime {
  uint16_t year;
  uint8_t month;    // 1-12
  uint8_t day;      // 1-31
  uint8_t weekday;  // Monday = 1 ... Sunday = 7
  uint8_t hour;     // 0-23
  uint8_t minute;   // 0-59
  bool dst;
  bool dst_change_soon;
};

// Returns the 59 DCF77 bits, with bit 0 in the least significant position.
uint64_t encode_dcf77(const DcfTime &time);

}  // namespace esphome::westerstrand_tc
