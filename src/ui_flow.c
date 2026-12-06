#include "ui_priv.h"

#include <stdio.h>
#include <string.h>

/* Attack, player sheet, menu, log, dice and the name editor.
 * Knob behavior is per screen and documented in docs/LAYOUTS.md. */

static int s_from;
static int s_to = -1;
static int s_kind = LR_HIT_DMG;
static int s_amount = 1;
static int s_slot;
static int s_link;
static int s_also;
static int s_ready;

static lv_obj_t *atk_title;
static lv_obj_t *atk_sub;
static lv_obj_t *atk_kind[4];
static lv_obj_t *atk_slot[2];
static lv_obj_t *atk_link;
static lv_obj_t *atk_also;
static lv_obj_t *atk_amt;
static lv_obj_t *atk_warn;
static lv_obj_t *atk_scr;

static int sheet_player;
static int sheet_sel;
static lv_obj_t *sheet_scr;
static lv_obj_t *sheet_hdr;
static lv_obj_t *sheet_col;
static lv_obj_t *sheet_rows[14];
static int sheet_stat[14];
static int sheet_n;

static int cmdr_def;
static int cmdr_sel;
static int cmdr_link_life = 1;
static lv_obj_t *cmdr_scr;
static lv_obj_t *cmdr_col;
static int cmdr_atk[LR_MAX_PLAYERS * 2];
static int cmdr_slot[LR_MAX_PLAYERS * 2];
static int cmdr_n;

static int menu_sel;
static int menu_edit;
static int menu_val;
static lv_obj_t *menu_scr;
static lv_obj_t *menu_col;
static lv_obj_t *menu_rows[20];
static lv_obj_t *menu_edit_box;
static lv_obj_t *menu_edit_num;
static int menu_n;

static lv_obj_t *log_scr;
static lv_obj_t *log_col;

static int die_i;
static int die_result;
static uint32_t die_rng = 1;
static lv_obj_t *die_scr;
static lv_obj_t *die_big;
static lv_obj_t *die_name;
static lv_obj_t *die_chips[8];

static int name_player;
static int name_ch;
static char name_buf[LR_NAME_LEN];
static lv_obj_t *name_scr;
static lv_obj_t *name_cur;
static lv_obj_t *name_big;

static const char k_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";

static void goto_arena(void)
{
    ui_goto(UI_ARENA);
}

static void ev_back(lv_event_t *e)
{
    (void)e;
    goto_arena();
}

static void die_start(void);
static void ev_roll(lv_event_t *e)
{
    (void)e;
    die_start();
}

static void mark_kind(void)
{
    const uint32_t on = 0x2A3A55;
    for (int i = 0; i < 4; i++) {
        if (!atk_kind[i]) continue;
        lv_obj_set_style_bg_color(atk_kind[i], lv_color_hex(i == s_kind ? on : COL_PANEL), 0);
    }
    bool partner = s_from >= 0 && (g_game.players[s_from].bits & LR_BIT_PARTNER) &&
                   (s_kind == LR_HIT_CMDR || s_kind == LR_HIT_INFECT);
    for (int i = 0; i < 2; i++) {
        if (!atk_slot[i]) continue;
        if (partner) lv_obj_remove_flag(atk_slot[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(atk_slot[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(atk_slot[i], lv_color_hex(i == s_slot ? on : COL_PANEL), 0);
    }
    if (atk_link) ui_button_text(atk_link, s_link ? "Lifelink on" : "Lifelink");
    if (atk_also) {
        if (s_kind == LR_HIT_INFECT && lr_rules(g_game.mode)->commander)
            lv_obj_remove_flag(atk_also, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(atk_also, LV_OBJ_FLAG_HIDDEN);
        ui_button_text(atk_also, s_also ? "Counts as commander" : "Commander infect");
    }
}

static void refresh_attack(void)
{
    if (!atk_title) return;
    const char *who = s_to < 0 ? "everyone" : g_game.players[s_to].name;
    char line[64];
    snprintf(line, sizeof line, "%s  ->  %s", g_game.players[s_from].name, who);
    lv_label_set_text(atk_sub, line);
    char amt[8];
    snprintf(amt, sizeof amt, "%d", s_amount);
    lv_label_set_text(atk_amt, amt);
    mark_kind();

    char warn[72] = "";
    const lr_rules_t *r = lr_rules(g_game.mode);
    if (s_to >= 0 && (s_kind == LR_HIT_CMDR || (s_kind == LR_HIT_INFECT && s_also)) && r->commander) {
        int have = lr_cmd_from(&g_game, s_to, s_from, s_slot);
        if (have + s_amount >= 21) snprintf(warn, sizeof warn, "Commander damage %d", have + s_amount);
    }
    if (s_to >= 0 && s_kind == LR_HIT_INFECT && r->poison) {
        int psn = g_game.players[s_to].poison + s_amount;
        if (psn >= 10) snprintf(warn, sizeof warn, "Poison %d", psn);
    }
    lv_label_set_text(atk_warn, warn);
}

static void kind_cb(lv_event_t *e)
{
    s_kind = (int)(intptr_t)lv_event_get_user_data(e);
    refresh_attack();
}

static void slot_cb(lv_event_t *e)
{
    s_slot = (int)(intptr_t)lv_event_get_user_data(e);
    refresh_attack();
}

static void link_cb(lv_event_t *e)
{
    (void)e;
    s_link ^= 1;
    refresh_attack();
}

static void also_cb(lv_event_t *e)
{
    (void)e;
    s_also ^= 1;
    refresh_attack();
}

static void amount_delta(int dir)
{
    s_amount += dir;
    if (s_amount < 1) s_amount = 1;
    if (s_amount > 40) s_amount = 40;
    refresh_attack();
}

static void amt_cb(lv_event_t *e)
{
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    amount_delta(dir);
}

static void confirm_attack(void)
{
    lr_attack_t hit;
    memset(&hit, 0, sizeof hit);
    hit.from = (uint8_t)s_from;
    hit.kind = (uint8_t)s_kind;
    hit.slot = (uint8_t)s_slot;
    hit.lifelink = (uint8_t)s_link;
    hit.also_commander = (uint8_t)s_also;
    hit.amount = (int16_t)s_amount;
    if (s_to < 0) {
        for (int i = 0; i < g_game.player_count; i++) {
            if (i == s_from) continue;
            hit.targets[hit.ntargets++] = (uint8_t)i;
        }
    } else {
        hit.targets[0] = (uint8_t)s_to;
        hit.ntargets = 1;
    }
    lr_attack(&g_game, &hit, lv_tick_get());
    int danger = 0;
    for (uint8_t i = 0; i < hit.ntargets; i++) danger |= lr_danger(&g_game, hit.targets[i]);
    ui_note_change(danger ? LR_HAPT_WARN : LR_HAPT_CONFIRM);
    ui_goto(UI_ARENA);
}

static void confirm_cb(lv_event_t *e)
{
    (void)e;
    confirm_attack();
}

static lv_obj_t *attack_create(void)
{
    atk_scr = ui_screen_new();
    ui_magic_bg_add(atk_scr);
    atk_title = ui_header(atk_scr, "Attack", COL_ROSE, ev_back);
    lv_obj_t *col = ui_column(atk_scr);
    lv_obj_set_style_pad_row(col, 4, 0);
    lv_obj_set_y(col, 68);
    lv_obj_set_height(col, 382);
    atk_sub = ui_label(col, "", &lv_font_montserrat_16, COL_GOLD);
    const char *names[] = {
        LV_SYMBOL_MINUS " Damage",
        LV_SYMBOL_PLUS " Heal",
        LV_SYMBOL_CHARGE " Cmdr",
        LV_SYMBOL_WARNING " Infect"
    };
    const uint32_t kcols[] = { COL_LOSS, COL_GAIN, COL_GOLD, COL_VIOLET };
    lv_obj_t *grid = lv_obj_create(col);
    lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid, 268, 88);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(grid, 8, 0);
    lv_obj_set_style_pad_row(grid, 8, 0);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 4; i++) {
        atk_kind[i] = ui_button(grid, names[i], kind_cb, (void *)(intptr_t)i);
        lv_obj_set_size(atk_kind[i], 128, 38);
        lv_obj_set_style_border_color(atk_kind[i], lv_color_hex(kcols[i]), 0);
        lv_obj_set_style_border_opa(atk_kind[i], 170, 0);
        lv_obj_t *kl = lv_obj_get_child(atk_kind[i], 0);
        if (kl) lv_obj_set_style_text_font(kl, &lv_font_montserrat_16, 0);
    }
    lv_obj_t *slots = lv_obj_create(col);
    lv_obj_remove_style_all(slots);
    lv_obj_set_size(slots, 268, 40);
    lv_obj_set_flex_flow(slots, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(slots, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(slots, LV_OBJ_FLAG_SCROLLABLE);
    atk_slot[0] = ui_button(slots, LV_SYMBOL_CHARGE " Cmdr", slot_cb, (void *)(intptr_t)0);
    atk_slot[1] = ui_button(slots, LV_SYMBOL_COPY " Partner", slot_cb, (void *)(intptr_t)1);
    lv_obj_set_width(atk_slot[0], 124);
    lv_obj_set_width(atk_slot[1], 124);
    atk_link = ui_button(col, "Lifelink", link_cb, NULL);
    lv_obj_set_height(atk_link, 34);
    atk_also = ui_button(col, "Commander infect", also_cb, NULL);
    lv_obj_set_height(atk_also, 34);
    atk_amt = ui_label(col, "1", &lv_font_montserrat_40, COL_INK);
    lv_obj_t *row = lv_obj_create(col);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, 268, 42);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *minus = ui_button(row, LV_SYMBOL_MINUS, amt_cb, (void *)(intptr_t)-1);
    lv_obj_t *plus = ui_button(row, LV_SYMBOL_PLUS, amt_cb, (void *)(intptr_t)1);
    lv_obj_set_width(minus, 84);
    lv_obj_set_width(plus, 84);
    lv_obj_set_height(minus, 38);
    lv_obj_set_height(plus, 38);
    lv_obj_set_style_border_color(minus, lv_color_hex(COL_LOSS), 0);
    lv_obj_set_style_border_color(plus, lv_color_hex(COL_GAIN), 0);
    atk_warn = ui_label(col, "", &lv_font_montserrat_14, COL_LOSS);
    lv_obj_t *actions = lv_obj_create(col);
    lv_obj_remove_style_all(actions);
    lv_obj_set_size(actions, 268, 42);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(actions, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(actions, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *ok = ui_button(actions, LV_SYMBOL_OK " Apply", confirm_cb, NULL);
    lv_obj_t *cancel = ui_button(actions, LV_SYMBOL_CLOSE " Cancel", ev_back, NULL);
    lv_obj_set_width(ok, 124);
    lv_obj_set_width(cancel, 124);
    lv_obj_set_height(ok, 38);
    lv_obj_set_height(cancel, 38);
    lv_obj_set_style_bg_color(ok, lv_color_hex(0x1B5E38), 0);
    lv_obj_set_style_border_color(ok, lv_color_hex(COL_GAIN), 0);
    lv_obj_set_style_border_color(cancel, lv_color_hex(COL_ROSE), 0);
    return atk_scr;
}

static void attack_enter(void)
{
    if (!s_ready) {
        s_kind = LR_HIT_DMG;
        s_amount = 1;
        s_slot = 0;
    }
    s_ready = 0;
    if (s_amount < 1) s_amount = 1;
    refresh_attack();
}

static void attack_knob(int step)
{
    if (step > 8) step = 8;
    if (step < -8) step = -8;
    amount_delta(step);
    lr_port_haptic(LR_HAPT_TICK);
}

static void attack_back(void)
{
    ui_goto(UI_ARENA);
}

void ui_attack_open(int from, int to)
{
    s_from = from;
    s_to = to;
    s_kind = LR_HIT_DMG;
    s_amount = 1;
    s_slot = 0;
    s_link = 0;
    s_also = 0;
    s_ready = 1;
    ui_goto(UI_ATTACK);
}

void ui_attack_preset(int from, int to, int kind, int amount, int slot)
{
    s_from = from;
    s_to = to;
    s_kind = kind;
    s_amount = amount;
    s_slot = slot;
    s_link = 0;
    s_also = 0;
    s_ready = 1;
}

void ui_bind_attack(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = attack_create;
    ops->enter = attack_enter;
    ops->refresh = refresh_attack;
    ops->knob = attack_knob;
    ops->press = confirm_attack;
    ops->back = attack_back;
}

static void sheet_rebuild(void);

static void sheet_row_cb(lv_event_t *e)
{
    sheet_sel = (int)(intptr_t)lv_event_get_user_data(e);
    sheet_rebuild();
}

static void open_color_cb(lv_event_t *e)
{
    (void)e;
    ui_color_open(sheet_player);
}

static void open_cmdr_cb(lv_event_t *e)
{
    (void)e;
    ui_cmdr_open(sheet_player);
}

static void do_sheet_action(int stat)
{
    uint32_t now = lv_tick_get();
    if (stat == -2) lr_set_monarch(&g_game, sheet_player, now);
    else if (stat == -3) lr_set_initiative(&g_game, sheet_player, now);
    else if (stat == -4) lr_set_partner(&g_game, sheet_player, !(g_game.players[sheet_player].bits & LR_BIT_PARTNER));
    else if (stat == -5) {
        ui_name_open(sheet_player);
        return;
    } else if (stat == -6) {
        ui_cmdr_open(sheet_player);
        return;
    }
    ui_note_change(LR_HAPT_TICK);
    sheet_rebuild();
}

static void sheet_rebuild(void)
{
    if (!sheet_col) return;
    lv_obj_clean(sheet_col);
    sheet_n = 0;
    lr_player_t *p = &g_game.players[sheet_player];
    const lr_rules_t *r = lr_rules(g_game.mode);
    uint32_t pcol = lr_palette(p->color);
    if (sheet_hdr) {
        lv_label_set_text(sheet_hdr, p->name);
        lv_obj_set_style_text_color(sheet_hdr, lv_color_hex(lr_palette_ink(p->color)), 0);
    }

    ui_icon_button(sheet_col, LV_SYMBOL_TINT, "Seat color", lr_palette_name(p->color), pcol, open_color_cb, NULL);

    if (r->commander && g_game.player_count >= 2) {
        int worst = 0;
        for (int a = 0; a < g_game.player_count; a++) {
            for (int s = 0; s < 2; s++) {
                if (p->cmd[a][s] > worst) worst = p->cmd[a][s];
            }
        }
        char cval[16];
        snprintf(cval, sizeof cval, "%d / 21", worst);
        ui_icon_button(sheet_col, LV_SYMBOL_CHARGE, "Commander Dmg", cval,
                       worst >= 21 ? COL_LOSS : COL_ROSE, open_cmdr_cb, NULL);
    }

    struct {
        const char *label;
        const char *icon;
        uint32_t accent;
        int stat;
    } rows[14];
    int n = 0;
    rows[n].label = "Life";
    rows[n].icon = LV_SYMBOL_PLUS;
    rows[n].accent = COL_GAIN;
    rows[n].stat = LR_STAT_LIFE;
    n++;
    if (r->poison) {
        rows[n].label = "Poison";
        rows[n].icon = LV_SYMBOL_WARNING;
        rows[n].accent = 0xA3E635;
        rows[n].stat = LR_STAT_POISON;
        n++;
    }
    static const uint32_t c_accents[4] = { COL_CYAN, COL_AMBER, COL_VIOLET, COL_ROSE };
    for (int c = 0; c < LR_MAX_COUNTERS; c++) {
        rows[n].label = g_game.counter_def[c].name;
        rows[n].icon = LV_SYMBOL_CHARGE;
        rows[n].accent = c_accents[c & 3];
        rows[n].stat = LR_STAT_C0 + c;
        n++;
    }
    if (r->monarch) {
        rows[n].label = "Monarch";
        rows[n].icon = LV_SYMBOL_OK;
        rows[n].accent = COL_GOLD;
        rows[n].stat = -2;
        n++;
    }
    if (r->initiative) {
        rows[n].label = "Initiative";
        rows[n].icon = LV_SYMBOL_PLAY;
        rows[n].accent = COL_CYAN;
        rows[n].stat = -3;
        n++;
    }
    if (r->commander) {
        rows[n].label = "Partner";
        rows[n].icon = LV_SYMBOL_COPY;
        rows[n].accent = COL_VIOLET;
        rows[n].stat = -4;
        n++;
    }
    rows[n].label = "Rename";
    rows[n].icon = LV_SYMBOL_EDIT;
    rows[n].accent = COL_GAIN;
    rows[n].stat = -5;
    n++;
    if (sheet_sel >= n) sheet_sel = 0;
    sheet_n = n;

    for (int i = 0; i < n; i++) {
        char val[24] = "";
        int stat = rows[i].stat;
        sheet_stat[i] = stat;
        if (stat == LR_STAT_LIFE) snprintf(val, sizeof val, "%d", p->life);
        else if (stat == LR_STAT_POISON) snprintf(val, sizeof val, "%d", p->poison);
        else if (stat >= LR_STAT_C0 && stat <= LR_STAT_C3)
            snprintf(val, sizeof val, "%d", p->counter[stat - LR_STAT_C0]);
        else if (stat == -2) snprintf(val, sizeof val, "%s", (p->bits & LR_BIT_MONARCH) ? "On" : "Off");
        else if (stat == -3) snprintf(val, sizeof val, "%s", (p->bits & LR_BIT_INITIATIVE) ? "On" : "Off");
        else if (stat == -4) snprintf(val, sizeof val, "%s", (p->bits & LR_BIT_PARTNER) ? "On" : "Off");
        lv_obj_t *b = ui_icon_button(sheet_col, rows[i].icon, rows[i].label, val,
                                     rows[i].accent, sheet_row_cb, (void *)(intptr_t)i);
        if (i == sheet_sel) {
            lv_obj_set_style_bg_color(b, lv_color_hex(COL_PANEL_HI), 0);
            lv_obj_set_style_border_width(b, 2, 0);
        }
        sheet_rows[i] = b;
    }

    ui_icon_button(sheet_col, LV_SYMBOL_LEFT, "Back to table", NULL, COL_VIOLET, ev_back, NULL);
}

static lv_obj_t *sheet_create(void)
{
    sheet_scr = ui_screen_new();
    ui_magic_bg_add(sheet_scr);
    sheet_hdr = ui_header(sheet_scr, "Player", COL_INK, ev_back);
    sheet_col = ui_column(sheet_scr);
    lv_obj_add_flag(sheet_col, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(sheet_col, LV_DIR_VER);
    lv_obj_set_height(sheet_col, 368);
    lv_obj_set_y(sheet_col, 72);
    return sheet_scr;
}

static void sheet_enter(void)
{
    sheet_rebuild();
}

static void sheet_knob(int step)
{
    if (sheet_n <= 0) return;
    int stat = sheet_stat[sheet_sel];
    if (stat >= 0) {
        int mag = step;
        if (mag > 10) mag = 10;
        if (mag < -10) mag = -10;
        lr_stat_add(&g_game, sheet_player, (lr_stat_t)stat, mag, lv_tick_get());
        ui_note_change(LR_HAPT_TICK);
    }
    sheet_rebuild();
}

static void sheet_press(void)
{
    if (sheet_n <= 0) return;
    int stat = sheet_stat[sheet_sel];
    if (stat < 0) do_sheet_action(stat);
    else {
        sheet_sel = (sheet_sel + 1) % sheet_n;
        sheet_rebuild();
    }
}

void ui_sheet_open(int player)
{
    sheet_player = player;
    sheet_sel = 0;
    ui_goto(UI_SHEET);
}

void ui_bind_sheet(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = sheet_create;
    ops->enter = sheet_enter;
    ops->refresh = sheet_rebuild;
    ops->knob = sheet_knob;
    ops->press = sheet_press;
    ops->back = goto_arena;
}

static void cmdr_rebuild(void);

static void cmdr_def_cb(lv_event_t *e)
{
    cmdr_def = (int)(intptr_t)lv_event_get_user_data(e);
    cmdr_sel = 0;
    cmdr_rebuild();
}

static void cmdr_link_cb(lv_event_t *e)
{
    (void)e;
    cmdr_link_life ^= 1;
    cmdr_rebuild();
}

static void cmdr_step_row(int row_idx, int delta)
{
    if (row_idx < 0 || row_idx >= cmdr_n) return;
    int atk = cmdr_atk[row_idx];
    int slot = cmdr_slot[row_idx];
    int before = lr_danger(&g_game, cmdr_def);
    lr_cmd_add(&g_game, cmdr_def, atk, slot, delta, cmdr_link_life != 0, lv_tick_get());
    int after = lr_danger(&g_game, cmdr_def);
    ui_note_change(after && !before ? LR_HAPT_WARN : LR_HAPT_TICK);
    cmdr_rebuild();
}

static void cmdr_delta_cb(lv_event_t *e)
{
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    int row_idx = packed >> 1;
    int delta = (packed & 1) ? 1 : -1;
    cmdr_sel = row_idx;
    cmdr_step_row(row_idx, delta);
}

static void cmdr_row_sel_cb(lv_event_t *e)
{
    cmdr_sel = (int)(intptr_t)lv_event_get_user_data(e);
    cmdr_rebuild();
}

static void cmdr_rebuild(void)
{
    if (!cmdr_col) return;
    lv_obj_clean(cmdr_col);
    cmdr_n = 0;
    int n = g_game.player_count;
    if (n < 1) n = 1;
    if (cmdr_def < 0 || cmdr_def >= n) cmdr_def = 0;

    /* Defender selector pill strip */
    lv_obj_t *tabs = lv_obj_create(cmdr_col);
    lv_obj_remove_style_all(tabs);
    lv_obj_set_size(tabs, LV_PCT(100), 36);
    lv_obj_set_flex_flow(tabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tabs, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(tabs, 6, 0);
    lv_obj_remove_flag(tabs, LV_OBJ_FLAG_SCROLLABLE);

    int tab_w = n <= 4 ? 62 : 42;
    for (int i = 0; i < n; i++) {
        uint32_t col = lr_palette(g_game.players[i].color);
        bool on = (i == cmdr_def);
        lv_obj_t *tb = lv_button_create(tabs);
        lv_obj_remove_style_all(tb);
        lv_obj_set_size(tb, tab_w, 32);
        lv_obj_set_style_radius(tb, 12, 0);
        lv_obj_set_style_bg_color(tb, lv_color_hex(col), 0);
        lv_obj_set_style_bg_opa(tb, on ? 220 : 52, 0);
        lv_obj_set_style_border_width(tb, on ? 2 : 1, 0);
        lv_obj_set_style_border_color(tb, lv_color_hex(on ? COL_INK : col), 0);
        lv_obj_add_flag(tb, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(tb, LV_OBJ_FLAG_SCROLLABLE);
        ui_style_press(tb);
        lv_obj_t *tl = ui_label(tb, g_game.players[i].name, &lv_font_montserrat_14,
                                on ? COL_INK : lr_palette_ink(g_game.players[i].color));
        lv_obj_center(tl);
        lv_obj_add_event_cb(tb, cmdr_def_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    char sub[56];
    snprintf(sub, sizeof sub, "Damage dealt to %s  (Life %d)",
             g_game.players[cmdr_def].name, g_game.players[cmdr_def].life);
    ui_label(cmdr_col, sub, &lv_font_montserrat_14, lr_palette_ink(g_game.players[cmdr_def].color));

    /* Opponent commander damage rows */
    for (int a = 0; a < n; a++) {
        if (a == cmdr_def) continue;
        int slots = (g_game.players[a].bits & LR_BIT_PARTNER) ? 2 : 1;
        for (int s = 0; s < slots && cmdr_n < LR_MAX_PLAYERS * 2; s++) {
            int row_i = cmdr_n++;
            cmdr_atk[row_i] = a;
            cmdr_slot[row_i] = s;
        }
    }
    if (cmdr_sel >= cmdr_n) cmdr_sel = 0;

    for (int i = 0; i < cmdr_n; i++) {
        int a = cmdr_atk[i];
        int s = cmdr_slot[i];
        int dmg = lr_cmd_from(&g_game, cmdr_def, a, s);
        uint32_t acol = lr_palette(g_game.players[a].color);
        bool lethal = dmg >= 21;
        bool warn = dmg >= 15;
        bool sel = (i == cmdr_sel);

        lv_obj_t *row = lv_obj_create(cmdr_col);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 50);
        lv_obj_set_style_bg_color(row, lv_color_hex(sel ? COL_PANEL_HI : COL_PANEL), 0);
        lv_obj_set_style_bg_opa(row, 232, 0);
        lv_obj_set_style_border_width(row, sel ? 2 : 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(lethal ? COL_LOSS : acol), 0);
        lv_obj_set_style_border_opa(row, lethal ? 240 : 170, 0);
        lv_obj_set_style_radius(row, 16, 0);
        lv_obj_set_style_pad_hor(row, 8, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 6, 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(row, cmdr_row_sel_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        /* Color dot */
        lv_obj_t *dot = lv_obj_create(row);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 14, 14);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(acol), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        char nbuf[24];
        if (s == 1) snprintf(nbuf, sizeof nbuf, "%s P2", g_game.players[a].name);
        else snprintf(nbuf, sizeof nbuf, "%s", g_game.players[a].name);
        lv_obj_t *nl = ui_label(row, nbuf, &lv_font_montserrat_16, COL_INK);
        lv_obj_set_flex_grow(nl, 1);
        lv_obj_set_style_text_align(nl, LV_TEXT_ALIGN_LEFT, 0);

        lv_obj_t *minus = ui_button(row, LV_SYMBOL_MINUS, cmdr_delta_cb, (void *)(intptr_t)((i << 1) | 0));
        lv_obj_set_size(minus, 38, 34);
        lv_obj_set_style_radius(minus, 12, 0);
        lv_obj_set_style_bg_color(minus, lv_color_hex(0x2D1B30), 0);
        lv_obj_set_style_border_color(minus, lv_color_hex(COL_ROSE), 0);

        char vbuf[12];
        snprintf(vbuf, sizeof vbuf, "%d", dmg);
        lv_obj_t *vl = ui_label(row, vbuf, &lv_font_montserrat_22,
                                lethal ? COL_LOSS : (warn ? COL_AMBER : COL_INK));
        lv_obj_set_width(vl, 36);

        lv_obj_t *plus = ui_button(row, LV_SYMBOL_PLUS, cmdr_delta_cb, (void *)(intptr_t)((i << 1) | 1));
        lv_obj_set_size(plus, 38, 34);
        lv_obj_set_style_radius(plus, 12, 0);
        lv_obj_set_style_bg_color(plus, lv_color_hex(0x4F1728), 0);
        lv_obj_set_style_border_color(plus, lv_color_hex(COL_GOLD), 0);
    }

    if (cmdr_n == 0) {
        ui_label(cmdr_col, "Need 2+ players", &lv_font_montserrat_16, COL_MUTED);
    }

    ui_icon_button(cmdr_col, LV_SYMBOL_CHARGE, "Also deduct life",
                   cmdr_link_life ? "On" : "Off", COL_GOLD, cmdr_link_cb, NULL);
    ui_icon_button(cmdr_col, LV_SYMBOL_LEFT, "Back to table", NULL, COL_VIOLET, ev_back, NULL);
}

static lv_obj_t *cmdr_create(void)
{
    cmdr_scr = ui_screen_new();
    ui_magic_bg_add(cmdr_scr);
    ui_header(cmdr_scr, "Cmdr Dmg", COL_ROSE, ev_back);
    cmdr_col = ui_column(cmdr_scr);
    lv_obj_add_flag(cmdr_col, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(cmdr_col, LV_DIR_VER);
    lv_obj_set_height(cmdr_col, 368);
    lv_obj_set_y(cmdr_col, 72);
    return cmdr_scr;
}

static void cmdr_enter(void)
{
    cmdr_rebuild();
}

static void cmdr_knob(int step)
{
    if (cmdr_n <= 0 || step == 0) return;
    int mag = step > 5 ? 5 : (step < -5 ? -5 : step);
    cmdr_step_row(cmdr_sel, mag);
}

static void cmdr_press(void)
{
    if (cmdr_n <= 0) return;
    cmdr_sel = (cmdr_sel + 1) % cmdr_n;
    cmdr_rebuild();
}

void ui_cmdr_open(int player)
{
    cmdr_def = player;
    cmdr_sel = 0;
    ui_goto(UI_CMDR);
}

void ui_bind_cmdr(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = cmdr_create;
    ops->enter = cmdr_enter;
    ops->refresh = cmdr_rebuild;
    ops->knob = cmdr_knob;
    ops->press = cmdr_press;
    ops->back = goto_arena;
}

static void menu_highlight(void)
{
    for (int i = 0; i < menu_n; i++) {
        if (!menu_rows[i]) continue;
        lv_obj_set_style_bg_color(menu_rows[i], lv_color_hex(i == menu_sel ? COL_PANEL_HI : COL_PANEL), 0);
    }
    if (menu_rows[menu_sel]) lv_obj_scroll_to_view(menu_rows[menu_sel], LV_ANIM_ON);
}

static void menu_show_edit(bool on)
{
    if (!menu_edit_box) return;
    if (on) lv_obj_remove_flag(menu_edit_box, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(menu_edit_box, LV_OBJ_FLAG_HIDDEN);
    if (on) {
        char buf[8];
        snprintf(buf, sizeof buf, "%d", menu_val);
        lv_label_set_text(menu_edit_num, buf);
    }
}

static void yes_mode(void);
static lr_mode_t s_pending_mode;

static void yes_mode(void)
{
    lr_set_mode(&g_game, s_pending_mode, lv_tick_get());
    ui_arena_invalidate();
    ui_note_change(LR_HAPT_CONFIRM);
}

static void yes_new(void)
{
    lr_new_game(&g_game, lv_tick_get());
    ui_arena_invalidate();
    ui_note_change(LR_HAPT_CONFIRM);
    ui_goto(UI_ARENA);
}

static void menu_activate(void)
{
    char body[72];
    switch (menu_sel) {
    case 0:
        ui_cmdr_open(g_game.focused);
        break;
    case 1:
        s_pending_mode = (lr_mode_t)((g_game.mode + 1) % LR_MODE_COUNT);
        snprintf(body, sizeof body, "Start %s? Life totals reset.", lr_rules(s_pending_mode)->label);
        ui_confirm("Format", body, yes_mode);
        break;
    case 2: {
        int n = g_game.player_count + 1;
        if (n > LR_MAX_PLAYERS) n = 1;
        lr_set_player_count(&g_game, n);
        ui_arena_invalidate();
        ui_note_change(LR_HAPT_TICK);
        break;
    }
    case 3:
        ui_color_open(g_game.focused);
        break;
    case 4:
        menu_edit = 1;
        menu_val = g_game.starting_life;
        menu_show_edit(true);
        break;
    case 5:
        menu_edit = 2;
        menu_val = g_game.brightness ? g_game.brightness : 80;
        menu_show_edit(true);
        break;
    case 6:
        lr_cycle_daynight(&g_game, lv_tick_get());
        ui_note_change(LR_HAPT_TICK);
        break;
    case 7:
        g_game.timer_on ^= 1;
        ui_note_change(LR_HAPT_TICK);
        break;
    case 8:
        menu_edit = 3;
        menu_val = g_game.turn_limit_s;
        menu_show_edit(true);
        break;
    case 9:
        g_game.knob_invert ^= 1;
        ui_note_change(LR_HAPT_TICK);
        break;
    case 10:
        g_game.sync_on ^= 1;
        lr_port_sync_enable(g_game.sync_on);
        ui_note_change(LR_HAPT_CONFIRM);
        break;
    case 11:
        menu_edit = 4;
        menu_val = g_game.group_id;
        menu_show_edit(true);
        break;
    case 12:
        ui_goto(UI_LOG);
        break;
    case 13:
        ui_goto(UI_DICE);
        break;
    case 14:
        ui_name_open(g_game.focused);
        break;
    case 15:
        ui_confirm("New game", "Reset life, poison and commander damage?", yes_new);
        break;
    default:
        break;
    }
}

static void menu_row_cb(lv_event_t *e)
{
    menu_sel = (int)(intptr_t)lv_event_get_user_data(e);
    menu_highlight();
    menu_activate();
}

static void commit_edit(void)
{
    if (menu_edit == 1) g_game.starting_life = (int16_t)menu_val;
    else if (menu_edit == 2) {
        g_game.brightness = (uint8_t)menu_val;
        lr_port_set_brightness(menu_val);
    } else if (menu_edit == 3) g_game.turn_limit_s = (uint16_t)menu_val;
    else if (menu_edit == 4) g_game.group_id = (uint8_t)menu_val;
    menu_edit = 0;
    menu_show_edit(false);
    ui_note_change(LR_HAPT_CONFIRM);
}

static const char *menu_value(int i, char *dst, size_t n)
{
    switch (i) {
    case 1:
        snprintf(dst, n, "%s", lr_rules(g_game.mode)->label);
        break;
    case 2:
        snprintf(dst, n, "%d", g_game.player_count);
        break;
    case 3:
        snprintf(dst, n, "%s", lr_palette_name(g_game.players[g_game.focused].color));
        break;
    case 4:
        snprintf(dst, n, "%d", g_game.starting_life);
        break;
    case 5:
        snprintf(dst, n, "%d%%", g_game.brightness);
        break;
    case 6:
        snprintf(dst, n, "%s", g_game.daynight == 1 ? "Day" : g_game.daynight == 2 ? "Night" : "Off");
        break;
    case 7:
        snprintf(dst, n, "%s", g_game.timer_on ? "On" : "Off");
        break;
    case 8:
        if (g_game.turn_limit_s) snprintf(dst, n, "%us", g_game.turn_limit_s);
        else snprintf(dst, n, "Off");
        break;
    case 9:
        snprintf(dst, n, "%s", g_game.knob_invert ? "Rev" : "Norm");
        break;
    case 10:
        snprintf(dst, n, "%s", g_game.sync_on ? "On" : "Off");
        break;
    case 11:
        snprintf(dst, n, "%u", g_game.group_id);
        break;
    default:
        dst[0] = 0;
        break;
    }
    return dst;
}

static void menu_fill(void)
{
    static const struct {
        const char *icon;
        const char *label;
        uint32_t accent;
    } items[] = {
        { LV_SYMBOL_CHARGE,   "Commander Dmg",  COL_ROSE   },
        { LV_SYMBOL_SHUFFLE,  "Format",         COL_VIOLET },
        { LV_SYMBOL_COPY,     "Players",        COL_CYAN   },
        { LV_SYMBOL_TINT,     "Seat color",     COL_GOLD   },
        { LV_SYMBOL_PLUS,     "Starting life",  COL_GAIN   },
        { LV_SYMBOL_EYE_OPEN, "Brightness",     COL_AMBER  },
        { LV_SYMBOL_LOOP,     "Day / Night",    0x60A5FA   },
        { LV_SYMBOL_PLAY,     "Turn timer",     0x2DD4BF   },
        { LV_SYMBOL_BELL,     "Turn limit",     0xFB923C   },
        { LV_SYMBOL_REFRESH,  "Knob direction", COL_VIOLET },
        { LV_SYMBOL_WIFI,     "ESP-NOW sync",   COL_CYAN   },
        { LV_SYMBOL_GPS,      "Sync group",     0x818CF8   },
        { LV_SYMBOL_LIST,     "Action log",     COL_GOLD   },
        { LV_SYMBOL_SHUFFLE,  "Dice",           0xF472B6   },
        { LV_SYMBOL_EDIT,     "Rename player",  COL_GAIN   },
        { LV_SYMBOL_POWER,    "New game",       COL_LOSS   },
    };
    menu_n = (int)(sizeof items / sizeof items[0]);
    lv_obj_clean(menu_col);
    for (int i = 0; i < menu_n; i++) {
        char value[24];
        menu_value(i, value, sizeof value);
        uint32_t acc = (i == 3) ? lr_palette(g_game.players[g_game.focused].color) : items[i].accent;
        menu_rows[i] = ui_icon_button(menu_col, items[i].icon, items[i].label, value,
                                      acc, menu_row_cb, (void *)(intptr_t)i);
    }
    char about[96];
    snprintf(about, sizeof about, "%s", lr_port_device_name());
    ui_label(menu_col, about, &lv_font_montserrat_14, COL_MUTED);
    if (lr_port_is_emulator())
        ui_label(menu_col, "Wheel or arrows turn the knob", &lv_font_montserrat_14, COL_MUTED);
    ui_icon_button(menu_col, LV_SYMBOL_LEFT, "Back to table", NULL, COL_VIOLET, ev_back, NULL);
    menu_highlight();
}

static void menu_knob(int step);
static void menu_press(void);
static void menu_back(void);

static void menu_adjust_cb(lv_event_t *e)
{
    menu_knob((int)(intptr_t)lv_event_get_user_data(e));
}

static void menu_finish_cb(lv_event_t *e)
{
    if (lv_event_get_user_data(e)) menu_press();
    else menu_back();
}

static lv_obj_t *menu_create(void)
{
    menu_scr = ui_screen_new();
    ui_magic_bg_add(menu_scr);
    ui_header(menu_scr, "Menu", COL_GOLD, ev_back);
    menu_col = ui_column(menu_scr);
    lv_obj_add_flag(menu_col, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(menu_col, LV_DIR_VER);
    lv_obj_set_height(menu_col, 368);
    lv_obj_set_y(menu_col, 72);

    menu_edit_box = lv_obj_create(menu_scr);
    lv_obj_remove_style_all(menu_edit_box);
    lv_obj_set_size(menu_edit_box, 480, 480);
    lv_obj_set_style_bg_color(menu_edit_box, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(menu_edit_box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(menu_edit_box, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(menu_edit_box, true, 0);
    lv_obj_remove_flag(menu_edit_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *hint = ui_label(menu_edit_box, "Turn or tap to adjust", &lv_font_montserrat_16, COL_MUTED);
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, -56);
    menu_edit_num = ui_label(menu_edit_box, "0", &lv_font_montserrat_48, COL_INK);
    lv_obj_center(menu_edit_num);
    lv_obj_t *minus = ui_button(menu_edit_box, LV_SYMBOL_MINUS, menu_adjust_cb, (void *)(intptr_t)-1);
    lv_obj_t *plus = ui_button(menu_edit_box, LV_SYMBOL_PLUS, menu_adjust_cb, (void *)(intptr_t)1);
    lv_obj_set_width(minus, 58);
    lv_obj_set_width(plus, 58);
    lv_obj_align(minus, LV_ALIGN_CENTER, -86, 0);
    lv_obj_align(plus, LV_ALIGN_CENTER, 86, 0);
    lv_obj_t *cancel = ui_button(menu_edit_box, "Cancel", menu_finish_cb, NULL);
    lv_obj_t *apply = ui_button(menu_edit_box, "Apply", menu_finish_cb, (void *)(intptr_t)1);
    lv_obj_set_width(cancel, 112);
    lv_obj_set_width(apply, 112);
    lv_obj_align(cancel, LV_ALIGN_CENTER, -63, 72);
    lv_obj_align(apply, LV_ALIGN_CENTER, 63, 72);
    lv_obj_add_flag(menu_edit_box, LV_OBJ_FLAG_HIDDEN);
    return menu_scr;
}

static void menu_enter(void)
{
    menu_edit = 0;
    menu_show_edit(false);
    menu_fill();
}

static void menu_knob(int step)
{
    if (menu_edit) {
        int mag = step;
        if (menu_edit == 2) mag = step > 0 ? 5 : -5;
        menu_val += mag;
        int lo = 0, hi = 99;
        if (menu_edit == 1) {
            lo = 1;
            hi = 999;
        }
        if (menu_edit == 2) {
            lo = 5;
            hi = 100;
        }
        if (menu_edit == 3) {
            lo = 0;
            hi = 600;
        }
        if (menu_edit == 4) {
            lo = 0;
            hi = 255;
        }
        if (menu_val < lo) menu_val = lo;
        if (menu_val > hi) menu_val = hi;
        menu_show_edit(true);
        lr_port_haptic(LR_HAPT_TICK);
        return;
    }
    if (menu_n <= 0) return;
    if (step > 0) menu_sel = (menu_sel + 1) % menu_n;
    else if (step < 0) menu_sel = (menu_sel + menu_n - 1) % menu_n;
    menu_highlight();
    lr_port_haptic(LR_HAPT_TICK);
}

static void menu_press(void)
{
    if (menu_edit) commit_edit();
    else menu_activate();
    if (!menu_edit && ui_screen() == UI_MENU) menu_fill();
}

static void menu_back(void)
{
    if (menu_edit) {
        menu_edit = 0;
        menu_show_edit(false);
        return;
    }
    ui_goto(UI_ARENA);
}

void ui_bind_menu(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = menu_create;
    ops->enter = menu_enter;
    ops->refresh = menu_fill;
    ops->knob = menu_knob;
    ops->press = menu_press;
    ops->back = menu_back;
}

static void log_fill(void)
{
    lv_obj_clean(log_col);
    if (g_game.log_n == 0) ui_label(log_col, "Nothing yet", &lv_font_montserrat_16, COL_MUTED);
    for (int i = g_game.log_n - 1; i >= 0; i--)
        ui_label(log_col, g_game.log[i], &lv_font_montserrat_16, COL_INK);
    ui_icon_button(log_col, LV_SYMBOL_LEFT, "Back to table", NULL, COL_VIOLET, ev_back, NULL);
}

static lv_obj_t *log_create(void)
{
    log_scr = ui_screen_new();
    ui_magic_bg_add(log_scr);
    ui_header(log_scr, "Action Log", COL_GOLD, ev_back);
    log_col = ui_column(log_scr);
    lv_obj_add_flag(log_col, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(log_col, LV_DIR_VER);
    lv_obj_set_height(log_col, 368);
    lv_obj_set_y(log_col, 72);
    return log_scr;
}

static void log_knob(int step)
{
    lv_obj_scroll_by(log_col, 0, step > 0 ? -36 : 36, LV_ANIM_ON);
}

void ui_bind_log(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = log_create;
    ops->enter = log_fill;
    ops->refresh = log_fill;
    ops->knob = log_knob;
    ops->press = goto_arena;
    ops->back = goto_arena;
}

static const char *k_die_name[] = {"Coin", "d4", "d6", "d8", "d10", "d12", "d20", "d100"};
static const int k_die_faces[] = {2, 4, 6, 8, 10, 12, 20, 100};

static int die_roll(int faces)
{
    die_rng = die_rng * 1664525u + 1013904223u;
    if (die_rng == 0) die_rng = 1;
    return (int)(die_rng % (uint32_t)faces);
}

static void die_show(int face, bool final)
{
    if (die_i == 0) lv_label_set_text(die_big, face ? "Tails" : "Heads");
    else {
        char buf[16];
        snprintf(buf, sizeof buf, "%d", (int)face);
        /* face is already 0..faces-1 during scramble; final stores 1..faces */
        if (final) snprintf(buf, sizeof buf, "%d", face);
        lv_label_set_text(die_big, buf);
    }
    for (int i = 0; i < 8; i++) {
        lv_obj_set_style_bg_color(die_chips[i], lv_color_hex(i == die_i ? COL_PANEL_HI : COL_PANEL), 0);
    }
}

static void die_exec(void *var, int32_t v)
{
    (void)var;
    if (v >= 12) {
        die_show(die_result, true);
        return;
    }
    int faces = k_die_faces[die_i];
    int show = die_roll(faces);
    if (die_i == 0) lv_label_set_text(die_big, show ? "Tails" : "Heads");
    else {
        char buf[16];
        snprintf(buf, sizeof buf, "%d", show + 1);
        lv_label_set_text(die_big, buf);
    }
}

static void die_start(void)
{
    if (die_rng == 1) die_rng = lv_tick_get() | 1u;
    int faces = k_die_faces[die_i];
    die_result = die_roll(faces) + 1;
    char line[48];
    if (die_i == 0) snprintf(line, sizeof line, "Coin  %s", die_result == 1 ? "Tails" : "Heads");
    else snprintf(line, sizeof line, "%s  %d", k_die_name[die_i], die_result);
    /* log through a tiny life-less note by pushing via attack? Keep it local on the label. */
    lv_label_set_text(die_name, line);
    lv_anim_delete(die_big, die_exec);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, die_big);
    lv_anim_set_values(&a, 0, 12);
    lv_anim_set_duration(&a, 520);
    lv_anim_set_exec_cb(&a, die_exec);
    lv_anim_start(&a);
    lr_port_haptic(LR_HAPT_CONFIRM);
}

static void die_chip_cb(lv_event_t *e)
{
    die_i = (int)(intptr_t)lv_event_get_user_data(e);
    lv_label_set_text(die_name, k_die_name[die_i]);
    die_show(die_i == 0 ? 0 : k_die_faces[die_i], true);
}

static lv_obj_t *dice_create(void)
{
    die_scr = ui_screen_new();
    ui_magic_bg_add(die_scr);
    ui_header(die_scr, "Dice", 0xF472B6, ev_back);
    lv_obj_t *col = ui_column(die_scr);
    lv_obj_set_y(col, 72);
    lv_obj_set_height(col, 372);
    die_big = ui_label(col, "?", &lv_font_montserrat_48, COL_GOLD);
    die_name = ui_label(col, "d20", &lv_font_montserrat_16, COL_CYAN);
    lv_obj_t *grid = lv_obj_create(col);
    lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid, 268, 92);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(grid, 8, 0);
    lv_obj_set_style_pad_row(grid, 8, 0);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 8; i++) {
        die_chips[i] = ui_button(grid, k_die_name[i], die_chip_cb, (void *)(intptr_t)i);
        lv_obj_set_size(die_chips[i], 60, 38);
    }
    ui_icon_button(col, LV_SYMBOL_SHUFFLE, "Roll", NULL, 0xF472B6, ev_roll, NULL);
    ui_icon_button(col, LV_SYMBOL_LEFT, "Back to table", NULL, COL_VIOLET, ev_back, NULL);
    die_i = 6;
    return die_scr;
}

static void dice_enter(void)
{
    lv_label_set_text(die_name, k_die_name[die_i]);
    die_show(0, true);
}

static void dice_knob(int step)
{
    if (step > 0) die_i = (die_i + 1) % 8;
    else if (step < 0) die_i = (die_i + 7) % 8;
    lv_label_set_text(die_name, k_die_name[die_i]);
    die_show(0, true);
    lr_port_haptic(LR_HAPT_TICK);
}

void ui_bind_dice(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = dice_create;
    ops->enter = dice_enter;
    ops->knob = dice_knob;
    ops->press = die_start;
    ops->back = goto_arena;
}

static void name_paint(void)
{
    lv_label_set_text(name_cur, name_buf[0] ? name_buf : " ");
    char ch[2] = {k_chars[name_ch], 0};
    lv_label_set_text(name_big, ch);
}

static void name_append(void)
{
    size_t n = strlen(name_buf);
    if (n + 1 >= sizeof name_buf) return;
    name_buf[n] = k_chars[name_ch];
    name_buf[n + 1] = 0;
    name_paint();
}

static void name_del(lv_event_t *e)
{
    (void)e;
    size_t n = strlen(name_buf);
    if (n) name_buf[n - 1] = 0;
    name_paint();
}

static void name_done(lv_event_t *e)
{
    (void)e;
    lr_set_name(&g_game, name_player, name_buf);
    ui_arena_invalidate();
    ui_note_change(LR_HAPT_CONFIRM);
    ui_goto(UI_ARENA);
}

static lv_obj_t *name_create(void)
{
    name_scr = ui_screen_new();
    ui_magic_bg_add(name_scr);
    ui_header(name_scr, "Rename", COL_GAIN, ev_back);
    lv_obj_t *col = ui_column(name_scr);
    lv_obj_set_y(col, 72);
    lv_obj_set_height(col, 372);
    name_cur = ui_label(col, "", &lv_font_montserrat_28, COL_INK);
    name_big = ui_label(col, "A", &lv_font_montserrat_48, COL_GOLD);
    ui_label(col, "Turn, press to add", &lv_font_montserrat_14, COL_MUTED);
    ui_icon_button(col, LV_SYMBOL_BACKSPACE, "Delete", NULL, COL_ROSE, name_del, NULL);
    ui_icon_button(col, LV_SYMBOL_OK, "Save name", NULL, COL_GAIN, name_done, NULL);
    return name_scr;
}

static void name_enter(void)
{
    name_paint();
}

static void name_knob(int step)
{
    int n = (int)strlen(k_chars);
    if (step > 0) name_ch = (name_ch + 1) % n;
    else if (step < 0) name_ch = (name_ch + n - 1) % n;
    name_paint();
    lr_port_haptic(LR_HAPT_TICK);
}

void ui_name_open(int player)
{
    name_player = player;
    name_ch = 0;
    memset(name_buf, 0, sizeof name_buf);
    strncpy(name_buf, g_game.players[player].name, sizeof name_buf - 1);
    ui_goto(UI_NAME);
}

void ui_bind_name(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = name_create;
    ops->enter = name_enter;
    ops->knob = name_knob;
    ops->press = name_append;
    ops->back = goto_arena;
}

static int color_player;
static int color_sel;
static lv_obj_t *color_scr;
static lv_obj_t *color_title;
static lv_obj_t *color_name;
static lv_obj_t *color_dot[16];

static void color_apply(int index)
{
    if (color_player < 0 || color_player >= g_game.player_count) return;
    g_game.players[color_player].color = (uint8_t)index;
    ui_arena_invalidate();
    ui_note_change(LR_HAPT_CONFIRM);
    ui_goto(UI_ARENA);
}

static void color_pick_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    color_apply((int)(intptr_t)lv_event_get_user_data(e));
}

static void color_style_sel(void)
{
    int n = lr_palette_count();
    for (int i = 0; i < n; i++) {
        if (!color_dot[i]) continue;
        int on = i == color_sel;
        lv_obj_set_style_border_width(color_dot[i], on ? 4 : 0, 0);
        lv_obj_set_style_transform_scale(color_dot[i], on ? 292 : 256, 0);
    }
    if (color_name) {
        lv_label_set_text(color_name, lr_palette_name((uint8_t)color_sel));
        lv_obj_set_style_text_color(color_name, lv_color_hex(lr_palette_ink((uint8_t)color_sel)), 0);
    }
    if (color_title && color_player >= 0 && color_player < g_game.player_count) {
        lv_label_set_text(color_title, g_game.players[color_player].name);
        lv_obj_set_style_text_color(color_title, lv_color_hex(lr_palette_ink(g_game.players[color_player].color)), 0);
    }
}

static void dot_scale(void *obj, int32_t v)
{
    lv_obj_set_style_transform_scale(obj, v, 0);
}

static lv_obj_t *color_create(void)
{
    color_scr = ui_screen_new();
    ui_magic_bg_add(color_scr);
    color_title = ui_header(color_scr, "Seat Color", COL_GOLD, ev_back);
    color_name = ui_label(color_scr, "", &lv_font_montserrat_28, COL_INK);
    lv_obj_align(color_name, LV_ALIGN_CENTER, 0, 142);
    lv_obj_t *hint = ui_label(color_scr, "Turn, or tap a color", &lv_font_montserrat_14, COL_MUTED);
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, 174);

    int n = lr_palette_count();
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) {
        int col = i % 3;
        int row = i / 3;
        lv_obj_t *dot = lv_button_create(color_scr);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 64, 64);
        lv_obj_set_pos(dot, 240 - 112 + col * 80, 128 + row * 80);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(lr_palette((uint8_t)i)), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(dot, lv_color_hex(COL_INK), 0);
        lv_obj_set_style_transform_pivot_x(dot, 32, 0);
        lv_obj_set_style_transform_pivot_y(dot, 32, 0);
        ui_style_press(dot);
        lv_obj_add_event_cb(dot, color_pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        color_dot[i] = dot;
    }
    return color_scr;
}

static void color_enter(void)
{
    int n = lr_palette_count();
    if (color_player >= 0 && color_player < g_game.player_count)
        color_sel = g_game.players[color_player].color % n;
    color_style_sel();
    for (int i = 0; i < n && i < 16; i++) {
        if (!color_dot[i]) continue;
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, color_dot[i]);
        lv_anim_set_values(&a, 40, i == color_sel ? 292 : 256);
        lv_anim_set_duration(&a, 280);
        lv_anim_set_delay(&a, (uint32_t)i * 35);
        lv_anim_set_exec_cb(&a, dot_scale);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
}

static void color_knob(int step)
{
    int n = lr_palette_count();
    if (n < 1) return;
    if (step > 0) color_sel = (color_sel + 1) % n;
    else if (step < 0) color_sel = (color_sel + n - 1) % n;
    color_style_sel();
    lr_port_haptic(LR_HAPT_TICK);
}

static void color_press(void)
{
    color_apply(color_sel);
}

void ui_color_open(int player)
{
    color_player = player;
    if (player >= 0 && player < LR_MAX_PLAYERS) color_sel = g_game.players[player].color;
    ui_goto(UI_COLOR);
}

void ui_bind_color(ui_ops_t *ops)
{
    memset(ops, 0, sizeof *ops);
    ops->create = color_create;
    ops->enter = color_enter;
    ops->refresh = color_style_sel;
    ops->knob = color_knob;
    ops->press = color_press;
    ops->back = goto_arena;
}
