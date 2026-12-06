#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// Host implementations of the SDK calls used by the LifeRing board and app.
enum { LOW, HIGH, OUTPUT };
enum { MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_INTERNAL = 2, MALLOC_CAP_8BIT = 4 };
uint32_t millis();
void delay(unsigned ms);
void delayMicroseconds(unsigned us);
inline void pinMode(int, int) {}
void digitalWrite(int pin, int value);
inline void *heap_caps_aligned_alloc(size_t alignment, size_t size, unsigned)
{
    return aligned_alloc(alignment, size);
}

struct SerialPort {
    void begin(unsigned) {}
    void println(const char *s = "") { puts(s); }
    void print(const char *s) { fputs(s, stdout); }
    template <typename... Args> void printf(const char *fmt, Args... args) { ::printf(fmt, args...); }
};
extern SerialPort Serial;

struct EspChip {
    uint64_t getEfuseMac() const;
};
extern EspChip ESP;

struct I2cBus {
    void begin(int, int, unsigned) {}
    void beginTransmission(int addr);
    void write(uint8_t value);
    int endTransmission(bool stop = true);
    int requestFrom(int addr, int size);
    int read();

private:
    int address = 0;
    int written = -1;
    int reg = -1;
    int next = 0;
    int available = 0;
    uint8_t pcf_latch = 0xff;
    uint8_t response[5] = {};
};
extern I2cBus Wire;

struct Preferences {
    void begin(const char *, bool) {}
    bool isKey(const char *);
    size_t getBytes(const char *, void *dst, size_t n);
    size_t putBytes(const char *, const void *src, size_t n);
};

using esp_err_t = int;
using portMUX_TYPE = int;
enum { ESP_OK = 0, PORT_MUX_INITIALIZER_UNLOCKED = 0, WIFI_OFF, WIFI_STA, WIFI_SECOND_CHAN_NONE };
#define portMUX_INITIALIZER_UNLOCKED PORT_MUX_INITIALIZER_UNLOCKED
inline void portENTER_CRITICAL(portMUX_TYPE *) {}
inline void portEXIT_CRITICAL(portMUX_TYPE *) {}
struct WifiRadio {
    void mode(int) {}
    void disconnect(bool, bool) {}
};
extern WifiRadio WiFi;
inline esp_err_t esp_wifi_set_channel(int, int) { return ESP_OK; }
struct esp_now_recv_info_t {};
struct esp_now_peer_info_t {
    uint8_t peer_addr[6];
    uint8_t channel;
    bool encrypt;
};
using EspNowReceive = void (*)(const esp_now_recv_info_t *, const uint8_t *, int);
esp_err_t esp_now_init();
esp_err_t esp_now_deinit();
esp_err_t esp_now_register_recv_cb(EspNowReceive cb);
inline esp_err_t esp_now_add_peer(const esp_now_peer_info_t *) { return ESP_OK; }
esp_err_t esp_now_send(const uint8_t *, const uint8_t *data, size_t size);

using gpio_num_t = int;
enum { GPIO_NUM_NC = -1, LCD_CLK_SRC_DEFAULT = 0, LCD_COLOR_FMT_RGB565 };
struct esp_lcd_rgb_panel_config_t {
    int clk_src;
    struct {
        int pclk_hz, h_res, v_res;
        int hsync_pulse_width, hsync_back_porch, hsync_front_porch;
        int vsync_pulse_width, vsync_back_porch, vsync_front_porch;
        struct { bool pclk_active_neg; } flags;
    } timings;
    int data_width, in_color_format, out_color_format, num_fbs;
    int bounce_buffer_size_px, dma_burst_size;
    gpio_num_t hsync_gpio_num, vsync_gpio_num, de_gpio_num, pclk_gpio_num, disp_gpio_num;
    gpio_num_t data_gpio_nums[16];
    struct { bool fb_in_psram; } flags;
};
struct VirtualPanel;
using esp_lcd_panel_handle_t = VirtualPanel *;
esp_err_t esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *cfg, esp_lcd_panel_handle_t *panel);
inline esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t) { return ESP_OK; }
inline esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t) { return ESP_OK; }
esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int x1, int y1, int x2, int y2, const void *px);

enum { LEDC_LOW_SPEED_MODE, LEDC_TIMER_8_BIT, LEDC_TIMER_0, LEDC_AUTO_CLK, LEDC_CHANNEL_0 };
struct ledc_timer_config_t { int speed_mode, duty_resolution, timer_num, freq_hz, clk_cfg; };
struct ledc_channel_config_t { int gpio_num, speed_mode, channel, timer_sel, duty, hpoint; };
inline esp_err_t ledc_timer_config(const ledc_timer_config_t *) { return ESP_OK; }
esp_err_t ledc_channel_config(const ledc_channel_config_t *cfg);
esp_err_t ledc_set_duty(int, int, uint32_t duty);
esp_err_t ledc_update_duty(int, int);

struct VirtualCounter;
using pcnt_unit_handle_t = VirtualCounter *;
using pcnt_channel_handle_t = VirtualCounter *;
enum {
    PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
    PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE
};
struct pcnt_unit_config_t { int high_limit, low_limit; };
struct pcnt_glitch_filter_config_t { unsigned max_glitch_ns; };
struct pcnt_chan_config_t { int edge_gpio_num, level_gpio_num; };
esp_err_t pcnt_new_unit(const pcnt_unit_config_t *cfg, pcnt_unit_handle_t *unit);
inline esp_err_t pcnt_unit_set_glitch_filter(pcnt_unit_handle_t, const pcnt_glitch_filter_config_t *) { return ESP_OK; }
inline esp_err_t pcnt_new_channel(pcnt_unit_handle_t unit, const pcnt_chan_config_t *, pcnt_channel_handle_t *channel)
{
    *channel = unit;
    return ESP_OK;
}
inline esp_err_t pcnt_channel_set_edge_action(pcnt_channel_handle_t, int, int) { return ESP_OK; }
inline esp_err_t pcnt_channel_set_level_action(pcnt_channel_handle_t, int, int) { return ESP_OK; }
inline esp_err_t pcnt_unit_enable(pcnt_unit_handle_t) { return ESP_OK; }
inline esp_err_t pcnt_unit_start(pcnt_unit_handle_t) { return ESP_OK; }
esp_err_t pcnt_unit_get_count(pcnt_unit_handle_t unit, int *count);
esp_err_t pcnt_unit_clear_count(pcnt_unit_handle_t unit);
