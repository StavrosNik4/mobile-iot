/* mbed Microcontroller Library
 * Copyright (c) 2019 ARM Limited
 * SPDX-License-Identifier: Apache-2.0
 */

// HC-SR04 ultrasonic distance sensor
// Wiring: VCC -> 5V, GND -> GND, Trig -> D2, Echo -> D3

#include "mbed.h"

#define ECHO_TIMEOUT_US 30000   // no echo after 30 ms = nothing in range (~5 m)
#define MEASURE_PERIOD_MS 500   // time between measurements (at least 60 ms)

Serial pc(USBTX, USBRX);

int main() {
  pc.baud(9600);
  DigitalOut trigger(D2);
  DigitalIn echo(D3);
  Timer t;

  while (true) {
    // 10 microsecond trigger pulse
    trigger = 0;
    wait_us(2);
    trigger = 1;
    wait_us(10);
    trigger = 0;

    // 1) wait for the echo to start
    t.reset();
    t.start();
    while (echo == 0 && t.read_us() < ECHO_TIMEOUT_US) {
    }
    bool echo_started = (echo == 1);

    // 2) time how long the echo stays high
    t.reset();
    while (echo == 1 && t.read_us() < ECHO_TIMEOUT_US) {
    }
    int duree = t.read_us();
    t.stop();

    if (!echo_started) {
      pc.printf("No echo: check the wiring (Echo -> D3, VCC -> 5V)\r\n");
    } else if (duree >= ECHO_TIMEOUT_US) {
      pc.printf("Out of range (nothing within ~5 m)\r\n");
    } else {
      // sound travels 0.0343 cm/us, and the echo covers the distance twice
      float distance = duree * 0.0343f / 2.0f;
      pc.printf("Duration echo = %d us | Distance = %.2f cm\r\n", duree,
                distance);
    }

    thread_sleep_for(MEASURE_PERIOD_MS);
  }
}
