// ultrasonic.cpp - HC-SR04 driver (see ultrasonic.h)
#include "ultrasonic.h"                                   // class

volatile uint32_t Ultrasonic::riseUs_ = 0;                // echo rising edge time
volatile uint32_t Ultrasonic::fallUs_ = 0;                // echo falling edge time
volatile bool Ultrasonic::done_ = false;                  // echo complete
uint8_t Ultrasonic::echoPin_ = 0;                         // echo pin for the ISR

constexpr uint32_t PING_PERIOD_US = 60000;                // HC-SR04 needs >= 60 ms between pings
constexpr uint32_t ECHO_TIMEOUT_US = 30000;               // ~5 m round trip; longer = no echo
constexpr float MM_PER_US = 0.1715f;                      // 343 m/s, halved for the round trip

void IRAM_ATTR Ultrasonic::onEcho() {                     // runs on every echo edge
  uint32_t now = micros();                                // edge time
  if (digitalRead(echoPin_)) riseUs_ = now;               // pulse started
  else { fallUs_ = now; done_ = true; }                   // pulse ended: reading ready
}

void Ultrasonic::begin(uint8_t trigPin, uint8_t echoPin) {  // set up
  trig_ = trigPin; echoPin_ = echoPin;                    // remember pins
  pinMode(trig_, OUTPUT); digitalWrite(trig_, LOW);       // trigger idle low
  pinMode(echoPin_, INPUT);                               // echo input (divided down to 3.3 V)
  attachInterrupt(digitalPinToInterrupt(echoPin_), onEcho, CHANGE);  // time both edges
}

void Ultrasonic::update() {                               // poll from loop()
  uint32_t now = micros();                                // current time
  if (waiting_) {                                         // a ping is in flight
    if (done_) {                                          // echo received
      waiting_ = false;                                   // ready for the next ping
      push((int)((fallUs_ - riseUs_) * MM_PER_US));       // pulse width -> mm
    } else if (now - pingUs_ > ECHO_TIMEOUT_US) {         // nothing came back
      waiting_ = false;                                   // give up on this ping
      push(-1);                                           // no echo
    }
    return;                                               // nothing else while waiting
  }
  if (now - pingUs_ < PING_PERIOD_US) return;             // too soon for another ping
  done_ = false;                                          // clear the previous result
  digitalWrite(trig_, HIGH); delayMicroseconds(10);       // 10 us trigger pulse
  digitalWrite(trig_, LOW);                               // end trigger
  pingUs_ = micros(); waiting_ = true;                    // ping sent
}

void Ultrasonic::push(int mm) {                           // add a reading
  last_ = mm;                                             // keep for debug
  hist_[idx_] = mm; idx_ = (idx_ + 1) % 5;                // ring buffer
  int s[5]; memcpy(s, hist_, sizeof s);                   // copy to sort
  for (int i = 1; i < 5; i++)                             // insertion sort (5 values)
    for (int j = i; j > 0 && s[j - 1] > s[j]; j--) { int t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; }  // swap down
  median_ = s[2];                                         // middle value (-1s sort first, so 3+ timeouts give -1)
}
