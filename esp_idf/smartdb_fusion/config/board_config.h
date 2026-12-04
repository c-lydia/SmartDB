#pragma once

#ifndef SMARTDB_WROOM
#define SMARTDB_WROOM 0
#endif

/* GPIO numbers, not header positions. Keep the S3 PCB mapping unchanged. */
#if SMARTDB_WROOM
#define SMARTDB_BOARD_NAME "smartdb_wroom"
#define SMARTDB_I2C_SDA 21
#define SMARTDB_I2C_SCL 22
#define SMARTDB_LED_RED 25
#define SMARTDB_LED_GREEN 26
#define SMARTDB_LED_BLUE 27
#else
#define SMARTDB_BOARD_NAME "smartdb_s3"
#define SMARTDB_I2C_SDA 10
#define SMARTDB_I2C_SCL 2
#define SMARTDB_LED_RED 6
#define SMARTDB_LED_GREEN 7
#define SMARTDB_LED_BLUE 8
#endif

#define SMARTDB_RELAY_GPIO 4
#define SMARTDB_BUZZER_GPIO 5
#define SMARTDB_BUTTON_GPIO 0
#define SMARTDB_ADC_ADDRESS 0x48
