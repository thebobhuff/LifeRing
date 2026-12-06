#include "model.h"

#include <stdio.h>
#include <string.h>

static const lr_rules_t k_rules[LR_MODE_COUNT] = {
    {"standard", "Standard", 20, -999, 2, 0, 1, 1, 1, 1},
    {"commander", "Commander", 40, -999, 4, 1, 1, 1, 1, 1},
    {"custom", "Custom", 30, -999, 4, 1, 1, 1, 1, 1},
    {"dnd", "D&D HP", 20, 0, 4, 0, 0, 0, 0, 0},
};

/* Arc is the seat color. Ink is the life-total color: every ink is light
 * enough to read on the near-black dial, including Black and Gray. */
static const struct {
    uint32_t arc;
    uint32_t ink;
    const char *name;
} k_palette[] = {
    {0xF4F0E6, 0xF7F4EC, "White"},
    {0x2F6FE6, 0x8EBEFF, "Blue"},
    {0x5C5670, 0xE4DCF2, "Black"},
    {0xE23B32, 0xFF8A80, "Red"},
    {0x1C9A62, 0x5EE6A8, "Green"},
    {0xE86A12, 0xFFB06A, "Orange"},
    {0xD63D86, 0xFFA3C7, "Pink"},
    {0x128E96, 0x6FE3DC, "Teal"},
    {0x8B93A1, 0xD5DAE3, "Gray"},
};

static const lr_counter_def_t k_mtg_counters[LR_MAX_COUNTERS] = {
    {"Energy", 99},
    {"Experience", 99},
    {"Ticket", 99},
    {"Rad", 99},
};

static const lr_counter_def_t k_dnd_counters[LR_MAX_COUNTERS] = {
    {"Temp", 99},
    {"Exhaust", 6},
    {"Inspire", 1},
    {"Death", 3},
};

const lr_rules_t *lr_rules(lr_mode_t mode)
{
    if (mode < 0 || mode >= LR_MODE_COUNT) mode = LR_MODE_COMMANDER;
    return &k_rules[mode];
}

static uint8_t palette_index(uint8_t index)
{
    return (uint8_t)(index % (uint8_t)(sizeof k_palette / sizeof k_palette[0]));
}

uint32_t lr_palette(uint8_t index)
{
    return k_palette[palette_index(index)].arc;
}

uint32_t lr_palette_ink(uint8_t index)
{
    return k_palette[palette_index(index)].ink;
}

const char *lr_palette_name(uint8_t index)
{
    return k_palette[palette_index(index)].name;
}

uint8_t lr_palette_count(void)
{
    return (uint8_t)(sizeof k_palette / sizeof k_palette[0]);
}

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static void copy_name(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    if (!src) src = "";
    for (; i + 1 < n && src[i]; i++) dst[i] = src[i];
    dst[i] = 0;
}

static void default_name(char *dst, size_t n, int i)
{
    if (n < 3) {
        if (n) dst[0] = 0;
        return;
    }
    dst[0] = 'P';
    dst[1] = (char)('1' + (i < 0 ? 0 : i > 8 ? 8 : i));
    dst[2] = 0;
}

static void log_note(lr_game_t *g, const char *text, bool live)
{
    if (live && g->log_live && g->log_n > 0) {
        snprintf(g->log[g->log_n - 1], LR_LOG_LEN, "%s", text);
        return;
    }
    if (g->log_n >= LR_LOG_MAX) {
        memmove(g->log[0], g->log[1], sizeof g->log[0] * (LR_LOG_MAX - 1));
        g->log_n = LR_LOG_MAX - 1;
    }
    snprintf(g->log[g->log_n], LR_LOG_LEN, "%s", text);
    g->log_n++;
    g->log_live = live ? 1 : 0;
}

void lr_txn_close(lr_game_t *g)
{
    if (g->undo_n == 0) return;
    g->undo[g->undo_n - 1].open = 0;
    g->log_live = 0;
}

static lr_txn_t *txn_push(lr_game_t *g, uint32_t now_ms)
{
    lr_txn_close(g);
    if (g->undo_n >= LR_UNDO_MAX) {
        memmove(&g->undo[0], &g->undo[1], sizeof(lr_txn_t) * (LR_UNDO_MAX - 1));
        g->undo_n = LR_UNDO_MAX - 1;
    }
    lr_txn_t *t = &g->undo[g->undo_n++];
    memset(t, 0, sizeof *t);
    t->open = 1;
    t->ms = now_ms;
    return t;
}

static lr_op_t *txn_op(lr_txn_t *t)
{
    if (t->n >= LR_OPS_MAX) return NULL;
    return &t->op[t->n++];
}

static void seed_player(lr_game_t *g, int i, bool fresh_life)
{
    lr_player_t *p = &g->players[i];
    if (p->name[0] == 0) {
        p->color = (uint8_t)(i % lr_palette_count());
        default_name(p->name, sizeof p->name, i);
    }
    if (p->cmdr[0][0] == 0) copy_name(p->cmdr[0], sizeof p->cmdr[0], "Cmdr");
    if (p->cmdr[1][0] == 0) copy_name(p->cmdr[1], sizeof p->cmdr[1], "Partner");
    if (fresh_life) {
        p->life = g->starting_life;
        p->delta = 0;
        p->delta_ms = 0;
        p->poison = 0;
        p->bits &= (uint8_t)~(LR_BIT_MONARCH | LR_BIT_INITIATIVE);
        memset(p->cmd, 0, sizeof p->cmd);
        memset(p->counter, 0, sizeof p->counter);
        p->turn_ms = 0;
    }
}

static void load_counters(lr_game_t *g)
{
    const lr_counter_def_t *src = (g->mode == LR_MODE_DND) ? k_dnd_counters : k_mtg_counters;
    memcpy(g->counter_def, src, sizeof g->counter_def);
}

void lr_new_game(lr_game_t *g, uint32_t now_ms)
{
    g->undo_n = 0;
    g->log_n = 0;
    g->log_live = 0;
    g->focused = 0;
    g->turn = 0;
    g->daynight = 0;
    g->turn_stamp_ms = now_ms;
    for (int i = 0; i < LR_MAX_PLAYERS; i++) seed_player(g, i, true);
    log_note(g, "New game", false);
}

void lr_set_player_count(lr_game_t *g, int n)
{
    if (n < 1) n = 1;
    if (n > LR_MAX_PLAYERS) n = LR_MAX_PLAYERS;
    for (int i = g->player_count; i < n; i++) seed_player(g, i, true);
    g->player_count = (uint8_t)n;
    if (g->focused >= g->player_count) g->focused = 0;
    if (g->turn >= g->player_count) g->turn = 0;
}

void lr_set_mode(lr_game_t *g, lr_mode_t mode, uint32_t now_ms)
{
    if (mode < 0 || mode >= LR_MODE_COUNT) mode = LR_MODE_COMMANDER;
    const lr_rules_t *r = &k_rules[mode];
    g->mode = mode;
    g->starting_life = r->starting_life;
    load_counters(g);
    g->player_count = 0;
    lr_set_player_count(g, r->default_players);
    lr_new_game(g, now_ms);
}

void lr_game_init(lr_game_t *g, lr_mode_t mode)
{
    memset(g, 0, sizeof *g);
    g->brightness = 80;
    g->group_id = 1;
    g->device_id = 0xA11CE001u;
    g->timer_on = 1;
    lr_set_mode(g, mode, 0);
}

int lr_knob_step(lr_knob_t *k, uint32_t now_ms, int detents)
{
    if (!k || detents == 0) return 0;
    int dir = detents > 0 ? 1 : -1;
    int count = iabs(detents);
    if (count > 4) count = 4;
    int total = 0;
    for (int i = 0; i < count; i++) {
        uint32_t now = now_ms;
        if (count > 1) now = k->last_ms + 18;
        uint32_t dt = (k->last_ms == 0) ? 1000u : (now - k->last_ms);
        int fresh = (k->last_ms == 0) || k->last_dir != dir || dt > 240;
        if (fresh) k->burst = 0;
        else if (k->burst < 30) k->burst++;
        k->last_dir = (int8_t)dir;
        k->last_ms = now;
        int step = 1;
        if (!fresh && (k->burst >= 7 || dt <= 30)) step = 10;
        else if (!fresh && (k->burst >= 4 || dt <= 55)) step = 5;
        else if (!fresh && (k->burst >= 2 || dt <= 100)) step = 2;
        total += dir * step;
    }
    return total;
}

static int clamp_life(const lr_game_t *g, int life)
{
    const lr_rules_t *r = lr_rules(g->mode);
    if (life < r->life_floor) life = r->life_floor;
    if (life > 999) life = 999;
    return life;
}

static void remember_delta(lr_player_t *p, int net, uint32_t now_ms)
{
    p->delta = (int16_t)net;
    p->delta_ms = now_ms;
}

void lr_life_add(lr_game_t *g, int player, int delta, uint32_t now_ms)
{
    if (player < 0 || player >= g->player_count || delta == 0) return;
    lr_player_t *p = &g->players[player];
    int before_now = p->life;
    int after = clamp_life(g, before_now + delta);
    if (after == before_now) return;

    lr_txn_t *open = NULL;
    if (g->undo_n > 0 && g->undo[g->undo_n - 1].open) open = &g->undo[g->undo_n - 1];
    if (open && open->n == 1 && open->op[0].kind == LR_OP_LIFE && open->op[0].player == player &&
        now_ms - open->ms < 1500) {
        open->op[0].after = (int16_t)after;
        open->ms = now_ms;
        p->life = (int16_t)after;
        int net = after - open->op[0].before;
        if (net == 0) {
            g->undo_n--;
            g->log_live = 0;
            if (g->log_n > 0) g->log_n--;
            p->delta = 0;
            return;
        }
        remember_delta(p, net, now_ms);
        char who[LR_NAME_LEN];
        memcpy(who, p->name, sizeof who);
        snprintf(open->text, sizeof open->text, "%s %d -> %d", who, open->op[0].before, after);
        log_note(g, open->text, true);
        return;
    }

    lr_txn_t *t = txn_push(g, now_ms);
    lr_op_t *op = txn_op(t);
    op->kind = LR_OP_LIFE;
    op->player = (uint8_t)player;
    op->before = (int16_t)before_now;
    op->after = (int16_t)after;
    p->life = (int16_t)after;
    remember_delta(p, after - before_now, now_ms);
    snprintf(t->text, sizeof t->text, "%s %d -> %d", p->name, before_now, after);
    log_note(g, t->text, true);
}

void lr_stat_add(lr_game_t *g, int player, lr_stat_t stat, int delta, uint32_t now_ms)
{
    if (stat == LR_STAT_LIFE) {
        lr_life_add(g, player, delta, now_ms);
        return;
    }
    if (player < 0 || player >= g->player_count || delta == 0) return;
    lr_player_t *p = &g->players[player];
    int before = 0;
    int after = 0;
    int cap = 99;
    lr_op_kind_t kind = LR_OP_POISON;
    uint8_t a = 0;
    const char *label = "poison";
    if (stat == LR_STAT_POISON) {
        if (!lr_rules(g->mode)->poison) return;
        before = p->poison;
        cap = 99;
        kind = LR_OP_POISON;
        label = "poison";
    } else {
        int idx = (int)stat - (int)LR_STAT_C0;
        if (idx < 0 || idx >= LR_MAX_COUNTERS) return;
        before = p->counter[idx];
        cap = g->counter_def[idx].maxv ? g->counter_def[idx].maxv : 99;
        kind = LR_OP_COUNTER;
        a = (uint8_t)idx;
        label = g->counter_def[idx].name;
    }
    after = before + delta;
    if (after < 0) after = 0;
    if (after > cap) after = cap;
    if (after == before) return;

    lr_txn_t *t = txn_push(g, now_ms);
    lr_op_t *op = txn_op(t);
    op->kind = (uint8_t)kind;
    op->player = (uint8_t)player;
    op->a = a;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    if (stat == LR_STAT_POISON) p->poison = (int8_t)after;
    else p->counter[a] = (int16_t)after;
    snprintf(t->text, sizeof t->text, "%s %s %d -> %d", p->name, label, before, after);
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

static void set_exclusive_bit(lr_game_t *g, int player, uint8_t bit, lr_op_kind_t kind, const char *label,
                              uint32_t now_ms)
{
    int before = 255;
    for (int i = 0; i < g->player_count; i++) {
        if (g->players[i].bits & bit) before = i;
    }
    int after = player;
    if (after == before) after = 255;
    if (after == before) return;
    lr_txn_t *t = txn_push(g, now_ms);
    lr_op_t *op = txn_op(t);
    op->kind = (uint8_t)kind;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    for (int i = 0; i < LR_MAX_PLAYERS; i++) {
        if (i == after) g->players[i].bits |= bit;
        else g->players[i].bits &= (uint8_t)~bit;
    }
    if (after == 255) snprintf(t->text, sizeof t->text, "%s cleared", label);
    else snprintf(t->text, sizeof t->text, "%s %s", g->players[after].name, label);
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

void lr_set_monarch(lr_game_t *g, int player, uint32_t now_ms)
{
    if (!lr_rules(g->mode)->monarch) return;
    set_exclusive_bit(g, player, LR_BIT_MONARCH, LR_OP_MONARCH, "monarch", now_ms);
}

void lr_set_initiative(lr_game_t *g, int player, uint32_t now_ms)
{
    if (!lr_rules(g->mode)->initiative) return;
    set_exclusive_bit(g, player, LR_BIT_INITIATIVE, LR_OP_INIT, "initiative", now_ms);
}

void lr_cycle_daynight(lr_game_t *g, uint32_t now_ms)
{
    if (!lr_rules(g->mode)->daynight) return;
    static const char *names[] = {"cleared", "Day", "Night"};
    int before = g->daynight;
    int after = (before + 1) % 3;
    lr_txn_t *t = txn_push(g, now_ms);
    lr_op_t *op = txn_op(t);
    op->kind = LR_OP_DAY;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    g->daynight = (uint8_t)after;
    snprintf(t->text, sizeof t->text, "%s", names[after]);
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

void lr_set_partner(lr_game_t *g, int player, bool on)
{
    if (player < 0 || player >= g->player_count) return;
    if (!lr_rules(g->mode)->commander) return;
    lr_player_t *p = &g->players[player];
    if (on) p->bits |= LR_BIT_PARTNER;
    else p->bits &= (uint8_t)~LR_BIT_PARTNER;
}

void lr_set_name(lr_game_t *g, int player, const char *name)
{
    if (player < 0 || player >= LR_MAX_PLAYERS) return;
    copy_name(g->players[player].name, sizeof g->players[player].name, name);
    if (g->players[player].name[0] == 0) default_name(g->players[player].name, LR_NAME_LEN, player);
}

void lr_cycle_color(lr_game_t *g, int player, int dir)
{
    if (player < 0 || player >= LR_MAX_PLAYERS || dir == 0) return;
    int n = lr_palette_count();
    int c = (int)g->players[player].color + (dir > 0 ? 1 : -1);
    if (c < 0) c = n - 1;
    if (c >= n) c = 0;
    g->players[player].color = (uint8_t)c;
}

void lr_pass_turn(lr_game_t *g, uint32_t now_ms)
{
    if (g->player_count == 0) return;
    if (g->timer_on && now_ms >= g->turn_stamp_ms) {
        g->players[g->turn].turn_ms += now_ms - g->turn_stamp_ms;
    }
    int before = g->turn;
    int after = (before + 1) % g->player_count;
    lr_txn_t *t = txn_push(g, now_ms);
    lr_op_t *op = txn_op(t);
    op->kind = LR_OP_TURN;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    g->turn = (uint8_t)after;
    g->turn_stamp_ms = now_ms;
    snprintf(t->text, sizeof t->text, "Turn -> %s", g->players[after].name);
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

static void bump_life_in(lr_game_t *g, lr_txn_t *t, int player, int delta)
{
    if (delta == 0) return;
    lr_player_t *p = &g->players[player];
    int before = p->life;
    int after = clamp_life(g, before + delta);
    if (after == before) return;
    lr_op_t *op = txn_op(t);
    if (!op) return;
    op->kind = LR_OP_LIFE;
    op->player = (uint8_t)player;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    p->life = (int16_t)after;
    remember_delta(p, after - before, t->ms);
}

static void bump_cmd(lr_game_t *g, lr_txn_t *t, int defender, int attacker, int slot, int amount)
{
    if (amount == 0) return;
    if (slot < 0) slot = 0;
    if (slot > 1) slot = 1;
    lr_player_t *p = &g->players[defender];
    int before = p->cmd[attacker][slot];
    int after = before + amount;
    if (after < 0) after = 0;
    if (after > 99) after = 99;
    if (after == before) return;
    lr_op_t *op = txn_op(t);
    if (!op) return;
    op->kind = LR_OP_CMD;
    op->player = (uint8_t)defender;
    op->a = (uint8_t)attacker;
    op->b = (uint8_t)slot;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    p->cmd[attacker][slot] = (int8_t)after;
}

void lr_cmd_add(lr_game_t *g, int defender, int attacker, int slot, int delta, bool adjust_life, uint32_t now_ms)
{
    if (!g || delta == 0) return;
    if (defender < 0 || defender >= g->player_count) return;
    if (attacker < 0 || attacker >= g->player_count || attacker == defender) return;
    if (slot < 0) slot = 0;
    if (slot > 1) slot = 1;
    lr_player_t *p = &g->players[defender];
    int before = p->cmd[attacker][slot];
    int after = before + delta;
    if (after < 0) after = 0;
    if (after > 99) after = 99;
    int actual = after - before;
    if (actual == 0) return;

    lr_txn_t *t = txn_push(g, now_ms);
    bump_cmd(g, t, defender, attacker, slot, actual);
    if (adjust_life) bump_life_in(g, t, defender, -actual);
    if (slot == 1) {
        snprintf(t->text, sizeof t->text, "%s P2 cmdr -> %s (%d)",
                 g->players[attacker].name, p->name, after);
    } else {
        snprintf(t->text, sizeof t->text, "%s cmdr -> %s (%d)",
                 g->players[attacker].name, p->name, after);
    }
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

static void bump_poison(lr_game_t *g, lr_txn_t *t, int player, int amount)
{
    if (amount == 0) return;
    lr_player_t *p = &g->players[player];
    int before = p->poison;
    int after = before + amount;
    if (after < 0) after = 0;
    if (after > 99) after = 99;
    if (after == before) return;
    lr_op_t *op = txn_op(t);
    if (!op) return;
    op->kind = LR_OP_POISON;
    op->player = (uint8_t)player;
    op->before = (int16_t)before;
    op->after = (int16_t)after;
    p->poison = (int8_t)after;
}

void lr_attack(lr_game_t *g, const lr_attack_t *hit, uint32_t now_ms)
{
    if (!hit || hit->amount <= 0 || hit->ntargets == 0) return;
    if (hit->from >= g->player_count) return;
    const lr_rules_t *r = lr_rules(g->mode);
    if ((hit->kind == LR_HIT_CMDR || hit->also_commander) && !r->commander) return;
    if (hit->kind == LR_HIT_INFECT && !r->poison) return;

    lr_txn_t *t = txn_push(g, now_ms);
    int dealt = 0;
    for (uint8_t i = 0; i < hit->ntargets && i < LR_MAX_PLAYERS; i++) {
        int to = hit->targets[i];
        if (to < 0 || to >= g->player_count || to == hit->from) continue;
        if (hit->kind == LR_HIT_HEAL) {
            bump_life_in(g, t, to, hit->amount);
        } else if (hit->kind == LR_HIT_INFECT) {
            bump_poison(g, t, to, hit->amount);
            if (hit->also_commander) bump_cmd(g, t, to, hit->from, hit->slot, hit->amount);
        } else {
            bump_life_in(g, t, to, -hit->amount);
            dealt += hit->amount;
            if (hit->kind == LR_HIT_CMDR || hit->also_commander)
                bump_cmd(g, t, to, hit->from, hit->slot, hit->amount);
        }
    }
    if (hit->lifelink && hit->kind != LR_HIT_HEAL && dealt > 0) bump_life_in(g, t, hit->from, dealt);

    const char *kind = "hit";
    if (hit->kind == LR_HIT_HEAL) kind = "heal";
    else if (hit->kind == LR_HIT_CMDR) kind = "commander";
    else if (hit->kind == LR_HIT_INFECT) kind = "infect";
    snprintf(t->text, sizeof t->text, "%s %s %d", g->players[hit->from].name, kind, hit->amount);
    if (t->n == 0) {
        g->undo_n--;
        return;
    }
    log_note(g, t->text, false);
    t->open = 0;
    g->log_live = 0;
}

static void apply_op_reverse(lr_game_t *g, const lr_op_t *op)
{
    switch (op->kind) {
    case LR_OP_LIFE:
        g->players[op->player].life = op->before;
        g->players[op->player].delta = 0;
        break;
    case LR_OP_POISON:
        g->players[op->player].poison = (int8_t)op->before;
        break;
    case LR_OP_CMD:
        g->players[op->player].cmd[op->a][op->b] = (int8_t)op->before;
        break;
    case LR_OP_COUNTER:
        g->players[op->player].counter[op->a] = op->before;
        break;
    case LR_OP_MONARCH:
    case LR_OP_INIT: {
        uint8_t bit = op->kind == LR_OP_MONARCH ? LR_BIT_MONARCH : LR_BIT_INITIATIVE;
        for (int i = 0; i < LR_MAX_PLAYERS; i++) g->players[i].bits &= (uint8_t)~bit;
        if (op->before >= 0 && op->before < LR_MAX_PLAYERS) g->players[op->before].bits |= bit;
        break;
    }
    case LR_OP_DAY:
        g->daynight = (uint8_t)op->before;
        break;
    case LR_OP_TURN:
        g->turn = (uint8_t)op->before;
        break;
    default:
        break;
    }
}

bool lr_undo(lr_game_t *g)
{
    if (g->undo_n == 0) return false;
    lr_txn_t t = g->undo[--g->undo_n];
    char line[LR_LOG_LEN];
    snprintf(line, sizeof line, "Undo %.66s", t.text);
    for (int i = (int)t.n - 1; i >= 0; i--) apply_op_reverse(g, &t.op[i]);
    g->log_live = 0;
    log_note(g, line, false);
    return true;
}

int lr_cmd_from(const lr_game_t *g, int defender, int attacker, int slot)
{
    if (defender < 0 || attacker < 0 || defender >= LR_MAX_PLAYERS || attacker >= LR_MAX_PLAYERS) return 0;
    if (slot < 0 || slot > 1) return 0;
    return g->players[defender].cmd[attacker][slot];
}

int lr_danger(const lr_game_t *g, int player)
{
    if (player < 0 || player >= g->player_count) return 0;
    const lr_player_t *p = &g->players[player];
    const lr_rules_t *r = lr_rules(g->mode);
    int f = 0;
    if (p->life <= 0) f |= LR_DANGER_LIFE;
    if (r->poison && p->poison >= 10) f |= LR_DANGER_POISON;
    if (r->commander) {
        for (int a = 0; a < g->player_count; a++) {
            for (int s = 0; s < 2; s++) {
                if (p->cmd[a][s] >= 21) f |= LR_DANGER_CMD;
            }
        }
    }
    return f;
}

uint32_t lr_turn_elapsed_ms(const lr_game_t *g, uint32_t now_ms)
{
    uint32_t base = g->players[g->turn].turn_ms;
    if (g->timer_on && now_ms >= g->turn_stamp_ms) base += now_ms - g->turn_stamp_ms;
    return base;
}

static void copy10(char *dst, const char *src)
{
    copy_name(dst, 10, src);
}

void lr_store_write(const lr_game_t *g, lr_store_t *out)
{
    memset(out, 0, sizeof *out);
    out->magic = LR_STORE_MAGIC;
    out->ver = LR_STORE_VER;
    out->mode = (uint8_t)g->mode;
    out->players = g->player_count;
    out->focused = g->focused;
    out->turn = g->turn;
    out->daynight = g->daynight;
    out->knob_invert = g->knob_invert;
    out->timer_on = g->timer_on;
    out->sync_on = g->sync_on;
    out->group_id = g->group_id;
    out->brightness = g->brightness;
    out->starting_life = g->starting_life;
    out->turn_limit_s = g->turn_limit_s;
    out->seq = g->seq;
    out->device_id = g->device_id;
    for (int c = 0; c < LR_MAX_COUNTERS; c++) {
        copy_name(out->counter_name[c], sizeof out->counter_name[c], g->counter_def[c].name);
        out->counter_max[c] = g->counter_def[c].maxv;
    }
    for (int i = 0; i < LR_MAX_PLAYERS; i++) {
        const lr_player_t *p = &g->players[i];
        copy10(out->p[i].name, p->name);
        out->p[i].color = p->color;
        out->p[i].bits = p->bits;
        out->p[i].life = p->life;
        out->p[i].poison = p->poison;
        copy10(out->p[i].cmdr0, p->cmdr[0]);
        copy10(out->p[i].cmdr1, p->cmdr[1]);
        memcpy(out->p[i].cmd, p->cmd, sizeof p->cmd);
        memcpy(out->p[i].counter, p->counter, sizeof p->counter);
        out->p[i].turn_ms = p->turn_ms;
    }
}

bool lr_store_read(lr_game_t *g, const lr_store_t *in, uint32_t now_ms)
{
    if (!in || in->magic != LR_STORE_MAGIC || in->ver != LR_STORE_VER) return false;
    if (in->mode >= LR_MODE_COUNT) return false;
    if (in->players < 1 || in->players > LR_MAX_PLAYERS) return false;
    uint32_t keep_id = g->device_id;
    lr_mode_t mode = (lr_mode_t)in->mode;
    lr_game_init(g, mode);
    g->device_id = in->device_id ? in->device_id : keep_id;
    g->player_count = in->players;
    g->focused = in->focused < in->players ? in->focused : 0;
    g->turn = in->turn < in->players ? in->turn : 0;
    g->daynight = in->daynight > 2 ? 0 : in->daynight;
    g->knob_invert = in->knob_invert ? 1 : 0;
    g->timer_on = in->timer_on ? 1 : 0;
    g->sync_on = in->sync_on ? 1 : 0;
    g->group_id = in->group_id;
    g->brightness = in->brightness ? in->brightness : 80;
    g->starting_life = in->starting_life;
    g->turn_limit_s = in->turn_limit_s;
    g->seq = in->seq;
    g->turn_stamp_ms = now_ms;
    g->undo_n = 0;
    g->log_n = 0;
    for (int c = 0; c < LR_MAX_COUNTERS; c++) {
        copy_name(g->counter_def[c].name, sizeof g->counter_def[c].name, in->counter_name[c]);
        g->counter_def[c].maxv = in->counter_max[c];
    }
    for (int i = 0; i < LR_MAX_PLAYERS; i++) {
        lr_player_t *p = &g->players[i];
        memset(p, 0, sizeof *p);
        copy_name(p->name, sizeof p->name, in->p[i].name);
        if (p->name[0] == 0) default_name(p->name, sizeof p->name, i);
        p->color = in->p[i].color;
        p->bits = in->p[i].bits;
        p->life = in->p[i].life;
        p->poison = in->p[i].poison;
        copy_name(p->cmdr[0], sizeof p->cmdr[0], in->p[i].cmdr0);
        copy_name(p->cmdr[1], sizeof p->cmdr[1], in->p[i].cmdr1);
        if (p->cmdr[0][0] == 0) copy_name(p->cmdr[0], sizeof p->cmdr[0], "Cmdr");
        if (p->cmdr[1][0] == 0) copy_name(p->cmdr[1], sizeof p->cmdr[1], "Partner");
        memcpy(p->cmd, in->p[i].cmd, sizeof p->cmd);
        memcpy(p->counter, in->p[i].counter, sizeof p->counter);
        p->turn_ms = in->p[i].turn_ms;
    }
    log_note(g, "Resumed", false);
    return true;
}

void lr_sync_write(const lr_game_t *g, lr_sync_pkt_t *out)
{
    memset(out, 0, sizeof *out);
    out->magic = LR_STORE_MAGIC;
    out->ver = LR_SYNC_VER;
    out->group_id = g->group_id;
    out->mode = (uint8_t)g->mode;
    out->players = g->player_count;
    out->focused = g->focused;
    out->turn = g->turn;
    out->daynight = g->daynight;
    out->timer_on = g->timer_on;
    out->seq = g->seq;
    out->starting_life = g->starting_life;
    out->turn_limit_s = g->turn_limit_s;
    out->device_id = g->device_id;
    for (int i = 0; i < LR_MAX_PLAYERS; i++) {
        out->p[i].life = g->players[i].life;
        out->p[i].poison = g->players[i].poison;
        out->p[i].bits = g->players[i].bits;
        memcpy(out->p[i].cmd, g->players[i].cmd, sizeof g->players[i].cmd);
        memcpy(out->p[i].counter, g->players[i].counter, sizeof g->players[i].counter);
    }
}

bool lr_sync_read(lr_game_t *g, const lr_sync_pkt_t *in, uint32_t now_ms)
{
    if (!in || in->magic != LR_STORE_MAGIC || in->ver != LR_SYNC_VER) return false;
    if (in->device_id == g->device_id) return false;
    if (in->group_id != g->group_id) return false;
    if (in->mode >= LR_MODE_COUNT) return false;
    if (in->players < 1 || in->players > LR_MAX_PLAYERS) return false;
    if (in->seq == g->seq && in->mode == g->mode) return false;

    g->mode = (lr_mode_t)in->mode;
    load_counters(g);
    g->player_count = in->players;
    g->focused = in->focused < in->players ? in->focused : 0;
    g->turn = in->turn < in->players ? in->turn : 0;
    g->daynight = in->daynight > 2 ? 0 : in->daynight;
    g->timer_on = in->timer_on ? 1 : 0;
    g->starting_life = in->starting_life;
    g->turn_limit_s = in->turn_limit_s;
    g->seq = in->seq;
    g->turn_stamp_ms = now_ms;
    g->undo_n = 0;
    for (int i = 0; i < LR_MAX_PLAYERS; i++) {
        g->players[i].life = in->p[i].life;
        g->players[i].poison = in->p[i].poison;
        g->players[i].bits = in->p[i].bits;
        g->players[i].delta = 0;
        memcpy(g->players[i].cmd, in->p[i].cmd, sizeof g->players[i].cmd);
        memcpy(g->players[i].counter, in->p[i].counter, sizeof g->players[i].counter);
        if (g->players[i].name[0] == 0) default_name(g->players[i].name, LR_NAME_LEN, i);
    }
    g->log_live = 0;
    log_note(g, "Synced", false);
    return true;
}
