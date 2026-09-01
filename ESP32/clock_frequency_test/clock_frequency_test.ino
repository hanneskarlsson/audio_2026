#include "driver/pcnt.h"

#define BCLK_PIN 26
#define WS_PIN   25

// Read hardware pulses on a given pin over 'sample_ms' milliseconds
uint32_t measure_frequency(int pin, pcnt_unit_t unit, uint32_t sample_ms) {
  pcnt_config_t pcnt_config = {};
  pcnt_config.pulse_gpio_num = pin;
  pcnt_config.ctrl_gpio_num = PCNT_PIN_NOT_USED;
  pcnt_config.channel = PCNT_CHANNEL_0;
  pcnt_config.unit = unit;
  pcnt_config.pos_mode = PCNT_COUNT_INC;  // Count on rising edge
  pcnt_config.neg_mode = PCNT_COUNT_DIS;
  pcnt_config.lctrl_mode = PCNT_MODE_KEEP;
  pcnt_config.hctrl_mode = PCNT_MODE_KEEP;
  pcnt_config.counter_h_lim = 32767;
  pcnt_config.counter_l_lim = -32768;

  pcnt_unit_config(&pcnt_config);
  pcnt_counter_clear(unit);
  pcnt_counter_resume(unit);

  delay(sample_ms);

  int16_t count = 0;
  pcnt_get_counter_value(unit, &count);
  pcnt_counter_clear(unit); // Fixed: changed pcnt_unit_clear -> pcnt_counter_clear

  // Scale measured count up to 1 second (1000 ms)
  return ((uint32_t)count * 1000) / sample_ms;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- Hardware Clock Frequency Counter ---");
}

void loop() {
  // Sample for 10ms so counter doesn't overflow 16-bit hardware limit (32767)
  uint32_t bclk_freq = measure_frequency(BCLK_PIN, PCNT_UNIT_0, 10);
  uint32_t ws_freq   = measure_frequency(WS_PIN,   PCNT_UNIT_1, 10);

  float ratio = (ws_freq > 0) ? (float)bclk_freq / ws_freq : 0.0;

  Serial.printf("BCLK (GPIO 26): %lu Hz | WS (GPIO 25): %lu Hz | Bit Ratio: %.1f\n", 
                bclk_freq, ws_freq, ratio);

  delay(1000);
}