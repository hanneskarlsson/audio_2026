#include <Arduino.h>
#include "driver/pcnt.h"

#define INPUT_PIN      27
#define PCNT_UNIT_USED PCNT_UNIT_0

void setup() {
    Serial.begin(115200);
    delay(500);

    pcnt_config_t pcnt_config = {};

    pcnt_config.pulse_gpio_num = INPUT_PIN;
    pcnt_config.ctrl_gpio_num  = PCNT_PIN_NOT_USED;

    // Count rising edges
    pcnt_config.pos_mode = PCNT_COUNT_INC;
    pcnt_config.neg_mode = PCNT_COUNT_DIS;

    pcnt_config.lctrl_mode = PCNT_MODE_KEEP;
    pcnt_config.hctrl_mode = PCNT_MODE_KEEP;

    // PCNT counter itself is only 16-bit, so use a short gate time.
    pcnt_config.counter_h_lim = 32767;
    pcnt_config.counter_l_lim = -32768;

    pcnt_config.unit    = PCNT_UNIT_USED;
    pcnt_config.channel = PCNT_CHANNEL_0;

    esp_err_t err = pcnt_unit_config(&pcnt_config);

    Serial.printf("pcnt_unit_config: %d\n", err);

    // Disable filter; 12.288 MHz is too fast for a restrictive filter.
    pcnt_filter_disable(PCNT_UNIT_USED);

    pcnt_counter_pause(PCNT_UNIT_USED);
    pcnt_counter_clear(PCNT_UNIT_USED);
    pcnt_counter_resume(PCNT_UNIT_USED);

    Serial.println("Frequency counter ready.");
}

void loop() {
    const uint32_t gate_us = 1000;   // 1 ms

    pcnt_counter_clear(PCNT_UNIT_USED);


    delayMicroseconds(gate_us);

    int16_t count = 0;
    pcnt_get_counter_value(PCNT_UNIT_USED, &count);

    /*
       With a 1 ms gate:

       frequency = count * 1000

       Example:
       count = 12288
       => 12,288,000 Hz
    */

    uint32_t frequency =
        (uint32_t)count * (1000000UL / gate_us);

    Serial.printf(
        "Count: %d | Frequency: %lu Hz | %.6f MHz\n",
        count,
        frequency,
        frequency / 1000000.0
    );

    delay(500);
}