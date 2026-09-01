// ESP32 clock timer - BT module to ADAU1701

#define I2S_USE_CALLBACKS false // Disable I2S driver callbacks to clean up IRAM warning

#include "AudioTools.h"

#define AMP_REMOTE_PIN 4

I2SStream i2s_in;
I2SStream i2s_out;

StreamCopy copier(i2s_out, i2s_in, 2048);

void setup() {
  Serial.begin(115200);
  // Set to Info to see if copier is moving bytes
  AudioToolsLogger.begin(Serial, AudioToolsLogLevel::Info);

  pinMode(AMP_REMOTE_PIN, OUTPUT);
  digitalWrite(AMP_REMOTE_PIN, LOW); // Start with amp OFF to prevent startup pops

  auto cfg_in = i2s_in.defaultConfig(RX_MODE);
  cfg_in.port_no = 0;
  cfg_in.sample_rate = 48000;
  cfg_in.bits_per_sample = 16;
  cfg_in.channels = 2;
  cfg_in.i2s_format = I2S_MSB_FORMAT;
  cfg_in.is_master = true;
  cfg_in.use_apll = true; // Match output port clock source
  i2s_in.begin(cfg_in);

  // ----------------------------------------------------------------
  // Configure output stream: ESP32 -> ADAU1701
  // ----------------------------------------------------------------
  auto cfg_out = i2s_out.defaultConfig(TX_MODE);
  cfg_out.port_no = 1;
  cfg_out.sample_rate = 48000;
  cfg_out.bits_per_sample = 16;
  cfg_out.channels = 2;
  cfg_out.i2s_format = I2S_PHILIPS_FORMAT;
  cfg_out.is_master = true;
  cfg_out.use_apll = true; // Match input port clock source
  i2s_out.begin(cfg_out);

  Serial.println("Pass through initialized");

  // ----------------------------------------------------------------
  // Enable Amplifier
  // ----------------------------------------------------------------
  delay(2000); // Wait 2 seconds for Bluetooth & DSP clocks to stabilize
  digitalWrite(AMP_REMOTE_PIN, HIGH); // Drive GPIO 4 HIGH for the entire session
  Serial.println("Amplifier turned ON");
}

void loop() {
  copier.copy();
}