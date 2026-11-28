// ultrasonic.h - HC-SR04 distance sensor, non-blocking (echo timed by interrupt so audio never stalls)
#pragma once                                              // include once
#include <Arduino.h>                                      // pins, micros

class Ultrasonic {                                        // one sensor
 public:
  void begin(uint8_t trigPin, uint8_t echoPin);           // set up pins and the echo interrupt
  void update();                                          // call often: triggers a ping every 60 ms and collects results
  int distanceMm() const { return median_; }              // median of the last 5 readings in mm, -1 = no echo
  int lastRawMm() const { return last_; }                 // latest single reading (debug)

 private:
  static void IRAM_ATTR onEcho();                         // echo edge interrupt
  static volatile uint32_t riseUs_, fallUs_;              // echo edge times
  static volatile bool done_;                             // falling edge seen
  static uint8_t echoPin_;                                // echo pin (used in the ISR)
  uint8_t trig_ = 0;                                      // trigger pin
  bool waiting_ = false;                                  // ping in flight
  uint32_t pingUs_ = 0;                                   // when the last ping was sent
  int hist_[5] = {-1, -1, -1, -1, -1};                    // last readings
  uint8_t idx_ = 0;                                       // ring index
  int median_ = -1;                                       // filtered distance
  int last_ = -1;                                         // latest reading
  void push(int mm);                                      // add a reading and recompute the median
};
