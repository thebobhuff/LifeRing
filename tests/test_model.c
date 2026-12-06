#include "model.h"

#include <stdio.h>
#include <string.h>

static int g_failed;

static void check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s\n", msg);
        g_failed++;
    }
}

static void test_palette(void)
{
    check(lr_palette_count() == 9, "nine seat colors");
    check(strcmp(lr_palette_name(0), "White") == 0, "white");
    check(strcmp(lr_palette_name(2), "Black") == 0, "black");
    check(strcmp(lr_palette_name(4), "Green") == 0, "green");
    for (uint8_t i = 0; i < lr_palette_count(); i++) {
        uint32_t ink = lr_palette_ink(i);
        int r = (ink >> 16) & 255;
        int g = (ink >> 8) & 255;
        int b = ink & 255;
        int y = (r * 3 + g * 6 + b) / 10;
        check(y >= 160, "ink stays light on the dark dial");
    }
    lr_game_t game;
    lr_game_init(&game, LR_MODE_COMMANDER);
    check(game.players[0].color != game.players[1].color, "seats start on different colors");
    game.players[1].color = 7;
    lr_store_t store;
    lr_store_write(&game, &store);
    lr_game_t loaded;
    memset(&loaded, 0, sizeof loaded);
    check(lr_store_read(&loaded, &store, 10), "color store");
    check(loaded.players[1].color == 7, "teal color saved");
}

static void test_knob(void)
{
    lr_knob_t k;
    memset(&k, 0, sizeof k);
    check(lr_knob_step(&k, 1000, 1) == 1, "first detent is 1");
    check(lr_knob_step(&k, 1080, 1) == 2, "80ms later steps by 2");
    check(lr_knob_step(&k, 1120, 1) == 5, "40ms later steps by 5");
    check(lr_knob_step(&k, 1145, 1) == 10, "25ms later steps by 10");
    check(lr_knob_step(&k, 1160, -1) == -1, "reverse resets to 1");
    check(lr_knob_step(&k, 2000, 1) == 1, "pause resets to 1");
    lr_knob_t burst;
    memset(&burst, 0, sizeof burst);
    int total = 0;
    uint32_t t = 5000;
    for (int i = 0; i < 9; i++) {
        total += lr_knob_step(&burst, t, 1);
        t += 20;
    }
    check(total > 40, "fast spin accelerates");
}

static void test_life_undo(void)
{
    lr_game_t g;
    lr_game_init(&g, LR_MODE_COMMANDER);
    check(g.player_count == 4, "commander starts at 4");
    check(g.players[0].life == 40, "commander life 40");
    lr_life_add(&g, 0, -1, 1000);
    lr_life_add(&g, 0, -1, 1100);
    lr_life_add(&g, 0, -5, 1200);
    check(g.players[0].life == 33, "grouped life");
    check(g.players[0].delta == -7, "running delta");
    check(g.undo_n == 1, "one grouped txn");
    check(lr_undo(&g), "undo");
    check(g.players[0].life == 40, "undo restores");
    check(g.players[0].delta == 0, "delta cleared");
    check(g.undo_n == 0, "stack empty");
}

static void test_attack(void)
{
    lr_game_t g;
    lr_game_init(&g, LR_MODE_COMMANDER);
    g.players[0].bits |= LR_BIT_PARTNER;
    lr_attack_t hit;
    memset(&hit, 0, sizeof hit);
    hit.from = 0;
    hit.targets[0] = 1;
    hit.ntargets = 1;
    hit.kind = LR_HIT_CMDR;
    hit.slot = 0;
    hit.amount = 5;
    lr_attack(&g, &hit, 2000);
    check(g.players[1].life == 35, "commander hit life");
    check(lr_cmd_from(&g, 1, 0, 0) == 5, "slot 0 damage");
    check(lr_cmd_from(&g, 1, 0, 1) == 0, "partner slot separate");
    hit.slot = 1;
    hit.amount = 3;
    hit.lifelink = 1;
    lr_attack(&g, &hit, 2100);
    check(lr_cmd_from(&g, 1, 0, 1) == 3, "partner damage tracked apart");
    check(g.players[0].life == 43, "lifelink");
    check(g.players[1].life == 32, "second hit");
    check(!(lr_danger(&g, 1) & LR_DANGER_CMD), "under 21");
    hit.slot = 0;
    hit.lifelink = 0;
    hit.amount = 16;
    lr_attack(&g, &hit, 2200);
    check(lr_cmd_from(&g, 1, 0, 0) == 21, "reaches 21");
    check(lr_danger(&g, 1) & LR_DANGER_CMD, "21 danger");
    check(lr_undo(&g), "undo last hit only");
    check(lr_cmd_from(&g, 1, 0, 0) == 5, "undo restores slot");
    check(g.players[1].life == 32, "undo restores life");

    memset(&hit, 0, sizeof hit);
    hit.from = 0;
    hit.targets[0] = 2;
    hit.ntargets = 1;
    hit.kind = LR_HIT_INFECT;
    hit.amount = 7;
    hit.also_commander = 1;
    hit.slot = 0;
    int life_before = g.players[2].life;
    lr_attack(&g, &hit, 2300);
    check(g.players[2].poison == 7, "infect poison");
    check(g.players[2].life == life_before, "infect skips life");
    check(lr_cmd_from(&g, 2, 0, 0) == 7, "infect commander still counts");

    memset(&hit, 0, sizeof hit);
    hit.from = 0;
    hit.ntargets = 2;
    hit.targets[0] = 1;
    hit.targets[1] = 2;
    hit.kind = LR_HIT_DMG;
    hit.amount = 2;
    int u = g.undo_n;
    lr_attack(&g, &hit, 2400);
    check(g.undo_n == u + 1, "multi target is one undo");
    lr_undo(&g);
}

static void test_tokens_and_dnd(void)
{
    lr_game_t g;
    lr_game_init(&g, LR_MODE_STANDARD);
    check(g.player_count == 2, "standard is 2");
    check(g.players[0].life == 20, "standard life");
    check(!lr_rules(g.mode)->commander, "standard has no commander");
    lr_set_monarch(&g, 0, 100);
    lr_set_monarch(&g, 1, 200);
    check(g.players[1].bits & LR_BIT_MONARCH, "monarch moved");
    check(!(g.players[0].bits & LR_BIT_MONARCH), "previous monarch cleared");
    lr_cycle_daynight(&g, 300);
    check(g.daynight == 1, "day");
    lr_cycle_daynight(&g, 400);
    check(g.daynight == 2, "night");
    lr_stat_add(&g, 0, LR_STAT_POISON, 10, 500);
    check(lr_danger(&g, 0) & LR_DANGER_POISON, "10 poison");

    lr_set_mode(&g, LR_MODE_DND, 0);
    check(g.players[0].life == 20, "dnd hp");
    lr_life_add(&g, 0, -50, 1000);
    check(g.players[0].life == 0, "dnd floor");
    lr_stat_add(&g, 0, LR_STAT_POISON, 3, 1100);
    check(g.players[0].poison == 0, "dnd ignores poison");
    check(strcmp(g.counter_def[1].name, "Exhaust") == 0, "dnd counter");
    lr_stat_add(&g, 0, LR_STAT_C1, 9, 1200);
    check(g.players[0].counter[1] == 6, "exhaustion cap");
}

static void test_store_and_sync(void)
{
    lr_game_t g;
    lr_game_init(&g, LR_MODE_COMMANDER);
    lr_set_name(&g, 0, "Blue");
    lr_life_add(&g, 0, -4, 1000);
    lr_store_t store;
    lr_store_write(&g, &store);
    lr_game_t h;
    memset(&h, 0, sizeof h);
    check(lr_store_read(&h, &store, 5000), "store reads");
    check(h.players[0].life == g.players[0].life, "store life");
    check(strcmp(h.players[0].name, "Blue") == 0, "store name");
    check(sizeof(lr_sync_pkt_t) <= 250, "esp-now packet fits");

    lr_sync_pkt_t pkt;
    g.seq = 3;
    lr_sync_write(&g, &pkt);
    pkt.device_id = 99;
    pkt.seq = 4;
    check(lr_sync_read(&h, &pkt, 6000), "sync applies");
    check(h.players[0].life == g.players[0].life, "sync life");
    pkt.device_id = h.device_id;
    check(!lr_sync_read(&h, &pkt, 7000), "ignore own packet");
}

int main(void)
{
    test_palette();
    test_knob();
    test_life_undo();
    test_attack();
    test_tokens_and_dnd();
    test_store_and_sync();
    if (g_failed) {
        fprintf(stderr, "%d failed\n", g_failed);
        return 1;
    }
    printf("ok\n");
    return 0;
}
