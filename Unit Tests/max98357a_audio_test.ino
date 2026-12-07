#include <driver/i2s.h>
#include <math.h>

const int I2S_BCLK = 26;
const int I2S_WS   = 25;
const int I2S_DIN  = 33;

const int SAMPLE_RATE = 16000;
const int AMPLITUDE   = 5000;

void playTone(float freqHz, int durationMs) {
  const int chunkSamples = 256;
  int16_t buffer[chunkSamples * 2];
  int totalSamples = (SAMPLE_RATE * durationMs) / 1000;
  int generated = 0;

  while (generated < totalSamples) {
    int count = min(chunkSamples, totalSamples - generated);
    for (int i = 0; i < count; i++) {
      float t = (float)(generated + i) / SAMPLE_RATE;
      int16_t sample = (int16_t)(sin(2.0f * PI * freqHz * t) * AMPLITUDE);
      buffer[i * 2]     = sample;
      buffer[i * 2 + 1] = sample;
    }
    size_t bytesWritten = 0;
    i2s_write(I2S_NUM_0, buffer, count * 2 * sizeof(int16_t), &bytesWritten, portMAX_DELAY);
    generated += count;
  }

  i2s_zero_dma_buffer(I2S_NUM_0);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  i2s_config_t i2s_config = {};
  i2s_config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  i2s_config.sample_rate = SAMPLE_RATE;
  i2s_config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  i2s_config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  i2s_config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  i2s_config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  i2s_config.dma_buf_count = 8;
  i2s_config.dma_buf_len = 256;
  i2s_config.use_apll = false;
  i2s_config.tx_desc_auto_clear = true;

  i2s_pin_config_t pin_config = {};
  pin_config.mck_io_num = I2S_PIN_NO_CHANGE;
  pin_config.bck_io_num = I2S_BCLK;
  pin_config.ws_io_num = I2S_WS;
  pin_config.data_out_num = I2S_DIN;
  pin_config.data_in_num = I2S_PIN_NO_CHANGE;

  esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  if (err != ESP_OK) {
    Serial.printf("I2S install failed: %d\n", err);
    while (true) delay(1000);
  }
  i2s_set_pin(I2S_NUM_0, &pin_config);
  i2s_zero_dma_buffer(I2S_NUM_0);

  Serial.println("MAX98357A Speaker Unit Test Ready (CS-MSM-A1)");
}

void loop() {
  Serial.println("Playing 440 Hz (A4)");
  playTone(440.0, 500);
  delay(200);

  Serial.println("Playing 523 Hz (C5)");
  playTone(523.25, 500);
  delay(200);

  Serial.println("Playing 659 Hz (E5)");
  playTone(659.25, 700);

  Serial.println("Cycle complete. Pausing 2s...");
  delay(2000);
}