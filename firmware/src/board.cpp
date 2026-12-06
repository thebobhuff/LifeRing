#include "board.h"

#ifdef LR_BOARD_EMULATOR
#include "virtual_esp32.h"
#else
#include <Arduino.h>
#include <Wire.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/pulse_cnt.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#endif

static esp_lcd_panel_handle_t s_panel;
static pcnt_unit_handle_t s_enc;
static int s_bl = -1;

static void spi_write9(uint16_t bits)
{
    digitalWrite(LR_LCD_CS, LOW);
    for (int i = 8; i >= 0; --i) {
        digitalWrite(LR_LCD_SCK, LOW);
        digitalWrite(LR_LCD_SDA, (bits >> i) & 1);
        delayMicroseconds(1);
        digitalWrite(LR_LCD_SCK, HIGH);
        delayMicroseconds(1);
    }
    digitalWrite(LR_LCD_CS, HIGH);
}

static void lcd_cmd(uint8_t cmd)
{
    spi_write9(cmd);
}

static void lcd_data(const uint8_t *data, int n)
{
    for (int i = 0; i < n; i++) spi_write9(0x100 | data[i]);
}

static void lcd_cmd_data(uint8_t cmd, const uint8_t *data, int n, int delay_ms)
{
    lcd_cmd(cmd);
    if (n) lcd_data(data, n);
    if (delay_ms) delay(delay_ms);
}

/* Elecrow / community ST7701 type-5 sequence for this 480x480 round panel.
 * 0x3A = 0x60 selects RGB565, matching the 16-bit bus. If black comes up green
 * on a particular batch, try 0x66 and see docs/HARDWARE.md. */
static void st7701_init_sequence(void)
{
    lcd_cmd_data(0x01, NULL, 0, 120);
    const uint8_t ff10[] = {0x77, 0x01, 0x00, 0x00, 0x10};
    lcd_cmd_data(0xFF, ff10, sizeof ff10, 0);
    const uint8_t c0[] = {0x3B, 0x00};
    const uint8_t c1[] = {0x0B, 0x02};
    const uint8_t c2[] = {0x00, 0x02};
    lcd_cmd_data(0xC0, c0, sizeof c0, 0);
    lcd_cmd_data(0xC1, c1, sizeof c1, 0);
    lcd_cmd_data(0xC2, c2, sizeof c2, 0);
    const uint8_t cc[] = {0x10};
    const uint8_t cd[] = {0x08};
    lcd_cmd_data(0xCC, cc, 1, 0);
    lcd_cmd_data(0xCD, cd, 1, 0);
    const uint8_t b0[] = {0x02, 0x13, 0x1B, 0x0D, 0x10, 0x05, 0x08, 0x07,
                          0x07, 0x24, 0x04, 0x11, 0x0E, 0x2C, 0x33, 0x1D};
    const uint8_t b1[] = {0x05, 0x13, 0x1B, 0x0D, 0x11, 0x05, 0x08, 0x07,
                          0x07, 0x24, 0x04, 0x11, 0x0E, 0x2C, 0x33, 0x1D};
    lcd_cmd_data(0xB0, b0, sizeof b0, 0);
    lcd_cmd_data(0xB1, b1, sizeof b1, 0);
    const uint8_t ff11[] = {0x77, 0x01, 0x00, 0x00, 0x11};
    lcd_cmd_data(0xFF, ff11, sizeof ff11, 0);
    const uint8_t one[][1] = {{0x5D}, {0x43}, {0x81}, {0x80}, {0x43}, {0x85}, {0x20}, {0x78}, {0x78}, {0x88}};
    const uint8_t cmds[] = {0xB0, 0xB1, 0xB2, 0xB3, 0xB5, 0xB7, 0xB8, 0xC1, 0xC2, 0xD0};
    for (int i = 0; i < 10; i++) lcd_cmd_data(cmds[i], one[i], 1, 0);
    const uint8_t e0[] = {0x00, 0x00, 0x02};
    const uint8_t e1[] = {0x03, 0xA0, 0x00, 0x00, 0x04, 0xA0, 0x00, 0x00, 0x00, 0x20, 0x20};
    const uint8_t e2[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    const uint8_t e3[] = {0x00, 0x00, 0x11, 0x00};
    const uint8_t e4[] = {0x22, 0x00};
    const uint8_t e5[] = {0x05, 0xEC, 0xA0, 0xA0, 0x07, 0xEE, 0xA0, 0xA0,
                          0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    const uint8_t e6[] = {0x00, 0x00, 0x11, 0x00};
    const uint8_t e7[] = {0x22, 0x00};
    const uint8_t e8[] = {0x06, 0xED, 0xA0, 0xA0, 0x08, 0xEF, 0xA0, 0xA0,
                          0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    const uint8_t eb[] = {0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00};
    const uint8_t ed[] = {0xFF, 0xFF, 0xFF, 0xBA, 0x0A, 0xBF, 0x45, 0xFF,
                          0xFF, 0x54, 0xFB, 0xA0, 0xAB, 0xFF, 0xFF, 0xFF};
    const uint8_t ef[] = {0x10, 0x0D, 0x04, 0x08, 0x3F, 0x1F};
    lcd_cmd_data(0xE0, e0, sizeof e0, 0);
    lcd_cmd_data(0xE1, e1, sizeof e1, 0);
    lcd_cmd_data(0xE2, e2, sizeof e2, 0);
    lcd_cmd_data(0xE3, e3, sizeof e3, 0);
    lcd_cmd_data(0xE4, e4, sizeof e4, 0);
    lcd_cmd_data(0xE5, e5, sizeof e5, 0);
    lcd_cmd_data(0xE6, e6, sizeof e6, 0);
    lcd_cmd_data(0xE7, e7, sizeof e7, 0);
    lcd_cmd_data(0xE8, e8, sizeof e8, 0);
    lcd_cmd_data(0xEB, eb, sizeof eb, 0);
    lcd_cmd_data(0xED, ed, sizeof ed, 0);
    lcd_cmd_data(0xEF, ef, sizeof ef, 0);
    const uint8_t ff13[] = {0x77, 0x01, 0x00, 0x00, 0x13};
    const uint8_t ef08[] = {0x08};
    lcd_cmd_data(0xFF, ff13, sizeof ff13, 0);
    lcd_cmd_data(0xEF, ef08, 1, 0);
    const uint8_t ff00[] = {0x77, 0x01, 0x00, 0x00, 0x00};
    const uint8_t mad[] = {0x08};
    const uint8_t fmt[] = {0x60};
    lcd_cmd_data(0xFF, ff00, sizeof ff00, 0);
    lcd_cmd_data(0x36, mad, 1, 0);
    lcd_cmd_data(0x3A, fmt, 1, 0);
    lcd_cmd_data(0x11, NULL, 0, 120);
    lcd_cmd_data(0x29, NULL, 0, 50);
}

#if LR_HAS_PCF8574
static uint8_t s_pcf = 0xFF;

static void pcf_write(uint8_t value)
{
    s_pcf = value;
    Wire.beginTransmission(LR_PCF_ADDR);
    Wire.write(value);
    Wire.endTransmission();
}

static int pcf_read(void)
{
    if (Wire.requestFrom(LR_PCF_ADDR, 1) != 1) return 0xFF;
    return Wire.read();
}

static void pcf_power_on(void)
{
    uint8_t rst = (uint8_t)((1 << LR_PCF_TP_RST) | (1 << LR_PCF_LCD_RST) | (1 << LR_PCF_LCD_PWR));
    uint8_t inputs = (uint8_t)((1 << LR_PCF_TP_INT) | (1 << LR_PCF_ENC_BTN) | 0xC2);
    pcf_write((uint8_t)(inputs & ~rst));
    delay(40);
    pcf_write((uint8_t)(inputs | (1 << LR_PCF_LCD_PWR)));
    delay(80);
    pcf_write((uint8_t)(inputs | rst));
    delay(120);
}
#endif

static bool rgb_start(void)
{
    esp_lcd_rgb_panel_config_t cfg = {};
    cfg.clk_src = LCD_CLK_SRC_DEFAULT;
    cfg.timings.pclk_hz = 16 * 1000 * 1000;
    cfg.timings.h_res = 480;
    cfg.timings.v_res = 480;
    cfg.timings.hsync_pulse_width = 10;
    cfg.timings.hsync_back_porch = 10;
    cfg.timings.hsync_front_porch = 20;
    cfg.timings.vsync_pulse_width = 10;
    cfg.timings.vsync_back_porch = 10;
    cfg.timings.vsync_front_porch = 8;
    cfg.timings.flags.pclk_active_neg = 1;
    cfg.data_width = 16;
    cfg.in_color_format = LCD_COLOR_FMT_RGB565;
    cfg.out_color_format = LCD_COLOR_FMT_RGB565;
    cfg.num_fbs = 1;
    cfg.bounce_buffer_size_px = 480 * 10;
    cfg.dma_burst_size = 64;
    cfg.hsync_gpio_num = (gpio_num_t)LR_PIN_HSYNC;
    cfg.vsync_gpio_num = (gpio_num_t)LR_PIN_VSYNC;
    cfg.de_gpio_num = (gpio_num_t)LR_PIN_DE;
    cfg.pclk_gpio_num = (gpio_num_t)LR_PIN_PCLK;
    cfg.disp_gpio_num = GPIO_NUM_NC;
    const int data[] = {LR_RGB_B0, LR_RGB_B1, LR_RGB_B2, LR_RGB_B3, LR_RGB_B4, LR_RGB_G0, LR_RGB_G1, LR_RGB_G2,
                        LR_RGB_G3, LR_RGB_G4, LR_RGB_G5, LR_RGB_R0, LR_RGB_R1, LR_RGB_R2, LR_RGB_R3, LR_RGB_R4};
    for (int i = 0; i < 16; i++) cfg.data_gpio_nums[i] = (gpio_num_t)data[i];
    cfg.flags.fb_in_psram = 1;
    return esp_lcd_new_rgb_panel(&cfg, &s_panel) == ESP_OK && esp_lcd_panel_reset(s_panel) == ESP_OK &&
           esp_lcd_panel_init(s_panel) == ESP_OK;
}

static void backlight_init(void)
{
    ledc_timer_config_t timer = {};
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = LEDC_TIMER_8_BIT;
    timer.timer_num = LEDC_TIMER_0;
    timer.freq_hz = 20000;
    timer.clk_cfg = LEDC_AUTO_CLK;
    ledc_channel_config_t ch = {};
    ch.gpio_num = LR_LCD_BL;
    ch.speed_mode = LEDC_LOW_SPEED_MODE;
    ch.channel = LEDC_CHANNEL_0;
    ch.timer_sel = LEDC_TIMER_0;
    ch.duty = 200;
    ch.hpoint = 0;
    if (ledc_timer_config(&timer) == ESP_OK && ledc_channel_config(&ch) == ESP_OK) s_bl = 0;
}

static void encoder_init(void)
{
    pcnt_unit_config_t unit = {};
    unit.high_limit = 1000;
    unit.low_limit = -1000;
    if (pcnt_new_unit(&unit, &s_enc) != ESP_OK) return;
    pcnt_glitch_filter_config_t filter = {};
    filter.max_glitch_ns = 1000;
    pcnt_unit_set_glitch_filter(s_enc, &filter);
    pcnt_chan_config_t ca = {};
    ca.edge_gpio_num = LR_ENC_A;
    ca.level_gpio_num = LR_ENC_B;
    pcnt_channel_handle_t cha = NULL;
    pcnt_new_channel(s_enc, &ca, &cha);
    pcnt_channel_set_edge_action(cha, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcnt_channel_set_level_action(cha, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcnt_chan_config_t cb = {};
    cb.edge_gpio_num = LR_ENC_B;
    cb.level_gpio_num = LR_ENC_A;
    pcnt_channel_handle_t chb = NULL;
    pcnt_new_channel(s_enc, &cb, &chb);
    pcnt_channel_set_edge_action(chb, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
    pcnt_channel_set_level_action(chb, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcnt_unit_enable(s_enc);
    pcnt_unit_clear_count(s_enc);
    pcnt_unit_start(s_enc);
}

const char *board_name(void)
{
    return LR_BOARD_NAME;
}

bool board_init(void)
{
#if LR_HAS_PCF8574
    Wire.begin(LR_I2C_SDA, LR_I2C_SCL, 400000);
    pcf_power_on();
#else
    Wire.begin(LR_TOUCH_SDA, LR_TOUCH_SCL, 400000);
    pinMode(LR_LCD_RST, OUTPUT);
    digitalWrite(LR_LCD_RST, LOW);
    delay(20);
    digitalWrite(LR_LCD_RST, HIGH);
    delay(120);
#endif
    pinMode(LR_LCD_CS, OUTPUT);
    pinMode(LR_LCD_SCK, OUTPUT);
    pinMode(LR_LCD_SDA, OUTPUT);
    digitalWrite(LR_LCD_CS, HIGH);
    digitalWrite(LR_LCD_SCK, HIGH);
    st7701_init_sequence();
    bool ok = rgb_start();
    backlight_init();
    board_set_brightness(80);
    encoder_init();
    return ok;
}

void board_set_brightness(int percent)
{
    if (percent < 1) percent = 1;
    if (percent > 100) percent = 100;
    if (s_bl < 0) return;
    uint32_t duty = (uint32_t)percent * 255 / 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

int board_encoder_delta(void)
{
    if (!s_enc) return 0;
    int count = 0;
    pcnt_unit_get_count(s_enc, &count);
    if (count) pcnt_unit_clear_count(s_enc);
    return count;
}

bool board_button_down(void)
{
#if LR_HAS_PCF8574
    int v = pcf_read();
    return (v & (1 << LR_PCF_ENC_BTN)) == 0;
#elif defined(LR_VIEWE_BTN_GPIO)
    return digitalRead(LR_VIEWE_BTN_GPIO) == LOW;
#else
    return false;
#endif
}

bool board_touch_read(int *x, int *y)
{
    Wire.beginTransmission(LR_TOUCH_ADDR);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)LR_TOUCH_ADDR, 5) != 5) return false;
    int pts = Wire.read();
    int xh = Wire.read();
    int xl = Wire.read();
    int yh = Wire.read();
    int yl = Wire.read();
    if ((pts & 0x0F) == 0) return false;
    *x = ((xh & 0x0F) << 8) | xl;
    *y = ((yh & 0x0F) << 8) | yl;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
    if (*x > 479) *x = 479;
    if (*y > 479) *y = 479;
    return true;
}

void board_blit(int x1, int y1, int x2, int y2, const void *px)
{
    if (!s_panel) return;
    esp_lcd_panel_draw_bitmap(s_panel, x1, y1, x2 + 1, y2 + 1, px);
}
