#pragma once
#include <Arduino.h>

#define ENABLE_EYES        1
#define ENABLE_MOTION      1
#define ENABLE_HEART_RATE  1
#define ENABLE_CLOUD       1
#define ENABLE_AUDIO       1

#define PIN_LCD_SCLK       12
#define PIN_LCD_MOSI       11
#define PIN_LCD_DC         13
#define PIN_LCD_RST        14
#define PIN_LCD_CS_L       10
#define PIN_LCD_CS_R       8
#define LCD_WIDTH          240
#define LCD_HEIGHT         280
#define LCD_SPI_HZ         20000000

#define PIN_I2C_SDA        4
#define PIN_I2C_SCL        5

#define PIN_I2S_BCLK       41
#define PIN_I2S_WS         42
#define PIN_I2S_MIC_SD     40
#define PIN_I2S_SPK_DIN    39

#define PIN_SERVO_1        15
#define PIN_SERVO_2        7
#define SERVO_MIN_DEG      15
#define SERVO_MAX_DEG      170
#define SERVO_CENTER_DEG   90

#define PIN_BUTTON         18
#define BTN_DEBOUNCE_MS    50
#define BTN_LONG_PRESS_MS  2000

#define PIN_RADAR_RX       16
#define PIN_RADAR_TX       17

#define HR_IR_THRESHOLD         50000
#define HR_MIN_VALID_BPM        45
#define HR_MAX_VALID_BPM        180
#define HR_SETTLE_MS            5000
#define HR_CALM_TRIGGER_BPM     95
#define HR_TRIGGER_COOLDOWN_MS  30000

#define CLOUD_POLL_INTERVAL_MS  2500

#define GEMINI_MODEL       "gemini-3.5-flash-lite"
#define AUDIO_SAMPLE_RATE  16000
#define AUDIO_RECORD_SEC   3
#define AUDIO_VOLUME       21
#define AUDIO_TTS_LANG     "en"

enum RobotMood {
  MOOD_IDLE,
  MOOD_LISTENING,
  MOOD_CALM,
  MOOD_HAPPY,
  MOOD_ALERT
};