#include "port.h"

/* Shared knob queue. Press edges are computed here so the firmware and the
 * emulator agree on short click vs long press. */

static int s_detents;
static bool s_down;
static uint32_t s_down_ms;
static bool s_long_sent;
static bool s_short;
static bool s_long;

void lr_port_add_detents(int n)
{
    s_detents += n;
}

int lr_port_take_detents(void)
{
    int n = s_detents;
    s_detents = 0;
    return n;
}

void lr_port_set_knob_down(bool down, uint32_t now_ms)
{
    if (s_down && !s_long_sent && now_ms - s_down_ms >= 450) {
        s_long_sent = true;
        s_long = true;
    }
    if (down && !s_down) {
        s_down = true;
        s_down_ms = now_ms;
        s_long_sent = false;
    } else if (!down && s_down) {
        s_down = false;
        if (!s_long_sent) s_short = true;
    }
}

bool lr_port_take_short_press(void)
{
    bool v = s_short;
    s_short = false;
    return v;
}

bool lr_port_take_long_press(void)
{
    bool v = s_long;
    s_long = false;
    return v;
}

#if defined(__GNUC__)
#define LR_WEAK __attribute__((weak))
#else
#define LR_WEAK
#endif

LR_WEAK void lr_port_haptic(int kind)
{
    (void)kind;
}

LR_WEAK void lr_port_set_brightness(int percent)
{
    (void)percent;
}

LR_WEAK bool lr_port_is_emulator(void)
{
    return false;
}

LR_WEAK const char *lr_port_device_name(void)
{
    return "LifeRing";
}

LR_WEAK uint32_t lr_port_device_id(void)
{
    return 0;
}

LR_WEAK bool lr_port_persist_read(void *dst, size_t n)
{
    (void)dst;
    (void)n;
    return false;
}

LR_WEAK void lr_port_persist_write(const void *src, size_t n)
{
    (void)src;
    (void)n;
}

LR_WEAK void lr_port_sync_enable(bool on)
{
    (void)on;
}

LR_WEAK void lr_port_sync_send(const void *pkt, size_t n)
{
    (void)pkt;
    (void)n;
}

LR_WEAK bool lr_port_sync_take(void *dst, size_t n)
{
    (void)dst;
    (void)n;
    return false;
}
