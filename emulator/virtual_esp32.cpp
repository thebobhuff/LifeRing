#include "virtual_esp32.h"
#include "board.h"

#include <algorithm>
#include <cstring>
#include <emscripten.h>

void setup();
void loop();

SerialPort Serial;
EspChip ESP;
I2cBus Wire;
WifiRadio WiFi;

namespace {
constexpr int panel_size = 480;
uint32_t elapsed_ms;
uint32_t boot_ms;
unsigned boot_us;
uint32_t chip_id;
bool booted;
bool touch_online;
bool touch_down;
bool button_down;
int touch_x, touch_y;
bool frame_dirty;
uint32_t backlight;
EspNowReceive receive_packet;
uint8_t packet_buffer[250];

struct PanelCommands {
    bool selected, clock, data, awake, enabled;
    unsigned bits, word;
    uint8_t command, format;

    void write(int pin, bool high)
    {
        if (pin == LR_LCD_CS) {
            if (high && selected && bits == 9) {
                if (!(word & 0x100)) {
                    command = (uint8_t)word;
                    if (command == 0x11) awake = true;
                    if (command == 0x29) enabled = true;
                } else if (command == 0x3a) {
                    format = (uint8_t)word;
                }
            }
            selected = !high;
            bits = word = 0;
        } else if (pin == LR_LCD_SCK) {
            if (selected && high && !clock) {
                word = (word << 1) | data;
                bits++;
            }
            clock = high;
        } else if (pin == LR_LCD_SDA) {
            data = high;
        }
    }
} panel_commands;
}

struct VirtualPanel { uint16_t pixels[panel_size * panel_size]; };
struct VirtualCounter { int count, low, high; };
static VirtualPanel panel;
static VirtualCounter counter;

EM_JS(int, storage_has_state, (), {
    return Module.board.read() !== null;
});
EM_JS(size_t, storage_read, (void *dst, size_t size), {
    const bytes = Module.board.read();
    if (!bytes || bytes.length !== size) return 0;
    HEAPU8.set(bytes, dst);
    return size;
});
EM_JS(size_t, storage_write, (const void *src, size_t size), {
    return Module.board.write(HEAPU8.subarray(src, src + size)) ? size : 0;
});
EM_JS(int, radio_open, (), { return Module.board.radioOpen(); });
EM_JS(void, radio_close, (), { Module.board.radioClose(); });
EM_JS(void, radio_send, (const uint8_t *data, size_t size), {
    Module.board.radioSend(HEAPU8.slice(data, data + size));
});

uint32_t millis() { return boot_ms + elapsed_ms; }
void delay(unsigned ms) { if (!booted) boot_ms += ms; }
void delayMicroseconds(unsigned us)
{
    if (booted) return;
    boot_us += us;
    boot_ms += boot_us / 1000;
    boot_us %= 1000;
}
void digitalWrite(int pin, int value) { panel_commands.write(pin, value != LOW); }
uint64_t EspChip::getEfuseMac() const { return chip_id; }

void I2cBus::beginTransmission(int addr)
{
    address = addr;
    written = -1;
}
void I2cBus::write(uint8_t value) { written = value; }
int I2cBus::endTransmission(bool)
{
    if (address == LR_TOUCH_ADDR && touch_online) {
        if (written >= 0) reg = written;
        return 0;
    }
#if LR_HAS_PCF8574
    if (address == LR_PCF_ADDR) {
        if (written >= 0) pcf_latch = (uint8_t)written;
        return 0;
    }
#endif
    return 2;
}
int I2cBus::requestFrom(int addr, int size)
{
    next = available = 0;
    if (addr == LR_TOUCH_ADDR && touch_online && reg == 0x02 && size == 5) {
        response[0] = touch_down;
        response[1] = (uint8_t)(touch_x >> 8);
        response[2] = (uint8_t)touch_x;
        response[3] = (uint8_t)(touch_y >> 8);
        response[4] = (uint8_t)touch_y;
        available = size;
    }
#if LR_HAS_PCF8574
    if (addr == LR_PCF_ADDR && size == 1) {
        response[0] = button_down ? pcf_latch & ~(1 << LR_PCF_ENC_BTN) : pcf_latch;
        available = size;
    }
#endif
    return available;
}
int I2cBus::read() { return next < available ? response[next++] : -1; }

bool Preferences::isKey(const char *) { return storage_has_state(); }
size_t Preferences::getBytes(const char *, void *dst, size_t n) { return storage_read(dst, n); }
size_t Preferences::putBytes(const char *, const void *src, size_t n) { return storage_write(src, n); }

esp_err_t esp_now_init() { return radio_open() ? ESP_OK : -1; }
esp_err_t esp_now_deinit()
{
    receive_packet = nullptr;
    radio_close();
    return ESP_OK;
}
esp_err_t esp_now_register_recv_cb(EspNowReceive cb)
{
    receive_packet = cb;
    return ESP_OK;
}
esp_err_t esp_now_send(const uint8_t *, const uint8_t *data, size_t size)
{
    radio_send(data, size);
    return ESP_OK;
}

esp_err_t esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *cfg, esp_lcd_panel_handle_t *handle)
{
    if (cfg->timings.h_res != panel_size || cfg->timings.v_res != panel_size ||
        cfg->data_width != 16 || cfg->out_color_format != LCD_COLOR_FMT_RGB565 ||
        !panel_commands.awake || !panel_commands.enabled ||
        (panel_commands.format != 0x60 && panel_commands.format != 0x66)) return -1;
    *handle = &panel;
    return ESP_OK;
}
esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t handle, int x1, int y1, int x2, int y2, const void *px)
{
    if (x1 < 0 || y1 < 0 || x2 > panel_size || y2 > panel_size || x1 >= x2 || y1 >= y2) return -1;
    size_t width = (size_t)(x2 - x1);
    auto source = static_cast<const uint16_t *>(px);
    for (int y = y1; y < y2; y++, source += width) {
        memcpy(handle->pixels + y * panel_size + x1, source, width * sizeof *source);
    }
    frame_dirty = true;
    return ESP_OK;
}

esp_err_t ledc_channel_config(const ledc_channel_config_t *cfg)
{
    backlight = cfg->duty;
    return ESP_OK;
}
esp_err_t ledc_set_duty(int, int, uint32_t duty)
{
    backlight = duty;
    return ESP_OK;
}
esp_err_t ledc_update_duty(int, int) { return ESP_OK; }

esp_err_t pcnt_new_unit(const pcnt_unit_config_t *cfg, pcnt_unit_handle_t *unit)
{
    counter = {0, cfg->low_limit, cfg->high_limit};
    *unit = &counter;
    return ESP_OK;
}
esp_err_t pcnt_unit_get_count(pcnt_unit_handle_t unit, int *count)
{
    *count = unit->count;
    return ESP_OK;
}
esp_err_t pcnt_unit_clear_count(pcnt_unit_handle_t unit)
{
    unit->count = 0;
    return ESP_OK;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void lr_emulator_boot(uint32_t id, bool touch_available)
{
    chip_id = id;
    touch_online = touch_available;
    setup();
    booted = true;
}
EMSCRIPTEN_KEEPALIVE void lr_emulator_step(uint32_t now)
{
    elapsed_ms = now;
    loop();
}
EMSCRIPTEN_KEEPALIVE const uint16_t *lr_emulator_frame()
{
    if (!frame_dirty) return nullptr;
    frame_dirty = false;
    return panel.pixels;
}
EMSCRIPTEN_KEEPALIVE uint32_t lr_emulator_backlight() { return backlight; }
EMSCRIPTEN_KEEPALIVE void lr_emulator_turn(int count)
{
    counter.count += std::clamp(count, -100, 100);
    if (counter.count >= counter.high || counter.count <= counter.low) counter.count = 0;
}
EMSCRIPTEN_KEEPALIVE void lr_emulator_button(bool down) { button_down = down; }
EMSCRIPTEN_KEEPALIVE void lr_emulator_touch(int x, int y, bool down)
{
    touch_x = std::clamp(x, 0, panel_size - 1);
    touch_y = std::clamp(y, 0, panel_size - 1);
    touch_down = down;
}
EMSCRIPTEN_KEEPALIVE uint8_t *lr_emulator_packet() { return packet_buffer; }
EMSCRIPTEN_KEEPALIVE void lr_emulator_receive(int size)
{
    if (receive_packet && size > 0 && size <= (int)sizeof packet_buffer) {
        const esp_now_recv_info_t info = {};
        receive_packet(&info, packet_buffer, size);
    }
}
}
