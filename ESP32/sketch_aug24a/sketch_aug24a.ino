#include <Arduino.h>
#include <math.h>
#include "BluetoothA2DPSink.h"
#include "driver/i2s.h"
#include "freertos/ringbuf.h"

#define I2S_PORT        I2S_NUM_0
#define I2S_BCK_IO      14
#define I2S_WS_IO       15
#define I2S_DATA_OUT_IO 22

#define SAMPLE_RATE 44100

// Around 0.5 s of 16-bit stereo audio:
// 44100 * 2ch * 2 bytes * 0.5 ≈ 88 kB
#define RING_SIZE (96 * 1024)

// I2S write chunk
#define FRAMES_PER_CHUNK 256
#define SAMPLES_PER_CHUNK (FRAMES_PER_CHUNK * 2)

BluetoothA2DPSink a2dp_sink;
RingbufHandle_t audio_rb;

volatile uint16_t bt_sample_rate = 0;
volatile uint32_t bt_bytes = 0;
volatile uint32_t rb_drops = 0;
volatile uint32_t i2s_bytes = 0;
volatile uint32_t empty_events = 0;
volatile int16_t peak_value = 0;


void sample_rate_callback(uint16_t rate)
{
    bt_sample_rate = rate;
}


void audio_data_callback(const uint8_t *data, uint32_t length)
{
    bt_bytes += length;

    // Peak meter only
    const int16_t *samples =
        reinterpret_cast<const int16_t *>(data);

    uint32_t count = length / sizeof(int16_t);

    int32_t local_peak = 0;

    for (uint32_t i = 0; i < count; i++) {
        int32_t v = abs((int32_t)samples[i]);

        if (v > local_peak)
            local_peak = v;
    }

    if (local_peak > peak_value)
        peak_value = local_peak;

    /*
     * Copy complete A2DP packet into ring buffer.
     *
     * Zero timeout:
     * NEVER block the Bluetooth callback.
     */
    BaseType_t ok = xRingbufferSend(
        audio_rb,
        data,
        length,
        0
    );

    if (ok != pdTRUE)
        rb_drops++;
}


void i2s_task(void *parameter)
{
    static int32_t out[SAMPLES_PER_CHUNK];

    /*
     * Give Bluetooth some time to build up data
     * before starting.
     */
    vTaskDelay(pdMS_TO_TICKS(250));

    while (true) {

        size_t item_size = 0;

        uint8_t *item =
            (uint8_t *)xRingbufferReceive(
                audio_rb,
                &item_size,
                pdMS_TO_TICKS(100)
            );

        if (item == nullptr) {
            empty_events++;
            continue;
        }

        const int16_t *src =
            reinterpret_cast<const int16_t *>(item);

        uint32_t samples =
            item_size / sizeof(int16_t);

        uint32_t offset = 0;

        while (offset < samples) {

            uint32_t n =
                samples - offset;

            if (n > SAMPLES_PER_CHUNK)
                n = SAMPLES_PER_CHUNK;

            // Keep stereo pairs intact.
            n &= ~1U;

            if (n == 0)
                break;

            for (uint32_t i = 0; i < n; i++) {

                /*
                 * This is the packing already proven
                 * to work with your local sine test.
                 */
                out[i] =
                    ((int32_t)src[offset + i]) << 8;
            }

            size_t written = 0;

            esp_err_t err =
                i2s_write(
                    I2S_PORT,
                    out,
                    n * sizeof(int32_t),
                    &written,
                    portMAX_DELAY
                );

            if (err == ESP_OK)
                i2s_bytes += written;

            offset += n;
        }

        vRingbufferReturnItem(
            audio_rb,
            item
        );
    }
}


void setup()
{
    Serial.begin(115200);

    // -----------------------------------------------------
    // Ring buffer
    // -----------------------------------------------------

    audio_rb =
        xRingbufferCreate(
            RING_SIZE,
            RINGBUF_TYPE_NOSPLIT
        );

    if (!audio_rb) {
        Serial.println("Ring buffer creation failed");
        while (true)
            delay(1000);
    }

    // -----------------------------------------------------
    // I2S
    // ADAU = master
    // ESP32 = slave
    // -----------------------------------------------------

    i2s_config_t config = {

        .mode =
            (i2s_mode_t)(
                I2S_MODE_SLAVE |
                I2S_MODE_TX
            ),

        .sample_rate = SAMPLE_RATE,

        .bits_per_sample =
            I2S_BITS_PER_SAMPLE_32BIT,

        .channel_format =
            I2S_CHANNEL_FMT_RIGHT_LEFT,

        .communication_format =
            I2S_COMM_FORMAT_STAND_I2S,

        .intr_alloc_flags = 0,

        /*
         * Increase DMA buffering too.
         */
        .dma_buf_count = 16,
        .dma_buf_len = 512,

        .use_apll = false,

        .tx_desc_auto_clear = true,

        .fixed_mclk = 0
    };


    i2s_pin_config_t pins = {

        .bck_io_num = I2S_BCK_IO,
        .ws_io_num = I2S_WS_IO,
        .data_out_num = I2S_DATA_OUT_IO,

        .data_in_num =
            I2S_PIN_NO_CHANGE
    };


    esp_err_t err;

    err =
        i2s_driver_install(
            I2S_PORT,
            &config,
            0,
            nullptr
        );

    Serial.printf(
        "I2S install: %d\n",
        err
    );

    err =
        i2s_set_pin(
            I2S_PORT,
            &pins
        );

    Serial.printf(
        "I2S pins: %d\n",
        err
    );


    // -----------------------------------------------------
    // I2S task
    // -----------------------------------------------------

    xTaskCreatePinnedToCore(
        i2s_task,
        "i2s_task",
        4096,
        nullptr,
        5,
        nullptr,
        1
    );


    // -----------------------------------------------------
    // Bluetooth
    // -----------------------------------------------------

    a2dp_sink.set_sample_rate_callback(
        sample_rate_callback
    );

    a2dp_sink.set_stream_reader(
        audio_data_callback,
        false
    );

    a2dp_sink.start(
        "ESP32_Audio_DSP"
    );
}


void loop()
{
    static uint32_t last = 0;

    if (millis() - last >= 1000) {

        last = millis();

        int16_t peak = peak_value;

        float dbfs =
            peak > 0
                ? 20.0f *
                  log10f(
                      (float)peak /
                      32767.0f
                  )
                : -96.0f;

        Serial.printf(
            "Rate:%u"
            " | Peak:%d (%5.1f dBFS)"
            " | BT:%u"
            " | I2S:%u"
            " | Empty:%u"
            " | Drops:%u\n",

            bt_sample_rate,
            peak,
            dbfs,
            bt_bytes,
            i2s_bytes,
            empty_events,
            rb_drops
        );

        bt_bytes = 0;
        i2s_bytes = 0;
        peak_value = 0;
    }
}