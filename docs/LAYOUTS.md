# Layouts and screens

The panel is 480×480. Both the device and the emulator clip to a circle, and the emulator darkens everything outside radius 234 so a widget in the corner is obviously off the glass. Keep new controls inside about 220 px of the center (`240, 240`). A column 280 px wide starting near y=48 stays on the glass; the menu and the attack screen use that column.

Player cards on the table are rotated to face each seat. Seat 0 is at the bottom, and seats continue clockwise. LVGL's arc angles start at 3 o'clock and increase clockwise, so seat `i` of `n` is centered at `90 + i * (360 / n)` degrees.

## Where a screen lives

Screens are plain LVGL objects. They do not include SDL or ESP-IDF headers.

| File | Screen |
| --- | --- |
| `src/ui.c` | Splash, the confirm dialog, navigation |
| `src/ui_arena.c` | The round table |
| `src/ui_flow.c` | Attack, player sheet, menu, log, dice, name editor |

Each screen fills a `ui_ops_t`:

```c
typedef struct {
    lv_obj_t *(*create)(void); /* build the widgets once */
    void (*enter)(void);       /* screen just became visible */
    void (*refresh)(void);     /* model changed, update labels */
    void (*knob)(int step);    /* already accelerated, and already inverted */
    void (*press)(void);       /* short knob press */
    void (*back)(void);        /* long press, or Esc */
} ui_ops_t;
```

`ui_init()` calls `ui_bind_*()` and stores the ops. `ui_goto(UI_ATTACK)` creates the screen the first time, fades it in over 180 ms, then calls `enter`. Buttons should use `ui_button()` or `ui_style_press()` so a press scales to about 90% and the color eases. Those transitions are the reason a new control should go through the helpers instead of a raw `lv_obj_create` with no style.

To add a screen:

1. Add an id next to `UI_NAME` in `src/ui_priv.h`.
2. Write `create` / `enter` / `knob` / `press` / `back` and a `ui_bind_...` function.
3. Call that bind from `bind_all()` in `src/ui.c`.
4. Open it with `ui_goto`. If the model changed, call `ui_note_change(LR_HAPT_TICK)` so the current screen refreshes and the game is saved.

`ui_confirm(title, body, yes)` is the modal. While it is up, the knob moves between No and Yes and a press activates the highlighted one. Touch still works on the two buttons.

## Knob and touch, per screen

The knob queue lives in `src/port_input.c`. Acceleration is `lr_knob_step()` in `src/model.c`: the first detent is ±1, a continued spin within 100 ms becomes 2, within 55 ms becomes 5, and within 30 ms or after a run of detents becomes 10. Reversing direction or pausing more than 240 ms resets to 1. One event is capped at four detents so a wild mouse wheel cannot jump a player by 40.

| Screen | Turn | Short press | Long press / Esc |
| --- | --- | --- | --- |
| Table | Focused player's life | Next seat | Menu |
| Attack | Amount, clamped to 1–40 | Apply | Back to the table |
| Player sheet | Selected numeric row | Next row, or toggle the row if it is an action | Back |
| Menu | Move the highlight, or edit the open number | Activate, or keep the number | Back, or cancel the editor |
| Log | Scroll | Back | Back |
| Dice | Change the die | Roll | Back |
| Name | Change the character | Append it | Back |

On the table, tapping a seat focuses it. Tapping the focused seat opens the sheet. Dragging from one seat to another opens an attack; dragging to the center targets every other player. The − and + chips repeat while held, and speed up after a few repeats. NEXT passes the turn and adds the elapsed time to that player. The undo chip pops one transaction, and a spin that stays on the same player is one transaction, so one undo restores the total from before the spin.

Life numbers tween. The delta chip under a total fades across about half a second once the knob has been still for a bit. Screen changes fade. Empty badges are hidden so they do not reserve a line.

## Adding a format

Formats are rows in `k_rules` in `src/model.c`:

```c
{"commander", "Commander", 40, -999, 4, 1, 1, 1, 1, 1},
```

The fields are id, menu label, starting life, life floor, default player count, and whether commander damage, poison, monarch, day/night, and initiative exist. A floor of `0` is what the D&D HP row uses; Magic rows use `-999` so life can go negative and still be undone. Counters are `k_mtg_counters` or `k_dnd_counters`. A new format that needs its own counters gets another array and a branch in `load_counters()`.

The attack screen hides Commander and Infect when the rules say those tracks do not exist. The sheet does the same for poison, monarch, initiative, and partner. You should not need a new screen just to drop a track.

Commander damage is stored per defender, per source player, per commander slot. Partners are two slots. Twenty-one is evaluated per slot, not as a sum. Infect adds poison and, when "Counts as commander" is on, the same commander-damage slot, and it does not change life.

## Colors, type, and the big numerals

The seat palette is White, Blue, Black, Red, Green, Orange, Pink, Teal, and Gray. Black's arc is a visible slate and its life total is a light lavender, so the number never disappears into the background.

Body text is LVGL's built-in Montserrat at 14–48 px. Life totals use three Montserrat Bold digit fonts so every seat stays readable: `font_dial` at 180 px for one or two players, `font_dial_112` for three or four (and the focused seat at five or six), and `font_dial_80` for the other seats in a five- or six-player game. A three-character total steps down one size so it still fits the wedge. Poison, commander damage, and monarch sit on the name line (`P3 p2`, `P1 c7`, `P2 M`) instead of a second row under the number.

Seat color is `players[i].color`, an index into `k_palette` in `model.c`. `lr_palette` is the arc, `lr_palette_ink` is the life total, and every ink color is light enough to read on the dark dial. The round chip on a seat and **Seat color** in the menu both open `UI_COLOR`. The choice is stored in the same snapshot as the rest of the game.

Regenerate a size with `lv_font_conv`:

```bash
npx lv_font_conv --font Montserrat-Bold.ttf --size 150 --bpp 4 --format lvgl \
  --range 32,43,45,48-57 --no-compress --lv-include lvgl.h \
  --lv-font-name font_dial -o src/font_dial.c
```

Declare each symbol from `LV_FONT_CUSTOM_DECLARE` in `lv_conf.h`.

## Checking a layout without the board

```bash
./build/lifering --demo commander4 --shot /tmp/table.png
```

Demos: `standard2`, `commander4`, `commander6`, `colors`, `damage`, `menu`, `spin`. They skip the splash and skip saving `lifering-state.bin`. Run `./build/lifering_tests` after any change to `model.c`. The tests cover acceleration, grouped undo, partner commander damage, infect, the D&D life floor, and the sync packet staying within 250 bytes.
