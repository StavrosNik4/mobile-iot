#include "mbed.h"

#define BLINKING_RATE_MS 500

int main()
{
    DigitalOut led(LED1);   // LD2, the green user LED (PA_5) on the Nucleo

    while (true) {
        led = !led;
        thread_sleep_for(BLINKING_RATE_MS);
    }
}
