#include "dcf77.h"

namespace esphome::westerstrand_tc {

namespace {

void put_bcd(uint64_t &frame, int start, int bits, uint8_t value) {
  uint8_t bcd = ((value / 10) << 4) | (value % 10);
  for (int i = 0; i < bits; i++) {
    if (bcd & (1 << i))
      frame |= uint64_t(1) << (start + i);
  }
}

void put_parity(uint64_t &frame, int start, int parity_bit) {
  int ones = 0;
  for (int i = start; i < parity_bit; i++)
    ones += (frame >> i) & 1;
  if (ones & 1)
    frame |= uint64_t(1) << parity_bit;
}

}  // namespace

uint64_t encode_dcf77(const DcfTime &time) {
  uint64_t frame = 0;
  if (time.dst_change_soon)
    frame |= uint64_t(1) << 16;
  frame |= uint64_t(1) << (time.dst ? 17 : 18);
  frame |= uint64_t(1) << 20;

  put_bcd(frame, 21, 7, time.minute);
  put_parity(frame, 21, 28);

  put_bcd(frame, 29, 6, time.hour);
  put_parity(frame, 29, 35);

  put_bcd(frame, 36, 6, time.day);
  put_bcd(frame, 42, 3, time.weekday);
  put_bcd(frame, 45, 5, time.month);
  put_bcd(frame, 50, 8, time.year % 100);
  put_parity(frame, 36, 58);
  return frame;
}

}  // namespace esphome::westerstrand_tc
