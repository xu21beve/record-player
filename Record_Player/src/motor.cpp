// motor.cpp - continuous-rotation servo driver (see motor.h)
#include "motor.h"                                        // API
#include "pins.h"                                         // pin, stop pulse, trim, range

namespace {                                               // private
constexpr uint8_t LEDC_CH = 4;                            // LEDC channel (0-3 left free for other users)
constexpr uint32_t PWM_HZ = 50;                           // servo frame rate (20 ms)
constexpr uint8_t PWM_BITS = 14;                          // duty resolution (14 is the ESP32-S3 maximum; 16 makes ledcSetup fail)
constexpr float RAMP_PER_S = 0.5f;                        // speed change per second (gentle on the Arduino 5 V supply)
float g_target = 0.0f;                                    // requested speed
float g_speed = 0.0f;                                     // current speed
uint32_t g_last = 0;                                      // last update (ms)
int g_pulse = SERVO_STOP_US + SERVO_TRIM_US;              // current pulse (us)

void write(float s) {                                     // output one speed
  g_pulse = SERVO_STOP_US + SERVO_TRIM_US + (int)(s * SERVO_RANGE_US);  // speed -> pulse width
  if (s == 0.0f && SERVO_OFF_WHEN_STOPPED) { g_pulse = 0; ledcWrite(LEDC_CH, 0); return; }  // stopped: no pulses, so the servo can't creep
  uint32_t duty = (uint32_t)((uint64_t)g_pulse * ((1UL << PWM_BITS) - 1) * PWM_HZ / 1000000UL);  // pulse / 20 ms frame
  ledcWrite(LEDC_CH, duty);                               // update PWM
}
}  // namespace

namespace motor {                                         // public API
void begin() {                                            // start
  if (!ledcSetup(LEDC_CH, PWM_HZ, PWM_BITS)) Serial.println("[motor] PWM setup FAILED");  // 50 Hz, 14-bit
  ledcAttachPin(PIN_SERVO, LEDC_CH);                      // to the servo pin
  write(0.0f); g_last = millis();                         // stopped
}
void setSpeed(float s) {                                  // new target
  s = constrain(s, -1.0f, 1.0f);                          // range
  if (s == g_target) return;                              // unchanged: stay quiet
  Serial.printf("[motor] %s: target %.2f (now %.2f, ramping)\n", s == 0.0f ? "stopping" : "should run", s, g_speed);  // log
  g_target = s;                                           // set
}
void stopNow() { g_target = g_speed = 0.0f; write(0.0f); Serial.println("[motor] stopped now"); }  // stop immediately
void update() {                                           // ramp toward the target
  uint32_t now = millis();                                // time
  float step = RAMP_PER_S * (now - g_last) / 1000.0f;     // allowed change
  g_last = now;                                           // remember
  if (g_speed == g_target) return;                        // nothing to do
  if (g_speed < g_target) g_speed = min(g_target, g_speed + step);  // speed up
  else g_speed = max(g_target, g_speed - step);           // slow down
  write(g_speed);                                         // output
  if (g_speed == g_target)                                // ramp finished
    Serial.printf("[motor] %s: speed %.2f, pulse %d us%s\n", g_speed == 0.0f ? "stopped" : "running", g_speed, g_pulse, g_pulse ? "" : " (signal off)");  // log
}
float speed() { return g_speed; }                         // current speed
int pulseUs() { return g_pulse; }                         // current pulse
}  // namespace motor
