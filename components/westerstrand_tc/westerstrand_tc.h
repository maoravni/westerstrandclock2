#pragma once

#include "esphome/core/defines.h"

#include <atomic>
#include <cstdint>
#include <string>

#include <esp_timer.h>

#include "esphome/components/select/select.h"
#include "esphome/components/time/posix_tz.h"
#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/core/preferences.h"
#include "esphome/core/time.h"

namespace esphome::westerstrand_tc {

struct TimeZone {
  const char *name;
  time::ParsedTimezone rules;
};

enum class Status : uint8_t {
  OFF,
  RESTARTING,
  WAITING_FOR_TIME,
  WAITING_FOR_MINUTE,
  TRANSMITTING,
  TRANSMISSION_STOPPED,
};

class WesterstrandTC;

class TimeZoneSelect : public select::Select {
 public:
  void set_parent(WesterstrandTC *parent) { this->parent_ = parent; }
  void restore(size_t fallback);

 protected:
  void control(size_t index) override;
  WesterstrandTC *parent_{nullptr};
  ESPPreferenceObject pref_;
};

class WesterstrandTC : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_in1_pin(InternalGPIOPin *pin) { this->in1_ = pin; }
  void set_in2_pin(InternalGPIOPin *pin) { this->in2_ = pin; }
  void set_timezones(const TimeZone *zones, size_t count, size_t fallback) {
    this->zones_ = zones;
    this->zone_count_ = count;
    this->zone_ = fallback;
  }
  void set_timezone_select(TimeZoneSelect *select) { this->zone_select_ = select; }

  void set_enabled(bool enabled) { this->enabled_ = enabled; }
  void set_transmit(bool transmit) { this->transmit_ = transmit; }
  void set_reverse_polarity(bool reverse) { this->reverse_ = reverse; }
  void set_tc_pol(bool tc_pol) { this->tc_pol_ = tc_pol; }
  void set_auto_dst(bool auto_dst) { this->auto_dst_ = auto_dst; }
  void set_timezone(size_t index);
  void restart();

  ESPTime local_now() const;
  const char *timezone_name() const { return this->zones_[this->zone_].name; }
  const char *status_text() const;
  std::string last_frame_text() const;

 protected:
  enum class Line : uint8_t { UNKNOWN, OFF, FORWARD, REVERSE };

  static void timer_callback_(void *arg);
  void tick_();
  void drive_(Line line);
  ESPTime to_local_(time_t utc) const;

  InternalGPIOPin *in1_{nullptr};
  InternalGPIOPin *in2_{nullptr};
  const TimeZone *zones_{nullptr};
  size_t zone_count_{0};
  TimeZoneSelect *zone_select_{nullptr};
  esp_timer_handle_t timer_{nullptr};

  std::atomic<bool> enabled_{true};
  std::atomic<bool> transmit_{true};
  std::atomic<bool> reverse_{false};
  std::atomic<bool> tc_pol_{false};
  std::atomic<bool> auto_dst_{true};
  std::atomic<size_t> zone_{0};
  std::atomic<bool> restart_requested_{false};
  std::atomic<Status> status_{Status::WAITING_FOR_TIME};
  std::atomic<uint32_t> last_frame_local_{0};

  // Only touched by the timer callback.
  Line line_{Line::UNKNOWN};
  int64_t restart_until_{0};
  time_t frame_minute_{0};
  uint64_t frame_{0};
  bool frame_active_{false};

  uint32_t logged_frame_{0};
};

}  // namespace esphome::westerstrand_tc
