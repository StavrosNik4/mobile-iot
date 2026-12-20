/*
 * Game feedback on the board: an RGB LED and a buzzer.
 *
 * The phone sends one event byte (the Feedback characteristic, see main.cpp); the board plays
 * a short light + sound pattern for it by itself:
 *
 *   0x00 STOP        silence, LED back to the idle colour
 *   0x01 POINT       quick rising "ding" (two high notes), green flash
 *   0x02 LIFE_LOST   falling three notes, red flash
 *   0x03 GAME_OVER   slow falling melody, red blinking
 *   0x04 COUNTDOWN   one short beep, orange flash (the app sends one per second in the last 3 s)
 *   0x05 GAME_START  rising arpeggio, blue -> green
 *
 * A pattern is a list of steps (note + colour + duration). Steps are scheduled on the event
 * queue with call_in(), so playing a sound never blocks BLE or the sensor loop. A new event
 * interrupts the pattern that is playing.
 *
 * Wiring (the BLE shield uses D3, D7, D11, D12, A0, A1; the LSM9DS0 uses D14, D15):
 *   RGB LED module   R -> D9, G -> D6, B -> D5, - -> GND   (same as ble_rgb)
 *   buzzer           S (signal) -> D10, + -> 3V3 (or 5V), - -> GND
 */
#ifndef FEEDBACK_H
#define FEEDBACK_H

#include "mbed.h"

/* PASSIVE buzzer (no oscillator inside: plays real notes from a PWM frequency) = 1.
 * ACTIVE buzzer (beeps at its own fixed pitch when powered, e.g. the sealed Elegoo module) = 0:
 * the same patterns are played as a rhythm of beeps. Quick test to tell them apart: connect S to
 * 3V3; if it beeps by itself it is active. */
#define BUZZER_PASSIVE 1

/* Only for an ACTIVE buzzer module that beeps when S is LOW (some modules with a PNP transistor). */
#define BUZZER_ACTIVE_LOW 0

class Feedback {
public:
    enum Event : uint8_t {
        STOP = 0x00,
        POINT = 0x01,
        LIFE_LOST = 0x02,
        GAME_OVER = 0x03,
        COUNTDOWN = 0x04,
        GAME_START = 0x05,
        LAST_EVENT = GAME_START
    };

    /* One step of a pattern: a note (0 Hz = silence) and an LED colour for `ms` milliseconds. */
    struct Step {
        uint16_t hz;
        uint16_t ms;
        uint8_t r, g, b;
    };

    explicit Feedback(events::EventQueue &queue);

    /* Sets up the PWM outputs and plays a short self-test (red, green, blue + a beep). */
    void begin();

    /* Play the pattern for an event byte from the phone. Returns false for an unknown byte. */
    bool play(uint8_t event);

    /* Colour shown when no pattern is playing (e.g. dim blue while a phone is connected). */
    void set_idle_color(uint8_t r, uint8_t g, uint8_t b);

    static const char *name(uint8_t event);

private:
    void start(const Step *steps, int count);
    void next_step();
    void set_color(uint8_t r, uint8_t g, uint8_t b);
    void set_tone(uint16_t hz);

    events::EventQueue &_queue;
    PwmOut _red, _green, _blue;
#if BUZZER_PASSIVE
    PwmOut _buzzer;
#else
    DigitalOut _buzzer;
#endif
    const Step *_steps = nullptr;
    int _count = 0;
    int _index = 0;
    int _pending = 0;                 // event-queue id of the next step (0 = none)
    uint8_t _idle[3] = {0, 0, 0};
};

#endif
