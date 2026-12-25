#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>

// Внешние объекты и функции из src/main.cpp
extern Preferences prefs;
extern lv_obj_t *app_container;
extern bool light_ui_mode;
extern int current_lang;
extern int home_page;
extern void clear_app_container();
extern void set_settings_bg(bool enable);
extern void load_home_screen();
extern lv_obj_t* create_back_header(lv_obj_t *parent, const char *title_text, lv_event_cb_t custom_back_cb);
extern lv_obj_t* create_app_header(lv_obj_t *parent, const char *title_text);
extern void speaker_play_click();
extern void speaker_play_error();
extern void speaker_play_game_pop();
extern void speaker_play_game_jump();
extern void speaker_play_game_over();
extern void speaker_play_game_win();

static inline const char* gp_tr(const char *en, const char *ru, const char *uk, const char *de) {
    if (current_lang == 1) return ru;
    if (current_lang == 2) return uk;
    if (current_lang == 3) return de;
    return en;
}

static inline uint32_t gp_card_bg()   { return light_ui_mode ? 0xFFFFFF : 0x27272A; }
static inline uint32_t gp_btn_bg()    { return light_ui_mode ? 0xE4E4E7 : 0x3F3F46; }
static inline uint32_t gp_text_main() { return light_ui_mode ? 0x18181B : 0xF4F4F5; }
static inline uint32_t gp_text_sub()  { return light_ui_mode ? 0x52525B : 0xA1A1AA; }
static inline uint32_t gp_border()    { return light_ui_mode ? 0xD4D4D8 : 0x3F3F46; }

// ============================================================================
// ИКОНКИ ДЛЯ РАБОЧЕГО СТОЛА (2-я вкладка, слоты 6, 7, 8)
// ============================================================================
void draw_invaders_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 24, 24);
    lv_obj_center(box);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Пришелец сверху
    lv_obj_t *al = lv_obj_create(box);
    lv_obj_set_size(al, 14, 7);
    lv_obj_set_pos(al, 5, 3);
    lv_obj_set_style_bg_color(al, lv_color_hex(0xA855F7), 0);
    lv_obj_set_style_border_width(al, 0, 0);
    lv_obj_set_style_radius(al, 2, 0);
    lv_obj_clear_flag(al, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Лазер
    lv_obj_t *lz = lv_obj_create(box);
    lv_obj_set_size(lz, 2, 5);
    lv_obj_set_pos(lz, 11, 11);
    lv_obj_set_style_bg_color(lz, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_width(lz, 0, 0);
    lv_obj_clear_flag(lz, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Корабль снизу
    lv_obj_t *sh = lv_obj_create(box);
    lv_obj_set_size(sh, 14, 5);
    lv_obj_set_pos(sh, 5, 17);
    lv_obj_set_style_bg_color(sh, lv_color_hex(0x22C55E), 0);
    lv_obj_set_style_border_width(sh, 0, 0);
    lv_obj_set_style_radius(sh, 2, 0);
    lv_obj_clear_flag(sh, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

void draw_tetris_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 24, 24);
    lv_obj_center(box);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    auto mk = [&](int x, int y, uint32_t col) {
        lv_obj_t *b = lv_obj_create(box);
        lv_obj_set_size(b, 6, 6);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_style_bg_color(b, lv_color_hex(col), 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_radius(b, 1, 0);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    };
    // T-фигура
    mk(9, 4, 0xA855F7);
    mk(2, 11, 0xA855F7);
    mk(9, 11, 0xA855F7);
    mk(16, 11, 0xA855F7);
    // Нижний блок
    mk(2, 18, 0x38BDF8);
    mk(9, 18, 0xFACC15);
    mk(16, 18, 0x22C55E);
}

void draw_mines_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 24, 24);
    lv_obj_center(box);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *core = lv_obj_create(box);
    lv_obj_set_size(core, 12, 12);
    lv_obj_center(core);
    lv_obj_set_style_bg_color(core, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_color(core, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(core, 1, 0);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(core, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *dot = lv_obj_create(core);
    lv_obj_set_size(dot, 3, 3);
    lv_obj_set_pos(dot, 2, 2);
    lv_obj_set_style_bg_color(dot, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// ============================================================================
// 1. ORBITAL INVADERS (КОСМИЧЕСКИЙ ШУТЕР)
// ============================================================================
#define INV_ROWS 3
#define INV_COLS 5
static const int INV_W = 224;
static const int INV_H = 160;
static const int INV_SHIP_W = 24;
static const int INV_SHIP_H = 10;
static const int INV_SHIP_Y = 144;

static int inv_score = 0;
static int inv_best = 0;
static int inv_lives = 3;
static int inv_wave = 1;
static bool inv_in_game = false;
static bool inv_over = false;
static float inv_ship_x = 100.0f;
static bool inv_alive[INV_ROWS][INV_COLS];
static float inv_grp_x = 16.0f;
static float inv_grp_y = 14.0f;
static float inv_grp_dx = 1.6f;
static float inv_pb_x = -10.0f, inv_pb_y = -10.0f;
static bool inv_pb_active = false;
static float inv_eb_x = -10.0f, inv_eb_y = -10.0f;
static bool inv_eb_active = false;
static int inv_fire_cd = 0;

static lv_timer_t *inv_timer = NULL;
static lv_obj_t *inv_stage = NULL;
static lv_obj_t *inv_ship_obj = NULL;
static lv_obj_t *inv_pb_obj = NULL;
static lv_obj_t *inv_eb_obj = NULL;
static lv_obj_t *inv_aliens[INV_ROWS][INV_COLS];
static lv_obj_t *inv_hud_lbl = NULL;
static lv_obj_t *inv_best_lbl = NULL;

void load_invaders_app();

static void inv_spawn_wave(int w) {
    inv_wave = w;
    for (int r = 0; r < INV_ROWS; r++)
        for (int c = 0; c < INV_COLS; c++)
            inv_alive[r][c] = true;
    inv_grp_x = 18.0f;
    inv_grp_y = 12.0f;
    inv_grp_dx = 1.4f + (w - 1) * 0.35f;
    inv_pb_active = false;
    inv_eb_active = false;
}

static void inv_reset_game() {
    inv_score = 0;
    inv_lives = 3;
    inv_over = false;
    inv_ship_x = (INV_W - INV_SHIP_W) / 2.0f;
    inv_spawn_wave(1);
}

static void inv_sync_visuals() {
    if (!inv_stage || !lv_obj_is_valid(inv_stage)) return;
    if (inv_ship_x < 4.0f) inv_ship_x = 4.0f;
    if (inv_ship_x > INV_W - INV_SHIP_W - 4) inv_ship_x = INV_W - INV_SHIP_W - 4;

    if (inv_ship_obj && lv_obj_is_valid(inv_ship_obj))
        lv_obj_set_pos(inv_ship_obj, (int)inv_ship_x, INV_SHIP_Y);

    if (inv_pb_obj && lv_obj_is_valid(inv_pb_obj)) {
        if (inv_pb_active) {
            lv_obj_clear_flag(inv_pb_obj, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(inv_pb_obj, (int)inv_pb_x, (int)inv_pb_y);
        } else {
            lv_obj_add_flag(inv_pb_obj, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (inv_eb_obj && lv_obj_is_valid(inv_eb_obj)) {
        if (inv_eb_active) {
            lv_obj_clear_flag(inv_eb_obj, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(inv_eb_obj, (int)inv_eb_x, (int)inv_eb_y);
        } else {
            lv_obj_add_flag(inv_eb_obj, LV_OBJ_FLAG_HIDDEN);
        }
    }

    for (int r = 0; r < INV_ROWS; r++) {
        for (int c = 0; c < INV_COLS; c++) {
            if (!inv_aliens[r][c] || !lv_obj_is_valid(inv_aliens[r][c])) continue;
            if (inv_alive[r][c]) {
                lv_obj_clear_flag(inv_aliens[r][c], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_pos(inv_aliens[r][c], (int)(inv_grp_x + c * 36), (int)(inv_grp_y + r * 20));
            } else {
                lv_obj_add_flag(inv_aliens[r][c], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (inv_hud_lbl && lv_obj_is_valid(inv_hud_lbl)) {
        lv_label_set_text_fmt(inv_hud_lbl, "%s:%d  W:%d  HP:%d",
                              gp_tr("Sc", "Сч", "Рах", "Pkt"), inv_score, inv_wave, inv_lives);
    }
    if (inv_best_lbl && lv_obj_is_valid(inv_best_lbl)) {
        lv_label_set_text_fmt(inv_best_lbl, "%s:%d", gp_tr("Best", "Рек", "Рек", "Rek"), inv_best);
    }
}

static void inv_tick() {
    if (!inv_in_game || inv_over) return;

    // Автострельба игрока
    if (!inv_pb_active) {
        if (inv_fire_cd <= 0) {
            inv_pb_active = true;
            inv_pb_x = inv_ship_x + INV_SHIP_W / 2.0f - 1.5f;
            inv_pb_y = INV_SHIP_Y - 8.0f;
            inv_fire_cd = 6;
        } else {
            inv_fire_cd--;
        }
    } else {
        inv_pb_y -= 6.5f;
        if (inv_pb_y < 0) inv_pb_active = false;
    }

    // Движение флота пришельцев
    inv_grp_x += inv_grp_dx;
    float min_x = 999, max_x = -999, max_y = 0;
    int alive_cnt = 0;
    for (int r = 0; r < INV_ROWS; r++) {
        for (int c = 0; c < INV_COLS; c++) {
            if (!inv_alive[r][c]) continue;
            alive_cnt++;
            float ax = inv_grp_x + c * 36;
            float ay = inv_grp_y + r * 20;
            if (ax < min_x) min_x = ax;
            if (ax + 22 > max_x) max_x = ax + 22;
            if (ay + 12 > max_y) max_y = ay + 12;

            // Попадание лазера игрока
            if (inv_pb_active &&
                inv_pb_x + 3 >= ax && inv_pb_x <= ax + 22 &&
                inv_pb_y + 8 >= ay && inv_pb_y <= ay + 12) {
                inv_alive[r][c] = false;
                inv_pb_active = false;
                inv_score += (3 - r) * 10;
                if (inv_score > inv_best) {
                    inv_best = inv_score;
                    prefs.putInt("inv_best", inv_best);
                }
                speaker_play_game_pop();
                alive_cnt--;
            }
        }
    }

    if (alive_cnt <= 0) {
        speaker_play_game_win();
        inv_spawn_wave(inv_wave + 1);
        inv_sync_visuals();
        return;
    }

    if (min_x <= 4.0f && inv_grp_dx < 0) {
        inv_grp_dx = -inv_grp_dx;
        inv_grp_y += 7.0f;
    } else if (max_x >= INV_W - 4 && inv_grp_dx > 0) {
        inv_grp_dx = -inv_grp_dx;
        inv_grp_y += 7.0f;
    }

    if (max_y >= INV_SHIP_Y - 2) {
        inv_over = true;
        inv_in_game = false;
        speaker_play_game_over();
        load_invaders_app();
        return;
    }

    // Выстрел пришельца
    if (!inv_eb_active && random(0, 18) == 0) {
        int tries = 0;
        while (tries < 15) {
            int rr = random(0, INV_ROWS);
            int cc = random(0, INV_COLS);
            if (inv_alive[rr][cc]) {
                inv_eb_active = true;
                inv_eb_x = inv_grp_x + cc * 36 + 10;
                inv_eb_y = inv_grp_y + rr * 20 + 12;
                break;
            }
            tries++;
        }
    } else if (inv_eb_active) {
        inv_eb_y += 4.0f + min(2.5f, (inv_wave - 1) * 0.3f);
        if (inv_eb_y > INV_H) {
            inv_eb_active = false;
        } else if (inv_eb_x + 4 >= inv_ship_x && inv_eb_x <= inv_ship_x + INV_SHIP_W &&
                   inv_eb_y + 7 >= INV_SHIP_Y && inv_eb_y <= INV_SHIP_Y + INV_SHIP_H) {
            inv_eb_active = false;
            inv_lives--;
            if (inv_lives <= 0) {
                inv_over = true;
                inv_in_game = false;
                speaker_play_game_over();
                load_invaders_app();
                return;
            } else {
                speaker_play_error();
            }
        }
    }

    inv_sync_visuals();
}

void load_invaders_app() {
    bool keep_in = inv_in_game;
    clear_app_container();
    inv_in_game = keep_in;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!inv_in_game) {
        create_app_header(app_container, gp_tr("Invaders", "Шутер", "Шутер", "Invaders"));
    } else {
        create_back_header(app_container, gp_tr("Invaders", "Шутер", "Шутер", "Invaders"), [](lv_event_t *e) {
            inv_in_game = false;
            load_invaders_app();
        });
    }

    if (!inv_in_game) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(gp_card_bg()), 0);
        lv_obj_set_style_border_width(menu_card, 0, 0);
        lv_obj_set_style_radius(menu_card, 12, 0);
        lv_obj_clear_flag(menu_card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *big_ico = lv_obj_create(menu_card);
        lv_obj_set_size(big_ico, 44, 44);
        lv_obj_align(big_ico, LV_ALIGN_TOP_MID, 0, 12);
        lv_obj_set_style_bg_color(big_ico, lv_color_hex(0x18181B), 0);
        lv_obj_set_style_radius(big_ico, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(big_ico, 0, 0);
        lv_obj_set_style_pad_all(big_ico, 0, 0);
        lv_obj_clear_flag(big_ico, LV_OBJ_FLAG_SCROLLABLE);
        draw_invaders_home_icon(big_ico, 0xA855F7);

        lv_obj_t *st = lv_label_create(menu_card);
        lv_label_set_text(st, inv_over ? gp_tr("Game Over", "Игра окончена", "Гру закінчено", "Game Over")
                                       : gp_tr("Main Menu", "Главное меню", "Головне меню", "Hauptmenü"));
        lv_obj_set_style_text_font(st, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(st, lv_color_hex(inv_over ? 0xEF4444 : gp_text_main()), 0);
        lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec = lv_label_create(menu_card);
        if (inv_over) {
            lv_label_set_text_fmt(rec, "%s: %d  |  %s: %d",
                                  gp_tr("Score", "Счет", "Рах.", "Punkte"), inv_score,
                                  gp_tr("Record", "Рекорд", "Рекорд", "Rekord"), inv_best);
        } else {
            lv_label_set_text_fmt(rec, "%s: %d", gp_tr("Record", "Рекорд", "Рекорд", "Rekord"), inv_best);
        }
        lv_obj_set_style_text_font(rec, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec, lv_color_hex(gp_text_sub()), 0);
        lv_obj_align(rec, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            inv_reset_game();
            inv_in_game = true;
            load_invaders_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, gp_tr("Play", "Играть", "Грати", "Spielen"));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(gp_btn_bg()), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            inv_best = 0; inv_score = 0;
            prefs.putInt("inv_best", 0);
            load_invaders_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, gp_tr("Reset Record", "Сбросить рекорд", "Скинути рекорд", "Rekord löschen"));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
        return;
    }

    lv_obj_t *hud = lv_obj_create(app_container);
    lv_obj_set_size(hud, 224, 22);
    lv_obj_set_pos(hud, 8, 33);
    lv_obj_set_style_bg_color(hud, lv_color_hex(gp_card_bg()), 0);
    lv_obj_set_style_border_width(hud, 0, 0);
    lv_obj_set_style_radius(hud, 6, 0);
    lv_obj_set_style_pad_left(hud, 6, 0);
    lv_obj_set_style_pad_right(hud, 6, 0);
    lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

    inv_hud_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(inv_hud_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(inv_hud_lbl, lv_color_hex(gp_text_main()), 0);
    lv_obj_align(inv_hud_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    inv_best_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(inv_best_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(inv_best_lbl, lv_color_hex(0xFACC15), 0);
    lv_obj_align(inv_best_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    inv_stage = lv_obj_create(app_container);
    lv_obj_set_size(inv_stage, INV_W, INV_H);
    lv_obj_set_pos(inv_stage, 8, 58);
    lv_obj_set_style_bg_color(inv_stage, lv_color_hex(0x090D16), 0);
    lv_obj_set_style_border_color(inv_stage, lv_color_hex(gp_border()), 0);
    lv_obj_set_style_border_width(inv_stage, 1, 0);
    lv_obj_set_style_radius(inv_stage, 10, 0);
    lv_obj_set_style_pad_all(inv_stage, 0, 0);
    lv_obj_clear_flag(inv_stage, LV_OBJ_FLAG_SCROLLABLE);

    uint32_t row_c[3] = {0xEC4899, 0xA855F7, 0x38BDF8};
    for (int r = 0; r < INV_ROWS; r++) {
        for (int c = 0; c < INV_COLS; c++) {
            lv_obj_t *al = lv_obj_create(inv_stage);
            lv_obj_set_size(al, 22, 12);
            lv_obj_set_style_bg_color(al, lv_color_hex(row_c[r]), 0);
            lv_obj_set_style_border_width(al, 0, 0);
            lv_obj_set_style_radius(al, 3, 0);
            lv_obj_clear_flag(al, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            inv_aliens[r][c] = al;
        }
    }

    inv_pb_obj = lv_obj_create(inv_stage);
    lv_obj_set_size(inv_pb_obj, 3, 8);
    lv_obj_set_style_bg_color(inv_pb_obj, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_width(inv_pb_obj, 0, 0);
    lv_obj_set_style_radius(inv_pb_obj, 1, 0);
    lv_obj_clear_flag(inv_pb_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    inv_eb_obj = lv_obj_create(inv_stage);
    lv_obj_set_size(inv_eb_obj, 4, 7);
    lv_obj_set_style_bg_color(inv_eb_obj, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_width(inv_eb_obj, 0, 0);
    lv_obj_set_style_radius(inv_eb_obj, 2, 0);
    lv_obj_clear_flag(inv_eb_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    inv_ship_obj = lv_obj_create(inv_stage);
    lv_obj_set_size(inv_ship_obj, INV_SHIP_W, INV_SHIP_H);
    lv_obj_set_style_bg_color(inv_ship_obj, lv_color_hex(0x22C55E), 0);
    lv_obj_set_style_border_color(inv_ship_obj, lv_color_hex(0xBBF7D0), 0);
    lv_obj_set_style_border_width(inv_ship_obj, 1, 0);
    lv_obj_set_style_radius(inv_ship_obj, 3, 0);
    lv_obj_clear_flag(inv_ship_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_add_event_cb(inv_stage, [](lv_event_t *e) {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) {
            lv_point_t pt;
            lv_indev_get_point(indev, &pt);
            inv_ship_x = (float)(pt.x - 8 - INV_SHIP_W / 2);
            inv_sync_visuals();
        }
    }, LV_EVENT_PRESSING, NULL);

    lv_obj_t *btn_l = lv_btn_create(app_container);
    lv_obj_set_size(btn_l, 108, 34);
    lv_obj_set_pos(btn_l, 8, 224);
    lv_obj_set_style_bg_color(btn_l, lv_color_hex(gp_btn_bg()), 0);
    lv_obj_set_style_bg_color(btn_l, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_l, 8, 0);
    lv_obj_set_style_shadow_width(btn_l, 0, 0);
    lv_obj_add_event_cb(btn_l, [](lv_event_t *e) { inv_ship_x -= 12.0f; inv_sync_visuals(); }, LV_EVENT_PRESSING, NULL);
    lv_obj_t *ll = lv_label_create(btn_l);
    lv_label_set_text(ll, "<");
    lv_obj_set_style_text_font(ll, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(ll, lv_color_hex(gp_text_main()), 0);
    lv_obj_center(ll);

    lv_obj_t *btn_r = lv_btn_create(app_container);
    lv_obj_set_size(btn_r, 108, 34);
    lv_obj_set_pos(btn_r, 124, 224);
    lv_obj_set_style_bg_color(btn_r, lv_color_hex(gp_btn_bg()), 0);
    lv_obj_set_style_bg_color(btn_r, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_r, 8, 0);
    lv_obj_set_style_shadow_width(btn_r, 0, 0);
    lv_obj_add_event_cb(btn_r, [](lv_event_t *e) { inv_ship_x += 12.0f; inv_sync_visuals(); }, LV_EVENT_PRESSING, NULL);
    lv_obj_t *rl = lv_label_create(btn_r);
    lv_label_set_text(rl, ">");
    lv_obj_set_style_text_font(rl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(rl, lv_color_hex(gp_text_main()), 0);
    lv_obj_center(rl);

    inv_sync_visuals();
    inv_timer = lv_timer_create([](lv_timer_t *t) {
        if (!inv_in_game || !inv_stage || !lv_obj_is_valid(inv_stage)) return;
        inv_tick();
    }, 35, NULL);
}

// ============================================================================
// 2. TETRIS (ТЕТРИС)
// ============================================================================
#define TET_W 10
#define TET_H 16
static uint8_t tet_grid[TET_H][TET_W];
static int tet_score = 0;
static int tet_best = 0;
static int tet_lines = 0;
static bool tet_in_game = false;
static bool tet_over = false;
static int tet_cur_t = 0, tet_cur_r = 0, tet_cur_x = 3, tet_cur_y = 0;
static lv_color_t *tet_buf = NULL;
static lv_obj_t *tet_canvas = NULL;
static lv_obj_t *tet_info_lbl = NULL;
static lv_timer_t *tet_timer = NULL;

// 7 фигур (I, O, T, S, Z, J, L), каждая 4x4 маска в 16 битах (по 4 поворота)
static const uint16_t TET_SHAPES[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444}, // I
    {0x6600, 0x6600, 0x6600, 0x6600}, // O
    {0x4E00, 0x4640, 0x0E40, 0x4C40}, // T
    {0x6C00, 0x4620, 0x06C0, 0x8C40}, // S
    {0xC600, 0x2640, 0x0C60, 0x4C80}, // Z
    {0x8E00, 0x6440, 0x0E20, 0x44C0}, // J
    {0x2E00, 0x4460, 0x0E80, 0xC440}  // L
};
static const uint32_t TET_COLS[8] = {
    0x111827, 0x38BDF8, 0xFACC15, 0xA855F7, 0x22C55E, 0xEF4444, 0x3B82F6, 0xF97316
};

void load_tetris_app();

static bool tet_cell_on(int t, int r, int x, int y) {
    return (TET_SHAPES[t][r] & (0x8000 >> (y * 4 + x))) != 0;
}

static bool tet_fits(int t, int r, int px, int py) {
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (!tet_cell_on(t, r, x, y)) continue;
            int gx = px + x, gy = py + y;
            if (gx < 0 || gx >= TET_W || gy >= TET_H) return false;
            if (gy >= 0 && tet_grid[gy][gx] != 0) return false;
        }
    }
    return true;
}

static void tet_spawn() {
    tet_cur_t = (int)random(0, 7);
    tet_cur_r = 0;
    tet_cur_x = 3;
    tet_cur_y = 0;
    if (!tet_fits(tet_cur_t, tet_cur_r, tet_cur_x, tet_cur_y)) {
        tet_over = true;
        tet_in_game = false;
        speaker_play_game_over();
        load_tetris_app();
    }
}

static void tet_reset_game() {
    memset(tet_grid, 0, sizeof(tet_grid));
    tet_score = 0;
    tet_lines = 0;
    tet_over = false;
    tet_cur_t = (int)random(0, 7);
    tet_cur_r = 0;
    tet_cur_x = 3;
    tet_cur_y = 0;
}

static void tet_draw() {
    if (!tet_canvas || !lv_obj_is_valid(tet_canvas) || !tet_buf) return;
    lv_canvas_fill_bg(tet_canvas, lv_color_hex(0x0F172A), LV_OPA_COVER);

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.radius = 2;

    for (int y = 0; y < TET_H; y++) {
        for (int x = 0; x < TET_W; x++) {
            if (tet_grid[y][x] != 0) {
                d.bg_color = lv_color_hex(TET_COLS[tet_grid[y][x]]);
                lv_canvas_draw_rect(tet_canvas, x * 10 + 1, y * 10 + 1, 8, 8, &d);
            }
        }
    }
    if (!tet_over) {
        d.bg_color = lv_color_hex(TET_COLS[tet_cur_t + 1]);
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 4; x++) {
                if (tet_cell_on(tet_cur_t, tet_cur_r, x, y)) {
                    int gx = tet_cur_x + x, gy = tet_cur_y + y;
                    if (gy >= 0 && gy < TET_H && gx >= 0 && gx < TET_W) {
                        lv_canvas_draw_rect(tet_canvas, gx * 10 + 1, gy * 10 + 1, 8, 8, &d);
                    }
                }
            }
        }
    }
    lv_obj_invalidate(tet_canvas);

    if (tet_info_lbl && lv_obj_is_valid(tet_info_lbl)) {
        lv_label_set_text_fmt(tet_info_lbl, "%s:\n%d\n\n%s:\n%d\n\n%s:\n%d",
                              gp_tr("Score", "Счет", "Рах.", "Punkte"), tet_score,
                              gp_tr("Lines", "Линии", "Лінії", "Reihen"), tet_lines,
                              gp_tr("Best", "Рекорд", "Рекорд", "Rekord"), tet_best);
    }
}

static void tet_lock_and_clear() {
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (tet_cell_on(tet_cur_t, tet_cur_r, x, y)) {
                int gx = tet_cur_x + x, gy = tet_cur_y + y;
                if (gy >= 0 && gy < TET_H && gx >= 0 && gx < TET_W)
                    tet_grid[gy][gx] = (uint8_t)(tet_cur_t + 1);
            }
        }
    }
    int cleared = 0;
    for (int y = TET_H - 1; y >= 0; y--) {
        bool full = true;
        for (int x = 0; x < TET_W; x++) if (tet_grid[y][x] == 0) { full = false; break; }
        if (full) {
            cleared++;
            for (int yy = y; yy > 0; yy--)
                for (int x = 0; x < TET_W; x++) tet_grid[yy][x] = tet_grid[yy - 1][x];
            for (int x = 0; x < TET_W; x++) tet_grid[0][x] = 0;
            y++;
        }
    }
    if (cleared > 0) {
        tet_lines += cleared;
        tet_score += cleared * cleared * 100;
        if (tet_score > tet_best) {
            tet_best = tet_score;
            prefs.putInt("tet_best", tet_best);
        }
        if (cleared >= 3) speaker_play_game_win();
        else speaker_play_game_pop();
    }
    tet_spawn();
}

static void tet_step_down() {
    if (!tet_in_game || tet_over) return;
    if (tet_fits(tet_cur_t, tet_cur_r, tet_cur_x, tet_cur_y + 1)) {
        tet_cur_y++;
    } else {
        tet_lock_and_clear();
        if (tet_over) return;
    }
    tet_draw();
}

void load_tetris_app() {
    bool keep_in = tet_in_game;
    clear_app_container();
    tet_in_game = keep_in;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!tet_in_game) {
        create_app_header(app_container, gp_tr("Tetris", "Тетрис", "Тетріс", "Tetris"));
    } else {
        create_back_header(app_container, gp_tr("Tetris", "Тетрис", "Тетріс", "Tetris"), [](lv_event_t *e) {
            tet_in_game = false;
            load_tetris_app();
        });
    }

    if (!tet_in_game) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(gp_card_bg()), 0);
        lv_obj_set_style_border_width(menu_card, 0, 0);
        lv_obj_set_style_radius(menu_card, 12, 0);
        lv_obj_clear_flag(menu_card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *big_ico = lv_obj_create(menu_card);
        lv_obj_set_size(big_ico, 44, 44);
        lv_obj_align(big_ico, LV_ALIGN_TOP_MID, 0, 12);
        lv_obj_set_style_bg_color(big_ico, lv_color_hex(0x18181B), 0);
        lv_obj_set_style_radius(big_ico, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(big_ico, 0, 0);
        lv_obj_set_style_pad_all(big_ico, 0, 0);
        lv_obj_clear_flag(big_ico, LV_OBJ_FLAG_SCROLLABLE);
        draw_tetris_home_icon(big_ico, 0xA855F7);

        lv_obj_t *st = lv_label_create(menu_card);
        lv_label_set_text(st, tet_over ? gp_tr("Game Over", "Игра окончена", "Гру закінчено", "Game Over")
                                       : gp_tr("Main Menu", "Главное меню", "Головне меню", "Hauptmenü"));
        lv_obj_set_style_text_font(st, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(st, lv_color_hex(tet_over ? 0xEF4444 : gp_text_main()), 0);
        lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec = lv_label_create(menu_card);
        if (tet_over) {
            lv_label_set_text_fmt(rec, "%s: %d  |  %s: %d",
                                  gp_tr("Score", "Счет", "Рах.", "Punkte"), tet_score,
                                  gp_tr("Record", "Рекорд", "Рекорд", "Rekord"), tet_best);
        } else {
            lv_label_set_text_fmt(rec, "%s: %d", gp_tr("Record", "Рекорд", "Рекорд", "Rekord"), tet_best);
        }
        lv_obj_set_style_text_font(rec, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec, lv_color_hex(gp_text_sub()), 0);
        lv_obj_align(rec, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            tet_reset_game();
            tet_in_game = true;
            load_tetris_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, gp_tr("Play", "Играть", "Грати", "Spielen"));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(gp_btn_bg()), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            tet_best = 0; tet_score = 0;
            prefs.putInt("tet_best", 0);
            load_tetris_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, gp_tr("Reset Record", "Сбросить рекорд", "Скинути рекорд", "Rekord löschen"));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
        return;
    }

    if (!tet_buf) {
        tet_buf = (lv_color_t *)malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(100, 160));
    }
    if (tet_buf) {
        tet_canvas = lv_canvas_create(app_container);
        lv_canvas_set_buffer(tet_canvas, tet_buf, 100, 160, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(tet_canvas, 14, 40);
        lv_obj_set_style_border_color(tet_canvas, lv_color_hex(gp_border()), 0);
        lv_obj_set_style_border_width(tet_canvas, 1, 0);
    }

    lv_obj_t *side = lv_obj_create(app_container);
    lv_obj_set_size(side, 106, 160);
    lv_obj_set_pos(side, 122, 40);
    lv_obj_set_style_bg_color(side, lv_color_hex(gp_card_bg()), 0);
    lv_obj_set_style_border_width(side, 0, 0);
    lv_obj_set_style_radius(side, 10, 0);
    lv_obj_set_style_pad_all(side, 8, 0);
    lv_obj_clear_flag(side, LV_OBJ_FLAG_SCROLLABLE);

    tet_info_lbl = lv_label_create(side);
    lv_obj_set_style_text_font(tet_info_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(tet_info_lbl, lv_color_hex(gp_text_main()), 0);
    lv_obj_align(tet_info_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    auto mk_tbtn = [&](int x, int w, const char *txt, uint32_t bg, lv_event_cb_t cb) {
        lv_obj_t *b = lv_btn_create(app_container);
        lv_obj_set_size(b, w, 40);
        lv_obj_set_pos(b, x, 212);
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(bg == 0x2563EB ? 0xFFFFFF : gp_text_main()), 0);
        lv_obj_center(l);
    };

    mk_tbtn(8,   52, "<",   gp_btn_bg(), [](lv_event_t *e) {
        if (tet_fits(tet_cur_t, tet_cur_r, tet_cur_x - 1, tet_cur_y)) { tet_cur_x--; tet_draw(); }
    });
    mk_tbtn(65,  52, "Rot", 0x2563EB,    [](lv_event_t *e) {
        int nr = (tet_cur_r + 1) % 4;
        if (tet_fits(tet_cur_t, nr, tet_cur_x, tet_cur_y)) { tet_cur_r = nr; tet_draw(); }
    });
    mk_tbtn(122, 52, "v",   gp_btn_bg(), [](lv_event_t *e) { tet_step_down(); });
    mk_tbtn(179, 53, ">",   gp_btn_bg(), [](lv_event_t *e) {
        if (tet_fits(tet_cur_t, tet_cur_r, tet_cur_x + 1, tet_cur_y)) { tet_cur_x++; tet_draw(); }
    });

    tet_draw();
    tet_timer = lv_timer_create([](lv_timer_t *t) {
        if (!tet_in_game || !tet_canvas || !lv_obj_is_valid(tet_canvas)) return;
        tet_step_down();
    }, 420, NULL);
}

// ============================================================================
// 3. MINESWEEPER (САПЁР 7x7)
// ============================================================================
#define MN_N 7
#define MN_MINES 8
static bool mn_mine[MN_N][MN_N];
static bool mn_open[MN_N][MN_N];
static bool mn_flag[MN_N][MN_N];
static uint8_t mn_adj[MN_N][MN_N];
static bool mn_in_game = false;
static bool mn_over = false;
static bool mn_won = false;
static bool mn_flag_mode = false;
static int mn_best_wins = 0;

void load_mines_app();

static void mn_reset_board() {
    memset(mn_mine, 0, sizeof(mn_mine));
    memset(mn_open, 0, sizeof(mn_open));
    memset(mn_flag, 0, sizeof(mn_flag));
    memset(mn_adj, 0, sizeof(mn_adj));
    mn_over = false;
    mn_won = false;
    mn_flag_mode = false;

    int placed = 0;
    while (placed < MN_MINES) {
        int r = (int)random(0, MN_N);
        int c = (int)random(0, MN_N);
        if (!mn_mine[r][c]) {
            mn_mine[r][c] = true;
            placed++;
        }
    }
    for (int r = 0; r < MN_N; r++) {
        for (int c = 0; c < MN_N; c++) {
            if (mn_mine[r][c]) continue;
            uint8_t cnt = 0;
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nr = r + dr, nc = c + dc;
                    if (nr >= 0 && nr < MN_N && nc >= 0 && nc < MN_N && mn_mine[nr][nc]) cnt++;
                }
            }
            mn_adj[r][c] = cnt;
        }
    }
}

static void mn_flood_open(int r, int c) {
    if (r < 0 || r >= MN_N || c < 0 || c >= MN_N) return;
    if (mn_open[r][c] || mn_flag[r][c]) return;
    mn_open[r][c] = true;
    if (mn_adj[r][c] == 0 && !mn_mine[r][c]) {
        for (int dr = -1; dr <= 1; dr++)
            for (int dc = -1; dc <= 1; dc++)
                if (dr != 0 || dc != 0) mn_flood_open(r + dr, c + dc);
    }
}

static bool mn_check_win() {
    for (int r = 0; r < MN_N; r++)
        for (int c = 0; c < MN_N; c++)
            if (!mn_mine[r][c] && !mn_open[r][c]) return false;
    return true;
}

void load_mines_app() {
    bool keep_in = mn_in_game;
    clear_app_container();
    mn_in_game = keep_in;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!mn_in_game) {
        create_app_header(app_container, gp_tr("Mines", "Сапёр", "Сапер", "Minen"));
    } else {
        create_back_header(app_container, gp_tr("Mines", "Сапёр", "Сапер", "Minen"), [](lv_event_t *e) {
            mn_in_game = false;
            load_mines_app();
        });
    }

    if (!mn_in_game) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(gp_card_bg()), 0);
        lv_obj_set_style_border_width(menu_card, 0, 0);
        lv_obj_set_style_radius(menu_card, 12, 0);
        lv_obj_clear_flag(menu_card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *big_ico = lv_obj_create(menu_card);
        lv_obj_set_size(big_ico, 44, 44);
        lv_obj_align(big_ico, LV_ALIGN_TOP_MID, 0, 12);
        lv_obj_set_style_bg_color(big_ico, lv_color_hex(0x18181B), 0);
        lv_obj_set_style_radius(big_ico, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(big_ico, 0, 0);
        lv_obj_set_style_pad_all(big_ico, 0, 0);
        lv_obj_clear_flag(big_ico, LV_OBJ_FLAG_SCROLLABLE);
        draw_mines_home_icon(big_ico, 0xEF4444);

        lv_obj_t *st = lv_label_create(menu_card);
        const char *st_t = mn_won ? gp_tr("YOU WIN!", "ПОБЕДА!", "ПЕРЕМОГА!", "GEWONNEN!")
                                  : (mn_over ? gp_tr("BOOM! Game Over", "БУМ! Проигрыш", "БУМ! Програш", "BOOM! Game Over")
                                             : gp_tr("Main Menu", "Главное меню", "Головне меню", "Hauptmenü"));
        lv_label_set_text(st, st_t);
        lv_obj_set_style_text_font(st, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(st, lv_color_hex(mn_won ? 0x4ADE80 : (mn_over ? 0xEF4444 : gp_text_main())), 0);
        lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec = lv_label_create(menu_card);
        lv_label_set_text_fmt(rec, "%s: %d", gp_tr("Wins", "Побед", "Перемог", "Siege"), mn_best_wins);
        lv_obj_set_style_text_font(rec, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec, lv_color_hex(gp_text_sub()), 0);
        lv_obj_align(rec, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            mn_reset_board();
            mn_in_game = true;
            load_mines_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, gp_tr("Play", "Играть", "Грати", "Spielen"));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(gp_btn_bg()), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            mn_best_wins = 0;
            prefs.putInt("mn_wins", 0);
            load_mines_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, gp_tr("Reset Record", "Сбросить рекорд", "Скинути рекорд", "Rekord löschen"));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
        return;
    }

    int flags_used = 0;
    for (int r = 0; r < MN_N; r++)
        for (int c = 0; c < MN_N; c++)
            if (mn_flag[r][c]) flags_used++;

    lv_obj_t *hud = lv_obj_create(app_container);
    lv_obj_set_size(hud, 224, 26);
    lv_obj_set_pos(hud, 8, 33);
    lv_obj_set_style_bg_color(hud, lv_color_hex(gp_card_bg()), 0);
    lv_obj_set_style_border_width(hud, 0, 0);
    lv_obj_set_style_radius(hud, 6, 0);
    lv_obj_set_style_pad_left(hud, 8, 0);
    lv_obj_set_style_pad_right(hud, 4, 0);
    lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *mlbl = lv_label_create(hud);
    lv_label_set_text_fmt(mlbl, "%s: %d", gp_tr("Mines", "Мины", "Міни", "Minen"), MN_MINES - flags_used);
    lv_obj_set_style_text_font(mlbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(mlbl, lv_color_hex(gp_text_main()), 0);
    lv_obj_align(mlbl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *mode_btn = lv_btn_create(hud);
    lv_obj_set_size(mode_btn, 92, 20);
    lv_obj_align(mode_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(mode_btn, lv_color_hex(mn_flag_mode ? 0xD97706 : 0x2563EB), 0);
    lv_obj_set_style_radius(mode_btn, 5, 0);
    lv_obj_set_style_shadow_width(mode_btn, 0, 0);
    lv_obj_set_style_pad_all(mode_btn, 0, 0);
    lv_obj_add_event_cb(mode_btn, [](lv_event_t *e) {
        mn_flag_mode = !mn_flag_mode;
        load_mines_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *mbl = lv_label_create(mode_btn);
    lv_label_set_text(mbl, mn_flag_mode ? gp_tr("Mode: Flag", "Режим: Флаг", "Режим: Прапор", "Modus: Flagge")
                                        : gp_tr("Mode: Open", "Режим: Откр.", "Режим: Відкр.", "Modus: Öffnen"));
    lv_obj_set_style_text_font(mbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(mbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(mbl);

    static char mn_cells[MN_N * MN_N][4];
    static const char *mn_map[MN_N * MN_N + MN_N];
    int mi = 0;
    for (int r = 0; r < MN_N; r++) {
        for (int c = 0; c < MN_N; c++) {
            int idx = r * MN_N + c;
            if (mn_open[r][c]) {
                if (mn_mine[r][c]) snprintf(mn_cells[idx], 4, "*");
                else if (mn_adj[r][c] == 0) snprintf(mn_cells[idx], 4, " ");
                else snprintf(mn_cells[idx], 4, "%d", mn_adj[r][c]);
            } else if (mn_flag[r][c]) {
                snprintf(mn_cells[idx], 4, "F");
            } else {
                snprintf(mn_cells[idx], 4, ".");
            }
            mn_map[mi++] = mn_cells[idx];
        }
        if (r < MN_N - 1) mn_map[mi++] = "\n";
    }
    mn_map[mi] = "";

    lv_obj_t *bm = lv_btnmatrix_create(app_container);
    lv_obj_set_size(bm, 224, 198);
    lv_obj_set_pos(bm, 8, 63);
    lv_btnmatrix_set_map(bm, mn_map);
    lv_obj_set_style_bg_color(bm, lv_color_hex(gp_card_bg()), LV_PART_MAIN);
    lv_obj_set_style_border_width(bm, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(bm, 9, LV_PART_MAIN);
    lv_obj_set_style_pad_all(bm, 3, LV_PART_MAIN);
    lv_obj_set_style_pad_row(bm, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_column(bm, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bm, lv_color_hex(gp_btn_bg()), LV_PART_ITEMS);
    lv_obj_set_style_text_color(bm, lv_color_hex(gp_text_main()), LV_PART_ITEMS);
    lv_obj_set_style_text_font(bm, &lv_font_montserrat_12, LV_PART_ITEMS);
    lv_obj_set_style_radius(bm, 4, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(bm, 0, LV_PART_ITEMS);
    lv_obj_clear_flag(bm, LV_OBJ_FLAG_SCROLLABLE);

    for (uint16_t idx = 0; idx < MN_N * MN_N; idx++) {
        int r = idx / MN_N, c = idx % MN_N;
        if (mn_open[r][c]) {
            lv_btnmatrix_set_btn_ctrl(bm, idx, LV_BTNMATRIX_CTRL_CHECKED);
        } else if (mn_flag[r][c]) {
            lv_btnmatrix_set_btn_ctrl(bm, idx, LV_BTNMATRIX_CTRL_CUSTOM_1);
        }
    }
    lv_obj_set_style_bg_color(bm, lv_color_hex(light_ui_mode ? 0xCBD5E1 : 0x18181B), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(bm, lv_color_hex(light_ui_mode ? 0x0F172A : 0x38BDF8), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(bm, lv_color_hex(0xD97706), LV_PART_ITEMS | LV_BTNMATRIX_CTRL_CUSTOM_1);
    lv_obj_set_style_text_color(bm, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_BTNMATRIX_CTRL_CUSTOM_1);

    lv_obj_add_event_cb(bm, [](lv_event_t *e) {
        uint16_t id = lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
        if (id == LV_BTNMATRIX_BTN_NONE || id >= MN_N * MN_N) return;
        int r = id / MN_N, c = id % MN_N;
        if (mn_open[r][c]) return;
        if (mn_flag_mode) {
            mn_flag[r][c] = !mn_flag[r][c];
            speaker_play_click();
            load_mines_app();
            return;
        }
        if (mn_flag[r][c]) return;
        if (mn_mine[r][c]) {
            mn_over = true;
            mn_in_game = false;
            speaker_play_game_over();
            load_mines_app();
            return;
        }
        mn_flood_open(r, c);
        if (mn_check_win()) {
            mn_won = true;
            mn_best_wins++;
            prefs.putInt("mn_wins", mn_best_wins);
            mn_in_game = false;
            speaker_play_game_win();
        } else {
            speaker_play_game_jump();
        }
        load_mines_app();
    }, LV_EVENT_VALUE_CHANGED, NULL);
}

// ============================================================================
// ОЧИСТКА ТАЙМЕРОВ И БУФЕРОВ ПРИ ПЕРЕХОДЕ НА ДРУГОЙ ЭКРАН
// ============================================================================
void games_pack_load_nvs() {
    inv_best     = prefs.getInt("inv_best", 0);
    tet_best     = prefs.getInt("tet_best", 0);
    mn_best_wins = prefs.getInt("mn_wins", 0);
}

void games_pack_cleanup() {
    if (inv_timer) { lv_timer_del(inv_timer); inv_timer = NULL; }
    inv_stage = NULL; inv_ship_obj = NULL; inv_pb_obj = NULL; inv_eb_obj = NULL;
    inv_hud_lbl = NULL; inv_best_lbl = NULL;
    for (int r = 0; r < INV_ROWS; r++)
        for (int c = 0; c < INV_COLS; c++) inv_aliens[r][c] = NULL;

    if (tet_timer) { lv_timer_del(tet_timer); tet_timer = NULL; }
    tet_canvas = NULL; tet_info_lbl = NULL;
    if (tet_buf) { free(tet_buf); tet_buf = NULL; }
}
