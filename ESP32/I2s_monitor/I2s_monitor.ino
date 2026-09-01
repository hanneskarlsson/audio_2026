#include <Arduino.h>
#include "driver/i2s.h"

#define I2S_PORT      I2S_NUM_0

#define I2S_BCLK_IN   26
#define I2S_LRCLK_IN  25
#define I2S_DATA_IN   27

// 256 stereo frames = 512 x int16_t samples
static int16_t buffer[512];

uint32_t total_blocks = 0;
uint32_t active_blocks = 0;
uint32_t silent_blocks = 0;

uint32_t active_to_silent = 0;
uint32_t silent_to_active = 0;

uint32_t longest_silent_run = 0;
uint32_t current_silent_run = 0;

bool previous_active = false;
bool have_previous_state = false;

int32_t maximum_peak = 0;

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println("Continuous physical I2S monitor");
    Serial.println("==============================");

    // --------------------------------------------------
    // I2S receiver configuration
    //
    // Master sends:
    // 44.1 kHz
    // 16-bit
    // stereo
    // standard I2S
    //
    // This ESP32 is SLAVE + RX.
    // --------------------------------------------------

    i2s_config_t cfg = {

        .mode = (i2s_mode_t)(
            I2S_MODE_SLAVE |
            I2S_MODE_RX
        ),

        .sample_rate = 44100,

        .bits_per_sample =
            I2S_BITS_PER_SAMPLE_16BIT,

        .channel_format =
            I2S_CHANNEL_FMT_RIGHT_LEFT,

        .communication_format =
            I2S_COMM_FORMAT_STAND_I2S,

        .intr_alloc_flags = 0,

        .dma_buf_count = 8,
        .dma_buf_len = 256,

        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };


    i2s_pin_config_t pins = {

        .bck_io_num = I2S_BCLK_IN,

        .ws_io_num = I2S_LRCLK_IN,

        .data_out_num =
            I2S_PIN_NO_CHANGE,

        .data_in_num =
            I2S_DATA_IN
    };


    esp_err_t err;

    err = i2s_driver_install(
        I2S_PORT,
        &cfg,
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

    Serial.println();
    Serial.println("Waiting for physical I2S stream...");
}


void loop()
{
    static uint32_t last_report = millis();

    size_t bytes_read = 0;

    // --------------------------------------------------
    // Read one block from physical I2S
    // --------------------------------------------------

    esp_err_t err = i2s_read(
        I2S_PORT,
        buffer,
        sizeof(buffer),
        &bytes_read,
        portMAX_DELAY
    );

    if (err != ESP_OK) {
        return;
    }


    uint32_t samples =
        bytes_read / sizeof(int16_t);


    // --------------------------------------------------
    // Find peak amplitude in this block
    // --------------------------------------------------

    int32_t peak = 0;

    for (uint32_t i = 0; i < samples; i++) {

        int32_t v = buffer[i];

        if (v < 0) {
            v = -v;
        }

        if (v > peak) {
            peak = v;
        }
    }


    total_blocks++;


    if (peak > maximum_peak) {
        maximum_peak = peak;
    }


    // --------------------------------------------------
    // Decide whether this block contains audio
    //
    // Our 500 Hz test tone is normally thousands of
    // counts in amplitude.
    //
    // Anything below 50 is effectively silence for
    // this diagnostic.
    // --------------------------------------------------

    bool active = peak >= 50;


    if (active) {

        active_blocks++;

        if (current_silent_run > 0) {

            if (
                current_silent_run >
                longest_silent_run
            ) {
                longest_silent_run =
                    current_silent_run;
            }

            current_silent_run = 0;
        }

    } else {

        silent_blocks++;

        current_silent_run++;

        if (
            current_silent_run >
            longest_silent_run
        ) {
            longest_silent_run =
                current_silent_run;
        }
    }


    // --------------------------------------------------
    // Count transitions
    // --------------------------------------------------

    if (have_previous_state) {

        if (
            previous_active &&
            !active
        ) {
            active_to_silent++;
        }

        if (
            !previous_active &&
            active
        ) {
            silent_to_active++;
        }
    }


    previous_active = active;
    have_previous_state = true;


    // --------------------------------------------------
    // Report once per second
    // --------------------------------------------------

    if (
        millis() - last_report >= 1000
    ) {

        last_report = millis();


        /*
         * Each block contains 256 stereo frames.
         *
         * At 44.1 kHz:
         *
         * 256 / 44100
         * = 0.005805 seconds
         * = 5.805 ms
         */

        float longest_silence_ms =
            longest_silent_run *
            (256.0f / 44100.0f) *
            1000.0f;


        Serial.println();
        Serial.println(
            "--- physical I2S report ---"
        );


        Serial.printf(
            "Blocks       : %lu\n",
            total_blocks
        );


        Serial.printf(
            "Active       : %lu\n",
            active_blocks
        );


        Serial.printf(
            "Silent       : %lu\n",
            silent_blocks
        );


        Serial.printf(
            "Transitions  : %lu -> silent, %lu -> active\n",
            active_to_silent,
            silent_to_active
        );


        Serial.printf(
            "Longest zero : %.1f ms\n",
            longest_silence_ms
        );


        Serial.printf(
            "Max peak     : %ld\n",
            maximum_peak
        );


        // --------------------------------------------------
        // Reset statistics for next second
        // --------------------------------------------------

        total_blocks = 0;
        active_blocks = 0;
        silent_blocks = 0;

        active_to_silent = 0;
        silent_to_active = 0;

        longest_silent_run = 0;
        current_silent_run = 0;

        maximum_peak = 0;
    }
}