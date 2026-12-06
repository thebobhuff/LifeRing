#ifndef LIFERING_UI_H
#define LIFERING_UI_H

/* Shared LifeRing interface. Call after lv_init() and after a display exists.
 * ui_set_demo() before ui_init() skips the splash and opens a canned table,
 * which is how the emulator grabs screenshots. */

void ui_set_demo(const char *name);
void ui_init(void);
void ui_shortcut(int key);

#endif
