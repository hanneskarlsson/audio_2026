#include <Arduino.h>
#include "driver/i2s.h"

#define I2S_PORT        I2S_NUM_0
#define I2S_BCK_IO      14
#define I2S_WS_IO       15
#define I2S_DATA_OUT_IO 22

void setup()
{
    Serial.begin(115200);

    i2s_config_t config = {
        .mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_TX),

        .sample_rate = 48000,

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

    esp_err_t err;

    err = i2s_driver_install(
        I2S_PORT,
        &config,
        0,
        nullptr
    );

    Serial.printf(
        "i2s_driver_install: %d\n",
        err
    );

    err = i2s_set_pin(
        I2S_PORT,
        &pins
    );

    Serial.printf(
        "i2s_set_pin: %d\n",
        err
    );

    Serial.println("Starting static I2S pattern...");
}

void loop()
{
    /*
     * 32-bit physical I2S slots.
     *
     * Left:
     *   0x40000000
     *
     * Right:
     *   0x00000000
     */

    static int32_t buffer[256];

    for (int i = 0; i < 256; i += 2) {

        buffer[i]     = 0x00000000;  // LEFT
        buffer[i + 1] = 0x40000000;  // RIGHT
    }

    size_t bytes_written = 0;

    esp_err_t err = i2s_write(
        I2S_PORT,
        buffer,
        sizeof(buffer),
        &bytes_written,
        portMAX_DELAY
    );

    if (err != ESP_OK) {
        Serial.printf(
            "I2S write error: %d\n",
            err
        );
    }
}