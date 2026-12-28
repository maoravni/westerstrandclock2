#include "westerstrand_tc.h"

#include <sys/time.h>
#include <cstdio>

#include "dcf77.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::westerstrand_tc {

static const char *const TAG = "westerstrand_tc";

static constexpr int64_t TICK_US = 2000;
static constexpr int64_t RESTART_US = 60000000;
static constexpr time_t MIN_VALID_EPOCH = 1700000000;

void TimeZoneSelect::restore(size_t fallback) {
  this->pref_ = this->make_entity_preference<uint32_t>();
  size_t index = fallback;
  uint32_t saved;
  if (this->pref_.load(&saved)) {
    for (size_t i = 0; i < this->size(); i++) {
      if (fnv1_hash(this->option_at(i)) == saved) {
        index = i;
        break;
      }
    }
  }
  this->parent_->set_timezone(index);
  this->publish_state(index);
}

void TimeZoneSelect::control(size_t index) {
  this->parent_->set_timezone(index);
  this->publish_state(index);
  uint32_t saved = fnv1_hash(this->option_at(index));
  this->pref_.save(&saved);
}

void WesterstrandTC::setup() {
  this->in1_->setup();
  this->in2_->setup();
  this->drive_(Line::OFF);

  if (this->zone_select_ != nullptr)
    this->zone_select_->restore(this->zone_);

  esp_timer_create_args_t args{};
  args.callback = &WesterstrandTC::timer_callback_;
  args.arg = this;
  args.name = "westerstrand_tc";
  if (esp_timer_create(&args, &this->timer_) != ESP_OK || esp_timer_start_periodic(this->timer_, TICK_US) != ESP_OK) {
    ESP_LOGE(TAG, "Could not start the time-code timer");
    this->mark_failed();
  }
}

void WesterstrandTC::loop() {
  uint32_t frame = this->last_frame_local_;
  if (frame != 0 && frame != this->logged_frame_) {
    this->logged_frame_ = frame;
    ESP_LOGI(TAG, "Sending time code for %s", this->last_frame_text().c_str());
  }
}

void WesterstrandTC::dump_config() {
  ESP_LOGCONFIG(TAG, "Westerstrand TC:");
  LOG_PIN("  IN1 Pin: ", this->in1_);
  LOG_PIN("  IN2 Pin: ", this->in2_);
  ESP_LOGCONFIG(TAG, "  Time zone: %s", this->timezone_name());
}

void WesterstrandTC::set_timezone(size_t index) {
  if (index < this->zone_count_)
    this->zone_ = index;
}

void WesterstrandTC::restart() { this->restart_requested_ = true; }

ESPTime WesterstrandTC::to_local_(time_t utc) const {
  time::ParsedTimezone rules = this->zones_[this->zone_].rules;
  if (!this->auto_dst_)
    rules.dst_start.type = time::DSTRuleType::NONE;
  struct tm local{};
  if (!time::epoch_to_local_tm(utc, rules, &local))
    return ESPTime::from_epoch_utc(utc);
  return ESPTime::from_c_tm(&local, utc);
}

ESPTime WesterstrandTC::local_now() const { return this->to_local_(::time(nullptr)); }

const char *WesterstrandTC::status_text() const {
  switch (this->status_.load()) {
    case Status::OFF:
      return "Off";
    case Status::RESTARTING:
      return "Restarting";
    case Status::WAITING_FOR_TIME:
      return "Waiting for time";
    case Status::WAITING_FOR_MINUTE:
      return "Waiting for next minute";
    case Status::TRANSMITTING:
      return "Transmitting";
    case Status::TRANSMISSION_STOPPED:
      return "Transmission stopped";
  }
  return "Unknown";
}

std::string WesterstrandTC::last_frame_text() const {
  uint32_t frame = this->last_frame_local_;
  if (frame == 0)
    return "None";
  ESPTime t = ESPTime::from_epoch_utc(frame);
  char buf[32];
  snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u", t.year, t.month, t.day_of_month, t.hour, t.minute);
  return buf;
}

void WesterstrandTC::timer_callback_(void *arg) { static_cast<WesterstrandTC *>(arg)->tick_(); }

void WesterstrandTC::drive_(Line line) {
  if (line == this->line_)
    return;
  this->line_ = line;
  this->in1_->digital_write(false);
  this->in2_->digital_write(false);
  if (line == Line::FORWARD)
    this->in1_->digital_write(true);
  else if (line == Line::REVERSE)
    this->in2_->digital_write(true);
}

void WesterstrandTC::tick_() {
  int64_t uptime = esp_timer_get_time();
  if (this->restart_requested_.exchange(false))
    this->restart_until_ = uptime + RESTART_US;

  if (!this->enabled_ || uptime < this->restart_until_) {
    this->frame_active_ = false;
    this->status_ = this->enabled_ ? Status::RESTARTING : Status::OFF;
    this->drive_(Line::OFF);
    return;
  }

  const Line idle = this->reverse_ ? Line::REVERSE : Line::FORWARD;
  const Line opposite = this->reverse_ ? Line::FORWARD : Line::REVERSE;

  if (!this->transmit_) {
    this->frame_active_ = false;
    this->status_ = Status::TRANSMISSION_STOPPED;
    this->drive_(idle);
    return;
  }

  struct timeval now;
  gettimeofday(&now, nullptr);
  if (now.tv_sec < MIN_VALID_EPOCH) {
    this->frame_active_ = false;
    this->status_ = Status::WAITING_FOR_TIME;
    this->drive_(idle);
    return;
  }

  const int second = now.tv_sec % 60;
  const time_t minute = now.tv_sec - second;

  if (minute != this->frame_minute_ || !this->frame_active_) {
    this->frame_active_ = false;
    if (second != 0) {
      this->status_ = Status::WAITING_FOR_MINUTE;
      this->drive_(idle);
      return;
    }
    // A DCF77 frame describes the minute that begins when the frame ends.
    const time_t next = minute + 60;
    ESPTime t = this->to_local_(next);
    ESPTime later = this->to_local_(next + 3600);
    DcfTime dcf{
        .year = t.year,
        .month = t.month,
        .day = t.day_of_month,
        .weekday = uint8_t(t.day_of_week == 1 ? 7 : t.day_of_week - 1),
        .hour = t.hour,
        .minute = t.minute,
        .dst = t.is_dst,
        .dst_change_soon = t.is_dst != later.is_dst,
    };
    this->frame_ = encode_dcf77(dcf);
    this->frame_minute_ = minute;
    this->frame_active_ = true;
    t.recalc_timestamp_utc();
    this->last_frame_local_ = t.timestamp;
  }

  this->status_ = Status::TRANSMITTING;
  if (second < 59) {
    const int pulse_ms = ((this->frame_ >> second) & 1) ? 200 : 100;
    if (now.tv_usec / 1000 < pulse_ms) {
      this->drive_(this->tc_pol_ ? opposite : Line::OFF);
      return;
    }
  }
  this->drive_(idle);
}

}  // namespace esphome::westerstrand_tc
