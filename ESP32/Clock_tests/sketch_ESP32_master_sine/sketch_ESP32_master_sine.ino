#include <Arduino.h>
#include <math.h>
#include <ESP_I2S.h>

#define I2S_BCLK  14
#define I2S_LRCLK 15
#define I2S_DATA  22
#define I2S_MCLK  3

I2SClass I2S;

static float phase = 0.0f;

void setup()
{
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("ESP32 new-I2S master test");
    Serial.println("Target:");
    Serial.println("  Fs    = 48 kHz");
    Serial.println("  BCLK  = 3.072 MHz");
    Serial.println("  MCLK  = 12.288 MHz");

    /*
     * setPins:
     *
     * BCLK, LRCLK/WS, DATA OUT, DATA IN, MCLK
     */
    I2S.setPins(
        I2S_BCLK,
        I2S_LRCLK,
        I2S_DATA,
        -1,
        I2S_MCLK
    );

    /*
     * Standard I2S
     * 48 kHz
     * 32-bit slots
     * stereo
     * master
     */
    bool ok = I2S.begin(
        I2S_MODE_STD,
        48000,
        I2S_DATA_BIT_WIDTH_32BIT,
        I2S_SLOT_MODE_STEREO,
        -1,
        I2S_ROLE_MASTER
    );

    Serial.printf(
        "I2S.begin() = %s\n",
        ok ? "OK" : "FAILED"
    );

    if (!ok) {
        while (true) {
            delay(1000);
        }
    }

    Serial.println("I2S clocks should now be running.");
}

void loop()
{
    static int32_t buffer[256];

    const float freq = 500.0f;
    const float fs   = 48000.0f;

    for (int frame = 0; frame < 128; frame++) {

        float s = sinf(phase);

        phase += 2.0f * PI * freq / fs;

        if (phase >= 2.0f * PI) {
            phase -= 2.0f * PI;
        }

        int16_t pcm16 =
            (int16_t)(s * 12000.0f);

        // 16-bit PCM -> MSB-aligned in 32-bit I2S slot.
        int32_t sample32 =
            ((int32_t)pcm16) << 16;

        buffer[frame * 2]     = sample32;
        buffer[frame * 2 + 1] = sample32;
    }

    I2S.write(
        (uint8_t *)buffer,
        sizeof(buffer)
    );
}