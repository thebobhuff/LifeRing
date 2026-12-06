#include "ui_priv.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

lr_game_t g_game;

static ui_ops_t s_ops[UI_COUNT];
static lv_obj_t *s_scr[UI_COUNT];
static lv_obj_t *s_magic_bg[UI_COUNT];
static int s_cur = -1;
static const char *s_demo;
static lr_knob_t s_knob;
static bool s_persist;
static bool s_sync;
static uint32_t s_persist_at;
static uint32_t s_sync_at;

static lv_obj_t *s_modal;
static lv_obj_t *s_modal_title;
static lv_obj_t *s_modal_body;
static lv_obj_t *s_modal_no;
static lv_obj_t *s_modal_yes;
static void (*s_modal_yes_cb)(void);
static int s_modal_choice;

static lv_style_transition_dsc_t s_trans;
static const lv_style_prop_t s_trans_props[] = {
    LV_STYLE_BG_COLOR,
    LV_STYLE_BG_OPA,
    LV_STYLE_TRANSFORM_SCALE_X,
    LV_STYLE_TRANSFORM_SCALE_Y,
    LV_STYLE_OPA,
    LV_STYLE_TEXT_COLOR,
    0};

static void style_init(void)
{
    static bool ready;
    if (ready) return;
    ready = true;
    lv_style_transition_dsc_init(&s_trans, s_trans_props, lv_anim_path_ease_out, 140, 0, NULL);
}

static void magic_bg_draw_cb(lv_event_t *e);
static void magic_bg_tick(lv_timer_t *t);

lv_obj_t *ui_magic_bg_add(lv_obj_t *screen)
{
    lv_obj_t *bg = lv_obj_create(screen);
    lv_obj_remove_style_all(bg);
    lv_obj_set_size(bg, 480, 480);
    lv_obj_set_pos(bg, 0, 0);
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(bg, magic_bg_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_move_background(bg);
    for (int i = 0; i < UI_COUNT; i++) {
        if (s_scr[i] == screen) s_magic_bg[i] = bg;
    }
    if (s_cur >= 0 && s_cur < UI_COUNT && (!s_scr[s_cur] || s_scr[s_cur] == screen)) {
        s_magic_bg[s_cur] = bg;
    }
    return bg;
}

lv_obj_t *ui_screen_new(void)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_remove_style_all(s);
    lv_obj_set_style_bg_color(s, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(s, true, 0);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    return s;
}

lv_obj_t *ui_header(lv_obj_t *screen, const char *title, uint32_t title_color, lv_event_cb_t back_cb)
{
    lv_obj_t *bar = lv_obj_create(screen);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, 256, 40);
    lv_obj_set_pos(bar, (480 - 256) / 2, 26);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(bar, 10, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back = lv_button_create(bar);
    lv_obj_remove_style_all(back);
    lv_obj_set_size(back, 84, 34);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x27204A), 0);
    lv_obj_set_style_bg_opa(back, 235, 0);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x3D3273), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(back, 1, 0);
    lv_obj_set_style_border_color(back, lv_color_hex(COL_VIOLET), 0);
    lv_obj_set_style_border_opa(back, 190, 0);
    lv_obj_set_style_radius(back, 17, 0);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    ui_style_press(back);
    lv_obj_t *bl = ui_label(back, LV_SYMBOL_LEFT " Back", &lv_font_montserrat_14, COL_INK);
    lv_obj_center(bl);
    if (back_cb) lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *tl = ui_label(bar, title ? title : "", &lv_font_montserrat_20, title_color ? title_color : COL_INK);
    lv_obj_set_flex_grow(tl, 1);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_LEFT, 0);
    return tl;
}

lv_obj_t *ui_column(lv_obj_t *screen)
{
    lv_obj_t *c = lv_obj_create(screen);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, 280, 360);
    lv_obj_set_pos(c, (480 - 280) / 2, 64);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 8, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text ? text : "");
    lv_obj_set_style_text_font(l, font ? font : LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

void ui_style_press(lv_obj_t *obj)
{
    lv_obj_set_style_transform_pivot_x(obj, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(obj, LV_PCT(50), 0);
    lv_obj_set_style_transition(obj, &s_trans, 0);
    lv_obj_set_style_transform_scale(obj, 230, LV_STATE_PRESSED);
}

lv_obj_t *ui_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_PCT(100), 46);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_PANEL), 0);
    lv_obj_set_style_bg_opa(b, 228, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(COL_LINE), 0);
    lv_obj_set_style_border_opa(b, 120, 0);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    ui_style_press(b);
    lv_obj_t *l = ui_label(b, text, &lv_font_montserrat_18, COL_INK);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

lv_obj_t *ui_icon_button(lv_obj_t *parent, const char *icon, const char *text, const char *val,
                         uint32_t accent, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_PCT(100), 46);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_PANEL), 0);
    lv_obj_set_style_bg_opa(b, 224, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(accent), 0);
    lv_obj_set_style_border_opa(b, 125, 0);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_style_pad_left(b, 8, 0);
    lv_obj_set_style_pad_right(b, 10, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 10, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    ui_style_press(b);

    lv_obj_t *badge = lv_obj_create(b);
    lv_obj_remove_style_all(badge);
    lv_obj_set_size(badge, 30, 30);
    lv_obj_set_style_radius(badge, 10, 0);
    lv_obj_set_style_bg_color(badge, lv_color_hex(accent), 0);
    lv_obj_set_style_bg_opa(badge, 56, 0);
    lv_obj_set_style_border_width(badge, 1, 0);
    lv_obj_set_style_border_color(badge, lv_color_hex(accent), 0);
    lv_obj_set_style_border_opa(badge, 140, 0);
    lv_obj_remove_flag(badge, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *il = ui_label(badge, icon ? icon : LV_SYMBOL_BULLET, &lv_font_montserrat_16, accent);
    lv_obj_center(il);

    lv_obj_t *tl = ui_label(b, text ? text : "", &lv_font_montserrat_16, COL_INK);
    lv_obj_set_flex_grow(tl, 1);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_CLIP);

    if (val && val[0]) {
        lv_obj_t *vl = ui_label(b, val, &lv_font_montserrat_14, accent);
        lv_obj_set_style_bg_color(vl, lv_color_hex(accent), 0);
        lv_obj_set_style_bg_opa(vl, 36, 0);
        lv_obj_set_style_radius(vl, 10, 0);
        lv_obj_set_style_pad_hor(vl, 8, 0);
        lv_obj_set_style_pad_ver(vl, 3, 0);
    }

    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

void ui_button_text(lv_obj_t *btn, const char *text)
{
    lv_obj_t *l = lv_obj_get_child(btn, 0);
    if (l) lv_label_set_text(l, text);
}

static void modal_style_choice(void)
{
    lv_obj_set_style_bg_color(s_modal_no, lv_color_hex(s_modal_choice == 0 ? COL_PANEL_HI : COL_PANEL), 0);
    lv_obj_set_style_bg_color(s_modal_yes, lv_color_hex(s_modal_choice == 1 ? 0x2F6B45 : COL_PANEL), 0);
}

static void modal_no_cb(lv_event_t *e)
{
    (void)e;
    lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
}

static void modal_yes_cb(lv_event_t *e)
{
    (void)e;
    void (*fn)(void) = s_modal_yes_cb;
    lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
    if (fn) fn();
}

static void modal_create(void)
{
    s_modal = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_modal);
    lv_obj_set_size(s_modal, 480, 480);
    lv_obj_set_style_bg_color(s_modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_modal, 160, 0);
    lv_obj_add_flag(s_modal, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_modal, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(s_modal);
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, 260, 210);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(COL_PANEL), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(panel, 24, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(panel, 16, 0);
    lv_obj_set_style_pad_row(panel, 10, 0);

    s_modal_title = ui_label(panel, "", &lv_font_montserrat_22, COL_INK);
    s_modal_body = ui_label(panel, "", &lv_font_montserrat_16, COL_MUTED);
    lv_obj_set_width(s_modal_body, 228);
    lv_label_set_long_mode(s_modal_body, LV_LABEL_LONG_WRAP);

    lv_obj_t *row = lv_obj_create(panel);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, 228, 48);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    s_modal_no = ui_button(row, "No", modal_no_cb, NULL);
    s_modal_yes = ui_button(row, "Yes", modal_yes_cb, NULL);
    lv_obj_set_width(s_modal_no, 100);
    lv_obj_set_width(s_modal_yes, 100);
}

void ui_confirm(const char *title, const char *body, void (*yes)(void))
{
    s_modal_yes_cb = yes;
    s_modal_choice = 1;
    lv_label_set_text(s_modal_title, title);
    lv_label_set_text(s_modal_body, body);
    modal_style_choice();
    lv_obj_remove_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_modal);
}

bool ui_modal_up(void)
{
    return s_modal && !lv_obj_has_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
}

static void close_modal(void)
{
    if (s_modal) lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
}

static void splash_stop(void);

void ui_goto(int id)
{
    if (id < 0 || id >= UI_COUNT || !s_ops[id].create) return;
    if (s_cur == UI_SPLASH && id != UI_SPLASH) splash_stop();
    if (!s_scr[id]) s_scr[id] = s_ops[id].create();
    s_cur = id;
    lv_screen_load_anim(s_scr[id], LV_SCR_LOAD_ANIM_FADE_IN, 220, 0, false);
    if (s_ops[id].enter) s_ops[id].enter();
}

int ui_screen(void)
{
    return s_cur;
}

void ui_refresh(void)
{
    if (s_cur >= 0 && s_ops[s_cur].refresh) s_ops[s_cur].refresh();
}

void ui_note_change(int haptic)
{
    s_persist = true;
    s_persist_at = lv_tick_get() + 600;
    if (g_game.sync_on) {
        s_sync = true;
        s_sync_at = lv_tick_get() + 70;
    }
    if (haptic) lr_port_haptic(haptic);
    ui_refresh();
}

static void do_persist(void)
{
    lr_store_t store;
    lr_store_write(&g_game, &store);
    lr_port_persist_write(&store, sizeof store);
    lr_port_set_brightness(g_game.brightness);
}

static void do_sync(void)
{
    if (!g_game.sync_on) return;
    if (g_game.seq < 65535) g_game.seq++;
    else g_game.seq = 1;
    lr_sync_pkt_t pkt;
    lr_sync_write(&g_game, &pkt);
    lr_port_sync_send(&pkt, sizeof pkt);
}

static void apply_incoming(void)
{
    lr_sync_pkt_t pkt;
    if (!lr_port_sync_take(&pkt, sizeof pkt)) return;
    uint32_t now = lv_tick_get();
    if (!lr_sync_read(&g_game, &pkt, now)) return;
    s_persist = true;
    s_persist_at = now + 600;
    ui_arena_invalidate();
    ui_refresh();
}

#define SPLASH_DURATION_MS 2900U
#define SPLASH_CX 240
#define SPLASH_CY 240
#define SPLASH_LOGO_Y 196
#define SPLASH_PI 3.14159265f

typedef struct {
    float angle_deg;
    float radius;
    float drift_r;
    float orbit_dps;
    float size;
    float freq;
    float phase;
    uint32_t color;
} splash_sparkle_t;

static const splash_sparkle_t s_sparkles[] = {
    {  18.0f, 198.0f,  10.0f,  26.0f,  9.5f, 3.2f, 0.2f, 0xFFF8DC },
    {  52.0f, 148.0f,  14.0f, -34.0f,  8.0f, 4.1f, 1.1f, 0xFFE08A },
    {  88.0f, 206.0f,   8.0f,  20.0f,  7.5f, 3.7f, 2.3f, 0x3DDC97 },
    { 124.0f, 134.0f,  16.0f, -42.0f, 10.5f, 2.9f, 0.7f, 0x4CC9F0 },
    { 156.0f, 188.0f,  12.0f,  30.0f,  8.5f, 4.4f, 1.8f, 0xFFF8DC },
    { 194.0f, 152.0f,  14.0f, -28.0f,  9.0f, 3.5f, 2.9f, 0xFF8FA3 },
    { 228.0f, 204.0f,  10.0f,  24.0f, 11.0f, 3.1f, 0.4f, 0xFFE08A },
    { 262.0f, 138.0f,  12.0f, -38.0f,  8.0f, 4.6f, 1.5f, 0xFFF8DC },
    { 298.0f, 194.0f,  12.0f,  32.0f,  9.5f, 3.3f, 2.6f, 0x4CC9F0 },
    { 334.0f, 158.0f,  15.0f, -30.0f,  8.5f, 3.9f, 0.9f, 0x3DDC97 },
    {  34.0f, 104.0f,  18.0f,  48.0f,  6.5f, 5.0f, 2.1f, 0xFFE08A },
    { 108.0f, 112.0f,  16.0f, -46.0f,  7.0f, 4.8f, 0.3f, 0xFFF8DC },
    { 176.0f,  96.0f,  20.0f,  52.0f,  6.5f, 5.2f, 1.4f, 0xFF8FA3 },
    { 246.0f, 108.0f,  18.0f, -44.0f,  7.5f, 4.5f, 2.7f, 0xFFE08A },
    { 312.0f, 102.0f,  16.0f,  46.0f,  6.5f, 5.1f, 1.9f, 0xFFF8DC },
    {  70.0f, 174.0f,  10.0f, -22.0f,  6.0f, 4.3f, 0.6f, 0xA78BFA },
    { 142.0f, 214.0f,   8.0f,  18.0f,  7.0f, 3.6f, 2.0f, 0xFFE08A },
    { 212.0f, 178.0f,  12.0f, -26.0f,  6.5f, 4.2f, 1.2f, 0x3DDC97 },
    { 280.0f, 214.0f,   8.0f,  22.0f,  7.5f, 3.8f, 2.8f, 0xFFF8DC },
    { 350.0f, 176.0f,  10.0f, -24.0f,  6.0f, 4.0f, 0.1f, 0xFF8FA3 }
};

static lv_obj_t *s_splash_fx;
static lv_obj_t *s_splash_title;
static lv_obj_t *s_splash_sub;
static lv_timer_t *s_splash_timer;
static uint32_t s_splash_t0;
static uint32_t s_splash_elapsed;

static float splash_clamp01(float v)
{
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static float splash_ease_out3(float t)
{
    float u = 1.0f - splash_clamp01(t);
    return 1.0f - u * u * u;
}

static float splash_ease_out_back(float t)
{
    float u = splash_clamp01(t) - 1.0f;
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

static float splash_norm_deg(float d)
{
    d = fmodf(d, 360.0f);
    if (d < 0.0f) d += 360.0f;
    return d;
}

static void splash_draw_circle(lv_layer_t *layer, float cx, float cy, float r, uint32_t hex, lv_opa_t opa)
{
    if (r < 0.8f || opa < 4) return;
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.bg_color = lv_color_hex(hex);
    dsc.bg_opa = opa;
    int32_t ri = (int32_t)lroundf(r);
    int32_t xi = (int32_t)lroundf(cx);
    int32_t yi = (int32_t)lroundf(cy);
    lv_area_t area = { xi - ri, yi - ri, xi + ri, yi + ri };
    lv_draw_rect(layer, &dsc, &area);
}

static void splash_draw_star(lv_layer_t *layer, float cx, float cy, float r, float rot_rad, uint32_t hex, lv_opa_t opa)
{
    if (r < 1.5f || opa < 6) return;
    float c = cosf(rot_rad);
    float s = sinf(rot_rad);
    float w = r * 0.24f;
    if (w < 0.9f) w = 0.9f;

    lv_draw_triangle_dsc_t tdsc;
    lv_draw_triangle_dsc_init(&tdsc);
    tdsc.bg_color = lv_color_hex(hex);
    tdsc.bg_opa = opa;

    /* Four slender diamond rays forming a 4-point sparkle */
    for (int i = 0; i < 4; i++) {
        float a = rot_rad + i * (SPLASH_PI * 0.5f);
        float ca = cosf(a), sa = sinf(a);
        float px = -sa, py = ca;
        tdsc.p[0].x = (lv_value_precise_t)(cx + ca * r);
        tdsc.p[0].y = (lv_value_precise_t)(cy + sa * r);
        tdsc.p[1].x = (lv_value_precise_t)(cx + px * w);
        tdsc.p[1].y = (lv_value_precise_t)(cy + py * w);
        tdsc.p[2].x = (lv_value_precise_t)(cx - px * w);
        tdsc.p[2].y = (lv_value_precise_t)(cy - py * w);
        lv_draw_triangle(layer, &tdsc);
    }

    /* Bright warm-white core */
    (void)c;
    (void)s;
    splash_draw_circle(layer, cx, cy, r * 0.24f, 0xFFFFFF, opa);
}

static void splash_draw_swirl(lv_layer_t *layer, int32_t cx, int32_t cy,
                              float radius, float head_deg, float span_deg,
                              float max_w, int dir, uint32_t color, lv_opa_t opa)
{
    if (span_deg < 4.0f || radius < 8.0f || opa < 6) return;
    const int segs = 8;
    float seg_span = span_deg / (float)segs;

    lv_draw_arc_dsc_t adsc;
    lv_draw_arc_dsc_init(&adsc);
    adsc.center.x = cx;
    adsc.center.y = cy;
    adsc.radius = (uint16_t)lroundf(radius);
    adsc.color = lv_color_hex(color);
    adsc.rounded = 1;

    for (int i = 0; i < segs; i++) {
        float frac = (float)(i + 1) / (float)segs;
        float t0 = (float)i * seg_span;
        float t1 = (float)(i + 1) * seg_span + 1.5f;
        float a0, a1;
        if (dir >= 0) {
            /* Tail trails behind head_deg in CCW direction */
            a0 = head_deg - span_deg + t0;
            a1 = head_deg - span_deg + t1;
        } else {
            /* CCW swirl: tail trails behind head_deg in CW direction */
            a0 = head_deg + span_deg - t1;
            a1 = head_deg + span_deg - t0;
        }
        adsc.start_angle = splash_norm_deg(a0);
        adsc.end_angle = splash_norm_deg(a1);
        int32_t w = (int32_t)lroundf(1.2f + (max_w - 1.2f) * frac * frac);
        if (w < 1) w = 1;
        adsc.width = w;
        adsc.opa = (lv_opa_t)lroundf((float)opa * (0.10f + 0.90f * frac * frac));
        lv_draw_arc(layer, &adsc);
    }

    /* Luminous comet head */
    float hrad = head_deg * (SPLASH_PI / 180.0f);
    float hx = (float)cx + cosf(hrad) * radius;
    float hy = (float)cy + sinf(hrad) * radius;
    splash_draw_circle(layer, hx, hy, max_w * 0.78f, color, (lv_opa_t)(opa * 3 / 4));
    splash_draw_circle(layer, hx, hy, max_w * 0.42f, 0xFFFDF0, opa);
}

static void splash_draw_logo(lv_layer_t *layer, float cx, float cy, float scale, float rot_deg, lv_opa_t opa)
{
    if (scale <= 0.02f || opa < 6) return;

    /* 1. Recessed dark circular medallion backing */
    splash_draw_circle(layer, cx, cy, 66.0f * scale, 0x0E111A, (lv_opa_t)((opa * 225) / 255));
    splash_draw_circle(layer, cx, cy, 52.0f * scale, 0x1A1520, (lv_opa_t)((opa * 200) / 255));

    /* 2. Sculpted outer golden LifeRing bezel */
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.center.x = (int32_t)lroundf(cx);
    ring.center.y = (int32_t)lroundf(cy);
    ring.start_angle = 0;
    ring.end_angle = 360;
    ring.rounded = 0;

    /* Warm dark-gold shadow edge */
    ring.radius = (uint16_t)lroundf(68.0f * scale);
    ring.width = (int32_t)lroundf(13.0f * scale);
    if (ring.width < 2) ring.width = 2;
    ring.color = lv_color_hex(0x8A5A19);
    ring.opa = opa;
    lv_draw_arc(layer, &ring);

    /* Primary brushed gold band */
    ring.radius = (uint16_t)lroundf(66.5f * scale);
    ring.width = (int32_t)lroundf(9.0f * scale);
    if (ring.width < 2) ring.width = 2;
    ring.color = lv_color_hex(COL_GOLD);
    lv_draw_arc(layer, &ring);

    /* Bright specular sheen along upper-left rim */
    ring.radius = (uint16_t)lroundf(66.5f * scale);
    ring.width = (int32_t)lroundf(3.5f * scale);
    if (ring.width < 1) ring.width = 1;
    ring.start_angle = splash_norm_deg(200.0f + rot_deg);
    ring.end_angle = splash_norm_deg(318.0f + rot_deg);
    ring.color = lv_color_hex(0xFFF3C4);
    ring.rounded = 1;
    ring.opa = (lv_opa_t)((opa * 230) / 255);
    lv_draw_arc(layer, &ring);

    /* Secondary subtle bottom-right rim reflection */
    ring.start_angle = splash_norm_deg(24.0f + rot_deg);
    ring.end_angle = splash_norm_deg(112.0f + rot_deg);
    ring.color = lv_color_hex(0xFFE08A);
    ring.opa = (lv_opa_t)((opa * 140) / 255);
    lv_draw_arc(layer, &ring);

    /* Inner filigree ring */
    ring.radius = (uint16_t)lroundf(51.0f * scale);
    ring.width = (int32_t)lroundf(2.0f * scale);
    if (ring.width < 1) ring.width = 1;
    ring.start_angle = 0;
    ring.end_angle = 360;
    ring.color = lv_color_hex(0xC9963B);
    ring.opa = (lv_opa_t)((opa * 170) / 255);
    lv_draw_arc(layer, &ring);

    /* 3. Precision rotary dial notches (12 ticks, 4 cardinal gold pips) */
    lv_draw_line_dsc_t tick;
    lv_draw_line_dsc_init(&tick);
    tick.round_start = 1;
    tick.round_end = 1;
    for (int i = 0; i < 12; i++) {
        float deg = i * 30.0f + rot_deg;
        float rad = deg * (SPLASH_PI / 180.0f);
        float ca = cosf(rad), sa = sinf(rad);
        bool cardinal = (i % 3) == 0;
        if (cardinal) {
            float gx = cx + ca * 62.0f * scale;
            float gy = cy + sa * 62.0f * scale;
            splash_draw_circle(layer, gx, gy, 3.2f * scale, 0xFFF5D1, opa);
        } else {
            tick.p1.x = (lv_value_precise_t)(cx + ca * 56.0f * scale);
            tick.p1.y = (lv_value_precise_t)(cy + sa * 56.0f * scale);
            tick.p2.x = (lv_value_precise_t)(cx + ca * 61.0f * scale);
            tick.p2.y = (lv_value_precise_t)(cy + sa * 61.0f * scale);
            tick.width = 2;
            tick.color = lv_color_hex(0x52360E);
            tick.opa = (lv_opa_t)((opa * 180) / 255);
            lv_draw_line(layer, &tick);
        }
    }

    /* 4. Centerpiece: Faceted Crimson-Gold Life Heart Emblem */
    float hy = cy + 2.0f * scale;
    float s = scale;
    /* Soft ruby glow behind heart */
    splash_draw_circle(layer, cx, hy - 2.0f * s, 32.0f * s, 0xFF4D6D, (lv_opa_t)((opa * 48) / 255));

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.bg_opa = opa;

    /* Upper-left lobe facet (brightest crimson-rose) */
    tri.bg_color = lv_color_hex(0xFF6B84);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx - 17.0f * s);
    tri.p[1].y = (lv_value_precise_t)(hy - 26.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx - 31.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 7.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Upper-left inner fill */
    tri.bg_color = lv_color_hex(0xF04465);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx - 31.0f * s);
    tri.p[1].y = (lv_value_precise_t)(hy - 7.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx);
    tri.p[2].y = (lv_value_precise_t)(hy + 5.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Upper-right lobe facet (rich ruby) */
    tri.bg_color = lv_color_hex(0xE03657);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx + 17.0f * s);
    tri.p[1].y = (lv_value_precise_t)(hy - 26.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx + 31.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 7.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Upper-right inner fill */
    tri.bg_color = lv_color_hex(0xC92647);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx + 31.0f * s);
    tri.p[1].y = (lv_value_precise_t)(hy - 7.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx);
    tri.p[2].y = (lv_value_precise_t)(hy + 5.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Lower-left facet (spine from hy-7 to hy+31 so LVGL vertical-edge triangle fills cleanly) */
    tri.bg_color = lv_color_hex(0xD62E50);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 7.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx);
    tri.p[1].y = (lv_value_precise_t)(hy + 31.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx - 31.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 7.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Lower-right facet (deepest crimson) */
    tri.bg_color = lv_color_hex(0x9E1935);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 7.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx);
    tri.p[1].y = (lv_value_precise_t)(hy + 31.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx + 31.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 7.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Central luminous diamond facet for extra jewel depth */
    tri.bg_color = lv_color_hex(0xF54B6E);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx);
    tri.p[1].y = (lv_value_precise_t)(hy + 12.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx - 15.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 5.0f * s);
    lv_draw_triangle(layer, &tri);

    tri.bg_color = lv_color_hex(0xC92647);
    tri.p[0].x = (lv_value_precise_t)(cx);
    tri.p[0].y = (lv_value_precise_t)(hy - 12.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx);
    tri.p[1].y = (lv_value_precise_t)(hy + 12.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx + 15.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 5.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Golden specular gem highlight on upper-left facet */
    tri.bg_color = lv_color_hex(0xFFE6EC);
    tri.bg_opa = (lv_opa_t)((opa * 210) / 255);
    tri.p[0].x = (lv_value_precise_t)(cx - 14.0f * s);
    tri.p[0].y = (lv_value_precise_t)(hy - 18.0f * s);
    tri.p[1].x = (lv_value_precise_t)(cx - 21.0f * s);
    tri.p[1].y = (lv_value_precise_t)(hy - 10.0f * s);
    tri.p[2].x = (lv_value_precise_t)(cx - 9.0f * s);
    tri.p[2].y = (lv_value_precise_t)(hy - 9.0f * s);
    lv_draw_triangle(layer, &tri);

    /* Crisp gold outline around the faceted heart */
    lv_draw_line_dsc_t hl;
    lv_draw_line_dsc_init(&hl);
    hl.color = lv_color_hex(0xFFE08A);
    hl.width = 2;
    hl.opa = (lv_opa_t)((opa * 210) / 255);
    hl.round_start = 1;
    hl.round_end = 1;
    const float hpts[6][2] = {
        {  0.0f, -12.0f }, { -17.0f, -26.0f }, { -31.0f, -7.0f },
        {  0.0f,  31.0f }, {  31.0f,  -7.0f }, {  17.0f, -26.0f }
    };
    for (int i = 0; i < 6; i++) {
        int j = (i + 1) % 6;
        hl.p1.x = (lv_value_precise_t)(cx + hpts[i][0] * s);
        hl.p1.y = (lv_value_precise_t)(hy + hpts[i][1] * s);
        hl.p2.x = (lv_value_precise_t)(cx + hpts[j][0] * s);
        hl.p2.y = (lv_value_precise_t)(hy + hpts[j][1] * s);
        lv_draw_line(layer, &hl);
    }
}

static void splash_fx_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    float t_ms = (float)s_splash_elapsed;
    float t_sec = t_ms * 0.001f;

    /* Overall fade-in at very start and gentle settle near end */
    float master_in = splash_clamp01(t_ms / 240.0f);
    float swirl_fade = master_in * (1.0f - 0.55f * splash_clamp01((t_ms - 2300.0f) / 600.0f));

    /* 1. Warm ambient radial halo behind logo */
    float glow_p = splash_ease_out3(t_ms / 1100.0f);
    float glow_pulse = 0.88f + 0.12f * sinf(t_sec * 4.2f);
    splash_draw_circle(layer, SPLASH_CX, SPLASH_LOGO_Y, 172.0f * glow_p,
                       0x3D2910, (lv_opa_t)lroundf(48.0f * glow_p * glow_pulse));
    splash_draw_circle(layer, SPLASH_CX, SPLASH_LOGO_Y, 118.0f * glow_p,
                       0x6B4616, (lv_opa_t)lroundf(62.0f * glow_p * glow_pulse));
    splash_draw_circle(layer, SPLASH_CX, SPLASH_LOGO_Y, 74.0f * glow_p,
                       0xC98A2E, (lv_opa_t)lroundf(44.0f * glow_p * glow_pulse));

    /* 2. Multi-layered counter-rotating arcane swirls */
    float sp = splash_ease_out3(t_ms / 2400.0f);
    float span_open = splash_ease_out3(t_ms / 750.0f);
    float expand_end = splash_clamp01((t_ms - 2200.0f) / 700.0f);
    lv_opa_t sw_opa = (lv_opa_t)lroundf(240.0f * swirl_fade);

    /* Outer pair (CW): Gold + Emerald */
    float r_out = 222.0f - 24.0f * sp + 18.0f * expand_end;
    float deg_out = 220.0f + 400.0f * sp + t_sec * 24.0f;
    splash_draw_swirl(layer, SPLASH_CX, SPLASH_CY, r_out, deg_out,
                      118.0f * span_open, 8.5f, +1, COL_GOLD, sw_opa);
    splash_draw_swirl(layer, SPLASH_CX, SPLASH_CY, r_out - 6.0f, deg_out + 180.0f,
                      96.0f * span_open, 6.5f, +1, COL_GAIN, (lv_opa_t)(sw_opa * 4 / 5));

    /* Mid pair (CCW): Crimson-Rose + Arcane Cyan */
    float r_mid = 176.0f - 22.0f * sp + 14.0f * expand_end;
    float deg_mid = 40.0f - 440.0f * sp - t_sec * 30.0f;
    splash_draw_swirl(layer, SPLASH_CX, SPLASH_CY, r_mid, deg_mid,
                      112.0f * span_open, 7.0f, -1, 0xFF5C7A, (lv_opa_t)(sw_opa * 5 / 6));
    splash_draw_swirl(layer, SPLASH_CX, SPLASH_CY, r_mid - 6.0f, deg_mid + 180.0f,
                      92.0f * span_open, 5.5f, -1, 0x4CC9F0, (lv_opa_t)(sw_opa * 4 / 5));

    /* Inner luminous gold vortex around the logo (CW) */
    float r_in = 128.0f - 24.0f * sp + 10.0f * expand_end;
    float deg_in = 290.0f + 520.0f * sp + t_sec * 38.0f;
    splash_draw_swirl(layer, SPLASH_CX, SPLASH_LOGO_Y, r_in, deg_in,
                      132.0f * span_open, 5.5f, +1, 0xFFE08A, sw_opa);

    /* 3. Expanding golden shockwave ring when the logo locks in (~780ms) */
    if (t_ms > 740.0f && t_ms < 1650.0f) {
        float rp = splash_ease_out3((t_ms - 740.0f) / 910.0f);
        lv_draw_arc_dsc_t rip;
        lv_draw_arc_dsc_init(&rip);
        rip.center.x = SPLASH_CX;
        rip.center.y = SPLASH_LOGO_Y;
        rip.radius = (uint16_t)lroundf(68.0f + 126.0f * rp);
        rip.width = (int32_t)lroundf(5.0f * (1.0f - rp) + 1.0f);
        rip.start_angle = 0;
        rip.end_angle = 360;
        rip.color = lv_color_hex(0xFFE599);
        rip.opa = (lv_opa_t)lroundf(180.0f * (1.0f - rp));
        lv_draw_arc(layer, &rip);
    }

    /* 4. LifeRing Logo Emblem (elastic pop-in + gentle heartbeat) */
    float logo_t = splash_clamp01((t_ms - 260.0f) / 680.0f);
    if (logo_t > 0.0f) {
        float scale = splash_ease_out_back(logo_t);
        if (t_ms > 940.0f) {
            /* Subtle double heartbeat pulse */
            float hb1 = expf(-powf((t_ms - 1340.0f) / 130.0f, 2.0f));
            float hb2 = expf(-powf((t_ms - 1960.0f) / 150.0f, 2.0f));
            scale = 1.0f + 0.048f * hb1 + 0.032f * hb2;
        }
        float rot = (1.0f - splash_ease_out3(logo_t)) * -42.0f;
        lv_opa_t lopa = (lv_opa_t)lroundf(255.0f * splash_clamp01(logo_t * 2.2f));
        splash_draw_logo(layer, SPLASH_CX, SPLASH_LOGO_Y, scale, rot, lopa);
    }

    /* 5. Golden flourish divider under wordmark */
    float bar_t = splash_ease_out3((t_ms - 880.0f) / 520.0f);
    if (bar_t > 0.01f) {
        float half_w = 64.0f * bar_t;
        lv_draw_line_dsc_t bar;
        lv_draw_line_dsc_init(&bar);
        bar.p1.x = (lv_value_precise_t)(SPLASH_CX - half_w);
        bar.p1.y = 344;
        bar.p2.x = (lv_value_precise_t)(SPLASH_CX + half_w);
        bar.p2.y = 344;
        bar.width = 2;
        bar.color = lv_color_hex(COL_GOLD);
        bar.opa = (lv_opa_t)lroundf(210.0f * bar_t);
        bar.round_start = 1;
        bar.round_end = 1;
        lv_draw_line(layer, &bar);
        splash_draw_star(layer, SPLASH_CX, 344.0f, 5.5f * bar_t, t_sec * 1.4f, 0xFFF5D1,
                         (lv_opa_t)lroundf(240.0f * bar_t));
    }

    /* 6. Twinkling 4-point orbiting sparkles */
    const int n_sp = (int)(sizeof(s_sparkles) / sizeof(s_sparkles[0]));
    for (int i = 0; i < n_sp; i++) {
        const splash_sparkle_t *sp_i = &s_sparkles[i];
        float tw = 0.5f + 0.5f * sinf(t_sec * sp_i->freq + sp_i->phase);
        float flare = 0.22f + 0.78f * tw * tw;
        float deg = sp_i->angle_deg + sp_i->orbit_dps * t_sec;
        float rad = deg * (SPLASH_PI / 180.0f);
        float rr = sp_i->radius + sp_i->drift_r * sinf(t_sec * 1.8f + sp_i->phase);
        float sx = SPLASH_CX + cosf(rad) * rr;
        float sy = SPLASH_CY + sinf(rad) * rr;
        float sz = sp_i->size * (0.55f + 0.85f * flare);
        lv_opa_t sopa = (lv_opa_t)lroundf(255.0f * flare * master_in);
        splash_draw_star(layer, sx, sy, sz, t_sec * 1.5f + sp_i->phase, sp_i->color, sopa);
    }

    /* 7. Celebratory 8-sparkle radial burst when the logo locks in */
    if (t_ms > 760.0f && t_ms < 1850.0f) {
        float bp = (t_ms - 760.0f) / 1090.0f;
        float be = splash_ease_out3(bp);
        float bfade = sinf(bp * SPLASH_PI);
        static const uint32_t bcols[4] = { 0xFFF8DC, 0xFFE08A, 0x4CC9F0, 0x3DDC97 };
        for (int i = 0; i < 8; i++) {
            float deg = i * 45.0f + 22.5f + be * 26.0f;
            float rad = deg * (SPLASH_PI / 180.0f);
            float rr = 66.0f + 108.0f * be;
            float sx = SPLASH_CX + cosf(rad) * rr;
            float sy = SPLASH_LOGO_Y + sinf(rad) * rr;
            float sz = (9.5f - 3.5f * bp) * bfade;
            lv_opa_t sopa = (lv_opa_t)lroundf(255.0f * bfade);
            splash_draw_star(layer, sx, sy, sz, bp * 3.0f + i * 0.4f, bcols[i & 3], sopa);
        }
    }
}

static void splash_stop(void)
{
    if (s_splash_timer) {
        lv_timer_delete(s_splash_timer);
        s_splash_timer = NULL;
    }
}

static void splash_skip(void)
{
    if (s_cur == UI_SPLASH) ui_goto(UI_ARENA);
}

static void splash_click_cb(lv_event_t *e)
{
    (void)e;
    splash_skip();
}

static void splash_tick(lv_timer_t *t)
{
    (void)t;
    if (s_cur != UI_SPLASH) {
        splash_stop();
        return;
    }
    s_splash_elapsed = lv_tick_get() - s_splash_t0;

    /* Animate wordmark slide-up + fade-in */
    if (s_splash_title) {
        float tp = splash_ease_out3(((float)s_splash_elapsed - 640.0f) / 560.0f);
        lv_obj_set_style_opa(s_splash_title, (lv_opa_t)lroundf(255.0f * tp), 0);
        lv_obj_align(s_splash_title, LV_ALIGN_CENTER, 0, (int32_t)lroundf(82.0f - 14.0f * tp));
    }
    if (s_splash_sub) {
        float sp = splash_ease_out3(((float)s_splash_elapsed - 960.0f) / 520.0f);
        lv_obj_set_style_opa(s_splash_sub, (lv_opa_t)lroundf(235.0f * sp), 0);
    }

    if (s_splash_fx) lv_obj_invalidate(s_splash_fx);

    if (s_splash_elapsed >= SPLASH_DURATION_MS) {
        ui_goto(UI_ARENA);
    }
}

static lv_obj_t *splash_create(void)
{
    lv_obj_t *s = ui_screen_new();
    lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s, splash_click_cb, LV_EVENT_CLICKED, NULL);

    s_splash_fx = lv_obj_create(s);
    lv_obj_remove_style_all(s_splash_fx);
    lv_obj_set_size(s_splash_fx, 480, 480);
    lv_obj_set_pos(s_splash_fx, 0, 0);
    lv_obj_remove_flag(s_splash_fx, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_splash_fx, splash_fx_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_splash_title = ui_label(s, "LifeRing", &lv_font_montserrat_40, COL_INK);
    lv_obj_set_style_text_letter_space(s_splash_title, 2, 0);
    lv_obj_align(s_splash_title, LV_ALIGN_CENTER, 0, 82);
    lv_obj_set_style_opa(s_splash_title, LV_OPA_TRANSP, 0);

    s_splash_sub = ui_label(s, "LIFE  ON  THE  DIAL", &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_style_text_letter_space(s_splash_sub, 3, 0);
    lv_obj_align(s_splash_sub, LV_ALIGN_CENTER, 0, 124);
    lv_obj_set_style_opa(s_splash_sub, LV_OPA_TRANSP, 0);

    return s;
}

static void splash_enter(void)
{
    splash_stop();
    s_splash_t0 = lv_tick_get();
    s_splash_elapsed = 0;
    if (s_splash_title) {
        lv_obj_set_style_opa(s_splash_title, LV_OPA_TRANSP, 0);
        lv_obj_align(s_splash_title, LV_ALIGN_CENTER, 0, 82);
    }
    if (s_splash_sub) {
        lv_obj_set_style_opa(s_splash_sub, LV_OPA_TRANSP, 0);
    }
    if (s_splash_fx) lv_obj_invalidate(s_splash_fx);
    s_splash_timer = lv_timer_create(splash_tick, 16, NULL);
}

static void magic_bg_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    float t = (float)lv_tick_get() * 0.001f;

    /* 1. Soft slow-orbiting mana-aurora nebulae */
    static const struct {
        float orbit_r;
        float speed;
        float phase;
        float blob_r;
        uint32_t col;
        lv_opa_t opa;
    } nebulae[4] = {
        { 118.0f,  0.19f, 0.0f, 138.0f, 0x6D28D9, 34 }, /* Royal violet */
        { 126.0f, -0.15f, 1.7f, 130.0f, 0x0891B2, 30 }, /* Arcane cyan */
        { 108.0f,  0.13f, 3.2f, 122.0f, 0xB45309, 28 }, /* Warm gold */
        { 132.0f, -0.17f, 4.7f, 126.0f, 0x059669, 26 }  /* Emerald */
    };
    for (int i = 0; i < 4; i++) {
        float a = t * nebulae[i].speed + nebulae[i].phase;
        float x = 240.0f + cosf(a) * nebulae[i].orbit_r;
        float y = 240.0f + sinf(a) * nebulae[i].orbit_r;
        splash_draw_circle(layer, x, y, nebulae[i].blob_r, nebulae[i].col, nebulae[i].opa);
    }

    /* 2. Concentric counter-rotating arcane magic rings */
    lv_draw_arc_dsc_t adsc;
    lv_draw_arc_dsc_init(&adsc);
    adsc.center.x = 240;
    adsc.center.y = 240;
    adsc.rounded = 1;

    /* Outer 6-segment rune ring (CW) */
    float out_rot = t * 8.0f;
    adsc.radius = 212;
    adsc.width = 2;
    for (int i = 0; i < 6; i++) {
        float a0 = out_rot + i * 60.0f;
        adsc.start_angle = splash_norm_deg(a0);
        adsc.end_angle = splash_norm_deg(a0 + 34.0f);
        adsc.color = lv_color_hex((i & 1) ? COL_CYAN : COL_VIOLET);
        adsc.opa = 56;
        lv_draw_arc(layer, &adsc);
    }

    /* Mid 4-segment gold filigree ring (CCW) */
    float mid_rot = -t * 11.0f;
    adsc.radius = 156;
    adsc.width = 2;
    for (int i = 0; i < 4; i++) {
        float a0 = mid_rot + i * 90.0f;
        adsc.start_angle = splash_norm_deg(a0);
        adsc.end_angle = splash_norm_deg(a0 + 48.0f);
        adsc.color = lv_color_hex((i & 1) ? COL_GOLD : COL_ROSE);
        adsc.opa = 48;
        lv_draw_arc(layer, &adsc);
    }

    /* 3. Rotating 6-point sacred geometry star (interlocking triangles) */
    lv_draw_line_dsc_t ldsc;
    lv_draw_line_dsc_init(&ldsc);
    ldsc.width = 1;
    ldsc.round_start = 1;
    ldsc.round_end = 1;
    float star_r = 152.0f + 6.0f * sinf(t * 0.9f);
    for (int tri = 0; tri < 2; tri++) {
        float base_deg = (tri == 0 ? t * 6.5f : -t * 6.5f + 60.0f);
        ldsc.color = lv_color_hex(tri == 0 ? COL_GOLD : COL_VIOLET);
        ldsc.opa = (lv_opa_t)lroundf(34.0f + 14.0f * sinf(t * 1.4f + tri * 2.1f));
        for (int k = 0; k < 3; k++) {
            float a1 = (base_deg + k * 120.0f) * (SPLASH_PI / 180.0f);
            float a2 = (base_deg + (k + 1) * 120.0f) * (SPLASH_PI / 180.0f);
            ldsc.p1.x = (lv_value_precise_t)(240.0f + cosf(a1) * star_r);
            ldsc.p1.y = (lv_value_precise_t)(240.0f + sinf(a1) * star_r);
            ldsc.p2.x = (lv_value_precise_t)(240.0f + cosf(a2) * star_r);
            ldsc.p2.y = (lv_value_precise_t)(240.0f + sinf(a2) * star_r);
            lv_draw_line(layer, &ldsc);
        }
    }

    /* Inner pulsing arcane halo ring */
    adsc.radius = (uint16_t)lroundf(98.0f + 4.0f * sinf(t * 1.6f));
    adsc.width = 2;
    adsc.start_angle = 0;
    adsc.end_angle = 360;
    adsc.color = lv_color_hex(COL_GOLD);
    adsc.opa = (lv_opa_t)lroundf(28.0f + 16.0f * (0.5f + 0.5f * sinf(t * 1.6f)));
    lv_draw_arc(layer, &adsc);

    /* 4. Gentle drifting ambient magic sparkles */
    for (int i = 0; i < 10; i++) {
        const splash_sparkle_t *sp = &s_sparkles[i];
        float tw = 0.5f + 0.5f * sinf(t * (sp->freq * 0.45f) + sp->phase);
        float flare = tw * tw;
        if (flare < 0.08f) continue;
        float deg = sp->angle_deg + sp->orbit_dps * 0.22f * t;
        float rad = deg * (SPLASH_PI / 180.0f);
        float rr = sp->radius * 0.95f + sp->drift_r * sinf(t * 0.7f + sp->phase);
        float sx = 240.0f + cosf(rad) * rr;
        float sy = 240.0f + sinf(rad) * rr;
        float sz = (3.5f + 4.2f * flare);
        splash_draw_star(layer, sx, sy, sz, t * 0.8f + sp->phase, sp->color,
                         (lv_opa_t)lroundf(145.0f * flare));
    }
}

static void magic_bg_tick(lv_timer_t *t)
{
    (void)t;
    if (s_cur <= UI_SPLASH || s_cur >= UI_COUNT) return;
    if (s_magic_bg[s_cur]) lv_obj_invalidate(s_magic_bg[s_cur]);
}

static void bind_all(void)
{
    ui_ops_t splash = {
        .create = splash_create,
        .enter = splash_enter,
        .press = splash_skip,
        .back = splash_skip
    };
    s_ops[UI_SPLASH] = splash;
    ui_bind_arena(&s_ops[UI_ARENA]);
    ui_bind_attack(&s_ops[UI_ATTACK]);
    ui_bind_sheet(&s_ops[UI_SHEET]);
    ui_bind_cmdr(&s_ops[UI_CMDR]);
    ui_bind_menu(&s_ops[UI_MENU]);
    ui_bind_log(&s_ops[UI_LOG]);
    ui_bind_dice(&s_ops[UI_DICE]);
    ui_bind_name(&s_ops[UI_NAME]);
    ui_bind_color(&s_ops[UI_COLOR]);
}

static void demo_standard2(void)
{
    lr_set_mode(&g_game, LR_MODE_STANDARD, 0);
    lr_life_add(&g_game, 0, -5, 0);
    lr_life_add(&g_game, 1, 4, 0);
    g_game.daynight = 1;
    g_game.turn_stamp_ms = 0;
}

static void demo_commander(void)
{
    lr_set_mode(&g_game, LR_MODE_COMMANDER, 0);
    g_game.players[1].life = 28;
    g_game.players[2].life = 36;
    g_game.players[3].life = 52;
    g_game.players[1].bits |= LR_BIT_MONARCH;
    g_game.players[2].poison = 3;
    g_game.players[0].cmd[1][0] = 7;
    g_game.daynight = 2;
    g_game.turn = 1;
    g_game.focused = 0;
    lr_life_add(&g_game, 0, -7, 0);
}

static void apply_demo(const char *name)
{
    if (!name) return;
    if (strcmp(name, "standard2") == 0) {
        demo_standard2();
        ui_goto(UI_ARENA);
    } else if (strcmp(name, "commander4") == 0 || strcmp(name, "spin") == 0) {
        if (strcmp(name, "spin") == 0) lr_set_mode(&g_game, LR_MODE_COMMANDER, 0);
        else demo_commander();
        ui_goto(UI_ARENA);
    } else if (strcmp(name, "damage") == 0) {
        demo_commander();
        g_game.players[2].cmd[0][0] = 17;
        g_game.players[0].bits |= LR_BIT_PARTNER;
        ui_attack_preset(0, 2, LR_HIT_CMDR, 5, 0);
        ui_goto(UI_ATTACK);
    } else if (strcmp(name, "menu") == 0) {
        lr_set_mode(&g_game, LR_MODE_COMMANDER, 0);
        ui_goto(UI_MENU);
    } else if (strcmp(name, "commander6") == 0) {
        lr_set_mode(&g_game, LR_MODE_COMMANDER, 0);
        lr_set_player_count(&g_game, 6);
        g_game.players[0].life = 40;
        g_game.players[1].life = 36;
        g_game.players[2].life = 22;
        g_game.players[3].life = 51;
        g_game.players[4].life = 17;
        g_game.players[5].life = 33;
        g_game.players[2].poison = 2;
        g_game.focused = 0;
        lr_life_add(&g_game, 0, -4, 0);
        ui_goto(UI_ARENA);
    } else if (strcmp(name, "colors") == 0) {
        lr_set_mode(&g_game, LR_MODE_COMMANDER, 0);
        ui_color_open(1);
    } else {
        ui_goto(UI_ARENA);
    }
}

static void dispatch_knob(int step)
{
    if (step == 0) return;
    if (ui_modal_up()) {
        s_modal_choice = step > 0 ? 1 : 0;
        modal_style_choice();
        lr_port_haptic(LR_HAPT_TICK);
        return;
    }
    if (s_cur >= 0 && s_ops[s_cur].knob) s_ops[s_cur].knob(step);
}

static void dispatch_press(void)
{
    if (ui_modal_up()) {
        if (s_modal_choice == 1 && s_modal_yes_cb) {
            void (*fn)(void) = s_modal_yes_cb;
            close_modal();
            fn();
        } else {
            close_modal();
        }
        lr_port_haptic(LR_HAPT_CONFIRM);
        return;
    }
    if (s_cur >= 0 && s_ops[s_cur].press) s_ops[s_cur].press();
}

static void dispatch_back(void)
{
    if (ui_modal_up()) {
        close_modal();
        return;
    }
    if (s_cur >= 0 && s_ops[s_cur].back) s_ops[s_cur].back();
    else ui_goto(UI_ARENA);
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    uint32_t now = lv_tick_get();
    if (lr_port_take_long_press()) {
        lr_port_haptic(LR_HAPT_CONFIRM);
        dispatch_back();
    }
    int det = lr_port_take_detents();
    if (det) {
        int step = lr_knob_step(&s_knob, now, det);
        if (g_game.knob_invert) step = -step;
        dispatch_knob(step);
    }
    if (lr_port_take_short_press()) dispatch_press();

    if (s_cur == UI_ARENA && s_ops[UI_ARENA].refresh) {
        static uint32_t last_clock;
        if (now - last_clock > 400) {
            last_clock = now;
            s_ops[UI_ARENA].refresh();
        }
    }
    if (s_persist && now >= s_persist_at) {
        s_persist = false;
        do_persist();
    }
    if (s_sync && now >= s_sync_at) {
        s_sync = false;
        do_sync();
    }
    apply_incoming();

    if (g_game.undo_n > 0 && g_game.undo[g_game.undo_n - 1].open &&
        now - g_game.undo[g_game.undo_n - 1].ms > 1500) {
        lr_txn_close(&g_game);
    }
}

void ui_shortcut(int key)
{
    uint32_t now = lv_tick_get();
    if (key == 27) {
        dispatch_back();
        return;
    }
    if (key == 'u' || key == 'U' || key == 'z' || key == 'Z' || key == 8) {
        if (lr_undo(&g_game)) ui_note_change(LR_HAPT_UNDO);
        return;
    }
    if (key == 'n' || key == 'N') {
        lr_pass_turn(&g_game, now);
        ui_note_change(LR_HAPT_CONFIRM);
        return;
    }
    if (key == 'm' || key == 'M') {
        ui_goto(UI_MENU);
        return;
    }
    if (key == 'd' || key == 'D') {
        ui_goto(UI_DICE);
        return;
    }
    if (key == 'l' || key == 'L') {
        ui_goto(UI_LOG);
        return;
    }
    if (key >= '1' && key <= '6') {
        int i = key - '1';
        if (i < g_game.player_count) {
            g_game.focused = (uint8_t)i;
            ui_arena_invalidate();
            if (s_cur != UI_ARENA) ui_goto(UI_ARENA);
            else ui_refresh();
        }
    }
}

void ui_set_demo(const char *name)
{
    s_demo = name;
}

void ui_init(void)
{
    style_init();
    memset(&s_knob, 0, sizeof s_knob);
    lr_store_t store;
    if (!s_demo && lr_port_persist_read(&store, sizeof store) && lr_store_read(&g_game, &store, lv_tick_get())) {
        lr_port_set_brightness(g_game.brightness);
        if (g_game.sync_on) lr_port_sync_enable(true);
    } else if (g_game.player_count == 0) {
        lr_game_init(&g_game, LR_MODE_COMMANDER);
    }
    uint32_t device_id = lr_port_device_id();
    if (device_id) g_game.device_id = device_id;
    bind_all();
    modal_create();
    lv_timer_create(poll_cb, 16, NULL);
    lv_timer_create(magic_bg_tick, 45, NULL);
    if (s_demo) apply_demo(s_demo);
    else ui_goto(UI_SPLASH);
}
