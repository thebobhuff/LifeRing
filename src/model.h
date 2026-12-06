#ifndef LIFERING_MODEL_H
#define LIFERING_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* LifeRing table model. No LVGL, no hardware. The UI and the firmware both
 * call this, and tests cover it directly. Add a format by extending
 * lr_mode_t and the rules table in model.c. */

#define LR_MAX_PLAYERS 6
#define LR_MAX_COUNTERS 4
#define LR_UNDO_MAX 24
#define LR_OPS_MAX 12
#define LR_LOG_MAX 40
#define LR_LOG_LEN 72
#define LR_NAME_LEN 12

#define LR_STORE_MAGIC 0x4C524E47u /* 'LRNG' */
#define LR_STORE_VER 1
#define LR_SYNC_VER 1

typedef enum {
    LR_MODE_STANDARD = 0,
    LR_MODE_COMMANDER,
    LR_MODE_CUSTOM,
    LR_MODE_DND,
    LR_MODE_COUNT
} lr_mode_t;

typedef enum {
    LR_HIT_DMG = 0,
    LR_HIT_HEAL,
    LR_HIT_CMDR,
    LR_HIT_INFECT
} lr_hit_t;

typedef enum {
    LR_STAT_LIFE = 0,
    LR_STAT_POISON,
    LR_STAT_C0,
    LR_STAT_C1,
    LR_STAT_C2,
    LR_STAT_C3
} lr_stat_t;

enum {
    LR_DANGER_LIFE = 1,
    LR_DANGER_POISON = 2,
    LR_DANGER_CMD = 4
};

enum {
    LR_BIT_MONARCH = 1,
    LR_BIT_INITIATIVE = 2,
    LR_BIT_PARTNER = 4
};

typedef struct {
    const char *id;
    const char *label;
    int16_t starting_life;
    int16_t life_floor;
    uint8_t default_players;
    uint8_t commander;
    uint8_t poison;
    uint8_t monarch;
    uint8_t daynight;
    uint8_t initiative;
} lr_rules_t;

typedef struct {
    char name[LR_NAME_LEN];
    uint8_t color;
    int16_t life;
    int16_t delta;
    uint32_t delta_ms;
    int8_t poison;
    uint8_t bits;
    char cmdr[2][LR_NAME_LEN];
    int8_t cmd[LR_MAX_PLAYERS][2];
    int16_t counter[LR_MAX_COUNTERS];
    uint32_t turn_ms;
} lr_player_t;

typedef enum {
    LR_OP_LIFE = 1,
    LR_OP_POISON,
    LR_OP_CMD,
    LR_OP_COUNTER,
    LR_OP_MONARCH,
    LR_OP_INIT,
    LR_OP_DAY,
    LR_OP_TURN,
    LR_OP_PARTNER
} lr_op_kind_t;

typedef struct {
    uint8_t kind;
    uint8_t player;
    uint8_t a;
    uint8_t b;
    int16_t before;
    int16_t after;
} lr_op_t;

typedef struct {
    uint8_t n;
    uint8_t open;
    uint32_t ms;
    lr_op_t op[LR_OPS_MAX];
    char text[LR_LOG_LEN];
} lr_txn_t;

typedef struct {
    char name[12];
    uint8_t maxv;
} lr_counter_def_t;

typedef struct {
    lr_mode_t mode;
    uint8_t player_count;
    uint8_t focused;
    uint8_t turn;
    uint8_t daynight; /* 0 none, 1 day, 2 night */
    uint8_t knob_invert;
    uint8_t timer_on;
    uint8_t sync_on;
    uint8_t group_id;
    uint8_t brightness;
    int16_t starting_life;
    uint16_t turn_limit_s;
    uint16_t seq;
    uint32_t device_id;
    uint32_t turn_stamp_ms;
    uint8_t log_n;
    uint8_t log_live;
    uint8_t undo_n;
    char log[LR_LOG_MAX][LR_LOG_LEN];
    lr_txn_t undo[LR_UNDO_MAX];
    lr_counter_def_t counter_def[LR_MAX_COUNTERS];
    lr_player_t players[LR_MAX_PLAYERS];
} lr_game_t;

typedef struct {
    uint32_t last_ms;
    int8_t last_dir;
    uint8_t burst;
} lr_knob_t;

typedef struct {
    uint8_t from;
    uint8_t targets[LR_MAX_PLAYERS];
    uint8_t ntargets;
    uint8_t kind;
    uint8_t slot;
    uint8_t lifelink;
    uint8_t also_commander;
    int16_t amount;
} lr_attack_t;

/* Full snapshot for the file / NVS. Not size-capped. */
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t ver;
    uint8_t mode;
    uint8_t players;
    uint8_t focused;
    uint8_t turn;
    uint8_t daynight;
    uint8_t knob_invert;
    uint8_t timer_on;
    uint8_t sync_on;
    uint8_t group_id;
    uint8_t brightness;
    int16_t starting_life;
    uint16_t turn_limit_s;
    uint16_t seq;
    uint32_t device_id;
    char counter_name[LR_MAX_COUNTERS][12];
    uint8_t counter_max[LR_MAX_COUNTERS];
    struct {
        char name[10];
        uint8_t color;
        uint8_t bits;
        int16_t life;
        int8_t poison;
        char cmdr0[10];
        char cmdr1[10];
        int8_t cmd[LR_MAX_PLAYERS][2];
        int16_t counter[LR_MAX_COUNTERS];
        uint32_t turn_ms;
    } p[LR_MAX_PLAYERS];
} lr_store_t;

/* ESP-NOW payload. Names stay local; life, poison, commander damage and
 * counters travel. Must stay under 250 bytes. */
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t ver;
    uint8_t group_id;
    uint8_t mode;
    uint8_t players;
    uint8_t focused;
    uint8_t turn;
    uint8_t daynight;
    uint8_t timer_on;
    uint16_t seq;
    int16_t starting_life;
    uint16_t turn_limit_s;
    uint32_t device_id;
    struct {
        int16_t life;
        int8_t poison;
        uint8_t bits;
        int8_t cmd[LR_MAX_PLAYERS][2];
        int16_t counter[LR_MAX_COUNTERS];
    } p[LR_MAX_PLAYERS];
} lr_sync_pkt_t;

const lr_rules_t *lr_rules(lr_mode_t mode);
uint32_t lr_palette(uint8_t index);
uint32_t lr_palette_ink(uint8_t index);
const char *lr_palette_name(uint8_t index);
uint8_t lr_palette_count(void);

void lr_game_init(lr_game_t *g, lr_mode_t mode);
void lr_set_mode(lr_game_t *g, lr_mode_t mode, uint32_t now_ms);
void lr_set_player_count(lr_game_t *g, int n);
void lr_new_game(lr_game_t *g, uint32_t now_ms);
void lr_txn_close(lr_game_t *g);

int lr_knob_step(lr_knob_t *k, uint32_t now_ms, int detents);

void lr_life_add(lr_game_t *g, int player, int delta, uint32_t now_ms);
void lr_stat_add(lr_game_t *g, int player, lr_stat_t stat, int delta, uint32_t now_ms);
void lr_cmd_add(lr_game_t *g, int defender, int attacker, int slot, int delta, bool adjust_life, uint32_t now_ms);
void lr_set_monarch(lr_game_t *g, int player, uint32_t now_ms);
void lr_set_initiative(lr_game_t *g, int player, uint32_t now_ms);
void lr_cycle_daynight(lr_game_t *g, uint32_t now_ms);
void lr_set_partner(lr_game_t *g, int player, bool on);
void lr_set_name(lr_game_t *g, int player, const char *name);
void lr_cycle_color(lr_game_t *g, int player, int dir);
void lr_pass_turn(lr_game_t *g, uint32_t now_ms);
void lr_attack(lr_game_t *g, const lr_attack_t *hit, uint32_t now_ms);
bool lr_undo(lr_game_t *g);

int lr_danger(const lr_game_t *g, int player);
int lr_cmd_from(const lr_game_t *g, int defender, int attacker, int slot);

uint32_t lr_turn_elapsed_ms(const lr_game_t *g, uint32_t now_ms);

void lr_store_write(const lr_game_t *g, lr_store_t *out);
bool lr_store_read(lr_game_t *g, const lr_store_t *in, uint32_t now_ms);
void lr_sync_write(const lr_game_t *g, lr_sync_pkt_t *out);
bool lr_sync_read(lr_game_t *g, const lr_sync_pkt_t *in, uint32_t now_ms);

#endif
