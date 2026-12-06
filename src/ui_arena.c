#include "ui_priv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lv_obj_t *s_scr;
static lv_obj_t *s_arc_bg[LR_MAX_PLAYERS];
static lv_obj_t *s_arc_fg[LR_MAX_PLAYERS];
static lv_obj_t *s_card[LR_MAX_PLAYERS];
static lv_obj_t *s_name[LR_MAX_PLAYERS];
static lv_obj_t *s_life[LR_MAX_PLAYERS];
static lv_obj_t *s_delta[LR_MAX_PLAYERS];
static lv_obj_t *s_badge[LR_MAX_PLAYERS];
static lv_obj_t *s_swatch[LR_MAX_PLAYERS];
static lv_obj_t *s_next;
static lv_obj_t *s_clock;
static lv_obj_t *s_day;
static lv_obj_t *s_cmdr;
static lv_obj_t *s_undo;
static lv_obj_t *s_menu;
static lv_obj_t *s_ghost;
static int s_built = -1;
static bool s_dirty = true;
static bool s_drag;
static bool s_suppress;
static int s_drag_from = -1;
static lv_point_t s_press_pt;
typedef struct {
    int idx;
    int shown;
    int target;
} tween_t;

static tween_t s_tw[LR_MAX_PLAYERS];

static int norm_deg(int d)
{
    while (d < 0) d += 360;
    while (d >= 360) d -= 360;
    return d;
}

static void polar(int deg, int radius, int *x, int *y)
{
    double a = deg * 3.141592653589793 / 180.0;
    *x = 240 + (int)lround(cos(a) * radius);
    *y = 240 + (int)lround(sin(a) * radius);
}

static const lv_font_t *life_font(int n, int life, int focused)
{
    int wide = life <= -10 || life >= 100;
    if (n <= 2) return wide ? &font_dial_112 : &font_dial;
    if (n <= 4) return wide ? &font_dial_80 : &font_dial_112;
    if (focused && !wide) return &font_dial_112;
    return &font_dial_80;
}

static void seat_box(int n, int focused, int *radius, int *w, int *h)
{
    if (n <= 1) {
        *radius = 0;
        *w = 300;
        *h = 176;
        return;
    }
    if (n <= 2) {
        *radius = 128;
        *w = 286;
        *h = 168;
        return;
    }
    if (n <= 4) {
        *radius = focused ? 152 : 168;
        *w = 176;
        *h = 108;
        return;
    }
    *radius = focused ? 146 : 178;
    *w = focused ? 156 : 116;
    *h = focused ? 112 : 78;
}

static void swatch_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_color_open((int)(intptr_t)lv_event_get_user_data(e));
}

static void hide_knob(lv_obj_t *arc)
{
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, -8, LV_PART_KNOB);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
}

static void prep_arc(lv_obj_t *arc, int width)
{
    lv_obj_remove_style_all(arc);
    lv_obj_set_size(arc, 458, 458);
    lv_obj_center(arc);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
    hide_knob(arc);
}

void ui_arena_invalidate(void)
{
    s_dirty = true;
}

static int hit_player(int x, int y)
{
    int dx = x - 240;
    int dy = y - 240;
    int r2 = dx * dx + dy * dy;
    if (r2 < 48 * 48) return -2;
    if (r2 > 236 * 236) return -1;
    double deg = atan2((double)dy, (double)dx) * 180.0 / 3.141592653589793;
    int d = norm_deg((int)lround(deg));
    int n = g_game.player_count;
    if (n < 1) return -1;
    int sweep = 360 / n;
    int best = 0;
    int best_dist = 999;
    for (int i = 0; i < n; i++) {
        int c = norm_deg(90 + i * sweep);
        int dist = abs(d - c);
        if (dist > 180) dist = 360 - dist;
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return best;
}

static void place_ghost(int x, int y)
{
    if (!s_ghost) return;
    lv_obj_set_pos(s_ghost, x - 28, y - 16);
    lv_obj_remove_flag(s_ghost, LV_OBJ_FLAG_HIDDEN);
}

static void life_exec(void *var, int32_t v)
{
    tween_t *tw = var;
    tw->shown = v;
    if (!s_life[tw->idx]) return;
    char buf[8];
    snprintf(buf, sizeof buf, "%d", (int)v);
    lv_label_set_text(s_life[tw->idx], buf);
}

static void tween_to(int i, int target)
{
    if (s_tw[i].target == target && s_tw[i].shown == target) {
        life_exec(&s_tw[i], target);
        return;
    }
    int from = s_tw[i].shown;
    s_tw[i].target = target;
    s_tw[i].idx = i;
    uint32_t dur = (uint32_t)(80 + abs(target - from) * 10);
    if (dur > 260) dur = 260;
    lv_anim_delete(&s_tw[i], life_exec);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &s_tw[i]);
    lv_anim_set_values(&a, from, target);
    lv_anim_set_duration(&a, dur);
    lv_anim_set_exec_cb(&a, life_exec);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void apply_step(int player, int step)
{
    if (step == 0) return;
    int before = lr_danger(&g_game, player);
    lr_life_add(&g_game, player, step, lv_tick_get());
    int after = lr_danger(&g_game, player);
    ui_note_change(after && !before ? LR_HAPT_WARN : LR_HAPT_TICK);
}

static void card_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    lv_indev_t *in = lv_indev_active();
    lv_point_t p;
    if (in) lv_indev_get_point(in, &p);
    if (code == LV_EVENT_PRESSED) {
        s_drag = false;
        s_suppress = false;
        s_drag_from = idx;
        s_press_pt = p;
    } else if (code == LV_EVENT_PRESSING) {
        int man = abs(p.x - s_press_pt.x) + abs(p.y - s_press_pt.y);
        if (man > 18) {
            s_drag = true;
            s_suppress = true;
            place_ghost(p.x, p.y);
        }
    } else if (code == LV_EVENT_RELEASED) {
        if (s_ghost) lv_obj_add_flag(s_ghost, LV_OBJ_FLAG_HIDDEN);
        if (s_drag) {
            int to = hit_player(p.x, p.y);
            if (to == -2) {
                ui_attack_open(idx, -1);
            } else if (to >= 0 && to != idx) {
                ui_attack_open(idx, to);
            }
            s_drag = false;
        }
    } else if (code == LV_EVENT_CLICKED) {
        if (s_suppress) {
            s_suppress = false;
            return;
        }
        if (g_game.focused == idx) ui_sheet_open(idx);
        else {
            g_game.focused = (uint8_t)idx;
            ui_refresh();
        }
    }
}

static void on_next(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lr_pass_turn(&g_game, lv_tick_get());
    ui_note_change(LR_HAPT_CONFIRM);
}

static void on_menu(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_goto(UI_MENU);
}

static void on_undo(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    if (lr_undo(&g_game)) ui_note_change(LR_HAPT_UNDO);
}

static void on_day(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lr_cycle_daynight(&g_game, lv_tick_get());
    ui_note_change(LR_HAPT_TICK);
}

static void on_cmdr(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    ui_cmdr_open(g_game.focused);
}

static void rebuild(void)
{
    for (int i = 0; i < LR_MAX_PLAYERS; i++) lv_anim_delete(&s_tw[i], life_exec);
    if (s_ghost) {
        lv_obj_delete(s_ghost);
        s_ghost = NULL;
    }
    if (!s_scr) return;
    lv_obj_clean(s_scr);
    ui_magic_bg_add(s_scr);
    memset(s_arc_bg, 0, sizeof s_arc_bg);
    memset(s_arc_fg, 0, sizeof s_arc_fg);
    memset(s_card, 0, sizeof s_card);
    memset(s_name, 0, sizeof s_name);
    memset(s_life, 0, sizeof s_life);
    memset(s_delta, 0, sizeof s_delta);
    memset(s_badge, 0, sizeof s_badge);
    memset(s_swatch, 0, sizeof s_swatch);
    s_next = s_clock = s_day = s_cmdr = s_undo = s_menu = NULL;

    int n = g_game.player_count;
    if (n < 1) n = 1;
    int sweep = 360 / n;

    for (int i = 0; i < n; i++) {
        int center = norm_deg(90 + i * sweep);
        int gap = n <= 2 ? 10 : 6;
        int a0 = norm_deg(center - sweep / 2 + gap / 2);
        int a1 = norm_deg(center + sweep / 2 - gap / 2);
        if (a1 <= a0) a1 += 360;

        int arc_w = n <= 2 ? 22 : (n <= 4 ? 16 : 12);
        s_arc_bg[i] = lv_arc_create(s_scr);
        prep_arc(s_arc_bg[i], arc_w);
        lv_arc_set_bg_angles(s_arc_bg[i], a0, a1 > 360 ? a1 - 360 : a1);
        if (a1 > 360) lv_arc_set_bg_angles(s_arc_bg[i], a0, a1);

        s_arc_fg[i] = lv_arc_create(s_scr);
        prep_arc(s_arc_fg[i], arc_w);
        lv_arc_set_bg_angles(s_arc_fg[i], a0, a0);

        int radius, w, h;
        seat_box(n, i == g_game.focused, &radius, &w, &h);
        int x, y;
        if (n <= 1) {
            x = 240;
            y = 118;
        } else {
            polar(center, radius, &x, &y);
        }
        s_card[i] = lv_obj_create(s_scr);
        lv_obj_remove_style_all(s_card[i]);
        lv_obj_set_size(s_card[i], w, h);
        lv_obj_set_pos(s_card[i], x - w / 2, y - h / 2);
        lv_obj_set_style_radius(s_card[i], 20, 0);
        lv_obj_set_style_bg_opa(s_card[i], LV_OPA_COVER, 0);
        lv_obj_set_style_transform_pivot_x(s_card[i], w / 2, 0);
        lv_obj_set_style_transform_pivot_y(s_card[i], h / 2, 0);
        lv_obj_set_style_transform_rotation(s_card[i], n <= 1 ? 0 : (center - 90) * 10, 0);
        lv_obj_set_flex_flow(s_card[i], LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(s_card[i], LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(s_card[i], 2, 0);
        lv_obj_set_style_pad_row(s_card[i], 0, 0);
        lv_obj_add_flag(s_card[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(s_card[i], LV_OBJ_FLAG_SCROLLABLE);
        ui_style_press(s_card[i]);
        lv_obj_add_event_cb(s_card[i], card_cb, LV_EVENT_ALL, (void *)(intptr_t)i);

        s_name[i] = ui_label(s_card[i], g_game.players[i].name, &lv_font_montserrat_14, COL_MUTED);
        s_life[i] = ui_label(s_card[i], "0", life_font(n, g_game.players[i].life, i == g_game.focused), COL_INK);
        lv_obj_set_style_text_letter_space(s_life[i], n >= 5 ? -1 : 0, 0);
        s_delta[i] = ui_label(s_card[i], "", &lv_font_montserrat_14, COL_LOSS);
        s_badge[i] = ui_label(s_card[i], "", &lv_font_montserrat_14, COL_INK);
        lv_obj_add_flag(s_badge[i], LV_OBJ_FLAG_HIDDEN);

        int sx, sy;
        polar(center, n <= 2 ? 208 : 214, &sx, &sy);
        s_swatch[i] = lv_button_create(s_scr);
        lv_obj_remove_style_all(s_swatch[i]);
        lv_obj_set_size(s_swatch[i], 26, 26);
        lv_obj_set_pos(s_swatch[i], sx - 13, sy - 13);
        lv_obj_set_style_radius(s_swatch[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(s_swatch[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(s_swatch[i], 2, 0);
        lv_obj_set_style_border_color(s_swatch[i], lv_color_hex(COL_INK), 0);
        lv_obj_set_style_border_opa(s_swatch[i], 180, 0);
        ui_style_press(s_swatch[i]);
        lv_obj_add_event_cb(s_swatch[i], swatch_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        s_tw[i].idx = i;
        s_tw[i].shown = g_game.players[i].life;
        s_tw[i].target = g_game.players[i].life;
    }

    s_next = ui_button(s_scr, "NEXT", on_next, NULL);
    lv_obj_set_size(s_next, 84, 84);
    lv_obj_set_pos(s_next, 240 - 42, 240 - 42);
    lv_obj_set_style_radius(s_next, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_next, lv_color_hex(0x1E1B4B), 0);
    lv_obj_set_style_bg_opa(s_next, 240, 0);
    lv_obj_set_style_border_width(s_next, 2, 0);
    lv_obj_set_style_border_color(s_next, lv_color_hex(COL_GOLD), 0);
    lv_obj_set_style_border_opa(s_next, 210, 0);
    s_clock = ui_label(s_next, "", &lv_font_montserrat_14, COL_GOLD);
    lv_obj_align(s_clock, LV_ALIGN_CENTER, 0, -14);
    lv_obj_t *cap = lv_obj_get_child(s_next, 0);
    if (cap) lv_obj_align(cap, LV_ALIGN_CENTER, 0, 10);

    s_day = ui_button(s_scr, "Day", on_day, NULL);
    lv_obj_set_size(s_day, 76, 28);
    lv_obj_set_pos(s_day, 240 - 38, 240 - 78);
    lv_obj_set_style_radius(s_day, 14, 0);
    lv_obj_set_style_border_width(s_day, 1, 0);

    s_cmdr = ui_button(s_scr, LV_SYMBOL_CHARGE " Cmdr", on_cmdr, NULL);
    lv_obj_set_size(s_cmdr, 86, 28);
    lv_obj_set_pos(s_cmdr, 240 - 43, 240 + 50);
    lv_obj_set_style_radius(s_cmdr, 14, 0);
    lv_obj_set_style_bg_color(s_cmdr, lv_color_hex(0x5E1428), 0);
    lv_obj_set_style_bg_opa(s_cmdr, 235, 0);
    lv_obj_set_style_border_width(s_cmdr, 1, 0);
    lv_obj_set_style_border_color(s_cmdr, lv_color_hex(COL_ROSE), 0);
    lv_obj_set_style_border_opa(s_cmdr, 210, 0);
    lv_obj_t *cl = lv_obj_get_child(s_cmdr, 0);
    if (cl) {
        lv_obj_set_style_text_font(cl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(cl, lv_color_hex(0xFFD6DE), 0);
    }

    s_undo = ui_button(s_scr, LV_SYMBOL_REFRESH, on_undo, NULL);
    lv_obj_set_size(s_undo, 40, 34);
    lv_obj_set_pos(s_undo, 240 - 92, 240 - 17);
    lv_obj_set_style_bg_color(s_undo, lv_color_hex(0x114540), 0);
    lv_obj_set_style_border_color(s_undo, lv_color_hex(COL_GAIN), 0);
    lv_obj_set_style_border_opa(s_undo, 190, 0);

    s_menu = ui_button(s_scr, LV_SYMBOL_SETTINGS, on_menu, NULL);
    lv_obj_set_size(s_menu, 40, 34);
    lv_obj_set_pos(s_menu, 240 + 52, 240 - 17);
    lv_obj_set_style_bg_color(s_menu, lv_color_hex(0x321B5E), 0);
    lv_obj_set_style_border_color(s_menu, lv_color_hex(COL_VIOLET), 0);
    lv_obj_set_style_border_opa(s_menu, 200, 0);

    s_ghost = ui_label(lv_layer_top(), "Hit", &lv_font_montserrat_16, COL_INK);
    lv_obj_set_style_bg_color(s_ghost, lv_color_hex(COL_LOSS), 0);
    lv_obj_set_style_bg_opa(s_ghost, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(s_ghost, 10, 0);
    lv_obj_set_style_pad_ver(s_ghost, 4, 0);
    lv_obj_set_style_radius(s_ghost, 12, 0);
    lv_obj_add_flag(s_ghost, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_ghost, LV_OBJ_FLAG_CLICKABLE);

    s_built = g_game.player_count;
    s_dirty = false;
}

static void paint(void)
{
    if (!s_scr || s_built != g_game.player_count || s_dirty) rebuild();
    int n = g_game.player_count;
    uint32_t now = lv_tick_get();
    const lr_rules_t *rules = lr_rules(g_game.mode);
    int sweep = n > 0 ? 360 / n : 360;

    for (int i = 0; i < n; i++) {
        lr_player_t *p = &g_game.players[i];
        uint32_t col = lr_palette(p->color);
        uint32_t ink = lr_palette_ink(p->color);
        bool focused = i == g_game.focused;
        int center = norm_deg(90 + i * sweep);
        int gap = n <= 2 ? 10 : 6;
        int a0 = norm_deg(center - sweep / 2 + gap / 2);
        int span = sweep - gap;
        int base = g_game.starting_life > 0 ? g_game.starting_life : 1;
        int shown_life = p->life < 0 ? 0 : p->life;
        int frac = shown_life * 100 / base;
        if (frac > 100) frac = 100;
        int end = a0 + span * frac / 100;
        lv_obj_set_style_arc_color(s_arc_bg[i], lv_color_hex(p->delta < 0 ? COL_LOSS : col), LV_PART_MAIN);
        lv_obj_set_style_arc_opa(s_arc_bg[i], focused ? 90 : 46, LV_PART_MAIN);
        lv_arc_set_bg_angles(s_arc_fg[i], a0, end <= a0 ? a0 + 1 : end);
        lv_obj_set_style_arc_color(s_arc_fg[i], lv_color_hex(col), LV_PART_MAIN);
        lv_obj_set_style_arc_opa(s_arc_fg[i], focused ? LV_OPA_COVER : 180, LV_PART_MAIN);

        lv_obj_set_style_bg_color(s_card[i], lv_color_hex(col), 0);
        lv_obj_set_style_bg_opa(s_card[i], focused ? 82 : 40, 0);
        lv_obj_set_style_border_width(s_card[i], focused ? 2 : 1, 0);
        lv_obj_set_style_border_color(s_card[i], lv_color_hex(col), 0);
        lv_obj_set_style_border_opa(s_card[i], focused ? 235 : 120, 0);
        int worst = 0;
        if (rules->commander) {
            for (int a = 0; a < n; a++) {
                for (int s = 0; s < 2; s++) {
                    if (p->cmd[a][s] > worst) worst = p->cmd[a][s];
                }
            }
        }
        char title[48];
        snprintf(title, sizeof title, "%s", p->name);
        if (rules->poison && p->poison) {
            size_t len = strlen(title);
            snprintf(title + len, sizeof title - len, " p%d", p->poison);
        }
        if (worst) {
            size_t len = strlen(title);
            snprintf(title + len, sizeof title - len, " c%d", worst);
        }
        if (p->bits & LR_BIT_MONARCH) {
            size_t len = strlen(title);
            snprintf(title + len, sizeof title - len, " M");
        }
        lv_label_set_text(s_name[i], title);
        lv_obj_set_style_text_color(s_name[i], lv_color_hex(ink), 0);
        int danger = lr_danger(&g_game, i);
        lv_obj_set_style_text_color(s_life[i], lv_color_hex(danger ? COL_LOSS : ink), 0);
        lv_obj_set_style_text_font(s_life[i], life_font(n, p->life, focused), 0);
        if (s_swatch[i]) lv_obj_set_style_bg_color(s_swatch[i], lv_color_hex(col), 0);
        tween_to(i, p->life);

        uint32_t age = now - p->delta_ms;
        if (p->delta && age < 1900) {
            char buf[12];
            snprintf(buf, sizeof buf, "%+d", p->delta);
            lv_label_set_text(s_delta[i], buf);
            lv_obj_set_style_text_color(s_delta[i], lv_color_hex(p->delta < 0 ? COL_LOSS : COL_GAIN), 0);
            lv_opa_t opa = LV_OPA_COVER;
            if (age > 1300) opa = (lv_opa_t)(255 - (age - 1300) * 255 / 600);
            lv_obj_set_style_opa(s_delta[i], opa, 0);
            lv_obj_remove_flag(s_delta[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_delta[i], LV_OBJ_FLAG_HIDDEN);
        }

        if (s_badge[i]) lv_obj_add_flag(s_badge[i], LV_OBJ_FLAG_HIDDEN);
    }

    uint32_t ms = lr_turn_elapsed_ms(&g_game, now);
    unsigned sec = ms / 1000;
    char clock[16];
    snprintf(clock, sizeof clock, "%u:%02u", sec / 60, sec % 60);
    if (s_clock) {
        lv_label_set_text(s_clock, g_game.timer_on ? clock : g_game.players[g_game.turn].name);
        bool over = g_game.turn_limit_s && sec > g_game.turn_limit_s;
        lv_obj_set_style_text_color(s_clock, lv_color_hex(over ? COL_LOSS : COL_MUTED), 0);
    }
    if (s_day) {
        const char *dn = "Day";
        if (g_game.daynight == 2) dn = "Night";
        ui_button_text(s_day, dn);
        lv_obj_set_style_bg_color(s_day, lv_color_hex(g_game.daynight == 2 ? 0x2E1F5E : 0x5C3410), 0);
        lv_obj_set_style_border_color(s_day, lv_color_hex(g_game.daynight == 2 ? COL_VIOLET : COL_AMBER), 0);
        lv_obj_set_style_border_opa(s_day, 200, 0);
        lv_obj_t *dl = lv_obj_get_child(s_day, 0);
        if (dl) lv_obj_set_style_text_font(dl, &lv_font_montserrat_14, 0);
        if (!rules->daynight || n <= 2) lv_obj_add_flag(s_day, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(s_day, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_cmdr) {
        if (!rules->commander || n < 2) lv_obj_add_flag(s_cmdr, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(s_cmdr, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_undo) {
        if (g_game.undo_n > 0) lv_obj_remove_flag(s_undo, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_undo, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *arena_create(void)
{
    s_scr = ui_screen_new();
    s_built = -1;
    s_dirty = true;
    return s_scr;
}

static void arena_enter(void)
{
    paint();
}

static void arena_knob(int step)
{
    apply_step(g_game.focused, step);
}

static void arena_press(void)
{
    if (g_game.player_count < 1) return;
    g_game.focused = (uint8_t)((g_game.focused + 1) % g_game.player_count);
    lr_port_haptic(LR_HAPT_TICK);
    s_dirty = true;
    paint();
}

static void arena_back(void)
{
    ui_goto(UI_MENU);
}

void ui_bind_arena(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = arena_create;
    ops->enter = arena_enter;
    ops->refresh = paint;
    ops->knob = arena_knob;
    ops->press = arena_press;
    ops->back = arena_back;
}
