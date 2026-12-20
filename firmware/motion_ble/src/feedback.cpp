#include "feedback.h"

using namespace std::chrono;

/* ---- Pins ------------------------------------------------------------------------------------
 * RGB: same wiring as ble_rgb (R and B as used in the lab). Set COMMON_ANODE if the module's
 * common pin goes to + (then the colours would come out inverted).
 * Buzzer on D10 = TIM4: a different timer from the LED pins (TIM2/TIM3), so the buzzer can change
 * its frequency without changing the LED's 1 kHz PWM. (TIM4 also sits on D14/D15, but those
 * pins are used as I2C there, not as PWM, so there is no conflict.) */
static const PinName RED_PIN = D9;       // TIM3
static const PinName GREEN_PIN = D6;     // TIM2
static const PinName BLUE_PIN = D5;      // TIM3
static const PinName BUZZER_PIN = D10;   // TIM4
static const bool COMMON_ANODE = false;

/* ---- Notes (Hz) ------------------------------------------------------------------------------ */
static const uint16_t NOTE_C4 = 262, NOTE_D4 = 294, NOTE_E4 = 330, NOTE_F4 = 349, NOTE_G4 = 392;
static const uint16_t NOTE_C5 = 523, NOTE_E5 = 659, NOTE_G5 = 784, NOTE_A5 = 880;
static const uint16_t NOTE_C6 = 1047, NOTE_G6 = 1568;
static const uint16_t REST = 0;

/* ---- Patterns: {note, ms, R, G, B} -------------------------------------------------------------
 * The short REST steps between notes keep the notes apart, which also makes the patterns
 * recognisable on an active buzzer (one pitch only: you hear the rhythm). */
static const Feedback::Step POINT_STEPS[] = {
    {NOTE_C6, 70, 0, 255, 0},
    {REST, 20, 0, 255, 0},
    {NOTE_G6, 130, 0, 255, 0},
    {REST, 150, 0, 255, 0},           // keep the green a bit longer
};
static const Feedback::Step LIFE_LOST_STEPS[] = {
    {NOTE_G4, 150, 255, 0, 0},
    {REST, 30, 255, 0, 0},
    {NOTE_E4, 150, 255, 0, 0},
    {REST, 30, 255, 0, 0},
    {NOTE_C4, 300, 255, 0, 0},
};
static const Feedback::Step GAME_OVER_STEPS[] = {
    {NOTE_G4, 220, 255, 0, 0},
    {REST, 60, 0, 0, 0},
    {NOTE_F4, 220, 255, 0, 0},
    {REST, 60, 0, 0, 0},
    {NOTE_E4, 220, 255, 0, 0},
    {REST, 60, 0, 0, 0},
    {NOTE_D4, 220, 255, 0, 0},
    {REST, 60, 0, 0, 0},
    {NOTE_C4, 700, 255, 0, 0},
    {REST, 300, 0, 0, 0},
};
static const Feedback::Step COUNTDOWN_STEPS[] = {
    {NOTE_A5, 90, 255, 110, 0},            // orange
    {REST, 60, 255, 110, 0},
};
static const Feedback::Step GAME_START_STEPS[] = {
    {NOTE_C5, 90, 0, 0, 255},
    {NOTE_E5, 90, 0, 0, 255},
    {NOTE_G5, 90, 0, 0, 255},
    {NOTE_C6, 220, 0, 255, 0},
};
static const Feedback::Step SELF_TEST_STEPS[] = {
    {REST, 300, 255, 0, 0},
    {REST, 300, 0, 255, 0},
    {REST, 300, 0, 0, 255},
    {NOTE_A5, 120, 0, 0, 0},
};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

Feedback::Feedback(events::EventQueue &queue)
    : _queue(queue), _red(RED_PIN), _green(GREEN_PIN), _blue(BLUE_PIN),
#if BUZZER_PASSIVE
      _buzzer(BUZZER_PIN)
#else
      _buzzer(BUZZER_PIN, BUZZER_ACTIVE_LOW ? 1 : 0)   // start silent
#endif
{
}

void Feedback::begin()
{
    // 1 kHz LED PWM: fast enough not to flicker. Pins on the same timer share this period.
    _red.period_ms(1);
    _green.period_ms(1);
    _blue.period_ms(1);
    set_tone(0);
    set_color(0, 0, 0);
    start(SELF_TEST_STEPS, COUNT(SELF_TEST_STEPS));
}

bool Feedback::play(uint8_t event)
{
    switch (event) {
    case STOP:
        start(nullptr, 0);
        return true;
    case POINT:
        start(POINT_STEPS, COUNT(POINT_STEPS));
        return true;
    case LIFE_LOST:
        start(LIFE_LOST_STEPS, COUNT(LIFE_LOST_STEPS));
        return true;
    case GAME_OVER:
        start(GAME_OVER_STEPS, COUNT(GAME_OVER_STEPS));
        return true;
    case COUNTDOWN:
        start(COUNTDOWN_STEPS, COUNT(COUNTDOWN_STEPS));
        return true;
    case GAME_START:
        start(GAME_START_STEPS, COUNT(GAME_START_STEPS));
        return true;
    default:
        return false;
    }
}

const char *Feedback::name(uint8_t event)
{
    switch (event) {
    case STOP: return "STOP";
    case POINT: return "POINT";
    case LIFE_LOST: return "LIFE_LOST";
    case GAME_OVER: return "GAME_OVER";
    case COUNTDOWN: return "COUNTDOWN";
    case GAME_START: return "GAME_START";
    default: return "?";
    }
}

void Feedback::set_idle_color(uint8_t r, uint8_t g, uint8_t b)
{
    _idle[0] = r;
    _idle[1] = g;
    _idle[2] = b;
    if (_steps == nullptr) {                  // not playing: show it now
        set_color(r, g, b);
    }
}

/* Stop whatever is playing and start a new pattern (nullptr = just stop). */
void Feedback::start(const Step *steps, int count)
{
    if (_pending != 0) {
        _queue.cancel(_pending);
        _pending = 0;
    }
    _steps = steps;
    _count = count;
    _index = 0;
    next_step();
}

/* Output the current step and schedule the next one; at the end, go quiet + idle colour. */
void Feedback::next_step()
{
    _pending = 0;
    if (_steps == nullptr || _index >= _count) {
        _steps = nullptr;
        set_tone(0);
        set_color(_idle[0], _idle[1], _idle[2]);
        return;
    }
    const Step &s = _steps[_index++];
    set_tone(s.hz);
    set_color(s.r, s.g, s.b);
    _pending = _queue.call_in(milliseconds(s.ms), callback(this, &Feedback::next_step));
    if (_pending == 0) {                      // queue full: never leave the buzzer on
        _steps = nullptr;
        set_tone(0);
        set_color(_idle[0], _idle[1], _idle[2]);
    }
}

void Feedback::set_color(uint8_t r, uint8_t g, uint8_t b)
{
    float fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
    if (COMMON_ANODE) {
        fr = 1.0f - fr;
        fg = 1.0f - fg;
        fb = 1.0f - fb;
    }
    _red = fr;
    _green = fg;
    _blue = fb;
}

void Feedback::set_tone(uint16_t hz)
{
#if BUZZER_PASSIVE
    if (hz == 0) {
        _buzzer.write(0.0f);                  // 0 % duty = silent
    } else {
        _buzzer.period_us(1000000 / hz);      // the note's period
        _buzzer.write(0.5f);                  // square wave
    }
#else
    bool on = hz != 0;                        // an active buzzer has its own pitch: just on/off
    _buzzer = BUZZER_ACTIVE_LOW ? !on : on;
#endif
}
