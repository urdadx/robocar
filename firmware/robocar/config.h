#pragma once

#include <Arduino.h>

// L298N control pins.
constexpr int PIN_ENA = 25;  // left motor speed
constexpr int PIN_IN1 = 26;
constexpr int PIN_IN2 = 27;
constexpr int PIN_IN3 = 14;
constexpr int PIN_IN4 = 33;  // not GPIO 12: that's a boot strapping pin
constexpr int PIN_ENB = 13;  // right motor speed
constexpr int PIN_LED = 2;   // on-board LED
constexpr int PIN_LOOK = 15;  // camera servo signal

// Flip one of these instead of rewiring if a wheel spins the wrong way.
constexpr bool INVERT_LEFT = false;
constexpr bool INVERT_RIGHT = false;
// Set true if the left motor is wired to OUT3/OUT4 instead of OUT1/OUT2.
constexpr bool SWAP_SIDES = false;

// Low frequency gives small motors more torque at part power through the L298N.
constexpr int PWM_FREQ_HZ = 300;
constexpr int PWM_BITS = 8;
// Balances mismatched motors so the car drives straight: power multiplier for each wheel,
// 0.5-1.0. If the car pulls left (right wheel faster), lower RIGHT_TRIM a little, and the
// other way round. Lowering it too far can stop that wheel at low speed.
constexpr float LEFT_TRIM = 1.00f;
constexpr float RIGHT_TRIM = 1.00f;
// Lowest duty (0-255) that still moves the car on the floor. Raise it if wheels hum but stall.
constexpr int MIN_DUTY = 160;
// Full power for this long whenever a wheel starts from a stop or reverses.
constexpr uint32_t KICK_MS = 80;
// Max change in motor output, in percent per second. Softens current spikes on the AA pack.
constexpr float RAMP_PER_SEC = 600.0f;
// Camera servo. Set LOOK_INVERT if it turns the wrong way; lower the range if the ribbon pulls.
constexpr bool LOOK_INVERT = false;
constexpr float LOOK_CENTER_DEG = 90;
constexpr float LOOK_RANGE_DEG = 80;  // each way from the centre; LOOK_DEG in controls.js shows it
constexpr float LOOK_DEG_PER_SEC = 120;
// Motors stop if no command arrives for this long.
constexpr uint32_t COMMAND_TIMEOUT_MS = 400;

constexpr const char *HOSTNAME = "robocar";
constexpr const char *AP_SSID = "RoboCar";
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 10000;
// On its own hotspot with nobody connected, the car looks for the home Wi-Fi this often.
constexpr uint32_t WIFI_RETRY_MS = 30000;
