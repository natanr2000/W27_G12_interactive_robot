#pragma once
#include <Arduino.h>

// ===== Feature Flags =====
#define ENABLE_EYES                 1
#define ENABLE_MOTION               1
#define ENABLE_HEART_RATE           1
#define ENABLE_CLOUD                1
#define ENABLE_AUDIO                1
#define ENABLE_RADAR                1

// ===== Dual ST7789 Eye Displays (SPI) =====
#define PIN_LCD_SCLK                12
#define PIN_LCD_MOSI                11
#define PIN_LCD_DC                  13
#define PIN_LCD_RST                 14
#define PIN_LCD_CS_L                10
#define PIN_LCD_CS_R                8
#define LCD_WIDTH                   240
#define LCD_HEIGHT                  280
#define LCD_SPI_HZ                  20000000

// ===== MAX30102 Heart-Rate Sensor (I2C) =====
#define PIN_I2C_SDA                 4
#define PIN_I2C_SCL                 5

// ===== I2S Audio (INMP441 Mic + MAX98357A Amp) =====
#define PIN_I2S_BCLK                41
#define PIN_I2S_WS                  42
#define PIN_I2S_MIC_SD              40
#define PIN_I2S_SPK_DIN             39

// ===== Servo Motors =====
#define PIN_SERVO_1                 15
#define PIN_SERVO_2                 7
#define SERVO_MIN_DEG               15
#define SERVO_MAX_DEG               170
#define SERVO_CENTER_DEG            90

// ===== Push Button =====
#define PIN_BUTTON                  18
#define BTN_DEBOUNCE_MS             50
#define BTN_LONG_PRESS_MS           2000

// ===== Ai-Thinker Rd-03D 24GHz Radar (UART1) =====
#define PIN_RADAR_RX                16
#define PIN_RADAR_TX                17
#define RADAR_BAUD                  256000
#define RADAR_TRIGGER_DIST_CM       250.0f
#define RADAR_MIN_HITS              3
#define RADAR_COOLDOWN_SEC          60
#define RADAR_SPEAK_ON_TRIGGER      1

// ===== Heart-Rate Thresholds =====
#define HR_IR_THRESHOLD             50000
#define HR_MIN_VALID_BPM            45
#define HR_MAX_VALID_BPM            180
#define HR_SETTLE_MS                5000
#define HR_CALM_TRIGGER_BPM         95
#define HR_EMERGENCY_BPM            130
#define HR_EMERGENCY_ENABLED_DEFAULT 0
#define HR_TRIGGER_COOLDOWN_MS      30000

// ===== Cloud & Diagnostics Intervals =====
#define CLOUD_POLL_INTERVAL_MS      2500
#define BPM_HISTORY_INTERVAL_MS     6000
#define DIAG_INTERVAL_MS            15000
#define DIAG_FAST_INTERVAL_MS       3000
#define ENABLE_WIFI_PORTAL          0
#define WIFI_PORTAL_TIMEOUT_S       120

// ===== AI & Audio Settings =====
#define GEMINI_MODEL                "gemini-3.5-flash-lite"
#define AUDIO_SAMPLE_RATE           16000
#define AUDIO_RECORD_SEC            3
#define AUDIO_VOLUME                21
#define AUDIO_TTS_LANG              "en"

enum RobotMood {
  MOOD_IDLE,
  MOOD_LISTENING,
  MOOD_THINKING,
  MOOD_CALM,
  MOOD_HAPPY,
  MOOD_ALERT
};