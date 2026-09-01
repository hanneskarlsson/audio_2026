#include "driver/i2s.h"

#define I2S_BT_PORT   I2S_NUM_0 // Bluetooth Input (Slave RX)
#define I2S_DSP_PORT  I2S_NUM_1 // DSP Output (Slave TX)

#define BUFFER_SIZE   512

uint8_t bt_raw_buffer[BUFFER_SIZE];
int32_t dsp_out_buffer[BUFFER_SIZE / 2]; // 32-bit output buffer

void setup() {
  Serial.begin(115200);
  delay(1000);

  // -------------------------------------------------------------
  // 1. Configure I2S_0: Receive Audio from TinySine (Slave RX)
  // -------------------------------------------------------------
  i2s_config_t i2s_bt_config = {
      .mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_RX),
      .sample_rate = 44100, // Most BT modules output 44.1kHz or 48kHz
      .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT, // TinySine standard 16-bit
      .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
      .communication_format = I2S_COMM_FORMAT_STAND_I2S, // Philips or Standard
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 8,
      .dma_buf_len = 128,
      .use_apll = false
  };

  i2s_pin_config_t bt_pin_config = {
      .bck_io_num = 14,
      .ws_io_num = 15,
      .data_out_num = I2S_PIN_NO_CHANGE,
      .data_in_num = 32
  };

  i2s_driver_install(I2S_BT_PORT, &i2s_bt_config, 0, NULL);
  i2s_set_pin(I2S_BT_PORT, &bt_pin_config);

  // -------------------------------------------------------------
  // 2. Configure I2S_1: Send Audio to ADAU1701 (OUR VERIFIED SETUP)
  // -------------------------------------------------------------
  i2s_config_t i2s_dsp_config = {
      .mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_TX),
      .sample_rate = 48000,
      .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
      .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
      .communication_format = I2S_COMM_FORMAT_STAND_MSB, // Left-Justified (MSB)
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 8,
      .dma_buf_len = 128,
      .use_apll = false
  };

  i2s_pin_config_t dsp_pin_config = {
      .bck_io_num = 26,   // MP11 / MP5
      .ws_io_num = 25,    // MP10 / MP4
      .data_out_num = 22, // MP0
      .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_driver_install(I2S_DSP_PORT, &i2s_dsp_config, 0, NULL);
  i2s_set_pin(I2S_DSP_PORT, &dsp_pin_config);

  Serial.println(">>> Bluetooth to DSP Bridge Active <<<");
}

void loop() {
  size_t bytes_read = 0;
  size_t bytes_written = 0;

  // 1. Read raw 16-bit PCM from TinySine Bluetooth
  i2s_read(I2S_BT_PORT, bt_raw_buffer, sizeof(bt_raw_buffer), &bytes_read, portMAX_DELAY);

  if (bytes_read > 0) {
    int16_t *samples16 = (int16_t *)bt_raw_buffer;
    size_t sample_count = bytes_read / sizeof(int16_t);

    // 2. Convert/shift 16-bit samples into Left-Justified 32-bit DMA slots for ADAU1701
    for (size_t i = 0; i < sample_count; i++) {
      dsp_out_buffer[i] = ((int32_t)samples16[i]) << 16;
    }

    // 3. Write processed stream out to ADAU1701
    i2s_write(I2S_DSP_PORT, dsp_out_buffer, sample_count * sizeof(int32_t), &bytes_written, portMAX_DELAY);
  }
}