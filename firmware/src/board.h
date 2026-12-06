#pragma once

#include <stdint.h>

/* Primary target: Elecrow CrowPanel 2.1" rotary (ST7701S + CST816 + EC encoder).
 * Alternate: VIEWE UEDX48480021-MD80ET, selected with -DBOARD_VIEWE_21.
 * Pin tables and the reasons for them live in docs/HARDWARE.md. */

#ifdef BOARD_VIEWE_21

#define LR_BOARD_NAME "VIEWE UEDX48480021-MD80ET"
#define LR_HAS_PCF8574 0
#define LR_LCD_RST 8
#define LR_LCD_BL 7
#define LR_LCD_CS 18
#define LR_LCD_SCK 13
#define LR_LCD_SDA 12
#define LR_PIN_DE 17
#define LR_PIN_VSYNC 3
#define LR_PIN_HSYNC 46
#define LR_PIN_PCLK 9
#define LR_TOUCH_SCL 15
#define LR_TOUCH_SDA 16
#define LR_TOUCH_ADDR 0x15
#define LR_ENC_A 6
#define LR_ENC_B 5
/* The public pin table does not name the encoder switch. Set LR_VIEWE_BTN_GPIO
 * if you have confirmed it on your unit; until then press is unavailable. */
#define LR_RGB_B0 10
#define LR_RGB_B1 11
#define LR_RGB_B2 12
#define LR_RGB_B3 13
#define LR_RGB_B4 14
#define LR_RGB_G0 21
#define LR_RGB_G1 47
#define LR_RGB_G2 48
#define LR_RGB_G3 45
#define LR_RGB_G4 38
#define LR_RGB_G5 39
#define LR_RGB_R0 40
#define LR_RGB_R1 41
#define LR_RGB_R2 42
#define LR_RGB_R3 2
#define LR_RGB_R4 1

#else

#define LR_BOARD_NAME "Elecrow CrowPanel 2.1 rotary"
#define LR_HAS_PCF8574 1
#define LR_LCD_BL 6
#define LR_LCD_CS 16
#define LR_LCD_SCK 2
#define LR_LCD_SDA 1
#define LR_PIN_DE 40
#define LR_PIN_VSYNC 7
#define LR_PIN_HSYNC 15
#define LR_PIN_PCLK 41
#define LR_I2C_SDA 38
#define LR_I2C_SCL 39
#define LR_TOUCH_ADDR 0x15
#define LR_PCF_ADDR 0x21
#define LR_ENC_A 42
#define LR_ENC_B 4
#define LR_PCF_TP_RST 0
#define LR_PCF_TP_INT 2
#define LR_PCF_LCD_PWR 3
#define LR_PCF_LCD_RST 4
#define LR_PCF_ENC_BTN 5
#define LR_RGB_B0 5
#define LR_RGB_B1 45
#define LR_RGB_B2 48
#define LR_RGB_B3 47
#define LR_RGB_B4 21
#define LR_RGB_G0 14
#define LR_RGB_G1 13
#define LR_RGB_G2 12
#define LR_RGB_G3 11
#define LR_RGB_G4 10
#define LR_RGB_G5 9
#define LR_RGB_R0 46
#define LR_RGB_R1 3
#define LR_RGB_R2 8
#define LR_RGB_R3 18
#define LR_RGB_R4 17

#endif

const char *board_name(void);
bool board_init(void);
void board_set_brightness(int percent);
int board_encoder_delta(void);
bool board_button_down(void);
bool board_touch_read(int *x, int *y);
void board_blit(int x1, int y1, int x2, int y2, const void *px);
