#include <Arduino.h>
#include <math.h>
#include "driver/i2s.h"

#define I2S_PORT        I2S_NUM_0
#define I2S_BCK_IO      14
#define I2S_WS_IO       15
#define I2S_DATA_OUT_IO 22

static float phase = 0.0f;

void setup() {
    Serial.begin(115200);

    i2s_config_t config = {
        .mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_TX),
        .sample_rate = 44100,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = 0,
        .dma_buf_count = 8,
        .dma_buf_len = 256,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pins = {
        .bck_io_num = I2S_BCK_IO,
        .ws_io_num = I2S_WS_IO,
        .data_out_num = I2S_DATA_OUT_IO,
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    i2s_driver_install(I2S_PORT, &config, 0, nullptr);
    i2s_set_pin(I2S_PORT, &pins);

    Serial.println("500 Hz local I2S test");
}

void loop() {
    static int32_t buffer[256];

    const float freq = 500.0f;
    const float fs = 44100.0f;

    for (int frame = 0; frame < 128; frame++) {
        float s = sinf(phase);

        phase += 2.0f * PI * freq / fs;

        if (phase >= 2.0f * PI)
            phase -= 2.0f * PI;

        int16_t pcm16 = (int16_t)(s * 12000.0f);

        /*
         * Put 16-bit PCM into the upper part
         * of the ADAU's 24-bit audio word.
         */
        int32_t sample32 = ((int32_t)pcm16) << 8;

        buffer[frame * 2]     = sample32;
        buffer[frame * 2 + 1] = sample32;
    }

    size_t written = 0;

i2s_write(
    I2S_PORT,
    buffer,
    sizeof(buffer),
    &written,
    portMAX_DELAY
);
}