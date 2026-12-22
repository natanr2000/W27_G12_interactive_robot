#include <driver/i2s.h>

const int I2S_BCLK = 26;
const int I2S_WS   = 25;
const int I2S_SDM  = 32;
const int I2S_DIN  = 33;

const int SAMPLE_RATE = 16000;
const int BUFFER_SAMPLES = 1024;
int32_t sampleBuffer[BUFFER_SAMPLES];

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(I2S_DIN, OUTPUT);
  digitalWrite(I2S_DIN, LOW);

  i2s_config_t i2s_config = {};
  i2s_config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  i2s_config.sample_rate = SAMPLE_RATE;
  i2s_config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  i2s_config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  i2s_config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  i2s_config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  i2s_config.dma_buf_count = 8;
  i2s_config.dma_buf_len = 256;
  i2s_config.use_apll = false;

  i2s_pin_config_t pin_config = {};
  pin_config.mck_io_num = I2S_PIN_NO_CHANGE;
  pin_config.bck_io_num = I2S_BCLK;
  pin_config.ws_io_num = I2S_WS;
  pin_config.data_out_num = I2S_PIN_NO_CHANGE;
  pin_config.data_in_num = I2S_SDM;

  esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  if (err != ESP_OK) {
    Serial.printf("I2S install failed: %d\n", err);
    while (true) delay(1000);
  }
  i2s_set_pin(I2S_NUM_0, &pin_config);
  i2s_zero_dma_buffer(I2S_NUM_0);

  Serial.println("INMP441 Microphone Unit Test Ready (CS-MSM-A1)");
}

void loop() {
  size_t bytesRead = 0;
  esp_err_t res = i2s_read(I2S_NUM_0, sampleBuffer, sizeof(sampleBuffer), &bytesRead, portMAX_DELAY);

  if (res == ESP_OK && bytesRead > 0) {
    int samplesCount = bytesRead / sizeof(int32_t);
    if (samplesCount < 2) return;

    int32_t minCh0 = 2147483647, maxCh0 = -2147483647;
    int32_t minCh1 = 2147483647, maxCh1 = -2147483647;

    for (int i = 0; i + 1 < samplesCount; i += 2) {
      int32_t s0 = sampleBuffer[i] >> 14;
      int32_t s1 = sampleBuffer[i + 1] >> 14;

      if (s0 < minCh0) minCh0 = s0;
      if (s0 > maxCh0) maxCh0 = s0;
      if (s1 < minCh1) minCh1 = s1;
      if (s1 > maxCh1) maxCh1 = s1;
    }

    int32_t ampCh0 = maxCh0 - minCh0;
    int32_t ampCh1 = maxCh1 - minCh1;
    int32_t level = (ampCh0 > ampCh1) ? ampCh0 : ampCh1;

    Serial.print("MicLevel:");
    Serial.println(level);
  }
}
