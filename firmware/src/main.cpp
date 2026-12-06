#ifdef LR_BOARD_EMULATOR
#include "virtual_esp32.h"
#else
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#endif
#include <string.h>

extern "C" {
#include "lvgl.h"
#include "port.h"
#include "ui.h"
}

#include "board.h"

static Preferences s_prefs;
static bool s_sync;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool s_pkt_ready;
static uint8_t s_pkt[256];
static size_t s_pkt_len;
static uint8_t s_broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static uint16_t *s_buf;

static uint32_t tick_cb(void)
{
    return millis();
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    board_blit(area->x1, area->y1, area->x2, area->y2, px);
    lv_display_flush_ready(disp);
}

static void pointer_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    int x = 0, y = 0;
    if (board_touch_read(&x, &y)) {
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void on_espnow(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    (void)info;
    if (len <= 0 || len > (int)sizeof s_pkt) return;
    portENTER_CRITICAL(&s_mux);
    memcpy(s_pkt, data, (size_t)len);
    s_pkt_len = (size_t)len;
    s_pkt_ready = true;
    portEXIT_CRITICAL(&s_mux);
}

extern "C" void lr_port_set_brightness(int percent)
{
    board_set_brightness(percent);
}

extern "C" const char *lr_port_device_name(void)
{
    return board_name();
}

extern "C" uint32_t lr_port_device_id(void)
{
    uint64_t mac = ESP.getEfuseMac();
    uint32_t id = (uint32_t)mac ^ (uint32_t)(mac >> 32);
    return id ? id : 1;
}

extern "C" bool lr_port_persist_read(void *dst, size_t n)
{
    if (!s_prefs.isKey("state")) return false;
    return s_prefs.getBytes("state", dst, n) == n;
}

extern "C" void lr_port_persist_write(const void *src, size_t n)
{
    s_prefs.putBytes("state", src, n);
}

extern "C" void lr_port_sync_enable(bool on)
{
    if (on == s_sync) return;
    s_sync = on;
    if (!on) {
        esp_now_deinit();
        WiFi.mode(WIFI_OFF);
        portENTER_CRITICAL(&s_mux);
        s_pkt_ready = false;
        portEXIT_CRITICAL(&s_mux);
        return;
    }
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, true);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    if (esp_now_init() != ESP_OK) {
        s_sync = false;
        return;
    }
    esp_now_register_recv_cb(on_espnow);
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, s_broadcast, 6);
    peer.channel = 1;
    peer.encrypt = false;
    esp_now_add_peer(&peer);
}

extern "C" void lr_port_sync_send(const void *pkt, size_t n)
{
    if (!s_sync || n == 0 || n > 250) return;
    esp_now_send(s_broadcast, (const uint8_t *)pkt, n);
}

extern "C" bool lr_port_sync_take(void *dst, size_t n)
{
    portENTER_CRITICAL(&s_mux);
    bool ready = s_pkt_ready && s_pkt_len == n;
    if (ready) {
        memcpy(dst, s_pkt, n);
        s_pkt_ready = false;
    }
    portEXIT_CRITICAL(&s_mux);
    return ready;
}

extern "C" void lr_port_haptic(int kind)
{
    /* Neither target board has a vibration motor. The hook is here so a buzzer
     * or LED pulse can be added without touching the UI. Kind is the strength
     * class from port.h (tick, confirm, warn, undo). */
    (void)kind;
}

void setup()
{
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("LifeRing");
    Serial.println(board_name());
    s_prefs.begin("lifering", false);
    bool panel = board_init();
    Serial.printf("display %s\n", panel ? "ok" : "init failed");
    Serial.print("i2c:");
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) Serial.printf(" 0x%02X", addr);
    }
    Serial.println();

    lv_init();
    lv_tick_set_cb(tick_cb);
    size_t bytes = 480 * 48 * 2;
    s_buf = (uint16_t *)heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_buf) s_buf = (uint16_t *)heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    lv_display_t *disp = lv_display_create(480, 480);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, s_buf, NULL, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, pointer_read);
    ui_init();
    Serial.println("ui ready");
}

void loop()
{
    int det = board_encoder_delta();
    if (det) lr_port_add_detents(det);
    lr_port_set_knob_down(board_button_down(), millis());
    lv_timer_handler();
    delay(5);
}
