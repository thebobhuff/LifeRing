#ifndef LIFERING_UI_PRIV_H
#define LIFERING_UI_PRIV_H

#include "lvgl.h"
#include "model.h"
#include "port.h"

#define COL_BG 0x090814
#define COL_INK 0xF6F3EC
#define COL_MUTED 0xA8B0C8
#define COL_PANEL 0x16182B
#define COL_PANEL_HI 0x262C4E
#define COL_LINE 0x3E4668
#define COL_GAIN 0x3DDC97
#define COL_LOSS 0xFF5C5C
#define COL_GOLD 0xE6B450
#define COL_CYAN 0x4CC9F0
#define COL_VIOLET 0xA78BFA
#define COL_ROSE 0xFF5C7A
#define COL_AMBER 0xFBBF24

enum {
    UI_SPLASH = 0,
    UI_ARENA,
    UI_ATTACK,
    UI_SHEET,
    UI_CMDR,
    UI_MENU,
    UI_LOG,
    UI_DICE,
    UI_NAME,
    UI_COLOR,
    UI_COUNT
};

typedef struct {
    lv_obj_t *(*create)(void);
    void (*enter)(void);
    void (*refresh)(void);
    void (*knob)(int step);
    void (*press)(void);
    void (*back)(void);
} ui_ops_t;

extern lr_game_t g_game;
extern const lv_font_t font_dial;
extern const lv_font_t font_dial_112;
extern const lv_font_t font_dial_80;

void ui_goto(int id);
int ui_screen(void);
void ui_refresh(void);
void ui_note_change(int haptic);
void ui_confirm(const char *title, const char *body, void (*yes)(void));
bool ui_modal_up(void);

lv_obj_t *ui_screen_new(void);
lv_obj_t *ui_magic_bg_add(lv_obj_t *screen);
lv_obj_t *ui_header(lv_obj_t *screen, const char *title, uint32_t title_color, lv_event_cb_t back_cb);
lv_obj_t *ui_column(lv_obj_t *screen);
lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color);
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user);
lv_obj_t *ui_icon_button(lv_obj_t *parent, const char *icon, const char *text, const char *val,
                         uint32_t accent, lv_event_cb_t cb, void *user);
void ui_button_text(lv_obj_t *btn, const char *text);
void ui_style_press(lv_obj_t *obj);

void ui_bind_arena(ui_ops_t *ops);
void ui_bind_attack(ui_ops_t *ops);
void ui_bind_sheet(ui_ops_t *ops);
void ui_bind_cmdr(ui_ops_t *ops);
void ui_bind_menu(ui_ops_t *ops);
void ui_bind_log(ui_ops_t *ops);
void ui_bind_dice(ui_ops_t *ops);
void ui_bind_name(ui_ops_t *ops);
void ui_bind_color(ui_ops_t *ops);

void ui_attack_open(int from, int to);
void ui_attack_preset(int from, int to, int kind, int amount, int slot);
void ui_sheet_open(int player);
void ui_cmdr_open(int player);
void ui_name_open(int player);
void ui_color_open(int player);
void ui_arena_invalidate(void);

#endif
