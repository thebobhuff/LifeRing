#ifndef LIFERING_PORT_H
#define LIFERING_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Hardware / emulator boundary. The UI calls these. Desktop, browser and
 * the ESP32 each provide the strong versions they care about. Weak defaults
 * in port_input.c keep a new port building before the device pieces exist. */

enum {
    LR_HAPT_TICK = 1,
    LR_HAPT_CONFIRM,
    LR_HAPT_WARN,
    LR_HAPT_UNDO
};

void lr_port_add_detents(int n);
int lr_port_take_detents(void);
void lr_port_set_knob_down(bool down, uint32_t now_ms);
bool lr_port_take_short_press(void);
bool lr_port_take_long_press(void);

void lr_port_haptic(int kind);
void lr_port_set_brightness(int percent);

bool lr_port_is_emulator(void);
const char *lr_port_device_name(void);
uint32_t lr_port_device_id(void);

bool lr_port_persist_read(void *dst, size_t n);
void lr_port_persist_write(const void *src, size_t n);

void lr_port_sync_enable(bool on);
void lr_port_sync_send(const void *pkt, size_t n);
bool lr_port_sync_take(void *dst, size_t n);

#endif
