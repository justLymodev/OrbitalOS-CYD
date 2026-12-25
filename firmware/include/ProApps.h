#pragma once
#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>
#include <Preferences.h>
#include <time.h>
#include <lvgl.h>
#include "FilesApp.h"
#include "GalleryApp.h"

// Внешние переменные и функции из src/main.cpp
extern lv_obj_t *app_container;
extern bool light_ui_mode;
extern int current_lang;
extern bool is_guest_mode;
extern bool phone_pin_enabled;
extern String phone_pin_code;
extern bool dnd_enabled;
extern int dt_year, dt_month, dt_day, dt_hour, dt_min;
extern bool cal_has_pin;
extern int cal_pinned_day, cal_pinned_month, cal_pinned_year;
extern int w_temp_now;
extern String w_loc_name;

extern void clear_app_container();
extern void set_settings_bg(bool enable);
extern void load_home_screen();
extern void apply_keyboard_theme(lv_obj_t *kb);
extern lv_obj_t* create_back_header(lv_obj_t *parent, const char *title_text, lv_event_cb_t custom_back_cb);
extern lv_obj_t* create_app_header(lv_obj_t *parent, const char *title_text);
extern void show_alert_popup(const char *title, const char *msg);

static inline const char* pro_tr(const char *en, const char *ru, const char *uk, const char *de) {
    if (current_lang == 1) return ru;
    if (current_lang == 2) return uk;
    if (current_lang == 3) return de;
    return en;
}

static inline uint32_t pro_card_bg()   { return light_ui_mode ? 0xFFFFFF : 0x27272A; }
static inline uint32_t pro_btn_bg()    { return light_ui_mode ? 0xE4E4E7 : 0x3F3F46; }
static inline uint32_t pro_text_main() { return light_ui_mode ? 0x18181B : 0xF4F4F5; }
static inline uint32_t pro_text_sub()  { return light_ui_mode ? 0x52525B : 0xA1A1AA; }

// Данные памяти LymoxPaint (выделяются только пока открыт редактор!)
static const int PAINT_W = 224;
static const int PAINT_H = 152;
static const size_t PAINT_BUF_BYTES = (PAINT_W * PAINT_H) / 2; // 17,024 байт (4-бит палитра)
static uint8_t *paint_pixels = NULL;
static bool paint_keep_buffer = false;

static bool tasks_screen_active = false;

static void pro_apps_cleanup() {
    tasks_screen_active = false;
    if (!paint_keep_buffer && paint_pixels) {
        free(paint_pixels);
        paint_pixels = NULL;
    }
}

// ============================================================================
// ИКОНКИ ПРИЛОЖЕНИЙ ДЛЯ 3-Й ВКЛАДКИ РАБОЧЕГО СТОЛА
// ============================================================================

// 1. Иконка LymoxTranslate (две карточки переводчика "A" <-> "Я")
inline void draw_translate_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *card_back = lv_obj_create(parent);
    lv_obj_set_size(card_back, 16, 15);
    lv_obj_align(card_back, LV_ALIGN_CENTER, 4, 4);
    lv_obj_set_style_bg_color(card_back, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(card_back, 0, 0);
    lv_obj_set_style_radius(card_back, 4, 0);
    lv_obj_set_style_pad_all(card_back, 0, 0);
    lv_obj_clear_flag(card_back, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *lb = lv_label_create(card_back);
    lv_label_set_text(lb, "Я");
    lv_obj_set_style_text_font(lb, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lb, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lb);

    lv_obj_t *card_front = lv_obj_create(parent);
    lv_obj_set_size(card_front, 16, 15);
    lv_obj_align(card_front, LV_ALIGN_CENTER, -4, -4);
    lv_obj_set_style_bg_color(card_front, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_border_color(card_front, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(card_front, 1, 0);
    lv_obj_set_style_radius(card_front, 4, 0);
    lv_obj_set_style_pad_all(card_front, 0, 0);
    lv_obj_clear_flag(card_front, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *lf = lv_label_create(card_front);
    lv_label_set_text(lf, "A");
    lv_obj_set_style_text_font(lf, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lf, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lf);
}

// 2. Иконка Трекера задач (чек-лист с зелёной галочкой)
inline void draw_tasks_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 22, 22);
    lv_obj_center(box);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_radius(box, 6, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *ok = lv_label_create(box);
    lv_label_set_text(ok, LV_SYMBOL_OK);
    lv_obj_set_style_text_font(ok, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ok, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(ok);
}

// 3. Иконка Менеджера паролей LymoxGuard (щит/замок безопасности)
inline void draw_guard_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    // Дужка замка
    lv_obj_t *shackle = lv_obj_create(parent);
    lv_obj_set_size(shackle, 12, 10);
    lv_obj_align(shackle, LV_ALIGN_CENTER, 0, -6);
    lv_obj_set_style_bg_opa(shackle, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(shackle, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_border_width(shackle, 2, 0);
    lv_obj_set_style_radius(shackle, 5, 0);
    lv_obj_clear_flag(shackle, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Корпус замка
    lv_obj_t *body = lv_obj_create(parent);
    lv_obj_set_size(body, 18, 14);
    lv_obj_align(body, LV_ALIGN_CENTER, 0, 3);
    lv_obj_set_style_bg_color(body, lv_color_hex(0xF59E0B), 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_radius(body, 4, 0);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_clear_flag(body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *keyhole = lv_obj_create(body);
    lv_obj_set_size(keyhole, 4, 6);
    lv_obj_center(keyhole);
    lv_obj_set_style_bg_color(keyhole, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(keyhole, 0, 0);
    lv_obj_set_style_radius(keyhole, 2, 0);
    lv_obj_clear_flag(keyhole, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// 4. Иконка LymoxPaint (художественная палитра с цветными красками)
inline void draw_paint_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *pal = lv_obj_create(parent);
    lv_obj_set_size(pal, 24, 24);
    lv_obj_center(pal);
    lv_obj_set_style_bg_color(pal, lv_color_hex(0xFDE68A), 0);
    lv_obj_set_style_border_color(pal, lv_color_hex(0xD97706), 0);
    lv_obj_set_style_border_width(pal, 1, 0);
    lv_obj_set_style_radius(pal, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(pal, 0, 0);
    lv_obj_clear_flag(pal, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    static const int dx[4] = {5, 13, 4, 13};
    static const int dy[4] = {4, 4, 12, 13};
    static const uint32_t dc[4] = {0xEF4444, 0x2563EB, 0x22C55E, 0xA855F7};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *d = lv_obj_create(pal);
        lv_obj_set_size(d, 5, 5);
        lv_obj_set_pos(d, dx[i], dy[i]);
        lv_obj_set_style_bg_color(d, lv_color_hex(dc[i]), 0);
        lv_obj_set_style_border_width(d, 0, 0);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
}

// ============================================================================
// 1. LYMOXTRANSLATE (Быстрый онлайн-переводчик без API-ключей!)
// ============================================================================
static const char *TR_SRC_CODES[7] = {"auto", "ru", "en", "uk", "de", "pl", "es"};
static const char *TR_SRC_NAMES[7] = {"AUTO", "RU", "EN", "UK", "DE", "PL", "ES"};
static const char *TR_DST_CODES[6] = {"en", "ru", "uk", "de", "pl", "es"};
static const char *TR_DST_NAMES[6] = {"EN", "RU", "UK", "DE", "PL", "ES"};

static int tr_src_idx = 0; // AUTO по умолчанию
static int tr_dst_idx = 0; // EN по умолчанию
static String tr_src_text = "";
static String tr_dst_text = "";
static String tr_status_txt = "";
static bool tr_input_mode = false;
static lv_obj_t *tr_ta = NULL;

// Парсит все переведённые сегменты из ответа Google GTX: [[["seg1","orig1",...],["seg2","orig2",...]],null,"ru"]
static String tr_parse_gtx_json(const String &raw) {
    int n = (int)raw.length();
    if (n < 6 || raw[0] != '[' || raw[1] != '[') return "";
    String out = "";
    int depth = 0;
    int i = 0;
    while (i < n) {
        char c = raw[i];
        if (c == '[') {
            depth++;
            if (depth == 3) {
                // Первый строковый элемент внутри сегмента — это перевод!
                int q = i + 1;
                while (q < n && raw[q] == ' ') q++;
                if (q < n && raw[q] == '"') {
                    q++;
                    String seg = "";
                    while (q < n) {
                        char sc = raw[q];
                        if (sc == '"') break;
                        if (sc == '\\' && q + 1 < n) {
                            char nx = raw[++q];
                            if (nx == 'n') seg += '\n';
                            else if (nx == '"') seg += '"';
                            else if (nx == '\\') seg += '\\';
                            else if (nx == '/') seg += '/';
                            else if (nx == 't') seg += ' ';
                            else if (nx == 'u' && q + 4 < n) {
                                int h1 = hex_val(raw[q + 1]);
                                int h2 = hex_val(raw[q + 2]);
                                int h3 = hex_val(raw[q + 3]);
                                int h4 = hex_val(raw[q + 4]);
                                if (h1 >= 0 && h2 >= 0 && h3 >= 0 && h4 >= 0) {
                                    uint32_t cp = ((uint32_t)h1 << 12) | ((uint32_t)h2 << 8) | ((uint32_t)h3 << 4) | (uint32_t)h4;
                                    if (cp < 0xD800 || cp > 0xDFFF) append_utf8(seg, cp);
                                    q += 4;
                                }
                            }
                        } else {
                            seg += sc;
                        }
                        q++;
                    }
                    out += seg;
                    // Пропускаем остаток сегмента до закрывающей ']' на depth == 2
                    i = q + 1;
                    bool in_s = false, esc = false;
                    while (i < n && depth >= 3) {
                        char cc = raw[i];
                        if (in_s) {
                            if (esc) esc = false;
                            else if (cc == '\\') esc = true;
                            else if (cc == '"') in_s = false;
                        } else {
                            if (cc == '"') in_s = true;
                            else if (cc == '[') depth++;
                            else if (cc == ']') depth--;
                        }
                        i++;
                    }
                    continue;
                }
            }
        } else if (c == ']') {
            depth--;
            if (depth < 2) break;
        }
        i++;
    }
    return web_sanitize_utf8(out);
}

static bool tr_perform_online_translate() {
    if (tr_src_text.length() == 0) {
        tr_dst_text = "";
        return false;
    }
    if (WiFi.status() != WL_CONNECTED) {
        tr_status_txt = pro_tr("Connect Wi-Fi first!", "Сначала подключи Wi-Fi!", "Спочатку підключи Wi-Fi!", "Erst WLAN verbinden!");
        return false;
    }

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 4000) {
        lv_timer_handler();
        delay(20);
    }
    if (web_tls_busy) {
        tr_status_txt = pro_tr("Network busy, retry", "Сеть занята, повтори", "Мережа зайнята", "Netz belegt");
        return false;
    }
    web_tls_busy = true;
    WiFi.setSleep(false);

    String url = String("https://translate.googleapis.com/translate_a/single?client=gtx&sl=") +
                 TR_SRC_CODES[tr_src_idx] + "&tl=" + TR_DST_CODES[tr_dst_idx] +
                 "&dt=t&q=" + web_url_encode(tr_src_text, false);

    String resp = "";
    int code = 0;
    WiFiClientSecure *client = new WiFiClientSecure();
    if (client) {
        client->setInsecure();
        client->setHandshakeTimeout(10);
        client->setTimeout(10);
        {
            HTTPClient http;
            http.setReuse(false);
            http.setTimeout(8000);
            http.setUserAgent("Mozilla/5.0");
            if (http.begin(*client, url)) {
                http.addHeader("Accept-Encoding", "identity");
                code = http.GET();
                if (code == 200) {
                    resp = http.getString();
                }
                http.end();
            }
        }
        client->stop();
        delete client;
    }
    web_tls_busy = false;

    if (code != 200 || resp.length() < 4) {
        tr_status_txt = String("HTTP ") + String(code);
        return false;
    }

    String res = tr_parse_gtx_json(resp);
    if (res.length() == 0) {
        tr_status_txt = pro_tr("Parse error", "Ошибка перевода", "Помилка перекладу", "Fehler");
        return false;
    }
    tr_dst_text = res;
    tr_status_txt = "";
    return true;
}

inline void load_lymox_translate_app() {
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (tr_input_mode) {
        create_back_header(app_container, "LymoxTranslate", [](lv_event_t *e) {
            tr_input_mode = false;
            tr_ta = NULL;
            load_lymox_translate_app();
        });

        tr_ta = lv_textarea_create(app_container);
        lv_obj_set_size(tr_ta, 224, 42);
        lv_obj_set_pos(tr_ta, 8, 36);
        lv_textarea_set_one_line(tr_ta, true);
        lv_textarea_set_text(tr_ta, tr_src_text.c_str());
        lv_textarea_set_placeholder_text(tr_ta, pro_tr("Type text to translate...", "Введите текст для перевода...", "Введіть текст...", "Text eingeben..."));
        lv_obj_set_style_bg_color(tr_ta, lv_color_hex(pro_card_bg()), 0);
        lv_obj_set_style_text_color(tr_ta, lv_color_hex(pro_text_main()), 0);
        lv_obj_set_style_border_color(tr_ta, lv_color_hex(0x3B82F6), 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 174);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, tr_ta);
        apply_keyboard_theme(kb);

        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            tr_src_text = tr_ta ? String(lv_textarea_get_text(tr_ta)) : "";
            tr_src_text.trim();
            tr_input_mode = false;
            tr_ta = NULL;
            tr_dst_text = pro_tr("Translating...", "Перевожу...", "Перекладаю...", "Uebersetze...");
            load_lymox_translate_app();
            lv_timer_handler();
            tr_perform_online_translate();
            load_lymox_translate_app();
        }, LV_EVENT_READY, NULL);
        return;
    }

    create_app_header(app_container, "LymoxTranslate");

    // 1. Панель выбора языков: [ AUTO/RU/... ]  <->  [ EN/RU/... ]
    lv_obj_t *lbar = lv_obj_create(app_container);
    lv_obj_set_size(lbar, 224, 30);
    lv_obj_set_pos(lbar, 8, 32);
    lv_obj_set_style_bg_color(lbar, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_width(lbar, 0, 0);
    lv_obj_set_style_radius(lbar, 9, 0);
    lv_obj_set_style_pad_all(lbar, 3, 0);
    lv_obj_clear_flag(lbar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *b_src = lv_btn_create(lbar);
    lv_obj_set_size(b_src, 86, 24);
    lv_obj_align(b_src, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(b_src, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(b_src, 6, 0);
    lv_obj_set_style_shadow_width(b_src, 0, 0);
    lv_obj_add_event_cb(b_src, [](lv_event_t *e) {
        tr_src_idx = (tr_src_idx + 1) % 7;
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sl = lv_label_create(b_src);
    lv_label_set_text_fmt(sl, "%s: %s", pro_tr("From", "Из", "З", "Von"), TR_SRC_NAMES[tr_src_idx]);
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(sl);

    lv_obj_t *b_swp = lv_btn_create(lbar);
    lv_obj_set_size(b_swp, 36, 24);
    lv_obj_align(b_swp, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(b_swp, lv_color_hex(pro_btn_bg()), 0);
    lv_obj_set_style_radius(b_swp, 6, 0);
    lv_obj_set_style_shadow_width(b_swp, 0, 0);
    lv_obj_add_event_cb(b_swp, [](lv_event_t *e) {
        int cur_dst_as_src = tr_dst_idx + 1; // 0=en -> src 2, 1=ru -> src 1
        if (tr_dst_idx == 0) cur_dst_as_src = 2;
        else if (tr_dst_idx == 1) cur_dst_as_src = 1;
        int cur_src_as_dst = (tr_src_idx == 2) ? 0 : ((tr_src_idx == 1) ? 1 : ((tr_src_idx > 2) ? (tr_src_idx - 1) : 1));
        tr_src_idx = cur_dst_as_src;
        tr_dst_idx = cur_src_as_dst;
        if (tr_dst_text.length() > 0) {
            String tmp = tr_src_text;
            tr_src_text = tr_dst_text;
            tr_dst_text = tmp;
        }
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *swl = lv_label_create(b_swp);
    lv_label_set_text(swl, "<->");
    lv_obj_set_style_text_font(swl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(swl, lv_color_hex(pro_text_main()), 0);
    lv_obj_center(swl);

    lv_obj_t *b_dst = lv_btn_create(lbar);
    lv_obj_set_size(b_dst, 86, 24);
    lv_obj_align(b_dst, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(b_dst, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(b_dst, 6, 0);
    lv_obj_set_style_shadow_width(b_dst, 0, 0);
    lv_obj_add_event_cb(b_dst, [](lv_event_t *e) {
        tr_dst_idx = (tr_dst_idx + 1) % 6;
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *dl = lv_label_create(b_dst);
    lv_label_set_text_fmt(dl, "%s: %s", pro_tr("To", "В", "На", "Auf"), TR_DST_NAMES[tr_dst_idx]);
    lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(dl);

    // 2. Карточка исходного текста (тап -> клавиатура)
    lv_obj_t *src_card = lv_obj_create(app_container);
    lv_obj_set_size(src_card, 224, 72);
    lv_obj_set_pos(src_card, 8, 66);
    lv_obj_set_style_bg_color(src_card, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_color(src_card, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_border_width(src_card, 1, 0);
    lv_obj_set_style_radius(src_card, 10, 0);
    lv_obj_set_style_pad_all(src_card, 7, 0);
    lv_obj_add_flag(src_card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(src_card, [](lv_event_t *e) {
        tr_input_mode = true;
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *src_lbl = lv_label_create(src_card);
    lv_label_set_text(src_lbl, tr_src_text.length() > 0
        ? tr_src_text.c_str()
        : pro_tr("Tap here to enter text...", "Нажми сюда, чтобы ввести текст...", "Натисни, щоб ввести текст...", "Tippen fuer Text..."));
    lv_label_set_long_mode(src_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(src_lbl, 204);
    lv_obj_set_style_text_font(src_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(src_lbl, lv_color_hex(tr_src_text.length() > 0 ? pro_text_main() : pro_text_sub()), 0);

    // 3. Карточка результата перевода
    lv_obj_t *dst_card = lv_obj_create(app_container);
    lv_obj_set_size(dst_card, 224, 86);
    lv_obj_set_pos(dst_card, 8, 142);
    lv_obj_set_style_bg_color(dst_card, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_color(dst_card, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(dst_card, 1, 0);
    lv_obj_set_style_radius(dst_card, 10, 0);
    lv_obj_set_style_pad_all(dst_card, 7, 0);

    lv_obj_t *dst_lbl = lv_label_create(dst_card);
    if (tr_status_txt.length() > 0) {
        lv_label_set_text(dst_lbl, tr_status_txt.c_str());
        lv_obj_set_style_text_color(dst_lbl, lv_color_hex(0xEF4444), 0);
    } else if (tr_dst_text.length() > 0) {
        lv_label_set_text(dst_lbl, tr_dst_text.c_str());
        lv_obj_set_style_text_color(dst_lbl, lv_color_hex(0x10B981), 0);
    } else {
        lv_label_set_text(dst_lbl, pro_tr("Translation appears here...", "Здесь появится перевод...", "Тут з'явиться переклад...", "Uebersetzung hier..."));
        lv_obj_set_style_text_color(dst_lbl, lv_color_hex(pro_text_sub()), 0);
    }
    lv_label_set_long_mode(dst_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(dst_lbl, 204);
    lv_obj_set_style_text_font(dst_lbl, &lv_font_montserrat_14, 0);

    // 4. Нижняя панель действий: [ Очистить ]  [ Перевести ]
    lv_obj_t *b_clr = lv_btn_create(app_container);
    lv_obj_set_size(b_clr, 68, 32);
    lv_obj_set_pos(b_clr, 8, 232);
    lv_obj_set_style_bg_color(b_clr, lv_color_hex(pro_btn_bg()), 0);
    lv_obj_set_style_radius(b_clr, 8, 0);
    lv_obj_set_style_shadow_width(b_clr, 0, 0);
    lv_obj_add_event_cb(b_clr, [](lv_event_t *e) {
        tr_src_text = "";
        tr_dst_text = "";
        tr_status_txt = "";
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cl = lv_label_create(b_clr);
    lv_label_set_text(cl, pro_tr("Clear", "Сброс", "Очист.", "Clear"));
    lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(cl, lv_color_hex(pro_text_main()), 0);
    lv_obj_center(cl);

    lv_obj_t *b_go = lv_btn_create(app_container);
    lv_obj_set_size(b_go, 150, 32);
    lv_obj_set_pos(b_go, 82, 232);
    lv_obj_set_style_bg_color(b_go, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(b_go, 8, 0);
    lv_obj_set_style_shadow_width(b_go, 0, 0);
    lv_obj_add_event_cb(b_go, [](lv_event_t *e) {
        if (tr_src_text.length() == 0) {
            tr_input_mode = true;
            load_lymox_translate_app();
            return;
        }
        tr_dst_text = pro_tr("Translating...", "Перевожу...", "Перекладаю...", "Uebersetze...");
        tr_status_txt = "";
        load_lymox_translate_app();
        lv_timer_handler();
        tr_perform_online_translate();
        load_lymox_translate_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *gl = lv_label_create(b_go);
    lv_label_set_text_fmt(gl, LV_SYMBOL_REFRESH " %s", pro_tr("Translate", "Перевести", "Перекласти", "Uebersetzen"));
    lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(gl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(gl);
}

// ============================================================================
// 2. TASK TRACKER (Трекер задач LymoTasks с приоритетами и прогресс-баром)
// ============================================================================
#define MAX_LYMO_TASKS 16
struct LymoTaskItem {
    bool done;
    uint8_t prio; // 0 = Normal, 1 = Important, 2 = Urgent
    String title;
};

static LymoTaskItem lymo_tasks[MAX_LYMO_TASKS];
static int lymo_task_count = 0;
static bool lymo_tasks_loaded = false;
static bool task_add_mode = false;
static uint8_t task_new_prio = 0;
static lv_obj_t *task_ta = NULL;

static void tasks_save_lfs() {
    init_internal_storage();
    if (!lfs_mounted) return;
    File f = LittleFS.open("/lymo_tasks.txt", "w");
    if (!f) return;
    for (int i = 0; i < lymo_task_count; i++) {
        String t = lymo_tasks[i].title;
        t.replace("\n", " ");
        t.replace("\r", "");
        t.replace("\t", " ");
        f.printf("%d\t%d\t%s\n", lymo_tasks[i].done ? 1 : 0, (int)lymo_tasks[i].prio, t.c_str());
    }
    f.close();
}

static void tasks_load_lfs() {
    if (lymo_tasks_loaded) return;
    init_internal_storage();
    if (!lfs_mounted) return;
    lymo_tasks_loaded = true;

    if (!LittleFS.exists("/lymo_tasks.txt")) {
        lymo_task_count = 2;
        lymo_tasks[0] = {false, 1, pro_tr("Test LymoPhone OS", "Затестить новые фишки LymoPhone", "Протестувати LymoPhone", "LymoPhone testen")};
        lymo_tasks[1] = {false, 0, pro_tr("Draw art in LymoxPaint", "Нарисовать арт в LymoxPaint", "Намалювати арт у LymoxPaint", "Bild in LymoxPaint malen")};
        tasks_save_lfs();
        return;
    }

    lymo_task_count = 0;
    File f = LittleFS.open("/lymo_tasks.txt", "r");
    if (!f) return;
    while (f.available() && lymo_task_count < MAX_LYMO_TASKS) {
        String ln = f.readStringUntil('\n');
        ln.replace("\r", "");
        int t1 = ln.indexOf('\t');
        int t2 = (t1 >= 0) ? ln.indexOf('\t', t1 + 1) : -1;
        if (t1 > 0 && t2 > t1) {
            lymo_tasks[lymo_task_count].done  = (ln.substring(0, t1).toInt() != 0);
            lymo_tasks[lymo_task_count].prio  = (uint8_t)constrain(ln.substring(t1 + 1, t2).toInt(), 0, 2);
            lymo_tasks[lymo_task_count].title = ln.substring(t2 + 1);
            if (lymo_tasks[lymo_task_count].title.length() > 0) lymo_task_count++;
        }
    }
    f.close();
}

static uint32_t task_prio_color(uint8_t p) {
    if (p == 2) return 0xEF4444; // Срочно
    if (p == 1) return 0xF59E0B; // Важно
    return 0x3B82F6;             // Обычная
}

inline void load_tasks_app();

static void tasks_async_refresh_cb(void *) {
    if (tasks_screen_active) load_tasks_app();
}

inline void load_tasks_app() {
    tasks_load_lfs();
    clear_app_container();
    tasks_screen_active = true;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (task_add_mode) {
        create_back_header(app_container, pro_tr("New Task", "Новая задача", "Нове завдання", "Neue Aufgabe"), [](lv_event_t *e) {
            task_add_mode = false;
            task_ta = NULL;
            load_tasks_app();
        });

        const char *pnames[3] = {
            pro_tr("Normal", "Обычн.", "Звич.", "Normal"),
            pro_tr("High",   "Важно",  "Важл.", "Wichtig"),
            pro_tr("Urgent", "Срочно", "Терм.", "Dringend")
        };
        for (int p = 0; p < 3; p++) {
            lv_obj_t *pb = lv_btn_create(app_container);
            lv_obj_set_size(pb, 71, 22);
            lv_obj_set_pos(pb, 8 + p * 76, 33);
            lv_obj_set_style_bg_color(pb, lv_color_hex(task_new_prio == p ? task_prio_color(p) : pro_btn_bg()), 0);
            lv_obj_set_style_radius(pb, 6, 0);
            lv_obj_set_style_shadow_width(pb, 0, 0);
            lv_obj_add_event_cb(pb, [](lv_event_t *e) {
                task_new_prio = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
                load_tasks_app();
            }, LV_EVENT_CLICKED, (void *)(uintptr_t)p);
            lv_obj_t *pl = lv_label_create(pb);
            lv_label_set_text(pl, pnames[p]);
            lv_obj_set_style_text_font(pl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(pl, lv_color_hex(task_new_prio == p ? 0xFFFFFF : pro_text_main()), 0);
            lv_obj_center(pl);
        }

        task_ta = lv_textarea_create(app_container);
        lv_obj_set_size(task_ta, 224, 38);
        lv_obj_set_pos(task_ta, 8, 58);
        lv_textarea_set_one_line(task_ta, true);
        lv_textarea_set_max_length(task_ta, 120);
        lv_textarea_set_placeholder_text(task_ta, pro_tr("What needs to be done?", "Что нужно сделать?", "Що зробити?", "Aufgabe eingeben..."));
        lv_obj_set_style_bg_color(task_ta, lv_color_hex(pro_card_bg()), 0);
        lv_obj_set_style_text_color(task_ta, lv_color_hex(pro_text_main()), 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 172);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, task_ta);
        apply_keyboard_theme(kb);
        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            String v = task_ta ? String(lv_textarea_get_text(task_ta)) : "";
            v.trim();
            task_add_mode = false;
            task_ta = NULL;
            if (v.length() > 0 && lymo_task_count < MAX_LYMO_TASKS) {
                lymo_tasks[lymo_task_count] = {false, task_new_prio, v};
                lymo_task_count++;
                tasks_save_lfs();
            }
            load_tasks_app();
        }, LV_EVENT_READY, NULL);
        return;
    }

    create_app_header(app_container, pro_tr("Tasks", "Задачи", "Завдання", "Aufgaben"));

    lv_obj_t *add_b = lv_btn_create(app_container);
    lv_obj_set_size(add_b, 64, 22);
    lv_obj_set_pos(add_b, 168, 5);
    lv_obj_set_style_bg_color(add_b, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(add_b, 6, 0);
    lv_obj_set_style_shadow_width(add_b, 0, 0);
    lv_obj_add_event_cb(add_b, [](lv_event_t *e) {
        task_add_mode = true;
        load_tasks_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *adl = lv_label_create(add_b);
    lv_label_set_text_fmt(adl, LV_SYMBOL_PLUS " %s", pro_tr("Add", "Нов.", "Дод.", "Neu"));
    lv_obj_set_style_text_font(adl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(adl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(adl);

    // Карточка прогресса выполнения задач
    int done_cnt = 0;
    for (int i = 0; i < lymo_task_count; i++) if (lymo_tasks[i].done) done_cnt++;
    int pct = (lymo_task_count > 0) ? (done_cnt * 100 / lymo_task_count) : 0;

    lv_obj_t *pcard = lv_obj_create(app_container);
    lv_obj_set_size(pcard, 224, 34);
    lv_obj_set_pos(pcard, 8, 33);
    lv_obj_set_style_bg_color(pcard, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_width(pcard, 0, 0);
    lv_obj_set_style_radius(pcard, 8, 0);
    lv_obj_set_style_pad_all(pcard, 5, 0);
    lv_obj_clear_flag(pcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *plbl = lv_label_create(pcard);
    lv_label_set_text_fmt(plbl, "%s: %d / %d (%d%%)",
                          pro_tr("Done", "Выполнено", "Виконано", "Erledigt"),
                          done_cnt, lymo_task_count, pct);
    lv_obj_set_style_text_font(plbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(plbl, lv_color_hex(pro_text_main()), 0);
    lv_obj_set_pos(plbl, 2, 0);

    lv_obj_t *pbar = lv_bar_create(pcard);
    lv_obj_set_size(pbar, 210, 6);
    lv_obj_set_pos(pbar, 2, 17);
    lv_bar_set_range(pbar, 0, 100);
    lv_bar_set_value(pbar, pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(pbar, lv_color_hex(pro_btn_bg()), LV_PART_MAIN);
    lv_obj_set_style_bg_color(pbar, lv_color_hex(0x10B981), LV_PART_INDICATOR);
    lv_obj_set_style_radius(pbar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(pbar, 3, LV_PART_INDICATOR);

    lv_obj_t *list = lv_obj_create(app_container);
    lv_obj_set_size(list, 224, 194);
    lv_obj_set_pos(list, 8, 71);
    lv_obj_set_style_bg_color(list, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 10, 0);
    lv_obj_set_style_pad_all(list, 5, 0);
    lv_obj_set_style_pad_row(list, 5, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

    if (lymo_task_count == 0) {
        lv_obj_t *em = lv_label_create(list);
        lv_label_set_text(em, pro_tr("All clear! Tap + Add above.", "Задач нет! Нажми + Нов. сверху.", "Завдань немає!", "Keine Aufgaben!"));
        lv_label_set_long_mode(em, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(em, 206);
        lv_obj_set_style_text_font(em, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(em, lv_color_hex(pro_text_sub()), 0);
        return;
    }

    for (int i = 0; i < lymo_task_count; i++) {
        // Адаптивный прямоугольник задачи: высота подстраивается под многострочный текст!
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_width(row, 212);
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_style_min_height(row, 48, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(pro_btn_bg()), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(task_prio_color(lymo_tasks[i].prio)), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_pad_top(row, 8, 0);
        lv_obj_set_style_pad_bottom(row, 8, 0);
        lv_obj_set_style_pad_left(row, 7, 0);
        lv_obj_set_style_pad_right(row, 6, 0);
        lv_obj_set_style_pad_column(row, 5, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        // Кнопка галочки + многострочный текст задачи
        lv_obj_t *chk = lv_btn_create(row);
        lv_obj_set_width(chk, 144);
        lv_obj_set_height(chk, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(chk, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(chk, 0, 0);
        lv_obj_set_style_shadow_width(chk, 0, 0);
        lv_obj_set_style_pad_all(chk, 0, 0);
        lv_obj_set_style_pad_column(chk, 7, 0);
        lv_obj_set_flex_flow(chk, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(chk, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_event_cb(chk, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx >= 0 && idx < lymo_task_count) {
                lymo_tasks[idx].done = !lymo_tasks[idx].done;
                tasks_save_lfs();
                lv_async_call(tasks_async_refresh_cb, NULL);
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *box_c = lv_obj_create(chk);
        lv_obj_set_size(box_c, 22, 22);
        lv_obj_set_style_bg_color(box_c, lv_color_hex(lymo_tasks[i].done ? 0x10B981 : pro_card_bg()), 0);
        lv_obj_set_style_border_color(box_c, lv_color_hex(0x10B981), 0);
        lv_obj_set_style_border_width(box_c, 2, 0);
        lv_obj_set_style_radius(box_c, 6, 0);
        lv_obj_set_style_pad_all(box_c, 0, 0);
        lv_obj_clear_flag(box_c, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        if (lymo_tasks[i].done) {
            lv_obj_t *ok = lv_label_create(box_c);
            lv_label_set_text(ok, LV_SYMBOL_OK);
            lv_obj_set_style_text_font(ok, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(ok, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(ok);
        }

        lv_obj_t *tl = lv_label_create(chk);
        lv_label_set_text(tl, lymo_tasks[i].title.c_str());
        lv_label_set_long_mode(tl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(tl, 115);
        lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_line_space(tl, 2, 0);
        lv_obj_set_style_text_color(tl, lv_color_hex(lymo_tasks[i].done ? pro_text_sub() : pro_text_main()), 0);

        // Правый блок кнопок (приоритет + удаление)
        lv_obj_t *act = lv_obj_create(row);
        lv_obj_set_size(act, 48, 26);
        lv_obj_set_style_bg_opa(act, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(act, 0, 0);
        lv_obj_set_style_pad_all(act, 0, 0);
        lv_obj_set_style_pad_column(act, 4, 0);
        lv_obj_set_flex_flow(act, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(act, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_clear_flag(act, LV_OBJ_FLAG_SCROLLABLE);

        // Кнопка смены приоритета (цветной бейдж)
        lv_obj_t *pr_b = lv_btn_create(act);
        lv_obj_set_size(pr_b, 20, 24);
        lv_obj_set_style_bg_color(pr_b, lv_color_hex(task_prio_color(lymo_tasks[i].prio)), 0);
        lv_obj_set_style_radius(pr_b, 6, 0);
        lv_obj_set_style_shadow_width(pr_b, 0, 0);
        lv_obj_add_event_cb(pr_b, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx >= 0 && idx < lymo_task_count) {
                lymo_tasks[idx].prio = (lymo_tasks[idx].prio + 1) % 3;
                tasks_save_lfs();
                lv_async_call(tasks_async_refresh_cb, NULL);
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        // Кнопка удаления задачи
        lv_obj_t *del_b = lv_btn_create(act);
        lv_obj_set_size(del_b, 24, 24);
        lv_obj_set_style_bg_color(del_b, lv_color_hex(0xB91C1C), 0);
        lv_obj_set_style_radius(del_b, 6, 0);
        lv_obj_set_style_shadow_width(del_b, 0, 0);
        lv_obj_add_event_cb(del_b, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx >= 0 && idx < lymo_task_count) {
                for (int j = idx + 1; j < lymo_task_count; j++) lymo_tasks[j - 1] = lymo_tasks[j];
                lymo_task_count--;
                tasks_save_lfs();
                lv_async_call(tasks_async_refresh_cb, NULL);
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *dl = lv_label_create(del_b);
        lv_label_set_text(dl, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(dl);
    }
}

// ============================================================================
// 3. LYMOXGUARD (Защищённый менеджер паролей с шифрованием и генератором)
// ============================================================================
#define MAX_GUARD_ITEMS 12
struct GuardEntry {
    String service;
    String login;
    String password;
};

static GuardEntry guard_items[MAX_GUARD_ITEMS];
static int guard_count = 0;
static bool guard_loaded = false;
static uint16_t guard_reveal_mask = 0;
static int guard_step = 0; // 0=list, 1=service, 2=login, 3=password
static String guard_tmp_srv = "";
static String guard_tmp_log = "";
static lv_obj_t *guard_ta = NULL;

static void guard_crypt_buf(uint8_t *buf, size_t len) {
    uint64_t mac = ESP.getEfuseMac();
    uint32_t state = (uint32_t)(mac ^ (mac >> 32) ^ 0xA55A7E31u);
    for (size_t i = 0; i < len; i++) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        buf[i] ^= (uint8_t)((state + i * 37u) & 0xFF);
    }
}

static void guard_save_vault() {
    init_internal_storage();
    if (!lfs_mounted) return;
    String plain = "";
    for (int i = 0; i < guard_count; i++) {
        String s = guard_items[i].service;  s.replace("\t", " "); s.replace("\n", "");
        String l = guard_items[i].login;    l.replace("\t", " "); l.replace("\n", "");
        String p = guard_items[i].password; p.replace("\t", " "); p.replace("\n", "");
        plain += s + "\t" + l + "\t" + p + "\n";
    }
    size_t n = plain.length();
    uint8_t *enc = (uint8_t *)malloc(n + 4);
    if (!enc) return;
    enc[0] = 'L'; enc[1] = 'G'; enc[2] = '0'; enc[3] = '1';
    if (n > 0) {
        memcpy(enc + 4, plain.c_str(), n);
        guard_crypt_buf(enc + 4, n);
    }
    File f = LittleFS.open("/lymox_guard.bin", "w");
    if (f) {
        f.write(enc, n + 4);
        f.close();
    }
    free(enc);
}

static void guard_load_vault() {
    if (guard_loaded) return;
    init_internal_storage();
    if (!lfs_mounted) return;
    guard_loaded = true;
    guard_count = 0;
    if (!LittleFS.exists("/lymox_guard.bin")) return;

    File f = LittleFS.open("/lymox_guard.bin", "r");
    if (!f) return;
    size_t sz = f.size();
    if (sz < 4 || sz > 4096) { f.close(); return; }
    uint8_t *buf = (uint8_t *)malloc(sz + 1);
    if (!buf) { f.close(); return; }
    f.read(buf, sz);
    f.close();

    if (buf[0] == 'L' && buf[1] == 'G' && buf[2] == '0' && buf[3] == '1') {
        size_t n = sz - 4;
        guard_crypt_buf(buf + 4, n);
        buf[sz] = '\0';
        String plain((const char *)(buf + 4));
        int pos = 0;
        while (pos < (int)plain.length() && guard_count < MAX_GUARD_ITEMS) {
            int nl = plain.indexOf('\n', pos);
            if (nl < 0) nl = plain.length();
            String ln = plain.substring(pos, nl);
            pos = nl + 1;
            int t1 = ln.indexOf('\t');
            int t2 = (t1 >= 0) ? ln.indexOf('\t', t1 + 1) : -1;
            if (t1 > 0 && t2 > t1) {
                guard_items[guard_count].service  = ln.substring(0, t1);
                guard_items[guard_count].login    = ln.substring(t1 + 1, t2);
                guard_items[guard_count].password = ln.substring(t2 + 1);
                guard_count++;
            }
        }
    }
    free(buf);
}

static String guard_generate_strong_pass() {
    static const char *chars = "abcdefghijkmnopqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789!@#$%&*";
    const int clen = (int)strlen(chars);
    String out = "";
    for (int i = 0; i < 14; i++) {
        out += chars[esp_random() % clen];
    }
    return out;
}

inline void load_lymox_guard_app() {
    guard_load_vault();
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (is_guest_mode) {
        create_app_header(app_container, "LymoxGuard");
        lv_obj_t *gl = lv_label_create(app_container);
        lv_label_set_text(gl, pro_tr("Guest Mode:\nVault access denied!", "Гостевой режим:\nДоступ к паролям закрыт!", "Гостьовий режим:\nДоступ закрито!", "Gastmodus:\nZugriff verweigert!"));
        lv_obj_set_style_text_font(gl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(gl, lv_color_hex(0xEF4444), 0);
        lv_obj_center(gl);
        return;
    }

    if (guard_step >= 1 && guard_step <= 3) {
        const char *st_hdr = (guard_step == 1)
            ? pro_tr("1/3 Service", "1/3 Сервис", "1/3 Сервіс", "1/3 Dienst")
            : ((guard_step == 2)
                ? pro_tr("2/3 Login", "2/3 Логин", "2/3 Логін", "2/3 Login")
                : pro_tr("3/3 Password", "3/3 Пароль", "3/3 Пароль", "3/3 Passwort"));

        create_back_header(app_container, st_hdr, [](lv_event_t *e) {
            guard_step = 0;
            guard_ta = NULL;
            load_lymox_guard_app();
        });

        if (guard_step == 3) {
            lv_obj_t *gen_b = lv_btn_create(app_container);
            lv_obj_set_size(gen_b, 84, 22);
            lv_obj_set_pos(gen_b, 148, 5);
            lv_obj_set_style_bg_color(gen_b, lv_color_hex(0xD97706), 0);
            lv_obj_set_style_radius(gen_b, 6, 0);
            lv_obj_set_style_shadow_width(gen_b, 0, 0);
            lv_obj_add_event_cb(gen_b, [](lv_event_t *e) {
                if (guard_ta) {
                    String gp = guard_generate_strong_pass();
                    lv_textarea_set_text(guard_ta, gp.c_str());
                }
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *gl = lv_label_create(gen_b);
            lv_label_set_text_fmt(gl, LV_SYMBOL_SHUFFLE " %s", pro_tr("Gen 14", "Ген.14", "Ген.14", "Gen.14"));
            lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(gl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(gl);
        }

        guard_ta = lv_textarea_create(app_container);
        lv_obj_set_size(guard_ta, 224, 40);
        lv_obj_set_pos(guard_ta, 8, 36);
        lv_textarea_set_one_line(guard_ta, true);
        lv_textarea_set_text(guard_ta, "");
        if (guard_step == 1) lv_textarea_set_placeholder_text(guard_ta, "GitHub / Gmail / Wi-Fi...");
        else if (guard_step == 2) lv_textarea_set_placeholder_text(guard_ta, "user@mail.com / @nick...");
        else lv_textarea_set_placeholder_text(guard_ta, pro_tr("Password or tap Gen 14", "Введи пароль или нажми Ген.14", "Введи пароль або Ген.14", "Passwort eingeben"));
        lv_obj_set_style_bg_color(guard_ta, lv_color_hex(pro_card_bg()), 0);
        lv_obj_set_style_text_color(guard_ta, lv_color_hex(pro_text_main()), 0);
        lv_obj_set_style_border_color(guard_ta, lv_color_hex(0xF59E0B), 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 174);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, guard_ta);
        apply_keyboard_theme(kb);
        if (guard_step >= 2) lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);

        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            String v = guard_ta ? String(lv_textarea_get_text(guard_ta)) : "";
            v.trim();
            guard_ta = NULL;
            if (v.length() == 0) {
                guard_step = 0;
                load_lymox_guard_app();
                return;
            }
            if (guard_step == 1) {
                guard_tmp_srv = v;
                guard_step = 2;
            } else if (guard_step == 2) {
                guard_tmp_log = v;
                guard_step = 3;
            } else if (guard_step == 3) {
                if (guard_count < MAX_GUARD_ITEMS) {
                    guard_items[guard_count] = {guard_tmp_srv, guard_tmp_log, v};
                    guard_count++;
                    guard_save_vault();
                }
                guard_step = 0;
            }
            load_lymox_guard_app();
        }, LV_EVENT_READY, NULL);
        return;
    }

    create_app_header(app_container, "LymoxGuard");

    lv_obj_t *add_b = lv_btn_create(app_container);
    lv_obj_set_size(add_b, 64, 22);
    lv_obj_set_pos(add_b, 168, 5);
    lv_obj_set_style_bg_color(add_b, lv_color_hex(0xD97706), 0);
    lv_obj_set_style_radius(add_b, 6, 0);
    lv_obj_set_style_shadow_width(add_b, 0, 0);
    lv_obj_add_event_cb(add_b, [](lv_event_t *e) {
        guard_tmp_srv = "";
        guard_tmp_log = "";
        guard_step = 1;
        load_lymox_guard_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *adl = lv_label_create(add_b);
    lv_label_set_text_fmt(adl, LV_SYMBOL_PLUS " %s", pro_tr("Add", "Нов.", "Дод.", "Neu"));
    lv_obj_set_style_text_font(adl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(adl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(adl);

    lv_obj_t *box = lv_obj_create(app_container);
    lv_obj_set_size(box, 224, 230);
    lv_obj_set_pos(box, 8, 34);
    lv_obj_set_style_bg_color(box, lv_color_hex(pro_card_bg()), 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 6, 0);
    lv_obj_set_style_pad_row(box, 6, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);

    if (!phone_pin_enabled || phone_pin_code.length() < 4) {
        lv_obj_t *warn = lv_label_create(box);
        lv_label_set_text(warn, pro_tr("Tip: Enable PIN in Security to lock vault!", "Совет: Включи PIN в Настройках для защиты входа!", "Порада: Увімкни PIN у Налаштуваннях!", "Tipp: PIN in Sicherheit aktivieren!"));
        lv_label_set_long_mode(warn, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(warn, 208);
        lv_obj_set_style_text_font(warn, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(warn, lv_color_hex(0xF59E0B), 0);
    }

    if (guard_count == 0) {
        lv_obj_t *em = lv_label_create(box);
        lv_label_set_text(em, pro_tr(
            "Encrypted Vault is empty.\nTap '+ Add' to store logins & generate strong passwords!",
            "Зашифрованное хранилище пусто.\nНажми '+ Нов.' сверху, чтобы сохранить или сгенерировать пароль!",
            "Сховище паролів порожнє.\nНатисни '+ Дод.' зверху!",
            "Tresor ist leer.\nTippe oben auf '+ Neu'!"
        ));
        lv_label_set_long_mode(em, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(em, 208);
        lv_obj_set_style_text_font(em, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(em, lv_color_hex(pro_text_sub()), 0);
        return;
    }

    for (int i = 0; i < guard_count; i++) {
        bool shown = ((guard_reveal_mask & (1u << i)) != 0);

        lv_obj_t *card = lv_obj_create(box);
        lv_obj_set_size(card, 210, 52);
        lv_obj_set_style_bg_color(card, lv_color_hex(pro_btn_bg()), 0);
        lv_obj_set_style_border_color(card, lv_color_hex(0xF59E0B), 0);
        lv_obj_set_style_border_width(card, shown ? 1 : 0, 0);
        lv_obj_set_style_radius(card, 8, 0);
        lv_obj_set_style_pad_all(card, 5, 0);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *sl = lv_label_create(card);
        lv_label_set_text_fmt(sl, "%s | %s", guard_items[i].service.c_str(), guard_items[i].login.c_str());
        lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT);
        lv_obj_set_width(sl, 144);
        lv_obj_set_pos(sl, 2, 1);
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sl, lv_color_hex(pro_text_main()), 0);

        lv_obj_t *pw = lv_label_create(card);
        lv_label_set_text(pw, shown ? guard_items[i].password.c_str() : "••••••••••");
        lv_label_set_long_mode(pw, LV_LABEL_LONG_DOT);
        lv_obj_set_width(pw, 144);
        lv_obj_set_pos(pw, 2, 22);
        lv_obj_set_style_text_font(pw, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(pw, lv_color_hex(shown ? 0x10B981 : pro_text_sub()), 0);

        // Кнопка Показать / Скрыть пароль
        lv_obj_t *eye_b = lv_btn_create(card);
        lv_obj_set_size(eye_b, 26, 36);
        lv_obj_set_pos(eye_b, 148, 3);
        lv_obj_set_style_bg_color(eye_b, lv_color_hex(shown ? 0x2563EB : pro_card_bg()), 0);
        lv_obj_set_style_radius(eye_b, 6, 0);
        lv_obj_set_style_shadow_width(eye_b, 0, 0);
        lv_obj_add_event_cb(eye_b, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            guard_reveal_mask ^= (uint16_t)(1u << idx);
            load_lymox_guard_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *eyl = lv_label_create(eye_b);
        lv_label_set_text(eyl, shown ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
        lv_obj_set_style_text_font(eyl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(eyl, lv_color_hex(shown ? 0xFFFFFF : pro_text_main()), 0);
        lv_obj_center(eyl);

        // Кнопка Удалить запись
        lv_obj_t *del_b = lv_btn_create(card);
        lv_obj_set_size(del_b, 24, 36);
        lv_obj_set_pos(del_b, 177, 3);
        lv_obj_set_style_bg_color(del_b, lv_color_hex(0xB91C1C), 0);
        lv_obj_set_style_radius(del_b, 6, 0);
        lv_obj_set_style_shadow_width(del_b, 0, 0);
        lv_obj_add_event_cb(del_b, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx >= 0 && idx < guard_count) {
                for (int j = idx + 1; j < guard_count; j++) guard_items[j - 1] = guard_items[j];
                guard_count--;
                guard_reveal_mask = 0;
                guard_save_vault();
                load_lymox_guard_app();
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *dl = lv_label_create(del_b);
        lv_label_set_text(dl, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(dl);
    }
}

// ============================================================================
// 4. LYMOXPAINT (Графический редактор с сохранением на Основу или SD в BMP!)
// ============================================================================
static const uint32_t PAINT_PALETTE[12] = {
    0xFFFFFF, // 0: Белый
    0x111115, // 1: Чёрный
    0xEF4444, // 2: Красный
    0xF97316, // 3: Оранжевый
    0xFACC15, // 4: Жёлтый
    0x22C55E, // 5: Зелёный
    0x06B6D4, // 6: Голубой
    0x2563EB, // 7: Синий
    0x8B5CF6, // 8: Фиолетовый
    0xEC4899, // 9: Розовый
    0x92400E, // 10: Коричневый
    0x71717A  // 11: Серый
};

static uint8_t paint_cur_col = 7;   // Синий по умолчанию
static uint8_t paint_bg_col  = 0;   // Белый холст (0) или Чёрный (1)
static int paint_brush_idx   = 1;   // 0=S (1px), 1=M (3px), 2=L (6px)
static bool paint_eraser     = false;
static bool paint_save_menu  = false;
static bool paint_save_to_sd = false;
static int paint_res_mode    = 1;   // 0 = Full 24-bit BMP (224x152), 1 = Proto BMP 224x152 (17KB), 2 = Mini BMP 112x76 (4.4KB)
static String paint_last_msg = "";
static int paint_prev_x = -1, paint_prev_y = -1;
static lv_obj_t *paint_canvas_obj = NULL;

static inline uint8_t paint_get_px(int x, int y) {
    if (!paint_pixels || x < 0 || x >= PAINT_W || y < 0 || y >= PAINT_H) return 0;
    size_t idx = (size_t)y * PAINT_W + (size_t)x;
    uint8_t b = paint_pixels[idx >> 1];
    return (idx & 1) ? (b & 0x0F) : (b >> 4);
}

static inline void paint_set_px(int x, int y, uint8_t c) {
    if (!paint_pixels || x < 0 || x >= PAINT_W || y < 0 || y >= PAINT_H) return;
    size_t idx = (size_t)y * PAINT_W + (size_t)x;
    uint8_t &b = paint_pixels[idx >> 1];
    if (idx & 1) b = (b & 0xF0) | (c & 0x0F);
    else         b = (b & 0x0F) | ((c & 0x0F) << 4);
}

static void paint_clear_canvas(uint8_t bg_idx) {
    if (!paint_pixels) return;
    uint8_t packed = (uint8_t)(((bg_idx & 0x0F) << 4) | (bg_idx & 0x0F));
    memset(paint_pixels, packed, PAINT_BUF_BYTES);
}

static void paint_stamp_disc(int cx, int cy, int r, uint8_t col) {
    for (int dy = -r; dy <= r; dy++) {
        int py = cy + dy;
        if (py < 0 || py >= PAINT_H) continue;
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r * r + 1) {
                paint_set_px(cx + dx, py, col);
            }
        }
    }
}

static void paint_stroke_line(int x0, int y0, int x1, int y1, int r, uint8_t col) {
    int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    while (true) {
        paint_stamp_disc(x0, y0, r, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// Мгновенная RLE-отрисовка холста без гигантского lv_canvas (0 байт лишнего ОЗУ!)
static void paint_canvas_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
    if (!obj || !draw_ctx || !paint_pixels) return;

    int bx = obj->coords.x1;
    int by = obj->coords.y1;
    const lv_area_t *clip = draw_ctx->clip_area;
    int y_start = max(0, (int)(clip->y1 - by));
    int y_end   = min(PAINT_H - 1, (int)(clip->y2 - by));

    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.radius = 0;

    for (int y = y_start; y <= y_end; y++) {
        int x = 0;
        while (x < PAINT_W) {
            uint8_t c = paint_get_px(x, y);
            int run = x + 1;
            while (run < PAINT_W && paint_get_px(run, y) == c) run++;
            dsc.bg_color = lv_color_hex(PAINT_PALETTE[c % 12]);
            lv_area_t a;
            a.x1 = (lv_coord_t)(bx + x);
            a.y1 = (lv_coord_t)(by + y);
            a.x2 = (lv_coord_t)(bx + run - 1);
            a.y2 = (lv_coord_t)(by + y);
            lv_draw_rect(draw_ctx, &dsc, &a);
            x = run;
        }
    }
}

static bool paint_export_bmp_file(bool to_sd, int mode, String &out_path) {
    if (!paint_pixels) return false;
    if (to_sd) {
        if (!sd_mounted && !mount_sd_card()) return false;
        begin_sd_bus();
    } else {
        init_internal_storage();
        if (!lfs_mounted) return false;
    }

    fs::FS &fs = to_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    if (!fs.exists("/Paint")) fs.mkdir("/Paint");

    char fname[32];
    int idx = 1;
    for (; idx < 999; idx++) {
        snprintf(fname, sizeof(fname), "/Paint/art_%03d.bmp", idx);
        if (!fs.exists(fname)) break;
    }
    out_path = String(fname);

    File f = fs.open(fname, "w");
    if (!f) {
        if (to_sd) restore_touch_bus();
        return false;
    }

    int out_w = (mode == 2) ? (PAINT_W / 2) : PAINT_W;
    int out_h = (mode == 2) ? (PAINT_H / 2) : PAINT_H;

    if (mode == 0) {
        // Режим 0: Полный 24-битный стандартный BMP (224x152, ~102 КБ)
        uint32_t row_stride = ((uint32_t)out_w * 3 + 3) & ~3u;
        uint32_t img_sz = row_stride * (uint32_t)out_h;
        uint32_t file_sz = 54 + img_sz;

        uint8_t hdr[54];
        memset(hdr, 0, sizeof(hdr));
        hdr[0] = 'B'; hdr[1] = 'M';
        memcpy(hdr + 2, &file_sz, 4);
        uint32_t off = 54, dib = 40;
        memcpy(hdr + 10, &off, 4);
        memcpy(hdr + 14, &dib, 4);
        int32_t bw = out_w, bh = out_h;
        memcpy(hdr + 18, &bw, 4);
        memcpy(hdr + 22, &bh, 4);
        uint16_t pl = 1, bpp = 24;
        memcpy(hdr + 26, &pl, 2);
        memcpy(hdr + 28, &bpp, 2);
        memcpy(hdr + 34, &img_sz, 4);
        f.write(hdr, 54);

        uint8_t row[680];
        for (int y = out_h - 1; y >= 0; y--) {
            memset(row, 0, row_stride);
            for (int x = 0; x < out_w; x++) {
                uint32_t c = PAINT_PALETTE[paint_get_px(x, y) % 12];
                row[x * 3 + 0] = (uint8_t)(c & 0xFF);
                row[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFF);
                row[x * 3 + 2] = (uint8_t)((c >> 16) & 0xFF);
            }
            f.write(row, row_stride);
        }
    } else {
        // Режим 1 и 2: Компактный стандартный 4-bit Windows BMP (17 КБ полный / 4.4 КБ мини — идеально для Flash!)
        uint32_t row_stride = (((uint32_t)out_w * 4 + 31) / 32) * 4;
        uint32_t img_sz = row_stride * (uint32_t)out_h;
        uint32_t off = 54 + 16 * 4; // 118 байт (заголовок + таблица из 16 цветов)
        uint32_t file_sz = off + img_sz;

        uint8_t hdr[54];
        memset(hdr, 0, sizeof(hdr));
        hdr[0] = 'B'; hdr[1] = 'M';
        memcpy(hdr + 2, &file_sz, 4);
        uint32_t dib = 40, ncolors = 16;
        memcpy(hdr + 10, &off, 4);
        memcpy(hdr + 14, &dib, 4);
        int32_t bw = out_w, bh = out_h;
        memcpy(hdr + 18, &bw, 4);
        memcpy(hdr + 22, &bh, 4);
        uint16_t pl = 1, bpp = 4;
        memcpy(hdr + 26, &pl, 2);
        memcpy(hdr + 28, &bpp, 2);
        memcpy(hdr + 34, &img_sz, 4);
        memcpy(hdr + 46, &ncolors, 4);
        f.write(hdr, 54);

        for (int i = 0; i < 16; i++) {
            uint32_t c = (i < 12) ? PAINT_PALETTE[i] : 0x000000;
            uint8_t bgra[4] = {
                (uint8_t)(c & 0xFF),
                (uint8_t)((c >> 8) & 0xFF),
                (uint8_t)((c >> 16) & 0xFF),
                0
            };
            f.write(bgra, 4);
        }

        uint8_t row[128];
        int step = (mode == 2) ? 2 : 1;
        for (int dy = out_h - 1; dy >= 0; dy--) {
            memset(row, 0, row_stride);
            int sy = dy * step;
            for (int dx = 0; dx < out_w; dx++) {
                uint8_t c = paint_get_px(dx * step, sy) & 0x0F;
                if ((dx & 1) == 0) row[dx >> 1] |= (uint8_t)(c << 4);
                else               row[dx >> 1] |= c;
            }
            f.write(row, row_stride);
        }
    }

    f.close();
    if (to_sd) restore_touch_bus();
    return true;
}

inline void load_lymox_paint_app() {
    if (!paint_pixels) {
        paint_pixels = (uint8_t *)malloc(PAINT_BUF_BYTES);
        if (paint_pixels) paint_clear_canvas(paint_bg_col);
    }

    paint_keep_buffer = true;
    clear_app_container();
    paint_keep_buffer = false;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!paint_pixels) {
        create_app_header(app_container, "LymoxPaint");
        lv_obj_t *er = lv_label_create(app_container);
        lv_label_set_text(er, pro_tr("Low RAM! Close apps & retry.", "Мало ОЗУ! Попробуй снова.", "Мало ОЗП!", "Wenig RAM!"));
        lv_obj_center(er);
        return;
    }

    // Экран сохранения рисунка (Выбор: Основа / SD-карта + Разрешение BMP / Прототип!)
    if (paint_save_menu) {
        create_back_header(app_container, pro_tr("Save BMP", "Сохранить BMP", "Зберегти BMP", "BMP speichern"), [](lv_event_t *e) {
            paint_save_menu = false;
            load_lymox_paint_app();
        });

        lv_obj_t *card = lv_obj_create(app_container);
        lv_obj_set_size(card, 224, 228);
        lv_obj_set_pos(card, 8, 36);
        lv_obj_set_style_bg_color(card, lv_color_hex(pro_card_bg()), 0);
        lv_obj_set_style_border_width(card, 0, 0);
        lv_obj_set_style_radius(card, 10, 0);
        lv_obj_set_style_pad_all(card, 8, 0);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *l1 = lv_label_create(card);
        lv_label_set_text(l1, pro_tr("1) Save Location:", "1) Куда сохранить:", "1) Куди зберегти:", "1) Speicherort:"));
        lv_obj_set_style_text_font(l1, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l1, lv_color_hex(pro_text_sub()), 0);
        lv_obj_set_pos(l1, 0, 0);

        lv_obj_t *b_int = lv_btn_create(card);
        lv_obj_set_size(b_int, 100, 28);
        lv_obj_set_pos(b_int, 0, 18);
        lv_obj_set_style_bg_color(b_int, lv_color_hex(!paint_save_to_sd ? 0x2563EB : pro_btn_bg()), 0);
        lv_obj_set_style_radius(b_int, 7, 0);
        lv_obj_set_style_shadow_width(b_int, 0, 0);
        lv_obj_add_event_cb(b_int, [](lv_event_t *e) {
            paint_save_to_sd = false;
            set_photo_save_pref(false);
            load_lymox_paint_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *il = lv_label_create(b_int);
        lv_label_set_text(il, pro_tr("Internal", "На основу", "Внутр.", "Intern"));
        lv_obj_set_style_text_font(il, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(il, lv_color_hex(!paint_save_to_sd ? 0xFFFFFF : pro_text_main()), 0);
        lv_obj_center(il);

        lv_obj_t *b_sd = lv_btn_create(card);
        lv_obj_set_size(b_sd, 100, 28);
        lv_obj_set_pos(b_sd, 106, 18);
        lv_obj_set_style_bg_color(b_sd, lv_color_hex(paint_save_to_sd ? 0x2563EB : pro_btn_bg()), 0);
        lv_obj_set_style_radius(b_sd, 7, 0);
        lv_obj_set_style_shadow_width(b_sd, 0, 0);
        lv_obj_add_event_cb(b_sd, [](lv_event_t *e) {
            paint_save_to_sd = true;
            set_photo_save_pref(true);
            load_lymox_paint_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *sl = lv_label_create(b_sd);
        lv_label_set_text(sl, pro_tr("SD Card", "На SD-карту", "На SD", "SD-Karte"));
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sl, lv_color_hex(paint_save_to_sd ? 0xFFFFFF : pro_text_main()), 0);
        lv_obj_center(sl);

        lv_obj_t *l2 = lv_label_create(card);
        lv_label_set_text(l2, pro_tr("2) Format / Resolution:", "2) Формат и разрешение:", "2) Формат BMP:", "2) BMP-Aufloesung:"));
        lv_obj_set_style_text_font(l2, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l2, lv_color_hex(pro_text_sub()), 0);
        lv_obj_set_pos(l2, 0, 52);

        const char *rmodes[3] = {
            pro_tr("BMP 224x152 24-bit (102 KB)", "BMP 224x152 24-бит (102 КБ)", "BMP 224x152 24-біт", "BMP 224x152 24-bit"),
            pro_tr("BMP 224x152 Proto (17 KB)",   "BMP 224x152 Прототип (17 КБ)", "BMP 224x152 Прототип", "BMP 224x152 Proto"),
            pro_tr("BMP 112x76 Mini (4 KB)",      "BMP 112x76 Мини (4 КБ)",       "BMP 112x76 Міні (4 КБ)", "BMP 112x76 Mini")
        };
        for (int m = 0; m < 3; m++) {
            lv_obj_t *rb = lv_btn_create(card);
            lv_obj_set_size(rb, 206, 26);
            lv_obj_set_pos(rb, 0, 70 + m * 30);
            lv_obj_set_style_bg_color(rb, lv_color_hex(paint_res_mode == m ? 0x0F766E : pro_btn_bg()), 0);
            lv_obj_set_style_radius(rb, 6, 0);
            lv_obj_set_style_shadow_width(rb, 0, 0);
            lv_obj_add_event_cb(rb, [](lv_event_t *e) {
                paint_res_mode = (int)(intptr_t)lv_event_get_user_data(e);
                load_lymox_paint_app();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)m);
            lv_obj_t *rl = lv_label_create(rb);
            lv_label_set_text(rl, rmodes[m]);
            lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(rl, lv_color_hex(paint_res_mode == m ? 0xFFFFFF : pro_text_main()), 0);
            lv_obj_center(rl);
        }

        lv_obj_t *go_b = lv_btn_create(card);
        lv_obj_set_size(go_b, 206, 32);
        lv_obj_set_pos(go_b, 0, 164);
        lv_obj_set_style_bg_color(go_b, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(go_b, 8, 0);
        lv_obj_set_style_shadow_width(go_b, 0, 0);
        lv_obj_add_event_cb(go_b, [](lv_event_t *e) {
            String saved_p = "";
            if (paint_export_bmp_file(paint_save_to_sd, paint_res_mode, saved_p)) {
                paint_last_msg = String("OK: ") + (paint_save_to_sd ? "SD:" : "Flash:") + saved_p;
            } else {
                paint_last_msg = pro_tr("Save failed (check SD/Flash)", "Ошибка записи (проверь SD)!", "Помилка запису!", "Speicherfehler!");
            }
            load_lymox_paint_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *gol = lv_label_create(go_b);
        lv_label_set_text_fmt(gol, LV_SYMBOL_SAVE " %s", pro_tr("Save Drawing Now", "Сохранить рисунок", "Зберегти малюнок", "Jetzt speichern"));
        lv_obj_set_style_text_font(gol, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(gol, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(gol);

        if (paint_last_msg.length() > 0) {
            lv_obj_t *st = lv_label_create(card);
            lv_label_set_text(st, paint_last_msg.c_str());
            lv_label_set_long_mode(st, LV_LABEL_LONG_DOT);
            lv_obj_set_width(st, 206);
            lv_obj_set_pos(st, 0, 198);
            lv_obj_set_style_text_font(st, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(st, lv_color_hex(paint_last_msg.startsWith("OK:") ? 0x10B981 : 0xEF4444), 0);
        }
        return;
    }

    // 1. Верхняя панель инструментов LymoxPaint
    auto make_tool_btn = [&](int x, int w, const char *txt, uint32_t bg, uint32_t fg, lv_event_cb_t cb) {
        lv_obj_t *b = lv_btn_create(app_container);
        lv_obj_set_size(b, w, 24);
        lv_obj_set_pos(b, x, 4);
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
        lv_obj_center(l);
    };

    static const char *b_names[3] = {"S (1px)", "M (3px)", "L (6px)"};
    make_tool_btn(8, 52, b_names[paint_brush_idx], pro_btn_bg(), pro_text_main(), [](lv_event_t *e) {
        paint_brush_idx = (paint_brush_idx + 1) % 3;
        load_lymox_paint_app();
    });

    make_tool_btn(63, 48, pro_tr("Erase", "Ласт.", "Гумка", "Rad."),
                  paint_eraser ? 0x2563EB : pro_btn_bg(),
                  paint_eraser ? 0xFFFFFF : pro_text_main(),
                  [](lv_event_t *e) {
                      paint_eraser = !paint_eraser;
                      load_lymox_paint_app();
                  });

    make_tool_btn(114, 34, paint_bg_col == 0 ? "BG:W" : "BG:B", pro_btn_bg(), pro_text_main(), [](lv_event_t *e) {
        paint_bg_col = (paint_bg_col == 0) ? 1 : 0;
        paint_clear_canvas(paint_bg_col);
        load_lymox_paint_app();
    });

    make_tool_btn(151, 28, "CLR", 0xB91C1C, 0xFFFFFF, [](lv_event_t *e) {
        paint_clear_canvas(paint_bg_col);
        if (paint_canvas_obj) lv_obj_invalidate(paint_canvas_obj);
    });

    make_tool_btn(182, 50, pro_tr("Save", "Сохр.", "Збер.", "Speich."), 0x16A34A, 0xFFFFFF, [](lv_event_t *e) {
        load_photo_save_pref();
        paint_save_to_sd = photo_save_to_sd;
        paint_last_msg = "";
        paint_save_menu = true;
        load_lymox_paint_app();
    });

    // 2. Поле для рисования 224x152 с плавной интерполяцией линий
    paint_canvas_obj = lv_obj_create(app_container);
    lv_obj_set_size(paint_canvas_obj, PAINT_W, PAINT_H);
    lv_obj_set_pos(paint_canvas_obj, 8, 32);
    lv_obj_set_style_bg_opa(paint_canvas_obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(paint_canvas_obj, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_width(paint_canvas_obj, 1, 0);
    lv_obj_set_style_radius(paint_canvas_obj, 0, 0);
    lv_obj_set_style_pad_all(paint_canvas_obj, 0, 0);
    lv_obj_clear_flag(paint_canvas_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(paint_canvas_obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(paint_canvas_obj, paint_canvas_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

    lv_obj_add_event_cb(paint_canvas_obj, [](lv_event_t *e) {
        lv_event_code_t code = lv_event_get_code(e);
        lv_obj_t *cv = lv_event_get_target(e);
        if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
            paint_prev_x = -1;
            paint_prev_y = -1;
            return;
        }
        lv_indev_t *indev = lv_indev_get_act();
        if (!indev) return;
        lv_point_t pt;
        lv_indev_get_point(indev, &pt);
        int lx = pt.x - cv->coords.x1;
        int ly = pt.y - cv->coords.y1;
        if (lx < 0 || lx >= PAINT_W || ly < 0 || ly >= PAINT_H) {
            paint_prev_x = -1;
            paint_prev_y = -1;
            return;
        }
        static const int radii[3] = {0, 2, 4};
        int r = radii[paint_brush_idx % 3];
        uint8_t col = paint_eraser ? paint_bg_col : paint_cur_col;

        if (code == LV_EVENT_PRESSED || paint_prev_x < 0) {
            paint_stamp_disc(lx, ly, r, col);
        } else {
            paint_stroke_line(paint_prev_x, paint_prev_y, lx, ly, r, col);
        }
        paint_prev_x = lx;
        paint_prev_y = ly;
        lv_obj_invalidate(cv);
    }, LV_EVENT_ALL, NULL);

    // 3. Нижняя палитра из 12 сочных цветов (2 ряда по 6 кнопок)
    for (int c = 0; c < 12; c++) {
        int col = c % 6;
        int rw  = c / 6;
        bool active_c = (!paint_eraser && paint_cur_col == c);
        lv_obj_t *sw = lv_btn_create(app_container);
        lv_obj_set_size(sw, 35, 36);
        lv_obj_set_pos(sw, 8 + col * 37, 188 + rw * 39);
        lv_obj_set_style_bg_color(sw, lv_color_hex(PAINT_PALETTE[c]), 0);
        lv_obj_set_style_border_color(sw, lv_color_hex(active_c ? 0x38BDF8 : 0x52525B), 0);
        lv_obj_set_style_border_width(sw, active_c ? 3 : 1, 0);
        lv_obj_set_style_radius(sw, 7, 0);
        lv_obj_set_style_shadow_width(sw, 0, 0);
        lv_obj_add_event_cb(sw, [](lv_event_t *e) {
            paint_cur_col = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
            paint_eraser = false;
            load_lymox_paint_app();
        }, LV_EVENT_CLICKED, (void *)(uintptr_t)c);
    }
}
