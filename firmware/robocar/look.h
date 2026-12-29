#pragma once

#include "config.h"

// The servo that turns the camera. It stays off until the first command, then centres
// before turning, since a servo can't report where it's pointing.
class Look {
 public:
  // position: -100 (left end) to 100 (right end); 0 is straight ahead.
  void set(int position) {
    position = constrain(position, -100, 100);
    position_ = position;
    target_ = LOOK_CENTER_DEG + (LOOK_INVERT ? -1 : 1) * position * LOOK_RANGE_DEG / 100.0f;
    wanted_ = true;
  }

  int position() const { return position_; }

  // Call often from loop(); turns the servo toward the target at LOOK_DEG_PER_SEC.
  void update(float dtSeconds) {
    if (!wanted_) return;
    if (!attached_) {
      if (!ledcAttach(PIN_LOOK, 50, 16)) return;
      attached_ = true;
      startedAt_ = millis();
      write();
      return;
    }
    if (millis() - startedAt_ < 600 || angle_ == target_) return;
    float target = target_, step = LOOK_DEG_PER_SEC * dtSeconds;
    angle_ = angle_ < target ? fminf(angle_ + step, target) : fmaxf(angle_ - step, target);
    write();
  }

 private:
  // 0-180 degrees is a 0.5-2.4 ms pulse, 50 times a second.
  void write() { ledcWrite(PIN_LOOK, (500 + angle_ * 1900 / 180) * 65536 / 20000); }

  volatile bool wanted_ = false;
  volatile int position_ = 0;
  volatile float target_ = LOOK_CENTER_DEG;
  bool attached_ = false;
  float angle_ = LOOK_CENTER_DEG;
  uint32_t startedAt_ = 0;
};
