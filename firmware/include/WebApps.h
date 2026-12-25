#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <SD.h>
#include <LovyanGFX.hpp>
#include <lvgl.h>

// Внешние объекты и функции из src/main.cpp
extern lv_obj_t *app_container;
extern bool light_ui_mode;
extern int current_lang;
extern int home_page;
extern Preferences prefs;
extern void clear_app_container();
extern void set_settings_bg(bool enable);
extern void load_home_screen();
extern void apply_keyboard_theme(lv_obj_t *kb);
extern lv_obj_t* create_back_header(lv_obj_t *parent, const char *title_text, lv_event_cb_t custom_back_cb);
extern lv_obj_t* create_app_header(lv_obj_t *parent, const char *title_text);
extern void show_lymo_toast_banner(const String &text);
extern void show_telegram_toast_banner(const String &sender, const String &preview, int chat_idx);
extern void push_telegram_lock_notification(const String &sender, const String &preview, int chat_idx);
extern void show_alert_popup(const char *title, const char *msg);
extern bool dnd_enabled;
extern bool ota_web_active;

// Общий флаг занятости TLS, чтобы фоновый Telegram и Gemini/Reddit никогда не открывали 2 SSL-сессии одновременно
static volatile bool web_tls_busy = false;

static inline const char* web_tr(const char *en, const char *ru, const char *uk, const char *de) {
    if (current_lang == 1) return ru;
    if (current_lang == 2) return uk;
    if (current_lang == 3) return de;
    return en;
}

static inline uint32_t web_card_bg()   { return light_ui_mode ? 0xFFFFFF : 0x27272A; }
static inline uint32_t web_btn_bg()    { return light_ui_mode ? 0xE4E4E7 : 0x3F3F46; }
static inline uint32_t web_text_main() { return light_ui_mode ? 0x18181B : 0xF4F4F5; }
static inline uint32_t web_text_sub()  { return light_ui_mode ? 0x52525B : 0xA1A1AA; }
static inline uint32_t web_border()    { return light_ui_mode ? 0xD4D4D8 : 0x3F3F46; }

// ============================================================================
// ХЕЛПЕРЫ: UTF-8 санитайзер (убирает квадратики!), JSON, HTML, URL-кодирование
// ============================================================================
static void append_utf8(String &out, uint32_t cp) {
    if (cp < 0x80) {
        out += (char)cp;
    } else if (cp < 0x800) {
        out += (char)(0xC0 | (cp >> 6));
        out += (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += (char)(0xE0 | (cp >> 12));
        out += (char)(0x80 | ((cp >> 6) & 0x3F));
        out += (char)(0x80 | (cp & 0x3F));
    }
}

static bool web_is_supported_cp(uint32_t cp) {
    if (cp == '\n' || cp == '\t' || (cp >= 0x20 && cp <= 0x7E)) return true;
    // Немецкие умлауты и базовые латинские буквы
    if (cp == 0x00C4 || cp == 0x00D6 || cp == 0x00DC ||
        cp == 0x00E4 || cp == 0x00F6 || cp == 0x00FC || cp == 0x00DF) return true;
    // Кириллица (RU + UK: Ё, І, Ї, Є, Ґ и все буквы А-Я / а-я)
    if ((cp >= 0x0400 && cp <= 0x045F) || cp == 0x0490 || cp == 0x0491) return true;
    return false;
}

// Заменяем все редкие Unicode-символы (тире, кавычки, эмодзи, IPA, маркеры)
// чтобы шрифт НИКОГДА не рисовал квадратики!
static String web_sanitize_utf8(const String &src) {
    String out;
    out.reserve(src.length());
    size_t n = src.length();
    size_t i = 0;
    while (i < n) {
        uint8_t b0 = (uint8_t)src[i];
        uint32_t cp = 0;
        size_t step = 1;
        if (b0 < 0x80) {
            cp = b0;
            step = 1;
        } else if ((b0 & 0xE0) == 0xC0 && i + 1 < n) {
            cp = ((uint32_t)(b0 & 0x1F) << 6) | ((uint8_t)src[i + 1] & 0x3F);
            step = 2;
        } else if ((b0 & 0xF0) == 0xE0 && i + 2 < n) {
            cp = ((uint32_t)(b0 & 0x0F) << 12) |
                 (((uint8_t)src[i + 1] & 0x3F) << 6) |
                 ((uint8_t)src[i + 2] & 0x3F);
            step = 3;
        } else if ((b0 & 0xF8) == 0xF0 && i + 3 < n) {
            // 4-байтовые символы (эмодзи и т.п.) — пропускаем, чтобы не было квадратиков
            i += 4;
            continue;
        } else {
            i++;
            continue;
        }
        i += step;

        if (web_is_supported_cp(cp)) {
            append_utf8(out, cp);
        } else if (cp == 0x00A0 || (cp >= 0x2000 && cp <= 0x200B) || cp == 0x202F || cp == 0xFEFF) {
            out += ' ';
        } else if ((cp >= 0x2010 && cp <= 0x2015) || cp == 0x2212 || cp == 0x00AD) {
            out += '-';
        } else if (cp == 0x2018 || cp == 0x2019 || cp == 0x201A || cp == 0x2032 || cp == 0x02BC) {
            out += '\'';
        } else if (cp == 0x201C || cp == 0x201D || cp == 0x201E || cp == 0x00AB || cp == 0x00BB || cp == 0x2033) {
            out += '"';
        } else if (cp == 0x2026) {
            out += "...";
        } else if (cp == 0x2022 || cp == 0x00B7 || cp == 0x25CF || cp == 0x25AA) {
            out += '*';
        } else if (cp == 0x00D7) {
            out += 'x';
        } else if (cp == 0x00F7) {
            out += '/';
        } else if (cp == 0x2192) {
            out += "->";
        } else if (cp == 0x2190) {
            out += "<-";
        } else if (cp == 0x00B0) {
            out += " deg";
        } else if (cp == 0x20AC) {
            out += "EUR";
        } else if (cp == 0x2116) {
            out += "No.";
        } else if (cp == 0x00A9) {
            out += "(c)";
        } else if (cp == 0x00AE) {
            out += "(R)";
        } else if (cp == 0x2122) {
            out += "TM";
        } else if (cp == 0x00B1) {
            out += "+/-";
        } else if (cp == 0x2264) {
            out += "<=";
        } else if (cp == 0x2265) {
            out += ">=";
        } else if (cp == 0x2260) {
            out += "!=";
        }
        // Остальные редкие символы (ударения, фонетические знаки и т.д.) просто опускаем
    }
    return out;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static String web_unescape_json(const String &src) {
    String out;
    out.reserve(src.length());
    size_t n = src.length();
    for (size_t i = 0; i < n; i++) {
        char c = src[i];
        if (c == '\\' && i + 1 < n) {
            char nx = src[++i];
            if (nx == '"') out += '"';
            else if (nx == '\\') out += '\\';
            else if (nx == '/') out += '/';
            else if (nx == 'n') out += '\n';
            else if (nx == 'r') {}
            else if (nx == 't') out += ' ';
            else if (nx == 'u' && i + 4 < n) {
                int h1 = hex_val(src[i + 1]);
                int h2 = hex_val(src[i + 2]);
                int h3 = hex_val(src[i + 3]);
                int h4 = hex_val(src[i + 4]);
                if (h1 >= 0 && h2 >= 0 && h3 >= 0 && h4 >= 0) {
                    uint32_t cp = ((uint32_t)h1 << 12) | ((uint32_t)h2 << 8) | ((uint32_t)h3 << 4) | (uint32_t)h4;
                    if (cp < 0xD800 || cp > 0xDFFF) {
                        append_utf8(out, cp);
                    }
                    i += 4;
                }
            }
        } else {
            out += c;
        }
    }
    return out;
}

static String web_escape_json(const String &src) {
    String out;
    out.reserve(src.length() + 16);
    for (size_t i = 0; i < src.length(); i++) {
        char c = src[i];
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') {}
        else if (c == '\t') out += ' ';
        else if ((uint8_t)c >= 0x20) out += c;
    }
    return out;
}

static String web_url_encode(const String &s, bool space_as_underscore = true) {
    String out;
    const char *hex = "0123456789ABCDEF";
    for (size_t i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == ' ' && space_as_underscore) {
            out += '_';
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

// Извлечь JSON строковое поле с декодированием \uXXXX на лету (max_len считается уже по готовому UTF-8!)
static bool web_json_get_str(const String &json, const char *key, String &out, int start_pos = 0, int *end_pos_out = NULL, int max_len = 4096) {
    String pat = String("\"") + key + "\":\"";
    int p = json.indexOf(pat, start_pos);
    if (p < 0) {
        pat = String("\"") + key + "\": \"";
        p = json.indexOf(pat, start_pos);
        if (p < 0) return false;
    }
    p += pat.length();
    out = "";
    out.reserve(min(max_len, 512));
    int i = p;
    int len = (int)json.length();
    while (i < len) {
        char c = json[i];
        if (c == '"') {
            break;
        } else if (c == '\\' && i + 1 < len) {
            char nx = json[++i];
            if (nx == '"') out += '"';
            else if (nx == '\\') out += '\\';
            else if (nx == '/') out += '/';
            else if (nx == 'n') out += '\n';
            else if (nx == 'r') {}
            else if (nx == 't') out += ' ';
            else if (nx == 'u' && i + 4 < len) {
                int h1 = hex_val(json[i + 1]);
                int h2 = hex_val(json[i + 2]);
                int h3 = hex_val(json[i + 3]);
                int h4 = hex_val(json[i + 4]);
                if (h1 >= 0 && h2 >= 0 && h3 >= 0 && h4 >= 0) {
                    uint32_t cp = ((uint32_t)h1 << 12) | ((uint32_t)h2 << 8) | ((uint32_t)h3 << 4) | (uint32_t)h4;
                    if (cp < 0xD800 || cp > 0xDFFF) {
                        append_utf8(out, cp);
                    }
                    i += 4;
                }
            }
        } else {
            out += c;
        }
        i++;
        if ((int)out.length() >= max_len) {
            while (i < len && json[i] != '"') {
                if (json[i] == '\\' && i + 1 < len) i++;
                i++;
            }
            break;
        }
    }
    if (end_pos_out) *end_pos_out = i + 1;
    return true;
}

static bool web_json_get_bool(const String &json, const char *key, bool def_val = false, int start_pos = 0) {
    String p_true = String("\"") + key + "\":true";
    String p_false = String("\"") + key + "\":false";
    int pt = json.indexOf(p_true, start_pos);
    int pf = json.indexOf(p_false, start_pos);
    if (pt < 0 && pf < 0) return def_val;
    if (pt >= 0 && (pf < 0 || pt < pf)) return true;
    return false;
}

static int64_t web_json_get_i64(const String &json, const char *key, int64_t def_val = 0, int start_pos = 0) {
    String pat = String("\"") + key + "\":";
    int p = json.indexOf(pat, start_pos);
    if (p < 0) return def_val;
    p += pat.length();
    while (p < (int)json.length() && json[p] == ' ') p++;
    return strtoll(json.c_str() + p, NULL, 10);
}

static String web_extract_url_from_pos(const String &html, int start) {
    int n = (int)html.length();
    int end = start;
    while (end < n) {
        char c = html[end];
        if (c == '"' || c == '\'' || c == '<' || c == '>' || (uint8_t)c <= ' ') break;
        end++;
    }
    if (end <= start) return "";
    String u = html.substring(start, end);
    u.replace("&amp;", "&");
    return u;
}

static bool web_is_video_url(const String &u) {
    String low = u;
    low.toLowerCase();
    return (low.indexOf(".mp4") >= 0 || low.indexOf(".gifv") >= 0 || low.indexOf("packaged-media.redd.it") >= 0);
}

static String web_extract_img_url(const String &html, bool direct_only = false) {
    // 1. Сначала ищем прямую ссылку i.redd.it (в r/pics она лежит в <a href="...">, пока enclosure пуст!)
    int pos = 0;
    while (true) {
        int ip = html.indexOf("https://i.redd.it/", pos);
        if (ip < 0) ip = html.indexOf("http://i.redd.it/", pos);
        if (ip < 0) break;
        String u = web_extract_url_from_pos(html, ip);
        if (u.length() > 18 && !web_is_video_url(u)) return u;
        pos = ip + 18;
    }
    if (direct_only) return "";

    // 2. Затем ищем i.imgur.com картинку (если это не gifv/mp4)
    pos = 0;
    while (true) {
        int ip = html.indexOf("https://i.imgur.com/", pos);
        if (ip < 0) break;
        String u = web_extract_url_from_pos(html, ip);
        if (u.length() > 20 && !web_is_video_url(u)) return u;
        pos = ip + 20;
    }

    // 3. Fallback: стандартный <img src="..."> или poster="..."
    int p = html.indexOf("<img ");
    if (p < 0) p = html.indexOf("poster=\"");
    if (p < 0) return "";
    int sp = html.indexOf("src=\"", p);
    if (sp < 0) sp = html.indexOf("poster=\"", p);
    if (sp < 0) return "";
    sp = html.indexOf('"', sp) + 1;
    int ep = html.indexOf('"', sp);
    if (ep <= sp) return "";
    String u = html.substring(sp, ep);
    u.replace("&amp;", "&");
    if ((u.startsWith("http://") || u.startsWith("https://")) && !web_is_video_url(u)) return u;
    return "";
}

static String web_decode_html_entities(const String &src) {
    String out;
    out.reserve(src.length());
    size_t n = src.length();
    for (size_t i = 0; i < n; i++) {
        if (src[i] == '&') {
            int semi = src.indexOf(';', i + 1);
            if (semi > (int)i && semi - (int)i <= 10) {
                String ent = src.substring(i + 1, semi);
                if (ent == "amp") { out += '&'; i = semi; continue; }
                if (ent == "quot") { out += '"'; i = semi; continue; }
                if (ent == "apos") { out += '\''; i = semi; continue; }
                if (ent == "lt") { out += '<'; i = semi; continue; }
                if (ent == "gt") { out += '>'; i = semi; continue; }
                if (ent == "nbsp") { out += ' '; i = semi; continue; }
                if (ent == "mdash" || ent == "ndash") { out += '-'; i = semi; continue; }
                if (ent == "hellip") { out += "..."; i = semi; continue; }
                if (ent == "laquo" || ent == "raquo" || ent == "ldquo" || ent == "rdquo") { out += '"'; i = semi; continue; }
                if (ent == "lsquo" || ent == "rsquo") { out += '\''; i = semi; continue; }
                if (ent.length() >= 2 && ent[0] == '#') {
                    uint32_t cp = 0;
                    if (ent[1] == 'x' || ent[1] == 'X') {
                        cp = (uint32_t)strtoul(ent.c_str() + 2, NULL, 16);
                    } else {
                        cp = (uint32_t)strtoul(ent.c_str() + 1, NULL, 10);
                    }
                    if (cp > 0 && cp < 0x10000) {
                        append_utf8(out, cp);
                        i = semi;
                        continue;
                    }
                }
            }
        }
        out += src[i];
    }
    return out;
}

static String web_strip_html(const String &html) {
    String out;
    out.reserve(min((size_t)850, html.length()));
    bool in_tag = false;
    for (size_t i = 0; i < html.length() && out.length() < 800; i++) {
        char c = html[i];
        if (c == '<') {
            in_tag = true;
            if (i + 2 < html.length()) {
                char n1 = html[i + 1];
                if (n1 == 'p' || n1 == 'b' || n1 == 'l' || n1 == '/') {
                    if (out.length() > 0 && out[out.length() - 1] != '\n' && out[out.length() - 1] != ' ') {
                        out += ' ';
                    }
                }
            }
        } else if (c == '>') {
            in_tag = false;
        } else if (!in_tag) {
            out += c;
        }
    }
    out = web_decode_html_entities(out);
    int sub_pos = out.indexOf("submitted by");
    if (sub_pos >= 0) out = out.substring(0, sub_pos);
    out.replace("[link]", "");
    out.replace("[comments]", "");
    out = web_sanitize_utf8(out);
    out.trim();
    return out;
}

// ============================================================================
// ОЧИСТКА ПАМЯТИ ВЕБ-ПРИЛОЖЕНИЙ (вызывается из clear_app_container)
// ============================================================================
static lgfx::LGFX_Sprite *red_img_sprite = NULL;
static lv_img_dsc_t red_img_dsc;
static lgfx::LGFX_Sprite *tg_img_sprite = NULL;
static lv_img_dsc_t tg_img_dsc;
static lv_obj_t *gem_thinking_lbl = NULL;
static bool gem_screen_active = false;
static bool tg_screen_active = false;
static bool tg_ui_dirty = false;
static inline void tg_request_ui_refresh() { tg_ui_dirty = true; }

static void web_apps_cleanup() {
    gem_thinking_lbl = NULL;
    gem_screen_active = false;
    tg_screen_active = false;
    tg_ui_dirty = false;
    if (red_img_sprite) {
        red_img_sprite->deleteSprite();
        delete red_img_sprite;
        red_img_sprite = NULL;
    }
    if (tg_img_sprite) {
        tg_img_sprite->deleteSprite();
        delete tg_img_sprite;
        tg_img_sprite = NULL;
    }
}

// ============================================================================
// ИКОНКИ ДЛЯ РАБОЧЕГО СТОЛА (3-я вкладка)
// ============================================================================
void draw_reddit_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_size(badge, 24, 24);
    lv_obj_center(badge);
    lv_obj_set_style_bg_color(badge, lv_color_hex(0xFF4500), 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *face = lv_obj_create(badge);
    lv_obj_set_size(face, 14, 10);
    lv_obj_align(face, LV_ALIGN_CENTER, 0, 2);
    lv_obj_set_style_bg_color(face, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(face, 0, 0);
    lv_obj_set_style_radius(face, 5, 0);
    lv_obj_set_style_pad_all(face, 0, 0);
    lv_obj_clear_flag(face, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *e1 = lv_obj_create(face);
    lv_obj_set_size(e1, 3, 3);
    lv_obj_set_pos(e1, 3, 3);
    lv_obj_set_style_bg_color(e1, lv_color_hex(0xFF4500), 0);
    lv_obj_set_style_border_width(e1, 0, 0);
    lv_obj_set_style_radius(e1, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(e1, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *e2 = lv_obj_create(face);
    lv_obj_set_size(e2, 3, 3);
    lv_obj_set_pos(e2, 8, 3);
    lv_obj_set_style_bg_color(e2, lv_color_hex(0xFF4500), 0);
    lv_obj_set_style_border_width(e2, 0, 0);
    lv_obj_set_style_radius(e2, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(e2, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *ant = lv_obj_create(badge);
    lv_obj_set_size(ant, 4, 4);
    lv_obj_set_pos(ant, 13, 3);
    lv_obj_set_style_bg_color(ant, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(ant, 0, 0);
    lv_obj_set_style_radius(ant, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(ant, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

void draw_wiki_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, "W");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(fg_col), 0);
    lv_obj_center(lbl);
    lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
}

void draw_gemini_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    // Яркий сине-фиолетовый градиентный бейдж со звездой Gemini
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_size(badge, 26, 26);
    lv_obj_center(badge);
    lv_obj_set_style_bg_color(badge, lv_color_hex(0x4F46E5), 0);
    lv_obj_set_style_bg_grad_color(badge, lv_color_hex(0x06B6D4), 0);
    lv_obj_set_style_bg_grad_dir(badge, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // 4-лучевая звезда из 2 перекрещённых лучей
    lv_obj_t *vbar = lv_obj_create(badge);
    lv_obj_set_size(vbar, 4, 16);
    lv_obj_center(vbar);
    lv_obj_set_style_bg_color(vbar, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(vbar, 0, 0);
    lv_obj_set_style_radius(vbar, 2, 0);
    lv_obj_clear_flag(vbar, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *hbar = lv_obj_create(badge);
    lv_obj_set_size(hbar, 16, 4);
    lv_obj_center(hbar);
    lv_obj_set_style_bg_color(hbar, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(hbar, 0, 0);
    lv_obj_set_style_radius(hbar, 2, 0);
    lv_obj_clear_flag(hbar, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *core = lv_obj_create(badge);
    lv_obj_set_size(core, 8, 8);
    lv_obj_center(core);
    lv_obj_set_style_bg_color(core, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(core, 0, 0);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(core, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// Векторный бумажный самолётик (поддерживает любой цвет темы через user_data и БЕЗ голубого кружка!)
static void tg_plane_vector_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
    if (!obj || !draw_ctx) return;

    uintptr_t ucol = (uintptr_t)lv_event_get_user_data(e);
    uint32_t main_col = (ucol != 0) ? (uint32_t)ucol : 0xFFFFFFu;
    // Контрастная тень центральной складки бумажного самолётика
    uint32_t fold_col = (ucol == 0) ? 0xB8DCFAu : ((main_col > 0x888888u) ? 0x8E8E98u : 0x6E6E78u);

    int w = lv_area_get_width(&obj->coords);
    int h = lv_area_get_height(&obj->coords);
    int bx = obj->coords.x1;
    int by = obj->coords.y1;

    auto sc_x = [&](int v) -> lv_coord_t { return (lv_coord_t)(bx + (v * w) / 28); };
    auto sc_y = [&](int v) -> lv_coord_t { return (lv_coord_t)(by + (v * h) / 28); };

    lv_draw_rect_dsc_t d_main;
    lv_draw_rect_dsc_init(&d_main);
    d_main.bg_color = lv_color_hex(main_col);
    d_main.bg_opa = LV_OPA_COVER;

    lv_draw_rect_dsc_t d_fold;
    lv_draw_rect_dsc_init(&d_fold);
    d_fold.bg_color = lv_color_hex(fold_col);
    d_fold.bg_opa = LV_OPA_COVER;

    // 1. Внутренняя складка оригами-самолётика
    lv_point_t fold_pts[3] = {
        { sc_x(9),  sc_y(15) },
        { sc_x(24), sc_y(5)  },
        { sc_x(12), sc_y(23) }
    };
    lv_draw_polygon(draw_ctx, &d_fold, fold_pts, 3);

    // 2. Левое крыло бумажного самолётика
    lv_point_t left_pts[3] = {
        { sc_x(2),  sc_y(12) },
        { sc_x(24), sc_y(5)  },
        { sc_x(10), sc_y(15) }
    };
    lv_draw_polygon(draw_ctx, &d_main, left_pts, 3);

    // 3. Правое крыло бумажного самолётика
    lv_point_t right_pts[3] = {
        { sc_x(12), sc_y(16) },
        { sc_x(24), sc_y(5)  },
        { sc_x(20), sc_y(23) }
    };
    lv_draw_polygon(draw_ctx, &d_main, right_pts, 3);
}

void draw_telegram_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    // Чистый бумажный самолётик БЕЗ голубого фона (рисуется прямо поверх кнопки темы!)
    lv_obj_t *plane = lv_obj_create(parent);
    lv_obj_set_size(plane, 26, 26);
    lv_obj_center(plane);
    lv_obj_set_style_bg_opa(plane, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(plane, 0, 0);
    lv_obj_set_style_pad_all(plane, 0, 0);
    lv_obj_clear_flag(plane, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(plane, tg_plane_vector_draw_cb, LV_EVENT_DRAW_MAIN_END, (void *)(uintptr_t)fg_col);
}

// ============================================================================
// 1. REDDIT CLIENT (живая лента + картинки JPEG + чистый текст без квадратиков)
// ============================================================================
#define MAX_REDDIT_POSTS 5
struct RedditPost {
    String title;
    String author;
    String body;
    String pubDate;
    String imgUrl;
};

static const char* web_lang_code() {
    if (current_lang == 1) return "ru";
    if (current_lang == 2) return "uk";
    if (current_lang == 3) return "de";
    return "en";
}

static const char *REDDIT_SUBS_EN[7] = {
    "esp32", "pics", "technology", "AskReddit", "todayilearned", "worldnews", "ukraine"
};
static const char *REDDIT_SUBS_RU[7] = {
    "Pikabu", "ru_gamer", "Popular_Science_Ru", "esp32", "pics", "technology", "worldnews"
};
static const char *REDDIT_SUBS_UK[7] = {
    "ukraine_ua", "ukraina", "ukraine", "esp32", "pics", "technology", "worldnews"
};
static const char *REDDIT_SUBS_DE[7] = {
    "de", "FragReddit", "esp32", "pics", "technology", "todayilearned", "worldnews"
};
static const int REDDIT_SUB_COUNT = 7;

static inline const char* reddit_sub_code(int idx) {
    int k = (idx % REDDIT_SUB_COUNT + REDDIT_SUB_COUNT) % REDDIT_SUB_COUNT;
    if (current_lang == 1) return REDDIT_SUBS_RU[k];
    if (current_lang == 2) return REDDIT_SUBS_UK[k];
    if (current_lang == 3) return REDDIT_SUBS_DE[k];
    return REDDIT_SUBS_EN[k];
}

static int red_sub_idx = 0;
static int red_last_lang = -1;
static RedditPost red_posts[MAX_REDDIT_POSTS];
static int red_post_count = 0;
static int red_open_idx = -1;
static String red_status_msg = "";
static String red_img_err = "";
static bool red_loaded_once = false;
static int red_tr_idx = -1;
static bool red_tr_active = false;
static String red_tr_title = "";
static String red_tr_body = "";
static String red_save_msg = "";
static bool red_img_ready = false;

void load_reddit_app();

static String web_parse_gtx_json(const String &raw) {
    int n = (int)raw.length();
    if (n < 6 || raw[0] != '[' || raw[1] != '[') return "";
    String out = "";
    int depth = 0, i = 0;
    while (i < n) {
        char c = raw[i];
        if (c == '[') {
            depth++;
            if (depth == 3) {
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
                                int h1 = hex_val(raw[q + 1]), h2 = hex_val(raw[q + 2]);
                                int h3 = hex_val(raw[q + 3]), h4 = hex_val(raw[q + 4]);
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

static bool web_gtx_translate(const String &src_txt, const char *tl_code, String &out) {
    out = "";
    if (src_txt.length() == 0 || WiFi.status() != WL_CONNECTED) return false;
    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 3500) {
        lv_timer_handler();
        delay(20);
    }
    if (web_tls_busy) return false;
    web_tls_busy = true;
    WiFi.setSleep(false);

    String clipped = src_txt.length() > 480 ? src_txt.substring(0, 480) : src_txt;
    String url = String("https://translate.googleapis.com/translate_a/single?client=gtx&sl=auto&tl=") +
                 tl_code + "&dt=t&q=" + web_url_encode(clipped, false);
    String resp = "";
    int code = 0;
    WiFiClientSecure *client = new WiFiClientSecure();
    if (client) {
        client->setInsecure();
        client->setHandshakeTimeout(8);
        client->setTimeout(8);
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(7000);
        http.setUserAgent("Mozilla/5.0");
        if (http.begin(*client, url)) {
            http.addHeader("Accept-Encoding", "identity");
            code = http.GET();
            if (code == 200) resp = http.getString();
            http.end();
        }
        client->stop();
        delete client;
    }
    web_tls_busy = false;
    if (code != 200 || resp.length() < 4) return false;
    out = web_parse_gtx_json(resp);
    return (out.length() > 0);
}

static String reddit_prefer_direct_url(const String &u) {
    const char *pref = "preview.redd.it/";
    int pi = u.indexOf(pref);
    if (pi >= 0 && pi <= 8) {
        int start = pi + (int)strlen(pref);
        int q = u.indexOf('?', start);
        String fname = (q > start) ? u.substring(start, q) : u.substring(start);
        if (fname.length() > 4 && fname.indexOf('/') < 0) {
            String low = fname;
            low.toLowerCase();
            if (low.endsWith(".jpg") || low.endsWith(".jpeg") || low.endsWith(".png") || low.endsWith(".webp")) {
                return String("https://i.redd.it/") + fname;
            }
        }
    }
    return u;
}

static bool reddit_decode_tmp_to_sprite() {
    if (!LittleFS.exists("/tmp_red.jpg")) return false;
    int spr_w = 140, spr_h = 94;
    if (red_img_sprite) {
        red_img_sprite->deleteSprite();
        delete red_img_sprite;
        red_img_sprite = NULL;
    }
    red_img_sprite = new lgfx::LGFX_Sprite();
    red_img_sprite->setColorDepth(lgfx::rgb565_nonswapped);
    if (!red_img_sprite->createSprite(spr_w, spr_h)) {
        spr_w = 112;
        spr_h = 76;
        if (!red_img_sprite->createSprite(spr_w, spr_h)) {
            red_img_err = "RAM";
            web_apps_cleanup();
            return false;
        }
    }
    bool ok = render_image_file_to_sprite(false, "/tmp_red.jpg", red_img_sprite, spr_w, spr_h,
                                          light_ui_mode ? 0xFFFFFFu : 0x27272Au);
    if (!ok) {
        red_img_err = "Decode";
        web_apps_cleanup();
        return false;
    }
    memset(&red_img_dsc, 0, sizeof(red_img_dsc));
    red_img_dsc.header.always_zero = 0;
    red_img_dsc.header.w = spr_w;
    red_img_dsc.header.h = spr_h;
    red_img_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    red_img_dsc.data_size = (uint32_t)spr_w * spr_h * 2;
    red_img_dsc.data = (const uint8_t *)red_img_sprite->getBuffer();
    return true;
}

// Загрузка и декодирование картинки поста через лёгкий HTTP wsrv.nl (0 КБ mbedTLS -> максимум RAM!)
static bool fetch_reddit_post_image(const String &raw_img_url) {
    if (red_img_ready && LittleFS.exists("/tmp_red.jpg") && reddit_decode_tmp_to_sprite()) {
        return true;
    }
    web_apps_cleanup();
    red_img_err = "";
    if (WiFi.status() != WL_CONNECTED) { red_img_err = "WiFi"; return false; }
    if (raw_img_url.length() == 0) { red_img_err = "NoURL"; return false; }

    init_internal_storage();
    if (!lfs_mounted) { red_img_err = "FS"; return false; }

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 3500) {
        lv_timer_handler();
        delay(20);
    }

    const int IMG_W = 140;
    const int IMG_H = 94;
    const char *bg_hex = light_ui_mode ? "ffffff" : "27272a";

    String clean_u = raw_img_url;
    clean_u.replace("&amp;", "&");
    String pref_u = reddit_prefer_direct_url(clean_u);

    String urls[2] = { pref_u, clean_u };
    int attempts = (pref_u != clean_u) ? 2 : 1;

    bool dl_ok = false;
    WiFi.setSleep(false);

    for (int a = 0; a < attempts && !dl_ok; a++) {
        String proxy_url = String("http://wsrv.nl/?url=") + web_url_encode(urls[a], false) +
                           "&w=" + String(IMG_W) + "&h=" + String(IMG_H) +
                           "&fit=contain&cbg=" + bg_hex + "&output=jpg&q=65";

        WiFiClient wc;
        HTTPClient http;
        http.useHTTP10(true);
        http.setReuse(false);
        http.setTimeout(9000);
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        http.setUserAgent("OrbitalOS-ESP32/2.0");

        if (http.begin(wc, proxy_url)) {
            http.addHeader("Accept-Encoding", "identity");
            int code = http.GET();
            if (code == 200) {
                File f = LittleFS.open("/tmp_red.jpg", "w");
                if (!f) {
                    red_img_err = "FS";
                } else {
                    WiFiClient *stream = http.getStreamPtr();
                    int total_len = http.getSize();
                    size_t written = 0;
                    unsigned long t0 = millis();
                    unsigned long last_rx = t0;
                    uint8_t buf[512];

                    while (millis() - t0 < 9500 && written < 26000) {
                        int avail = stream->available();
                        if (avail > 0) {
                            int to_read = (avail > (int)sizeof(buf)) ? (int)sizeof(buf) : avail;
                            if (total_len > 0 && (int)written + to_read > total_len) {
                                to_read = total_len - (int)written;
                                if (to_read <= 0) break;
                            }
                            int rd = stream->readBytes(buf, to_read);
                            if (rd > 0) {
                                written += f.write(buf, rd);
                                last_rx = millis();
                                if (total_len > 0 && (int)written >= total_len) break;
                            }
                        } else {
                            if (!http.connected() && !stream->available()) break;
                            if (millis() - last_rx > 3500) break;
                            lv_timer_handler();
                            delay(5);
                        }
                    }
                    f.close();

                    if (written < 64) {
                        red_img_err = "Empty";
                    } else {
                        File chk = LittleFS.open("/tmp_red.jpg", "r");
                        bool has_soi = false;
                        if (chk) {
                            uint8_t h[32];
                            size_t r = chk.read(h, min((size_t)32, (size_t)chk.size()));
                            chk.close();
                            for (size_t i = 0; i + 1 < r; i++) {
                                if (h[i] == 0xFF && h[i + 1] == 0xD8) { has_soi = true; break; }
                            }
                        }
                        if (has_soi) dl_ok = true;
                        else red_img_err = "BadJPG";
                    }
                }
            } else {
                red_img_err = String("HTTP ") + String(code);
            }
            http.end();
        } else {
            red_img_err = "Conn";
        }
        wc.stop();
        Serial.printf("[Reddit IMG] try=%d url=%s err=%s ok=%d\n", a, urls[a].c_str(), red_img_err.c_str(), dl_ok ? 1 : 0);
    }

    if (!dl_ok) return false;
    return reddit_decode_tmp_to_sprite();
}

// Загрузка ленты Reddit через rss2json (HTTP 200 без 403-блокировки!)
static bool fetch_reddit_feed(const char *sub) {
    if (WiFi.status() != WL_CONNECTED) {
        red_status_msg = web_tr("Connect Wi-Fi first!", "Сначала подключи Wi-Fi!", "Спочатку підключи Wi-Fi!", "Erst WLAN verbinden!");
        return false;
    }

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 4000) {
        lv_timer_handler();
        delay(20);
    }
    if (web_tls_busy) {
        red_status_msg = web_tr("Network busy, tap Refresh", "Сеть занята, нажми Обновить", "Мережа зайнята, онови", "Netz belegt");
        return false;
    }
    web_tls_busy = true;
    WiFi.setSleep(false);

    WiFiClientSecure *client = new WiFiClientSecure();
    if (!client) {
        web_tls_busy = false;
        return false;
    }
    client->setInsecure();
    client->setHandshakeTimeout(10);
    client->setTimeout(10);

    red_post_count = 0;
    int code = 0;
    {
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(8000);
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        http.setUserAgent("OrbitalOS-ESP32/2.0");

        String url = String("https://api.rss2json.com/v1/api.json?rss_url=https://www.reddit.com/r/") + sub + "/.rss";
        if (!http.begin(*client, url)) {
            client->stop();
            delete client;
            web_tls_busy = false;
            red_status_msg = web_tr("Connection failed", "Ошибка соединения", "Помилка з'єднання", "Verbindungsfehler");
            return false;
        }
        http.addHeader("Accept-Encoding", "identity");

        code = http.GET();
        if (code != 200) {
            red_status_msg = String(web_tr("Server HTTP ", "Ошибка сервера ", "Помилка сервера ", "Serverfehler ")) + String(code);
            http.end();
            client->stop();
            delete client;
            web_tls_busy = false;
            return false;
        }

        WiFiClient *stream = http.getStreamPtr();
        String buf;
        buf.reserve(6800);
        uint8_t tmp[256];
        unsigned long t0 = millis();
        size_t total_read = 0;
        const size_t MAX_STREAM_BYTES = 52000;
        bool in_items = false;

        while ((http.connected() || stream->available()) && total_read < MAX_STREAM_BYTES && red_post_count < MAX_REDDIT_POSTS) {
            if (millis() - t0 > 8500) break;
            int avail = stream->available();
            if (avail > 0) {
                int rd = stream->readBytes(tmp, min(avail, (int)sizeof(tmp)));
                total_read += rd;
                for (int i = 0; i < rd; i++) buf += (char)tmp[i];

                if (!in_items) {
                    int ip = buf.indexOf("\"items\"");
                    if (ip >= 0) {
                        buf.remove(0, ip + 7);
                        in_items = true;
                    } else if (buf.length() > 1500) {
                        buf.remove(0, buf.length() - 256);
                    }
                }

                if (in_items) {
                    while (red_post_count < MAX_REDDIT_POSTS) {
                        int tpos = buf.indexOf("\"title\"");
                        if (tpos < 0) break;
                        int next_t = buf.indexOf("\"title\"", tpos + 8);
                        int epos = buf.indexOf("\"enclosure\"", tpos);
                        if (next_t < 0 && epos < 0 && buf.length() < 6000) break;
                        if (next_t < 0 && epos >= 0 && (int)buf.length() - epos < 240 && buf.length() < 6000) break;

                        String s_title = "", s_date = "", s_auth = "", s_thumb = "", s_cont = "", s_encl = "";
                        int after_t = tpos;
                        bool ok_t = web_json_get_str(buf, "title", s_title, tpos, &after_t, 260);
                        int dpos = buf.indexOf("\"pubDate\"", tpos);
                        if (dpos >= 0 && (next_t < 0 || dpos < next_t)) web_json_get_str(buf, "pubDate", s_date, dpos, NULL, 40);
                        int apos = buf.indexOf("\"author\"", tpos);
                        if (apos >= 0 && (next_t < 0 || apos < next_t)) web_json_get_str(buf, "author", s_auth, apos, NULL, 60);
                        int thpos = buf.indexOf("\"thumbnail\"", tpos);
                        if (thpos >= 0 && (next_t < 0 || thpos < next_t)) web_json_get_str(buf, "thumbnail", s_thumb, thpos, NULL, 320);

                        int cpos = buf.indexOf("\"content\"", tpos);
                        int after_c = after_t;
                        if (cpos >= 0 && (next_t < 0 || cpos < next_t)) {
                            web_json_get_str(buf, "content", s_cont, cpos, &after_c, 2800);
                        }

                        int after_e = after_c;
                        if (epos >= 0 && (next_t < 0 || epos < next_t)) {
                            int lpos = buf.indexOf("\"link\"", epos);
                            if (lpos >= 0 && (next_t < 0 || lpos < next_t)) {
                                web_json_get_str(buf, "link", s_encl, lpos, &after_e, 340);
                            }
                        }

                        if (ok_t && s_title.length() > 0) {
                            s_encl.replace("&amp;", "&");
                            s_thumb.replace("&amp;", "&");
                            if (web_is_video_url(s_encl)) s_encl = "";
                            if (web_is_video_url(s_thumb)) s_thumb = "";

                            String direct_u = web_extract_img_url(s_cont, true);
                            String img = "";
                            if (s_encl.startsWith("http") && s_encl.indexOf("i.redd.it/") >= 0) {
                                img = s_encl;
                            } else if (direct_u.length() > 0) {
                                img = direct_u;
                            } else if (s_encl.startsWith("http")) {
                                img = s_encl;
                            } else if (s_thumb.startsWith("http")) {
                                img = s_thumb;
                            } else {
                                img = web_extract_img_url(s_cont, false);
                            }

                            red_posts[red_post_count].title   = web_sanitize_utf8(web_decode_html_entities(s_title));
                            red_posts[red_post_count].author  = web_sanitize_utf8(s_auth.length() > 0 ? s_auth : "reddit");
                            red_posts[red_post_count].pubDate = s_date.length() >= 10 ? s_date.substring(0, 10) : "";
                            red_posts[red_post_count].body    = web_strip_html(s_cont);
                            red_posts[red_post_count].imgUrl  = img;
                            red_post_count++;
                        }

                        int cut = (next_t > tpos) ? next_t : max(after_t, max(after_c, after_e));
                        if (cut <= tpos) cut = tpos + 8;
                        if (cut > (int)buf.length()) cut = buf.length();
                        buf.remove(0, cut);
                    }
                }

                if (buf.length() > 6400) {
                    buf.remove(0, buf.length() - 1600);
                }
            } else {
                lv_timer_handler();
                delay(5);
            }
        }
        http.end();
    }
    client->stop();
    delete client;
    web_tls_busy = false;

    if (red_post_count == 0) {
        red_status_msg = web_tr("No posts parsed. Tap Refresh.", "Не удалось загрузить. Обновите.", "Не вдалося завантажити.", "Keine Posts geladen.");
        return false;
    }
    red_status_msg = "";
    red_loaded_once = true;
    return true;
}

void load_reddit_app() {
    if (red_last_lang != current_lang) {
        red_last_lang = current_lang;
        red_sub_idx = 0;
        red_open_idx = -1;
        red_loaded_once = false;
        red_tr_idx = -1;
        red_tr_active = false;
    }

    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (red_open_idx >= 0 && red_open_idx < red_post_count) {
        if (red_tr_idx != red_open_idx) {
            red_tr_idx = red_open_idx;
            red_tr_active = false;
            red_tr_title = "";
            red_tr_body = "";
            red_save_msg = "";
            red_img_ready = false;
        }

        // Экран чтения поста (с картинкой, кнопкой сохранения на Flash/SD и переводом в 1 тап!)
        create_back_header(app_container, "Reddit", [](lv_event_t *e) {
            red_open_idx = -1;
            red_tr_active = false;
            red_save_msg = "";
            load_reddit_app();
        });

        lv_obj_t *b_tr = lv_btn_create(app_container);
        lv_obj_set_size(b_tr, 76, 22);
        lv_obj_set_pos(b_tr, 156, 5);
        lv_obj_set_style_bg_color(b_tr, lv_color_hex(red_tr_active ? 0x0F766E : 0x2563EB), 0);
        lv_obj_set_style_radius(b_tr, 6, 0);
        lv_obj_set_style_shadow_width(b_tr, 0, 0);
        lv_obj_add_event_cb(b_tr, [](lv_event_t *e) {
            if (red_tr_active) {
                red_tr_active = false;
                load_reddit_app();
                return;
            }
            if (red_open_idx >= 0 && red_open_idx < red_post_count && red_tr_title.length() == 0) {
                lv_obj_t *lbl = lv_obj_get_child(lv_event_get_target(e), 0);
                if (lbl) lv_label_set_text(lbl, "...");
                lv_timer_handler();
                const char *tl_code = web_lang_code();
                String t_out = "";
                if (web_gtx_translate(red_posts[red_open_idx].title, tl_code, t_out)) {
                    red_tr_title = t_out;
                }
                if (red_posts[red_open_idx].body.length() > 0) {
                    String b_out = "";
                    if (web_gtx_translate(red_posts[red_open_idx].body, tl_code, b_out)) {
                        red_tr_body = b_out;
                    }
                }
            }
            if (red_tr_title.length() > 0) red_tr_active = true;
            load_reddit_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *trl = lv_label_create(b_tr);
        lv_label_set_text(trl, red_tr_active
            ? web_tr("Orig.", "Ориг.", "Ориг.", "Orig.")
            : web_tr("Translate", "Перевод", "Переклад", "Uebers."));
        lv_obj_set_style_text_font(trl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(trl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(trl);

        lv_obj_t *box = lv_obj_create(app_container);
        lv_obj_set_size(box, 224, 232);
        lv_obj_set_pos(box, 8, 34);
        lv_obj_set_style_bg_color(box, lv_color_hex(web_card_bg()), 0);
        lv_obj_set_style_border_width(box, 0, 0);
        lv_obj_set_style_radius(box, 10, 0);
        lv_obj_set_style_pad_all(box, 8, 0);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(box, 6, 0);

        lv_obj_t *meta = lv_label_create(box);
        lv_label_set_text_fmt(meta, "r/%s | %s | %s",
                              reddit_sub_code(red_sub_idx),
                              red_posts[red_open_idx].author.c_str(),
                              red_posts[red_open_idx].pubDate.c_str());
        lv_label_set_long_mode(meta, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(meta, 204);
        lv_obj_set_style_text_font(meta, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(meta, lv_color_hex(0xFF4500), 0);

        const String &show_title = (red_tr_active && red_tr_title.length() > 0) ? red_tr_title : red_posts[red_open_idx].title;
        lv_obj_t *tl = lv_label_create(box);
        lv_label_set_text(tl, show_title.c_str());
        lv_label_set_long_mode(tl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(tl, 204);
        lv_obj_set_style_text_font(tl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(tl, lv_color_hex(web_text_main()), 0);

        // Если в посте есть картинка — рисуем + кнопка Скачать рядом/снизу!
        if (red_posts[red_open_idx].imgUrl.length() > 0) {
            lv_obj_t *img_slot = lv_obj_create(box);
            lv_obj_set_size(img_slot, 204, 106);
            lv_obj_set_style_bg_color(img_slot, lv_color_hex(web_btn_bg()), 0);
            lv_obj_set_style_border_width(img_slot, 0, 0);
            lv_obj_set_style_radius(img_slot, 8, 0);
            lv_obj_set_style_pad_all(img_slot, 2, 0);
            lv_obj_clear_flag(img_slot, LV_OBJ_FLAG_SCROLLABLE);

            if (!red_img_ready || !red_img_sprite) {
                lv_obj_t *ld = lv_label_create(img_slot);
                lv_label_set_text(ld, web_tr("Loading photo...", "Загрузка фото...", "Завантаження фото...", "Lade Bild..."));
                lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(ld, lv_color_hex(web_text_sub()), 0);
                lv_obj_center(ld);
                lv_timer_handler();
                red_img_ready = fetch_reddit_post_image(red_posts[red_open_idx].imgUrl);
                if (!red_img_ready) {
                    lv_label_set_long_mode(ld, LV_LABEL_LONG_WRAP);
                    lv_obj_set_width(ld, 196);
                    lv_obj_set_style_text_align(ld, LV_TEXT_ALIGN_CENTER, 0);
                    if (red_img_err.length() > 0) {
                        lv_label_set_text_fmt(ld, "%s (%s)",
                                              web_tr("Photo unavailable", "Фото недоступно", "Фото недоступне", "Bild nicht verfuegbar"),
                                              red_img_err.c_str());
                    } else {
                        lv_label_set_text(ld, web_tr("Photo unavailable", "Фото недоступно", "Фото недоступне", "Bild nicht verfuegbar"));
                    }
                }
            }

            if (red_img_ready && red_img_sprite) {
                lv_obj_clean(img_slot);
                lv_obj_set_style_bg_color(img_slot, lv_color_hex(web_card_bg()), 0);
                lv_obj_t *im = lv_img_create(img_slot);
                lv_img_set_src(im, &red_img_dsc);
                lv_obj_center(im);

                lv_obj_t *b_dl = lv_btn_create(box);
                lv_obj_set_size(b_dl, 204, 24);
                lv_obj_set_style_bg_color(b_dl, lv_color_hex(0x2AABEE), 0);
                lv_obj_set_style_radius(b_dl, 7, 0);
                lv_obj_set_style_shadow_width(b_dl, 0, 0);
                lv_obj_add_event_cb(b_dl, [](lv_event_t *e) {
                    bool dst_sd = false;
                    String dst_p = "";
                    if (alloc_gallery_save_slot("red", "jpg", dst_sd, dst_p) &&
                        copy_media_file(false, "/tmp_red.jpg", dst_sd, dst_p)) {
                        red_save_msg = String(dst_sd ? "SD:" : "Flash:") + dst_p;
                    } else {
                        red_save_msg = web_tr("Save failed", "Ошибка сохранения", "Помилка збереження", "Speicherfehler");
                    }
                    load_reddit_app();
                }, LV_EVENT_CLICKED, NULL);
                lv_obj_t *dlbl = lv_label_create(b_dl);
                if (red_save_msg.length() > 0) {
                    lv_label_set_text_fmt(dlbl, LV_SYMBOL_OK " %s", red_save_msg.c_str());
                } else {
                    load_photo_save_pref();
                    lv_label_set_text_fmt(dlbl, LV_SYMBOL_DOWNLOAD " %s (%s)",
                        web_tr("Download Photo", "Скачать фото", "Завантажити фото", "Foto laden"),
                        photo_save_to_sd ? "SD" : "Flash");
                }
                lv_obj_set_style_text_font(dlbl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(dlbl, lv_color_hex(0xFFFFFF), 0);
                lv_obj_center(dlbl);
            }
        }

        String btxt = (red_tr_active && red_tr_body.length() > 0) ? red_tr_body : red_posts[red_open_idx].body;
        if (btxt.length() > 0 || red_posts[red_open_idx].imgUrl.length() == 0) {
            if (btxt.length() == 0) {
                btxt = web_tr("(No text body)", "(Без текстового описания)", "(Без текстового опису)", "(Kein Text)");
            }
            lv_obj_t *bl = lv_label_create(box);
            lv_label_set_text(bl, btxt.c_str());
            lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(bl, 204);
            lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(bl, lv_color_hex(web_text_sub()), 0);
        }
        return;
    }

    create_app_header(app_container, web_tr("Reddit Feed", "Лента Reddit", "Стрічка Reddit", "Reddit Feed"));

    // Панель выбора сабреддита + кнопка обновить
    lv_obj_t *bar = lv_obj_create(app_container);
    lv_obj_set_size(bar, 224, 28);
    lv_obj_set_pos(bar, 8, 34);
    lv_obj_set_style_bg_color(bar, lv_color_hex(web_card_bg()), 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 8, 0);
    lv_obj_set_style_pad_all(bar, 2, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *bp = lv_btn_create(bar);
    lv_obj_set_size(bp, 26, 24);
    lv_obj_align(bp, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(bp, lv_color_hex(web_btn_bg()), 0);
    lv_obj_set_style_shadow_width(bp, 0, 0);
    lv_obj_add_event_cb(bp, [](lv_event_t *e) {
        red_sub_idx = (red_sub_idx - 1 + REDDIT_SUB_COUNT) % REDDIT_SUB_COUNT;
        red_loaded_once = false;
        load_reddit_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lpl = lv_label_create(bp);
    lv_label_set_text(lpl, "<");
    lv_obj_set_style_text_color(lpl, lv_color_hex(web_text_main()), 0);
    lv_obj_center(lpl);

    lv_obj_t *sub_lbl = lv_label_create(bar);
    lv_label_set_text_fmt(sub_lbl, "r/%s", reddit_sub_code(red_sub_idx));
    lv_label_set_long_mode(sub_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(sub_lbl, 124);
    lv_obj_set_style_text_align(sub_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(sub_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sub_lbl, lv_color_hex(0xFF4500), 0);
    lv_obj_align(sub_lbl, LV_ALIGN_CENTER, -14, 0);

    lv_obj_t *bn = lv_btn_create(bar);
    lv_obj_set_size(bn, 26, 24);
    lv_obj_align(bn, LV_ALIGN_RIGHT_MID, -30, 0);
    lv_obj_set_style_bg_color(bn, lv_color_hex(web_btn_bg()), 0);
    lv_obj_set_style_shadow_width(bn, 0, 0);
    lv_obj_add_event_cb(bn, [](lv_event_t *e) {
        red_sub_idx = (red_sub_idx + 1) % REDDIT_SUB_COUNT;
        red_loaded_once = false;
        load_reddit_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lnl = lv_label_create(bn);
    lv_label_set_text(lnl, ">");
    lv_obj_set_style_text_color(lnl, lv_color_hex(web_text_main()), 0);
    lv_obj_center(lnl);

    lv_obj_t *bref = lv_btn_create(bar);
    lv_obj_set_size(bref, 26, 24);
    lv_obj_align(bref, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(bref, lv_color_hex(0xFF4500), 0);
    lv_obj_set_style_shadow_width(bref, 0, 0);
    lv_obj_add_event_cb(bref, [](lv_event_t *e) {
        red_loaded_once = false;
        load_reddit_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rfl = lv_label_create(bref);
    lv_label_set_text(rfl, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(rfl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rfl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(rfl);

    lv_obj_t *feed = lv_obj_create(app_container);
    lv_obj_set_size(feed, 224, 200);
    lv_obj_set_pos(feed, 8, 66);
    lv_obj_set_style_bg_color(feed, lv_color_hex(web_card_bg()), 0);
    lv_obj_set_style_border_width(feed, 0, 0);
    lv_obj_set_style_radius(feed, 10, 0);
    lv_obj_set_style_pad_all(feed, 6, 0);
    lv_obj_set_style_pad_row(feed, 6, 0);
    lv_obj_set_flex_flow(feed, LV_FLEX_FLOW_COLUMN);

    if (!red_loaded_once) {
        lv_obj_t *ld = lv_label_create(feed);
        lv_label_set_text(ld, web_tr("Loading Reddit...", "Загрузка Reddit...", "Завантаження Reddit...", "Lade Reddit..."));
        lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ld, lv_color_hex(web_text_sub()), 0);
        lv_timer_handler();

        fetch_reddit_feed(reddit_sub_code(red_sub_idx));
        lv_obj_clean(feed);
    }

    if (red_post_count == 0) {
        lv_obj_t *err = lv_label_create(feed);
        lv_label_set_text(err, red_status_msg.length() > 0 ? red_status_msg.c_str() : web_tr("No posts.", "Нет постов.", "Немає постів.", "Keine Posts."));
        lv_label_set_long_mode(err, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(err, 208);
        lv_obj_set_style_text_font(err, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(err, lv_color_hex(0xEF4444), 0);
        return;
    }

    for (int i = 0; i < red_post_count; i++) {
        lv_obj_t *card = lv_btn_create(feed);
        lv_obj_set_width(card, 210);
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(card, lv_color_hex(web_btn_bg()), 0);
        lv_obj_set_style_radius(card, 8, 0);
        lv_obj_set_style_shadow_width(card, 0, 0);
        lv_obj_set_style_pad_all(card, 6, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(card, 3, 0);
        lv_obj_add_event_cb(card, [](lv_event_t *e) {
            red_open_idx = (int)(intptr_t)lv_event_get_user_data(e);
            load_reddit_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *tl = lv_label_create(card);
        lv_label_set_text(tl, red_posts[i].title.c_str());
        lv_label_set_long_mode(tl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(tl, 196);
        lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(tl, lv_color_hex(web_text_main()), 0);

        lv_obj_t *mt = lv_label_create(card);
        if (red_posts[i].imgUrl.length() > 0) {
            lv_label_set_text_fmt(mt, "%s %s | %s",
                web_tr("[Photo]", "[Фото]", "[Фото]", "[Foto]"),
                red_posts[i].author.c_str(), red_posts[i].pubDate.c_str());
        } else {
            lv_label_set_text_fmt(mt, "%s | %s", red_posts[i].author.c_str(), red_posts[i].pubDate.c_str());
        }
        lv_obj_set_style_text_font(mt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(mt, lv_color_hex(0xFF4500), 0);
    }
}

// ============================================================================
// 2. WIKIPEDIA CLIENT (Поиск + Случайная статья на языке интерфейса!)
// ============================================================================
static String wiki_title = "";
static String wiki_desc  = "";
static String wiki_text  = "";
static String wiki_query = "";
static bool wiki_search_mode = false;
static lv_obj_t *wiki_ta = NULL;

void load_wiki_app();

static const char* wiki_lang_code() {
    if (current_lang == 1) return "ru";
    if (current_lang == 2) return "uk";
    if (current_lang == 3) return "de";
    return "en";
}

static bool wiki_opensearch_first(const char *lang, const String &q, String &found_title) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(5000);
    http.setUserAgent("OrbitalOS-ESP32/2.0 (Educational ESP32 Project)");
    String url = String("https://") + lang + ".wikipedia.org/w/api.php?action=opensearch&search=" + web_url_encode(q) + "&limit=1&format=json";
    if (!http.begin(client, url)) return false;
    int code = http.GET();
    if (code != 200) { http.end(); return false; }
    String body = http.getString();
    http.end();

    int b1 = body.indexOf('[');
    int b2 = (b1 >= 0) ? body.indexOf('[', b1 + 1) : -1;
    if (b2 < 0) return false;
    int q1 = body.indexOf('"', b2 + 1);
    int q2 = (q1 >= 0) ? body.indexOf('"', q1 + 1) : -1;
    if (q1 < 0 || q2 <= q1) return false;
    found_title = web_unescape_json(body.substring(q1 + 1, q2));
    return found_title.length() > 0;
}

static bool fetch_wiki_article(const String &query, bool is_random) {
    if (WiFi.status() != WL_CONNECTED) {
        wiki_title = "Wi-Fi";
        wiki_desc  = "";
        wiki_text  = web_tr("Connect Wi-Fi first!", "Сначала подключи Wi-Fi!", "Спочатку підключи Wi-Fi!", "Erst WLAN verbinden!");
        return false;
    }

    const char *lang = wiki_lang_code();
    String target_title = "";

    if (!is_random && query.length() > 0) {
        if (!wiki_opensearch_first(lang, query, target_title)) {
            if (strcmp(lang, "en") != 0 && wiki_opensearch_first("en", query, target_title)) {
                lang = "en";
            } else {
                wiki_title = web_tr("Not found", "Не найдено", "Не знайдено", "Nicht gefunden");
                wiki_desc  = query;
                wiki_text  = web_tr("Try another word or tap Random.", "Попробуй другое слово или нажми Случ.", "Спробуй інше слово або Випадк.", "Anderes Wort oder Zufall tippen.");
                return false;
            }
        }
    }

    unsigned long tw_wiki = millis();
    while (web_tls_busy && millis() - tw_wiki < 3500) delay(20);
    web_tls_busy = true;

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(12);
    HTTPClient http;
    http.setReuse(false);
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    http.setUserAgent("OrbitalOS-ESP32/2.0 (Educational ESP32 Project)");

    String url = String("https://") + lang + ".wikipedia.org/w/api.php?action=query&prop=extracts&exintro=1&explaintext=1&exchars=3200&redirects=1&format=json";
    if (is_random || target_title.length() == 0) {
        url += "&generator=random&grnnamespace=0";
    } else {
        url += "&titles=" + web_url_encode(target_title);
    }

    if (!http.begin(client, url)) {
        web_tls_busy = false;
        wiki_title = "Error";
        wiki_text  = "HTTP begin failed";
        return false;
    }
    http.addHeader("Accept-Encoding", "identity");

    int code = http.GET();
    if (code != 200) {
        wiki_title = web_tr("Error", "Ошибка", "Помилка", "Fehler");
        wiki_desc  = String("HTTP ") + String(code);
        wiki_text  = web_tr("Try again or tap Random.", "Попробуй ещё раз или Случ.", "Спробуй ще раз або Випадк.", "Nochmal versuchen.");
        http.end();
        client.stop();
        web_tls_busy = false;
        return false;
    }

    String payload = http.getString();
    http.end();
    client.stop();
    web_tls_busy = false;

    String t = "", ex = "";
    web_json_get_str(payload, "title", t, 0, NULL, 300);
    web_json_get_str(payload, "extract", ex, 0, NULL, 8192);

    wiki_title = web_sanitize_utf8(t.length() > 0 ? t : "Wikipedia");
    wiki_desc  = String(lang) + ".wikipedia.org";
    wiki_text  = web_sanitize_utf8(ex.length() > 0 ? ex : web_tr("(No summary)", "(Нет описания)", "(Немає опису)", "(Keine Zusammenfassung)"));
    return true;
}

void load_wiki_app() {
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (wiki_search_mode) {
        create_back_header(app_container, web_tr("Search", "Поиск", "Пошук", "Suche"), [](lv_event_t *e) {
            wiki_search_mode = false;
            wiki_ta = NULL;
            load_wiki_app();
        });

        wiki_ta = lv_textarea_create(app_container);
        lv_obj_set_size(wiki_ta, 224, 34);
        lv_obj_set_pos(wiki_ta, 8, 38);
        lv_textarea_set_one_line(wiki_ta, true);
        lv_textarea_set_placeholder_text(wiki_ta, web_tr("Topic (e.g. ESP32)...", "Запрос (напр. ESP32)...", "Запит (напр. ESP32)...", "Thema (z.B. ESP32)..."));
        lv_textarea_set_text(wiki_ta, wiki_query.c_str());
        lv_obj_set_style_bg_color(wiki_ta, lv_color_hex(web_card_bg()), 0);
        lv_obj_set_style_text_color(wiki_ta, lv_color_hex(web_text_main()), 0);
        lv_obj_set_style_border_color(wiki_ta, lv_color_hex(web_border()), 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 178);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, wiki_ta);
        apply_keyboard_theme(kb);

        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            if (wiki_ta) {
                wiki_query = String(lv_textarea_get_text(wiki_ta));
                wiki_query.trim();
            }
            wiki_search_mode = false;
            wiki_ta = NULL;
            wiki_title = "";
            load_wiki_app();
        }, LV_EVENT_READY, NULL);
        return;
    }

    create_app_header(app_container, "Wikipedia");

    lv_obj_t *btn_s = lv_btn_create(app_container);
    lv_obj_set_size(btn_s, 110, 26);
    lv_obj_set_pos(btn_s, 8, 34);
    lv_obj_set_style_bg_color(btn_s, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(btn_s, 7, 0);
    lv_obj_set_style_shadow_width(btn_s, 0, 0);
    lv_obj_add_event_cb(btn_s, [](lv_event_t *e) {
        wiki_search_mode = true;
        load_wiki_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sl = lv_label_create(btn_s);
    lv_label_set_text_fmt(sl, LV_SYMBOL_EDIT " %s", web_tr("Search", "Поиск", "Пошук", "Suche"));
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(sl);

    lv_obj_t *btn_r = lv_btn_create(app_container);
    lv_obj_set_size(btn_r, 110, 26);
    lv_obj_set_pos(btn_r, 122, 34);
    lv_obj_set_style_bg_color(btn_r, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_radius(btn_r, 7, 0);
    lv_obj_set_style_shadow_width(btn_r, 0, 0);
    lv_obj_add_event_cb(btn_r, [](lv_event_t *e) {
        wiki_query = "";
        wiki_title = "";
        load_wiki_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rl = lv_label_create(btn_r);
    lv_label_set_text_fmt(rl, LV_SYMBOL_SHUFFLE " %s", web_tr("Random", "Случ.", "Випадк.", "Zufall"));
    lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(rl);

    lv_obj_t *box = lv_obj_create(app_container);
    lv_obj_set_size(box, 224, 200);
    lv_obj_set_pos(box, 8, 64);
    lv_obj_set_style_bg_color(box, lv_color_hex(web_card_bg()), 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 8, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 5, 0);

    if (wiki_title.length() == 0) {
        lv_obj_t *ld = lv_label_create(box);
        lv_label_set_text(ld, web_tr("Loading Wikipedia...", "Загрузка Википедии...", "Завантаження Вікіпедії...", "Lade Wikipedia..."));
        lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ld, lv_color_hex(web_text_sub()), 0);
        lv_timer_handler();

        fetch_wiki_article(wiki_query, wiki_query.length() == 0);
        lv_obj_clean(box);
    }

    lv_obj_t *tl = lv_label_create(box);
    lv_label_set_text(tl, wiki_title.c_str());
    lv_label_set_long_mode(tl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(tl, 204);
    lv_obj_set_style_text_font(tl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(tl, lv_color_hex(web_text_main()), 0);

    if (wiki_desc.length() > 0) {
        lv_obj_t *dl = lv_label_create(box);
        lv_label_set_text(dl, wiki_desc.c_str());
        lv_label_set_long_mode(dl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(dl, 204);
        lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(dl, lv_color_hex(0x38BDF8), 0);
    }

    lv_obj_t *bl = lv_label_create(box);
    lv_label_set_text(bl, wiki_text.c_str());
    lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(bl, 204);
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(web_text_sub()), 0);
}

// ============================================================================
// 3. GEMINI AI CHAT (Память диалога + сохранённые темы бесед в LittleFS + SD ключ)
// ============================================================================
#define GEMINI_MAX_MSGS   10
#define GEMINI_MAX_TOPICS 6

struct GeminiMsg {
    bool is_user;
    String text;
};

struct GeminiTopicMeta {
    int id;
    String title;
};

static GeminiMsg gem_msgs[GEMINI_MAX_MSGS];
static int gem_msg_count = 0;
static GeminiTopicMeta gem_topics[GEMINI_MAX_TOPICS];
static int gem_topic_count = 0;
static int gem_cur_topic_id = -1; // -1 = новая беседа
static bool gem_topics_loaded = false;

static String gem_api_key = "";
static bool gem_key_loaded = false;
static int gem_screen_mode = 0; // 0 = chat, 1 = ask, 2 = key, 3 = saved topics
static lv_obj_t *gem_ta = NULL;
static String gem_pending_prompt = "";

void load_gemini_app();

static void gemini_async_refresh_cb(void *) {
    if (gem_screen_active) load_gemini_app();
}

// Вытаскивает чистый ключ Google Gemini (AQ.... или AIza...) из любого текста файла
// (игнорирует UTF-8 BOM от Блокнота, пробелы, переносы, подписи вида KEY=...)
static String gemini_extract_aiza_key(const String &raw, bool allow_generic_token = false) {
    int p = raw.indexOf("AQ.");
    if (p < 0) p = raw.indexOf("AIza");
    if (p >= 0) {
        String k;
        k.reserve(60);
        for (size_t i = (size_t)p; i < raw.length() && k.length() < 96; i++) {
            char c = raw[i];
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') {
                k += c;
            } else {
                break;
            }
        }
        if (k.length() >= 28) return k;
    }
    if (allow_generic_token) {
        // Для специальных файлов (gemini_key.txt / api.txt) берём любой чистый ASCII-токен >= 28 символов
        String cur;
        for (size_t i = 0; i < raw.length(); i++) {
            char c = raw[i];
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') {
                cur += c;
            } else {
                if (cur.length() >= 28 && cur.length() <= 120) return cur;
                cur = "";
            }
        }
        if (cur.length() >= 28 && cur.length() <= 120) return cur;
    }
    return "";
}

static bool gemini_is_valid_key(const String &k) {
    if (k.length() < 28) return false;
    if (k.startsWith("AQ.") || k.startsWith("AIza")) return true;
    for (size_t i = 0; i < k.length(); i++) {
        char c = k[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) {
            return false;
        }
    }
    return true;
}

static bool gemini_try_read_file(fs::FS &fs, const char *path, String &out, bool is_dedicated_key_file = false) {
    File f = fs.open(path, "r");
    if (!f || f.isDirectory()) {
        if (f) f.close();
        return false;
    }
    String s;
    s.reserve(256);
    size_t max_rd = 4096;
    while (f.available() && s.length() < max_rd) {
        s += (char)f.read();
    }
    f.close();
    String k = gemini_extract_aiza_key(s, is_dedicated_key_file);
    if (k.length() >= 28) {
        Serial.printf("[GeminiKey] Found valid key in %s\n", path);
        out = k;
        return true;
    }
    return false;
}

static bool gemini_scan_dir_for_key(fs::FS &fs, const String &dir_path, String &out, int depth = 0) {
    File dir = fs.open(dir_path);
    if (!dir || !dir.isDirectory()) {
        if (dir) dir.close();
        return false;
    }
    String files_to_check[24];
    String dirs_to_check[8];
    int f_cnt = 0, d_cnt = 0;

    File entry = dir.openNextFile();
    while (entry && (f_cnt < 24 || d_cnt < 8)) {
        String raw = String(entry.name());
        int sl = raw.lastIndexOf('/');
        String cname = (sl >= 0) ? raw.substring(sl + 1) : raw;
        bool is_d = entry.isDirectory();
        size_t sz = entry.size();
        entry.close();

        if (cname.length() > 0 && !cname.startsWith(".")) {
            String full = (dir_path == "/") ? ("/" + cname) : (dir_path + "/" + cname);
            if (is_d) {
                if (depth < 1 && d_cnt < 8) dirs_to_check[d_cnt++] = full;
            } else if (sz >= 25 && sz <= 8192 && f_cnt < 24) {
                files_to_check[f_cnt++] = full;
            }
        }
        entry = dir.openNextFile();
    }
    dir.close();

    for (int i = 0; i < f_cnt; i++) {
        if (gemini_try_read_file(fs, files_to_check[i].c_str(), out)) return true;
    }
    for (int i = 0; i < d_cnt; i++) {
        if (gemini_scan_dir_for_key(fs, dirs_to_check[i], out, depth + 1)) return true;
    }
    return false;
}

static void gemini_save_api_key(const String &raw_k) {
    String clean = gemini_extract_aiza_key(raw_k, true);
    if (clean.length() < 28) {
        clean = raw_k;
        clean.trim();
    }
    gem_api_key = clean;
    gem_key_loaded = gemini_is_valid_key(gem_api_key);
    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    wprefs.putString("gemini_key", gem_api_key);
    wprefs.end();
    Serial.printf("[Gemini] Saved API key (len=%u)\n", (unsigned)gem_api_key.length());
}

static bool gem_sd_checked_this_boot = false;

static void gemini_load_api_key() {
    // 1. Всегда перепроверяем NVS (через отдельный wprefs, чтобы НЕ закрывать глобальный prefs темы!)
    Preferences wprefs;
    wprefs.begin("orbital_os", true);
    String saved = wprefs.getString("gemini_key", "");
    wprefs.end();
    String clean_saved = gemini_extract_aiza_key(saved, true);
    if (gemini_is_valid_key(clean_saved)) {
        gem_api_key = clean_saved;
        gem_key_loaded = true;
    } else {
        gem_api_key = "";
        gem_key_loaded = false;
    }

    // Если валидный ключ уже загружен И мы уже проверяли SD-карту после включения — готово
    if (gemini_is_valid_key(gem_api_key) && gem_sd_checked_this_boot) return;

    const char *paths[] = {
        "/gemini_key.txt",
        "/gemini_key.txt.txt",
        "/api.txt",
        "/apikey.txt",
        "/key.txt",
        "/gemini.txt",
        "/gemini_key",
        "/Notes/gemini_key.txt",
        "/GEMINI_KEY.TXT"
    };
    const int PATH_CNT = 9;

    // 2. ПРИОРИТЕТ: Проверяем SD-карту (файл с ключом на SD автоматически обновляет и сохраняет ключ в NVS!)
    if (!sd_mounted) mount_sd_card();
    if (sd_mounted) {
        gem_sd_checked_this_boot = true;
        begin_sd_bus();
        String sd_key = "";
        for (int i = 0; i < PATH_CNT; i++) {
            if (gemini_try_read_file(SD, paths[i], sd_key, true)) break;
        }
        if (sd_key.length() < 28) {
            gemini_scan_dir_for_key(SD, "/", sd_key, 0);
        }
        restore_touch_bus();

        if (gemini_is_valid_key(sd_key)) {
            if (sd_key != gem_api_key) {
                gemini_save_api_key(sd_key);
            } else {
                gem_api_key = sd_key;
                gem_key_loaded = true;
            }
            return;
        }
    }

    // 3. Проверяем внутреннюю память (LittleFS), если на SD ключа нет
    if (!gemini_is_valid_key(gem_api_key)) {
        init_internal_storage();
        if (lfs_mounted) {
            String lfs_key = "";
            for (int i = 0; i < PATH_CNT; i++) {
                if (gemini_try_read_file(LittleFS, paths[i], lfs_key, true)) break;
            }
            if (lfs_key.length() < 28) {
                gemini_scan_dir_for_key(LittleFS, "/", lfs_key, 0);
            }
            if (gemini_is_valid_key(lfs_key)) {
                gemini_save_api_key(lfs_key);
                return;
            }
        }
    }
}

static String gemini_utf8_trunc(String s, size_t max_bytes) {
    s.trim();
    if (s.length() <= max_bytes) return s;
    size_t cut = max_bytes;
    while (cut > 0 && (((uint8_t)s[cut]) & 0xC0) == 0x80) cut--;
    return s.substring(0, cut);
}

static bool gemini_is_err_msg(const String &txt) {
    return txt.startsWith("HTTP ") || txt.startsWith("Gemini HTTP ") ||
           txt.startsWith("Low RAM") || txt.startsWith("HTTP begin") ||
           txt.startsWith("Connect Wi-Fi") || txt.startsWith("Сначала подключи Wi-Fi") ||
           txt.startsWith("Спочатку підключи Wi-Fi") || txt.startsWith("Erst WLAN") ||
           txt.startsWith("No API key") || txt.startsWith("Нет API ключа") ||
           txt.startsWith("Немає API ключа") || txt.startsWith("Kein API-Key") ||
           txt.startsWith("Empty reply") || txt.startsWith("Пустой ответ") ||
           txt.startsWith("Порожня відповідь") || txt.startsWith("Leere Antwort");
}

static void gemini_save_topics_index() {
    init_internal_storage();
    if (!lfs_mounted) return;
    File f = LittleFS.open("/gem_idx.txt", "w");
    if (!f) return;
    for (int i = 0; i < gem_topic_count; i++) {
        String t = gem_topics[i].title;
        t.replace("\r", " ");
        t.replace("\n", " ");
        t.replace("\t", " ");
        f.printf("%d\t%s\n", gem_topics[i].id, t.c_str());
    }
    f.close();
}

static void gemini_save_cur_topic() {
    if (gem_msg_count <= 0) return;
    init_internal_storage();
    if (!lfs_mounted) return;

    int found = -1;
    if (gem_cur_topic_id >= 0) {
        for (int i = 0; i < gem_topic_count; i++) {
            if (gem_topics[i].id == gem_cur_topic_id) { found = i; break; }
        }
    }

    if (found < 0) {
        int slot = -1;
        for (int s = 0; s < GEMINI_MAX_TOPICS; s++) {
            bool used = false;
            for (int i = 0; i < gem_topic_count; i++) {
                if (gem_topics[i].id == s) { used = true; break; }
            }
            if (!used) { slot = s; break; }
        }
        if (slot < 0) {
            slot = gem_topics[GEMINI_MAX_TOPICS - 1].id;
            gem_topic_count = GEMINI_MAX_TOPICS - 1;
        }
        gem_cur_topic_id = slot;
        for (int j = min(gem_topic_count, GEMINI_MAX_TOPICS - 1); j > 0; j--) {
            gem_topics[j] = gem_topics[j - 1];
        }
        if (gem_topic_count < GEMINI_MAX_TOPICS) gem_topic_count++;
        gem_topics[0].id = slot;
        gem_topics[0].title = "Chat";
        for (int m = 0; m < gem_msg_count; m++) {
            if (gem_msgs[m].is_user && gem_msgs[m].text.length() > 0) {
                String tt = gemini_utf8_trunc(web_sanitize_utf8(gem_msgs[m].text), 42);
                if (gem_msgs[m].text.length() > tt.length() && tt.length() > 3) tt += "...";
                gem_topics[0].title = tt;
                break;
            }
        }
    } else if (found > 0) {
        GeminiTopicMeta mv = gem_topics[found];
        for (int j = found; j > 0; j--) gem_topics[j] = gem_topics[j - 1];
        gem_topics[0] = mv;
    }

    gemini_save_topics_index();

    char tpath[24];
    snprintf(tpath, sizeof(tpath), "/gem_t%d.txt", gem_cur_topic_id);
    File f = LittleFS.open(tpath, "w");
    if (!f) return;
    for (int i = 0; i < gem_msg_count; i++) {
        String esc = gem_msgs[i].text;
        esc.replace("\\", "\\\\");
        esc.replace("\n", "\\n");
        esc.replace("\r", "");
        esc.replace("\t", " ");
        f.printf("%d\t%s\n", gem_msgs[i].is_user ? 1 : 0, esc.c_str());
    }
    f.close();
}

static bool gemini_load_topic_msgs(int slot_id) {
    init_internal_storage();
    if (!lfs_mounted || slot_id < 0 || slot_id >= GEMINI_MAX_TOPICS) return false;
    char tpath[24];
    snprintf(tpath, sizeof(tpath), "/gem_t%d.txt", slot_id);
    gem_msg_count = 0;
    gem_cur_topic_id = slot_id;
    if (!LittleFS.exists(tpath)) return false;

    File f = LittleFS.open(tpath, "r");
    if (!f) return false;
    while (f.available() && gem_msg_count < GEMINI_MAX_MSGS) {
        String line = f.readStringUntil('\n');
        line.replace("\r", "");
        int t1 = line.indexOf('\t');
        if (t1 > 0) {
            bool is_u = (line.substring(0, t1).toInt() != 0);
            String raw = line.substring(t1 + 1);
            String unesc;
            unesc.reserve(raw.length());
            for (size_t k = 0; k < raw.length(); k++) {
                if (raw[k] == '\\' && k + 1 < raw.length()) {
                    char nx = raw[++k];
                    if (nx == 'n') unesc += '\n';
                    else if (nx == '\\') unesc += '\\';
                    else unesc += nx;
                } else {
                    unesc += raw[k];
                }
            }
            if (unesc.length() > 0) {
                gem_msgs[gem_msg_count].is_user = is_u;
                gem_msgs[gem_msg_count].text = web_sanitize_utf8(unesc);
                gem_msg_count++;
            }
        }
    }
    f.close();
    return (gem_msg_count > 0);
}

static void gemini_load_topics_once() {
    if (gem_topics_loaded) return;
    gem_topics_loaded = true;
    init_internal_storage();
    if (!lfs_mounted || !LittleFS.exists("/gem_idx.txt")) return;

    File f = LittleFS.open("/gem_idx.txt", "r");
    if (!f) return;
    gem_topic_count = 0;
    while (f.available() && gem_topic_count < GEMINI_MAX_TOPICS) {
        String line = f.readStringUntil('\n');
        line.replace("\r", "");
        int t1 = line.indexOf('\t');
        if (t1 > 0) {
            int sid = line.substring(0, t1).toInt();
            String ttl = web_sanitize_utf8(line.substring(t1 + 1));
            ttl.trim();
            if (sid >= 0 && sid < GEMINI_MAX_TOPICS && ttl.length() > 0) {
                gem_topics[gem_topic_count].id = sid;
                gem_topics[gem_topic_count].title = ttl;
                gem_topic_count++;
            }
        }
    }
    f.close();

    if (gem_topic_count > 0 && gem_msg_count == 0 && gem_cur_topic_id < 0) {
        gemini_load_topic_msgs(gem_topics[0].id);
    }
}

static void gemini_delete_topic(int idx) {
    if (idx < 0 || idx >= gem_topic_count) return;
    int del_id = gem_topics[idx].id;
    init_internal_storage();
    if (lfs_mounted) {
        char tpath[24];
        snprintf(tpath, sizeof(tpath), "/gem_t%d.txt", del_id);
        if (LittleFS.exists(tpath)) LittleFS.remove(tpath);
    }
    for (int i = idx + 1; i < gem_topic_count; i++) gem_topics[i - 1] = gem_topics[i];
    gem_topic_count--;
    gemini_save_topics_index();
    if (gem_cur_topic_id == del_id) {
        gem_cur_topic_id = -1;
        gem_msg_count = 0;
    }
}

static void gemini_push_msg(bool is_user, const String &txt) {
    if (gem_msg_count >= GEMINI_MAX_MSGS) {
        for (int i = 1; i < GEMINI_MAX_MSGS; i++) gem_msgs[i - 1] = gem_msgs[i];
        gem_msg_count = GEMINI_MAX_MSGS - 1;
    }
    String clean = web_sanitize_utf8(txt);
    gem_msgs[gem_msg_count].is_user = is_user;
    gem_msgs[gem_msg_count].text = clean;
    gem_msg_count++;
    if (is_user || !gemini_is_err_msg(clean)) {
        gemini_save_cur_topic();
    }
}

// Извлекает все видимые части ответа из candidates[0].content.parts,
// пропуская внутренние блоки размышлений ("thought": true) и склеивая части без обрезки!
static String gemini_parse_full_answer(const String &resp) {
    int cand_pos = resp.indexOf("\"candidates\"");
    if (cand_pos < 0) cand_pos = 0;
    int parts_pos = resp.indexOf("\"parts\"", cand_pos);
    int search_pos = (parts_pos >= 0) ? parts_pos : cand_pos;
    int stop_pos = resp.indexOf("\"usageMetadata\"", search_pos);
    if (stop_pos < 0) stop_pos = resp.length();

    String full_ans = "";
    while (search_pos < stop_pos) {
        int tkey = resp.indexOf("\"text\"", search_pos);
        if (tkey < 0 || tkey >= stop_pos) break;

        int chk_from = max(cand_pos, tkey - 60);
        String before_seg = resp.substring(chk_from, tkey);
        bool is_thought = (before_seg.indexOf("\"thought\":true") >= 0 ||
                           before_seg.indexOf("\"thought\": true") >= 0);

        String seg = "";
        int next_pos = tkey + 6;
        if (web_json_get_str(resp, "text", seg, tkey, &next_pos, 8192)) {
            int chk_to = min((int)resp.length(), next_pos + 45);
            String after_seg = resp.substring(next_pos, chk_to);
            if (after_seg.indexOf("\"thought\":true") >= 0 ||
                after_seg.indexOf("\"thought\": true") >= 0) {
                is_thought = true;
            }
            if (!is_thought && seg.length() > 0) {
                full_ans += seg;
            }
        }
        if (next_pos <= search_pos) search_pos = tkey + 6;
        else search_pos = next_pos;
    }
    return full_ans;
}

static String gemini_build_request_body(const String &prompt, bool use_history) {
    const char *lang_hint = "Reply in English.";
    if (current_lang == 1) lang_hint = "Reply in Russian.";
    else if (current_lang == 2) lang_hint = "Reply in Ukrainian.";
    else if (current_lang == 3) lang_hint = "Reply in German.";

    String sys_txt = String("You are Gemini AI running natively on LymoPhone Proto-1 (OrbitalOS on ESP32). ") +
                     lang_hint +
                     " Remember the conversation history and current topic to give coherent follow-ups. Keep your answer clear and complete (around 60-140 words), ALWAYS finish every sentence to the end, plain text only, no markdown, no emojis.";

    String body = String("{\"systemInstruction\":{\"parts\":[{\"text\":\"") + web_escape_json(sys_txt) + "\"}]},\"contents\":[";

    bool turn_is_user[GEMINI_MAX_MSGS];
    String turn_text[GEMINI_MAX_MSGS];
    int turn_cnt = 0;

    if (use_history && gem_msg_count > 0) {
        for (int i = 0; i < gem_msg_count; i++) {
            const String &mt = gem_msgs[i].text;
            bool u = gem_msgs[i].is_user;
            if (mt.length() == 0) continue;
            if (!u && gemini_is_err_msg(mt)) continue;
            if (turn_cnt == 0 && !u) continue;
            if (turn_cnt > 0 && turn_is_user[turn_cnt - 1] == u) {
                turn_text[turn_cnt - 1] += String("\n") + mt;
            } else if (turn_cnt < GEMINI_MAX_MSGS) {
                turn_is_user[turn_cnt] = u;
                turn_text[turn_cnt] = mt;
                turn_cnt++;
            }
        }
    }

    if (turn_cnt == 0 || !turn_is_user[turn_cnt - 1]) {
        if (turn_cnt >= GEMINI_MAX_MSGS) {
            for (int i = 1; i < GEMINI_MAX_MSGS; i++) {
                turn_is_user[i - 1] = turn_is_user[i];
                turn_text[i - 1] = turn_text[i];
            }
            turn_cnt = GEMINI_MAX_MSGS - 1;
        }
        turn_is_user[turn_cnt] = true;
        turn_text[turn_cnt] = prompt;
        turn_cnt++;
    }

    // Ограничиваем общий объём истории до ~3600 байт с конца, сохраняя первый user-ход с конца
    int start_idx = turn_cnt - 1;
    size_t acc_len = turn_text[start_idx].length();
    for (int i = turn_cnt - 2; i >= 0; i--) {
        if (acc_len + turn_text[i].length() > 3600) break;
        acc_len += turn_text[i].length();
        start_idx = i;
    }
    while (start_idx < turn_cnt - 1 && !turn_is_user[start_idx]) start_idx++;

    bool first_item = true;
    for (int i = start_idx; i < turn_cnt; i++) {
        if (!first_item) body += ",";
        first_item = false;
        body += String("{\"role\":\"") + (turn_is_user[i] ? "user" : "model") +
                "\",\"parts\":[{\"text\":\"" + web_escape_json(turn_text[i]) + "\"}]}";
    }
    body += "],\"generationConfig\":{\"maxOutputTokens\":4096}}";
    return body;
}

static String gemini_post_body(const String &body) {
    if (WiFi.status() != WL_CONNECTED) {
        return web_tr("Connect Wi-Fi first!", "Сначала подключи Wi-Fi!", "Спочатку підключи Wi-Fi!", "Erst WLAN verbinden!");
    }
    if (!gemini_is_valid_key(gem_api_key)) {
        return web_tr("No API key! Tap SET KEY or put it on SD.",
                      "Нет API ключа! Нажми SET KEY или закинь на SD.",
                      "Немає API ключа! Натисни SET KEY або на SD.",
                      "Kein API-Key! Tippe SET KEY oder auf SD.");
    }

    static const char *GEM_MODELS[] = {
        "gemini-3.5-flash-lite",
        "gemini-flash-lite-latest",
        "gemini-flash-latest",
        "gemini-3.8-flash"
    };
    static const int GEM_MODEL_COUNT = 4;
    static int gem_active_model = 0;
    static int gem_route = 0; // 0=Google direct, 1=Cloudflare Worker, 2=Render Bridge

    unsigned long t_wait = millis();
    while (web_tls_busy && millis() - t_wait < 4000) delay(25);
    web_tls_busy = true;
    WiFi.setSleep(false);
    int code = 0;
    String resp = "";
    int route_switches = 0;
    for (int attempt = 0; attempt < GEM_MODEL_COUNT; attempt++) {
        resp = "";
        int idx = (gem_active_model + attempt) % GEM_MODEL_COUNT;

        WiFiClientSecure *client = new WiFiClientSecure();
        if (!client) {
            web_tls_busy = false;
            return "Low RAM for TLS";
        }
        client->setInsecure();
        client->setHandshakeTimeout(gem_route == 2 ? 15 : 12);
        client->setTimeout(gem_route == 2 ? 30 : 25);

        Serial.printf("[Gemini] try=%s route=%d heap=%u blk=%u\n",
                      GEM_MODELS[idx],
                      gem_route,
                      (unsigned)ESP.getFreeHeap(),
                      (unsigned)ESP.getMaxAllocHeap());

        {
            HTTPClient http;
            http.useHTTP10(true);
            http.setReuse(false);
            http.setTimeout(gem_route == 2 ? 30000 : 25000);
            http.setUserAgent("OrbitalOS-ESP32/2.0");

            const char *gem_host = (gem_route == 2)
                ? "https://lymophone-tg-bridge.onrender.com/gemini"
                : ((gem_route == 1)
                    ? "https://lymo-gemini-proxy.zatsm1kaa.workers.dev"
                    : "https://generativelanguage.googleapis.com");
            String url = String(gem_host) + "/v1beta/models/" +
                         GEM_MODELS[idx] + ":generateContent?key=" + gem_api_key;
            if (!http.begin(*client, url)) {
                client->stop();
                delete client;
                web_tls_busy = false;
                return "HTTP begin failed";
            }
            http.addHeader("Content-Type", "application/json");
            http.addHeader("x-goog-api-key", gem_api_key);

            code = http.POST(body);
            if (code > 0) {
                resp = http.getString();
            }
            http.end();
        }
        client->stop();
        delete client;

        Serial.printf("[Gemini] code=%d len=%u\n", code, (unsigned)resp.length());

        if (code == 200) {
            gem_active_model = idx;
            break;
        }
        if (gem_route < 2 && route_switches < 2 &&
            (code < 0 || ((code == 400 || code == 403) && resp.indexOf("location") >= 0))) {
            gem_route++;
            route_switches++;
            Serial.printf("[Gemini] switching fallback route -> %d\n", gem_route);
            attempt--;
            delay(150);
            continue;
        }
        if (code < 0) {
            delay(350);
            continue;
        }
        if (code != 404 && code != 400 && code != 503 && code != 429) break;
        delay(250);
    }
    web_tls_busy = false;

    if (code != 200) {
        String err_msg = "";
        web_json_get_str(resp, "message", err_msg, 0, NULL, 220);
        if (err_msg.length() > 0) return String("HTTP ") + String(code) + ": " + web_sanitize_utf8(err_msg);
        return String("Gemini HTTP ") + String(code);
    }

    String ans = gemini_parse_full_answer(resp);
    if (ans.length() == 0) {
        return web_tr("Empty reply from Gemini.", "Пустой ответ от Gemini.", "Порожня відповідь Gemini.", "Leere Antwort von Gemini.");
    }
    ans.replace("**", "");
    ans.replace("##", "");
    ans = web_sanitize_utf8(ans);
    ans.trim();
    return ans;
}

static String gemini_ask_api(const String &prompt) {
    return gemini_post_body(gemini_build_request_body(prompt, false));
}

// --- Фоновая задача на Core 0 + плавная анимация "Думаю..." в чате ---
static volatile bool gem_bg_running = false;
static volatile bool gem_bg_done = false;
static String gem_bg_body = "";
static String gem_bg_result = "";
static lv_timer_t *gem_think_timer = NULL;
static uint8_t gem_think_dots = 0;

static const char* gemini_thinking_frame(uint8_t step) {
    uint8_t d = step % 3;
    if (current_lang == 1) {
        return (d == 0) ? "Думаю." : ((d == 1) ? "Думаю.." : "Думаю...");
    } else if (current_lang == 2) {
        return (d == 0) ? "Думаю." : ((d == 1) ? "Думаю.." : "Думаю...");
    } else if (current_lang == 3) {
        return (d == 0) ? "Denke." : ((d == 1) ? "Denke.." : "Denke...");
    }
    return (d == 0) ? "Thinking." : ((d == 1) ? "Thinking.." : "Thinking...");
}

static void gemini_bg_task(void *param) {
    String res = gemini_post_body(gem_bg_body);
    gem_bg_result = res;
    gem_bg_done = true;
    gem_bg_running = false;
    vTaskDelete(NULL);
}

static void gemini_think_timer_cb(lv_timer_t *t) {
    if (gem_bg_done) {
        gem_bg_done = false;
        gemini_push_msg(false, gem_bg_result);
        gem_thinking_lbl = NULL;
        if (gem_think_timer) {
            lv_timer_del(gem_think_timer);
            gem_think_timer = NULL;
        }
        if (gem_screen_active && gem_screen_mode == 0) {
            load_gemini_app();
        }
        return;
    }
    if (gem_bg_running && gem_screen_active && gem_thinking_lbl) {
        gem_think_dots = (gem_think_dots + 1) % 3;
        lv_label_set_text(gem_thinking_lbl, gemini_thinking_frame(gem_think_dots));
    }
}

static void gemini_start_async_request(const String &prompt) {
    if (gem_bg_running) return;
    gemini_load_api_key();
    // Собираем JSON с историей строго на Core 1 до запуска фоновой задачи!
    gem_bg_body = gemini_build_request_body(prompt, true);
    gem_bg_result = "";
    gem_bg_done = false;
    gem_bg_running = true;
    gem_think_dots = 0;

    if (!gem_think_timer) {
        gem_think_timer = lv_timer_create(gemini_think_timer_cb, 380, NULL);
    }
    if (xTaskCreatePinnedToCore(gemini_bg_task, "gem_https", 10240, NULL, 1, NULL, 0) != pdPASS) {
        gem_bg_running = false;
        gem_bg_result = gemini_post_body(gem_bg_body);
        gem_bg_done = true;
    }
}

static void gemini_sparkle_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
    if (!obj || !draw_ctx) return;

    uintptr_t ucol = (uintptr_t)lv_event_get_user_data(e);
    uint32_t main_col = (ucol != 0) ? (uint32_t)ucol : (light_ui_mode ? 0x1A73E8u : 0x60A5FAu);
    uint32_t core_col = (ucol == 0xFFFFFFu) ? 0xE0F2FEu : (light_ui_mode ? 0x38BDF8u : 0xA855F7u);

    int w = lv_area_get_width(&obj->coords);
    int h = lv_area_get_height(&obj->coords);
    int x1 = obj->coords.x1;
    int y1 = obj->coords.y1;
    int x2 = obj->coords.x2;
    int y2 = obj->coords.y2;
    int cx = x1 + w / 2;
    int cy = y1 + h / 2;
    int d = max(2, w / 5);

    lv_draw_rect_dsc_t d_main;
    lv_draw_rect_dsc_init(&d_main);
    d_main.bg_color = lv_color_hex(main_col);
    d_main.bg_opa = LV_OPA_COVER;

    lv_point_t v_pts[4] = {
        { (lv_coord_t)cx, (lv_coord_t)y1 },
        { (lv_coord_t)(cx + d), (lv_coord_t)cy },
        { (lv_coord_t)cx, (lv_coord_t)y2 },
        { (lv_coord_t)(cx - d), (lv_coord_t)cy }
    };
    lv_draw_polygon(draw_ctx, &d_main, v_pts, 4);

    lv_point_t h_pts[4] = {
        { (lv_coord_t)cx, (lv_coord_t)(cy - d) },
        { (lv_coord_t)x2, (lv_coord_t)cy },
        { (lv_coord_t)cx, (lv_coord_t)(cy + d) },
        { (lv_coord_t)x1, (lv_coord_t)cy }
    };
    lv_draw_polygon(draw_ctx, &d_main, h_pts, 4);

    if (w >= 16) {
        int c2 = max(2, w / 7);
        lv_draw_rect_dsc_t d_core;
        lv_draw_rect_dsc_init(&d_core);
        d_core.bg_color = lv_color_hex(core_col);
        d_core.bg_opa = LV_OPA_COVER;
        lv_point_t c_pts[4] = {
            { (lv_coord_t)cx, (lv_coord_t)(cy - c2) },
            { (lv_coord_t)(cx + c2), (lv_coord_t)cy },
            { (lv_coord_t)cx, (lv_coord_t)(cy + c2) },
            { (lv_coord_t)(cx - c2), (lv_coord_t)cy }
        };
        lv_draw_polygon(draw_ctx, &d_core, c_pts, 4);
    }
}

void load_gemini_app() {
    if (!gem_bg_running) {
        gemini_load_api_key();
        gemini_load_topics_once();
    }
    clear_app_container();
    gem_screen_active = true;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    uint32_t gem_bg       = light_ui_mode ? 0xFFFFFF : 0x131314;
    uint32_t gem_surf     = light_ui_mode ? 0xF0F4F9 : 0x1E1F20;
    uint32_t gem_user_bub = light_ui_mode ? 0xE9EEF6 : 0x282A2C;
    uint32_t gem_bdr      = light_ui_mode ? 0xDCE2EA : 0x333537;
    uint32_t gem_txt      = light_ui_mode ? 0x1F1F1F : 0xE3E3E3;
    uint32_t gem_sub      = light_ui_mode ? 0x5F6368 : 0x9AA0A6;
    uint32_t gem_accent   = light_ui_mode ? 0x1A73E8 : 0x8AB4F8;

    lv_obj_t *bg_root = lv_obj_create(app_container);
    lv_obj_set_size(bg_root, 240, 270);
    lv_obj_set_pos(bg_root, 0, 0);
    lv_obj_set_style_bg_color(bg_root, lv_color_hex(gem_bg), 0);
    lv_obj_set_style_border_width(bg_root, 0, 0);
    lv_obj_set_style_radius(bg_root, 0, 0);
    lv_obj_set_style_pad_all(bg_root, 0, 0);
    lv_obj_clear_flag(bg_root, LV_OBJ_FLAG_SCROLLABLE);

    if (gem_screen_mode == 1 || gem_screen_mode == 2) {
        bool is_key = (gem_screen_mode == 2);
        create_back_header(app_container,
                           is_key ? "Gemini Key" : web_tr("Ask Gemini", "Спроси Gemini", "Запитай Gemini", "Gemini fragen"),
                           [](lv_event_t *e) {
                               gem_screen_mode = 0;
                               gem_ta = NULL;
                               load_gemini_app();
                           });

        if (is_key) {
            // Кнопка принудительного чтения ключа с SD-карты + сохранения в NVS
            lv_obj_t *btn_sd = lv_btn_create(app_container);
            lv_obj_set_size(btn_sd, 74, 22);
            lv_obj_set_pos(btn_sd, 158, 5);
            lv_obj_set_style_bg_color(btn_sd, lv_color_hex(0x1A73E8), 0);
            lv_obj_set_style_radius(btn_sd, 11, 0);
            lv_obj_set_style_shadow_width(btn_sd, 0, 0);
            lv_obj_add_event_cb(btn_sd, [](lv_event_t *e) {
                sd_mounted = false;
                gem_sd_checked_this_boot = false;
                gemini_load_api_key();
                gem_screen_mode = 0;
                gem_ta = NULL;
                load_gemini_app();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *sdl = lv_label_create(btn_sd);
            lv_label_set_text(sdl, LV_SYMBOL_SD_CARD " SD->Save");
            lv_obj_set_style_text_font(sdl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(sdl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(sdl);
        }

        gem_ta = lv_textarea_create(app_container);
        lv_obj_set_size(gem_ta, 224, 42);
        lv_obj_set_pos(gem_ta, 8, 36);
        lv_textarea_set_one_line(gem_ta, true);
        lv_textarea_set_text(gem_ta, "");
        lv_textarea_set_placeholder_text(gem_ta,
            is_key
                ? (gemini_is_valid_key(gem_api_key) ? "Saved! Enter new or tap SD..." : "AIzaSy... or tap SD->Save")
                : web_tr("Ask Gemini...", "Спроси Gemini...", "Запитай Gemini...", "Gemini fragen..."));
        lv_obj_set_style_bg_color(gem_ta, lv_color_hex(gem_surf), 0);
        lv_obj_set_style_text_color(gem_ta, lv_color_hex(gem_txt), 0);
        lv_obj_set_style_border_color(gem_ta, lv_color_hex(gem_accent), 0);
        lv_obj_set_style_radius(gem_ta, 12, 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 174);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, gem_ta);
        apply_keyboard_theme(kb);
        if (is_key) {
            lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
        }

        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            String val = gem_ta ? String(lv_textarea_get_text(gem_ta)) : "";
            val.trim();
            int prev_mode = gem_screen_mode;
            gem_screen_mode = 0;
            gem_ta = NULL;
            if (prev_mode == 2) {
                if (val.length() >= 10) gemini_save_api_key(val);
            } else if (val.length() > 0) {
                gem_pending_prompt = val;
            }
            load_gemini_app();
        }, LV_EVENT_READY, NULL);
        return;
    }

    // 0. Экран сохранённых тем бесед Gemini
    if (gem_screen_mode == 3) {
        create_back_header(app_container, web_tr("Topics", "Темы бесед", "Теми розмов", "Themen"), [](lv_event_t *e) {
            gem_screen_mode = 0;
            load_gemini_app();
        });

        lv_obj_t *b_nw = lv_btn_create(app_container);
        lv_obj_set_size(b_nw, 68, 22);
        lv_obj_set_pos(b_nw, 164, 5);
        lv_obj_set_style_bg_color(b_nw, lv_color_hex(0x1A73E8), 0);
        lv_obj_set_style_radius(b_nw, 8, 0);
        lv_obj_set_style_shadow_width(b_nw, 0, 0);
        lv_obj_add_event_cb(b_nw, [](lv_event_t *e) {
            if (gem_bg_running) return;
            gem_cur_topic_id = -1;
            gem_msg_count = 0;
            gem_screen_mode = 0;
            lv_async_call(gemini_async_refresh_cb, NULL);
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *nwl = lv_label_create(b_nw);
        lv_label_set_text_fmt(nwl, LV_SYMBOL_PLUS " %s", web_tr("New", "Новый", "Новий", "Neu"));
        lv_obj_set_style_text_font(nwl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(nwl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(nwl);

        lv_obj_t *tlist = lv_obj_create(app_container);
        lv_obj_set_size(tlist, 224, 228);
        lv_obj_set_pos(tlist, 8, 36);
        lv_obj_set_style_bg_color(tlist, lv_color_hex(gem_surf), 0);
        lv_obj_set_style_border_width(tlist, 0, 0);
        lv_obj_set_style_radius(tlist, 10, 0);
        lv_obj_set_style_pad_all(tlist, 6, 0);
        lv_obj_set_style_pad_row(tlist, 6, 0);
        lv_obj_set_flex_flow(tlist, LV_FLEX_FLOW_COLUMN);

        if (gem_topic_count == 0) {
            lv_obj_t *em = lv_label_create(tlist);
            lv_label_set_text(em, web_tr("No saved topics yet.\nStart chatting!", "История бесед пуста.\nНачни новый диалог!", "Історія тем порожня.\nПочни новий чат!", "Keine Themen gespeichert."));
            lv_label_set_long_mode(em, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(em, 206);
            lv_obj_set_style_text_font(em, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(em, lv_color_hex(gem_sub), 0);
            return;
        }

        for (int i = 0; i < gem_topic_count; i++) {
            bool is_cur = (gem_topics[i].id == gem_cur_topic_id);
            lv_obj_t *trow = lv_obj_create(tlist);
            lv_obj_set_size(trow, 210, 42);
            lv_obj_set_style_bg_color(trow, lv_color_hex(gem_user_bub), 0);
            lv_obj_set_style_border_color(trow, lv_color_hex(is_cur ? gem_accent : gem_bdr), 0);
            lv_obj_set_style_border_width(trow, 1, 0);
            lv_obj_set_style_radius(trow, 9, 0);
            lv_obj_set_style_pad_all(trow, 0, 0);
            lv_obj_clear_flag(trow, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *op_b = lv_btn_create(trow);
            lv_obj_set_size(op_b, 174, 40);
            lv_obj_align(op_b, LV_ALIGN_LEFT_MID, 0, 0);
            lv_obj_set_style_bg_opa(op_b, LV_OPA_TRANSP, 0);
            lv_obj_set_style_shadow_width(op_b, 0, 0);
            lv_obj_set_style_pad_left(op_b, 8, 0);
            lv_obj_set_style_pad_right(op_b, 4, 0);
            lv_obj_add_event_cb(op_b, [](lv_event_t *e) {
                if (gem_bg_running) return;
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                if (idx >= 0 && idx < gem_topic_count) {
                    gemini_load_topic_msgs(gem_topics[idx].id);
                    gem_screen_mode = 0;
                    lv_async_call(gemini_async_refresh_cb, NULL);
                }
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

            lv_obj_t *tl = lv_label_create(op_b);
            lv_label_set_text_fmt(tl, "%s %s", is_cur ? ">" : LV_SYMBOL_EDIT, gem_topics[i].title.c_str());
            lv_label_set_long_mode(tl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(tl, 160);
            lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(tl, lv_color_hex(is_cur ? gem_accent : gem_txt), 0);
            lv_obj_align(tl, LV_ALIGN_LEFT_MID, 0, 0);

            lv_obj_t *del_b = lv_btn_create(trow);
            lv_obj_set_size(del_b, 26, 28);
            lv_obj_align(del_b, LV_ALIGN_RIGHT_MID, -6, 0);
            lv_obj_set_style_bg_color(del_b, lv_color_hex(0xB91C1C), 0);
            lv_obj_set_style_radius(del_b, 6, 0);
            lv_obj_set_style_shadow_width(del_b, 0, 0);
            lv_obj_add_event_cb(del_b, [](lv_event_t *e) {
                if (gem_bg_running) return;
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                gemini_delete_topic(idx);
                lv_async_call(gemini_async_refresh_cb, NULL);
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            lv_obj_t *dl = lv_label_create(del_b);
            lv_label_set_text(dl, LV_SYMBOL_TRASH);
            lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(dl);
        }
        return;
    }

    // 1. Шапка Gemini: [⚙*]  Gemini  [Flash]    [Темы]  [+]
    lv_obj_t *hdr = lv_obj_create(bg_root);
    lv_obj_set_size(hdr, 240, 32);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_style_bg_color(hdr, lv_color_hex(gem_bg), 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *btn_cfg = lv_btn_create(hdr);
    lv_obj_set_size(btn_cfg, 28, 28);
    lv_obj_set_pos(btn_cfg, 4, 2);
    lv_obj_set_style_bg_opa(btn_cfg, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(btn_cfg, 0, 0);
    lv_obj_add_event_cb(btn_cfg, [](lv_event_t *e) {
        gem_screen_mode = 2;
        load_gemini_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cfl = lv_label_create(btn_cfg);
    lv_label_set_text(cfl, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(cfl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(cfl, lv_color_hex(gem_sub), 0);
    lv_obj_center(cfl);

    lv_obj_t *kdot = lv_obj_create(btn_cfg);
    lv_obj_set_size(kdot, 6, 6);
    lv_obj_set_pos(kdot, 19, 3);
    lv_obj_set_style_bg_color(kdot, lv_color_hex(gemini_is_valid_key(gem_api_key) ? 0x22C55E : 0xF59E0B), 0);
    lv_obj_set_style_border_width(kdot, 0, 0);
    lv_obj_set_style_radius(kdot, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(kdot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *gtitle = lv_label_create(hdr);
    lv_label_set_text(gtitle, "Gemini");
    lv_obj_set_style_text_font(gtitle, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(gtitle, lv_color_hex(gem_txt), 0);
    lv_obj_set_pos(gtitle, 34, 6);

    lv_obj_t *mpill = lv_obj_create(hdr);
    lv_obj_set_size(mpill, 52, 18);
    lv_obj_set_pos(mpill, 98, 7);
    lv_obj_set_style_bg_color(mpill, lv_color_hex(gem_surf), 0);
    lv_obj_set_style_border_color(mpill, lv_color_hex(gem_bdr), 0);
    lv_obj_set_style_border_width(mpill, 1, 0);
    lv_obj_set_style_radius(mpill, 9, 0);
    lv_obj_set_style_pad_all(mpill, 0, 0);
    lv_obj_clear_flag(mpill, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *mpl = lv_label_create(mpill);
    lv_label_set_text(mpl, "Flash");
    lv_obj_set_style_text_font(mpl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(mpl, lv_color_hex(gem_accent), 0);
    lv_obj_center(mpl);

    // Кнопка списка сохранённых тем разговоров
    lv_obj_t *btn_hist = lv_btn_create(hdr);
    lv_obj_set_size(btn_hist, 26, 26);
    lv_obj_set_pos(btn_hist, 178, 3);
    lv_obj_set_style_bg_color(btn_hist, lv_color_hex(gem_surf), 0);
    lv_obj_set_style_border_color(btn_hist, lv_color_hex(gem_topic_count > 0 ? gem_accent : gem_bdr), 0);
    lv_obj_set_style_border_width(btn_hist, 1, 0);
    lv_obj_set_style_radius(btn_hist, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(btn_hist, 0, 0);
    lv_obj_add_event_cb(btn_hist, [](lv_event_t *e) {
        if (gem_bg_running) return;
        gem_screen_mode = 3;
        load_gemini_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *hsl = lv_label_create(btn_hist);
    lv_label_set_text(hsl, LV_SYMBOL_LIST);
    lv_obj_set_style_text_font(hsl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(hsl, lv_color_hex(gem_txt), 0);
    lv_obj_center(hsl);

    lv_obj_t *btn_new = lv_btn_create(hdr);
    lv_obj_set_size(btn_new, 26, 26);
    lv_obj_set_pos(btn_new, 208, 3);
    lv_obj_set_style_bg_color(btn_new, lv_color_hex(gem_surf), 0);
    lv_obj_set_style_border_color(btn_new, lv_color_hex(gem_bdr), 0);
    lv_obj_set_style_border_width(btn_new, 1, 0);
    lv_obj_set_style_radius(btn_new, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(btn_new, 0, 0);
    lv_obj_add_event_cb(btn_new, [](lv_event_t *e) {
        if (gem_bg_running) return;
        gem_cur_topic_id = -1;
        gem_msg_count = 0;
        gem_screen_mode = 0;
        load_gemini_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *nwl = lv_label_create(btn_new);
    lv_label_set_text(nwl, LV_SYMBOL_PLUS);
    lv_obj_set_style_text_font(nwl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(nwl, lv_color_hex(gem_txt), 0);
    lv_obj_center(nwl);

    // 2. Прокручиваемая лента (экран приветствия ИЛИ чистая лента диалога)
    lv_obj_t *chat = lv_obj_create(bg_root);
    lv_obj_set_size(chat, 240, 194);
    lv_obj_set_pos(chat, 0, 32);
    lv_obj_set_style_bg_opa(chat, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chat, 0, 0);
    lv_obj_set_style_radius(chat, 0, 0);
    lv_obj_set_style_pad_top(chat, 4, 0);
    lv_obj_set_style_pad_bottom(chat, 6, 0);
    lv_obj_set_style_pad_left(chat, 10, 0);
    lv_obj_set_style_pad_right(chat, 10, 0);
    lv_obj_set_style_pad_row(chat, 8, 0);
    lv_obj_set_flex_flow(chat, LV_FLEX_FLOW_COLUMN);

    if (gem_pending_prompt.length() > 0 && !gem_bg_running) {
        String q = gem_pending_prompt;
        gem_pending_prompt = "";
        gemini_push_msg(true, q);
        gemini_start_async_request(q);
    }

    if (gem_msg_count == 0 && !gem_bg_running) {
        // Экран приветствия мобильного Gemini: звезда + цветной заголовок + быстрые чипы!
        lv_obj_t *sp_big = lv_obj_create(chat);
        lv_obj_set_size(sp_big, 28, 28);
        lv_obj_set_style_bg_opa(sp_big, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(sp_big, 0, 0);
        lv_obj_set_style_pad_all(sp_big, 0, 0);
        lv_obj_clear_flag(sp_big, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(sp_big, gemini_sparkle_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

        lv_obj_t *hi1 = lv_label_create(chat);
        lv_label_set_text(hi1, web_tr("Hello!", "Привет!", "Привіт!", "Hallo!"));
        lv_obj_set_style_text_font(hi1, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(hi1, lv_color_hex(light_ui_mode ? 0x1A73E8 : 0x4E8FF7), 0);

        lv_obj_t *hi2 = lv_label_create(chat);
        lv_label_set_text(hi2, web_tr("How can I help?", "Чем я могу помочь?", "Чим можу допомогти?", "Wie kann ich helfen?"));
        lv_label_set_long_mode(hi2, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(hi2, 218);
        lv_obj_set_style_text_font(hi2, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(hi2, lv_color_hex(gem_sub), 0);

        if (!gemini_is_valid_key(gem_api_key)) {
            lv_obj_t *kcard = lv_obj_create(chat);
            lv_obj_set_width(kcard, 218);
            lv_obj_set_height(kcard, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(kcard, lv_color_hex(gem_surf), 0);
            lv_obj_set_style_border_color(kcard, lv_color_hex(0xF59E0B), 0);
            lv_obj_set_style_border_width(kcard, 1, 0);
            lv_obj_set_style_radius(kcard, 12, 0);
            lv_obj_set_style_pad_all(kcard, 8, 0);
            lv_obj_set_style_pad_row(kcard, 6, 0);
            lv_obj_set_flex_flow(kcard, LV_FLEX_FLOW_COLUMN);
            lv_obj_clear_flag(kcard, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *kt = lv_label_create(kcard);
            lv_label_set_text(kt, web_tr(
                "Add a free API key from aistudio.google.com/apikey or save /gemini_key.txt to SD.",
                "Добавь бесплатный ключ с aistudio.google.com/apikey или сохрани /gemini_key.txt на SD.",
                "Додай безкоштовний ключ з aistudio.google.com/apikey або на SD.",
                "Fuege einen API-Key von aistudio.google.com/apikey hinzu."
            ));
            lv_label_set_long_mode(kt, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(kt, 200);
            lv_obj_set_style_text_font(kt, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(kt, lv_color_hex(gem_txt), 0);

            lv_obj_t *kb_set = lv_btn_create(kcard);
            lv_obj_set_size(kb_set, 128, 26);
            lv_obj_set_style_bg_color(kb_set, lv_color_hex(0x1A73E8), 0);
            lv_obj_set_style_radius(kb_set, 13, 0);
            lv_obj_set_style_shadow_width(kb_set, 0, 0);
            lv_obj_add_event_cb(kb_set, [](lv_event_t *e) {
                gem_screen_mode = 2;
                load_gemini_app();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *kbl = lv_label_create(kb_set);
            lv_label_set_text(kbl, web_tr("Set API Key", "Ввести API ключ", "Ввести API ключ", "API-Key eingeben"));
            lv_obj_set_style_text_font(kbl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(kbl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(kbl);
        } else {
            const char *qs[4] = {
                web_tr("Tell a fun space fact", "Расскажи факт о космосе", "Розкажи факт про космос", "Weltraum-Fakt erzaehlen"),
                web_tr("Cool ESP32 project idea", "Идея проекта на ESP32", "Ідея проєкту на ESP32", "Coole ESP32 Projektidee"),
                web_tr("Explain AI simply", "Объясни ИИ простыми словами", "Поясни ШІ простими словами", "KI einfach erklaeren"),
                web_tr("Write a short poem", "Напиши короткий стих", "Напиши короткий вірш", "Kurzes Gedicht schreiben")
            };
            static const uint32_t dot_cols[4] = { 0x4285F4, 0xA855F7, 0x06B6D4, 0x10B981 };
            for (int k = 0; k < 4; k++) {
                lv_obj_t *qb = lv_btn_create(chat);
                lv_obj_set_width(qb, 218);
                lv_obj_set_height(qb, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_color(qb, lv_color_hex(gem_surf), 0);
                lv_obj_set_style_border_color(qb, lv_color_hex(gem_bdr), 0);
                lv_obj_set_style_border_width(qb, 1, 0);
                lv_obj_set_style_radius(qb, 14, 0);
                lv_obj_set_style_shadow_width(qb, 0, 0);
                lv_obj_set_style_pad_top(qb, 6, 0);
                lv_obj_set_style_pad_bottom(qb, 6, 0);
                lv_obj_set_style_pad_left(qb, 8, 0);
                lv_obj_set_style_pad_right(qb, 8, 0);
                lv_obj_set_flex_flow(qb, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(qb, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_set_style_pad_column(qb, 7, 0);
                lv_obj_add_event_cb(qb, [](lv_event_t *e) {
                    const char *p = (const char *)lv_event_get_user_data(e);
                    gem_pending_prompt = String(p);
                    load_gemini_app();
                }, LV_EVENT_CLICKED, (void *)qs[k]);

                lv_obj_t *cdot = lv_obj_create(qb);
                lv_obj_set_size(cdot, 6, 6);
                lv_obj_set_style_bg_color(cdot, lv_color_hex(dot_cols[k]), 0);
                lv_obj_set_style_border_width(cdot, 0, 0);
                lv_obj_set_style_radius(cdot, LV_RADIUS_CIRCLE, 0);
                lv_obj_clear_flag(cdot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

                lv_obj_t *ql = lv_label_create(qb);
                lv_label_set_text(ql, qs[k]);
                lv_label_set_long_mode(ql, LV_LABEL_LONG_WRAP);
                lv_obj_set_width(ql, 186);
                lv_obj_set_style_text_font(ql, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(ql, lv_color_hex(gem_txt), 0);
            }
        }
    } else {
        for (int i = 0; i < gem_msg_count; i++) {
            if (gem_msgs[i].is_user) {
                // Сообщение пользователя — мягкий скруглённый пузырь справа как в мобильном Gemini
                lv_obj_t *row = lv_obj_create(chat);
                lv_obj_set_width(row, 218);
                lv_obj_set_height(row, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(row, 0, 0);
                lv_obj_set_style_pad_all(row, 0, 0);
                lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

                int bw = (gem_msgs[i].text.length() <= 14) ? 106 : ((gem_msgs[i].text.length() <= 28) ? 150 : 182);
                lv_obj_t *bub = lv_obj_create(row);
                lv_obj_set_width(bub, bw);
                lv_obj_set_height(bub, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_color(bub, lv_color_hex(gem_user_bub), 0);
                lv_obj_set_style_border_width(bub, 0, 0);
                lv_obj_set_style_radius(bub, 14, 0);
                lv_obj_set_style_pad_all(bub, 8, 0);
                lv_obj_clear_flag(bub, LV_OBJ_FLAG_SCROLLABLE);

                lv_obj_t *ml = lv_label_create(bub);
                lv_label_set_text(ml, gem_msgs[i].text.c_str());
                lv_label_set_long_mode(ml, LV_LABEL_LONG_WRAP);
                lv_obj_set_width(ml, bw - 16);
                lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(ml, lv_color_hex(gem_txt), 0);
            } else {
                // Ответ Gemini — открытый текст на всю ширину со звездой ✦ Gemini (без рамки-коробки!)
                lv_obj_t *resp_box = lv_obj_create(chat);
                lv_obj_set_width(resp_box, 218);
                lv_obj_set_height(resp_box, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_opa(resp_box, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(resp_box, 0, 0);
                lv_obj_set_style_pad_all(resp_box, 2, 0);
                lv_obj_set_style_pad_row(resp_box, 3, 0);
                lv_obj_set_flex_flow(resp_box, LV_FLEX_FLOW_COLUMN);
                lv_obj_clear_flag(resp_box, LV_OBJ_FLAG_SCROLLABLE);

                lv_obj_t *ghdr = lv_obj_create(resp_box);
                lv_obj_set_size(ghdr, 214, 18);
                lv_obj_set_style_bg_opa(ghdr, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(ghdr, 0, 0);
                lv_obj_set_style_pad_all(ghdr, 0, 0);
                lv_obj_set_style_pad_column(ghdr, 5, 0);
                lv_obj_set_flex_flow(ghdr, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(ghdr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_clear_flag(ghdr, LV_OBJ_FLAG_SCROLLABLE);

                lv_obj_t *sp_sm = lv_obj_create(ghdr);
                lv_obj_set_size(sp_sm, 16, 16);
                lv_obj_set_style_bg_opa(sp_sm, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(sp_sm, 0, 0);
                lv_obj_set_style_pad_all(sp_sm, 0, 0);
                lv_obj_clear_flag(sp_sm, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
                lv_obj_add_event_cb(sp_sm, gemini_sparkle_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

                lv_obj_t *gl = lv_label_create(ghdr);
                lv_label_set_text(gl, "Gemini");
                lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(gl, lv_color_hex(gem_accent), 0);

                lv_obj_t *ml = lv_label_create(resp_box);
                lv_label_set_text(ml, gem_msgs[i].text.c_str());
                lv_label_set_long_mode(ml, LV_LABEL_LONG_WRAP);
                lv_obj_set_width(ml, 214);
                lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(ml, lv_color_hex(gem_txt), 0);
            }
        }

        // Живой индикатор размышления со звездой Gemini
        if (gem_bg_running) {
            lv_obj_t *trow = lv_obj_create(chat);
            lv_obj_set_width(trow, 218);
            lv_obj_set_height(trow, 24);
            lv_obj_set_style_bg_opa(trow, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(trow, 0, 0);
            lv_obj_set_style_pad_all(trow, 2, 0);
            lv_obj_set_style_pad_column(trow, 6, 0);
            lv_obj_set_flex_flow(trow, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(trow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_clear_flag(trow, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *sp_th = lv_obj_create(trow);
            lv_obj_set_size(sp_th, 16, 16);
            lv_obj_set_style_bg_opa(sp_th, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(sp_th, 0, 0);
            lv_obj_set_style_pad_all(sp_th, 0, 0);
            lv_obj_clear_flag(sp_th, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(sp_th, gemini_sparkle_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

            gem_thinking_lbl = lv_label_create(trow);
            lv_label_set_text(gem_thinking_lbl, gemini_thinking_frame(gem_think_dots));
            lv_obj_set_style_text_font(gem_thinking_lbl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(gem_thinking_lbl, lv_color_hex(gem_accent), 0);
        }

        lv_obj_update_layout(chat);
        lv_obj_scroll_to_y(chat, 9999, LV_ANIM_OFF);
    }

    // 3. Нижняя плавающая строка-пилюля "Спроси Gemini" + круглая градиентная кнопка со звездой
    lv_obj_t *pill = lv_btn_create(bg_root);
    lv_obj_set_size(pill, 224, 34);
    lv_obj_set_pos(pill, 8, 230);
    lv_obj_set_style_bg_color(pill, lv_color_hex(gem_surf), 0);
    lv_obj_set_style_bg_color(pill, lv_color_hex(gem_user_bub), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(pill, lv_color_hex(gem_bdr), 0);
    lv_obj_set_style_border_width(pill, 1, 0);
    lv_obj_set_style_radius(pill, 17, 0);
    lv_obj_set_style_shadow_width(pill, 0, 0);
    lv_obj_set_style_pad_all(pill, 0, 0);
    lv_obj_add_event_cb(pill, [](lv_event_t *e) {
        gem_screen_mode = 1;
        load_gemini_app();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *al = lv_label_create(pill);
    lv_label_set_text(al, web_tr("Ask Gemini", "Спроси Gemini", "Запитай Gemini", "Gemini fragen"));
    lv_obj_set_style_text_font(al, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(al, lv_color_hex(gem_sub), 0);
    lv_obj_align(al, LV_ALIGN_LEFT_MID, 14, 0);

    lv_obj_t *s_orb = lv_obj_create(pill);
    lv_obj_set_size(s_orb, 26, 26);
    lv_obj_align(s_orb, LV_ALIGN_RIGHT_MID, -4, 0);
    lv_obj_set_style_bg_color(s_orb, lv_color_hex(0x4285F4), 0);
    lv_obj_set_style_bg_grad_color(s_orb, lv_color_hex(0x06B6D4), 0);
    lv_obj_set_style_bg_grad_dir(s_orb, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_width(s_orb, 0, 0);
    lv_obj_set_style_radius(s_orb, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(s_orb, 0, 0);
    lv_obj_clear_flag(s_orb, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *sp_btn = lv_obj_create(s_orb);
    lv_obj_set_size(sp_btn, 16, 16);
    lv_obj_center(sp_btn);
    lv_obj_set_style_bg_opa(sp_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sp_btn, 0, 0);
    lv_obj_set_style_pad_all(sp_btn, 0, 0);
    lv_obj_clear_flag(sp_btn, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sp_btn, gemini_sparkle_draw_cb, LV_EVENT_DRAW_MAIN_END, (void *)(uintptr_t)0xFFFFFFu);
}

// ============================================================================
// 4. TELEGRAM MESSENGER (Фото, история чатов, закреп, подпись имён, корзина, @юз, AI)
// ============================================================================
#define TG_MAX_CHATS 18
#define TG_MAX_MSGS  12

struct TgMsg {
    bool from_me;
    String text;
};

struct TgChat {
    String chat_id;
    String username;    // без '@', напр. "justm1kaa"
    String name;
    bool custom_name;   // true = контакт подписан вручную (не перезаписывать именем из TG)
    bool pinned;        // true = чат закреплён наверху списка
    bool muted;         // true = режим «Не беспокоить» для этого чата
    String pending_msg;
    TgMsg msgs[TG_MAX_MSGS];
    int msg_count;
    bool unread;
    bool can_write;     // false для read-only каналов/ограниченных чатов
};

struct TgIncomingEvent {
    bool valid;
    String chat_id;
    String username;
    String sender;
    String text;
};

static TgChat tg_chats[TG_MAX_CHATS];
static int tg_chat_count = 0;
static int tg_open_chat = -1;
static int tg_input_mode = 0; // 0=view, 1=msg, 2=token, 3=@user, 4=rename, 5=bridge_url, 6=phone, 7=code, 8=2fa_pwd
static lv_obj_t *tg_ta = NULL;
static bool tg_settings_open = false;
static bool tg_sticker_open = false;
static bool tg_photo_picker_open = false;
static int tg_active_photo_msg = -1;
static bool tg_hist_loaded = false;
static uint8_t tg_photo_ring_idx = 0;
static String tg_new_contact_name = "";

static String tg_bot_token = "";
static bool tg_token_loaded = false;
static bool tg_sd_checked = false;
static bool tg_ai_autoreply = false;
static int64_t tg_last_update_id = 0;

static int tg_mode = 1; // 0 = BotFather, 1 = Personal Account (Bridge)
static String tg_bridge_url = "";
static String tg_bridge_session = "";
static bool tg_bridge_cfg_loaded = false;
static bool tg_bridge_auth_ok = false;
static String tg_bridge_user = "";
static String tg_bridge_hint = "";
static String tg_bridge_status = "";
static int64_t tg_bridge_last_id = 0;
static bool tg_bridge_need_chats = false;
static bool tg_bridge_need_msgs = false;
static String tg_bridge_msgs_cid = "";
static int tg_bridge_action = 0; // 0=none, 1=health, 2=phone, 3=code, 4=2fa_pwd, 5=logout, 6=qr_start
static String tg_bridge_arg = "";
static bool tg_qr_active = false;
static int tg_qr_size = 0;
static uint8_t tg_qr_bits[256];
static unsigned long tg_qr_last_poll_ms = 0;
static String tg_code_via = "";
static bool tg_poll_requested = false;

static volatile bool tg_bg_busy = false;
static volatile bool tg_send_done_flag = false;
static volatile bool tg_send_need_start_hint = false;
static volatile bool tg_has_pending_out = false;
static volatile bool tg_has_pending_photo = false;
static volatile bool tg_photo_sending = false;
static char tg_out_photo_cid[64] = {0};
static char tg_photo_err_buf[128] = {0};
static uint8_t tg_png_scan[1 + 80 * 3];
static uint8_t tg_tx_chunk[512];
static bool tg_has_queued_photo_prep = false;
static String tg_queued_photo_chat = "";
static String tg_queued_photo_spec = "";
static bool tg_has_queued_msg = false;
static String tg_queued_msg_chat = "";
static String tg_queued_msg_uname = "";
static String tg_queued_msg_text = "";
static String tg_queued_photo_uname = "";
static char tg_send_err_buf[96] = {0};
static String tg_out_chat_id = "";
static String tg_out_text = "";
static unsigned long tg_last_auto_chats_ms = 0;
static unsigned long tg_last_poll_ms = 0;

struct TgDlCacheEntry {
    String cid;
    int64_t mid;
    String spec;
};
static TgDlCacheEntry tg_dl_cache[8];
static uint8_t tg_dl_ring = 0;
static int tg_queued_dl_chat = -1;
static int tg_queued_dl_msg = -1;
static bool tg_dl_in_progress = false;
static int tg_dl_target_chat = -1;
static int tg_dl_target_msg = -1;

static String tg_dl_cache_find(const String &cid, int64_t mid) {
    if (mid <= 0 || cid.length() == 0) return "";
    for (int i = 0; i < 8; i++) {
        if (tg_dl_cache[i].mid == mid && tg_dl_cache[i].cid == cid) return tg_dl_cache[i].spec;
    }
    return "";
}

static void tg_dl_cache_put(const String &cid, int64_t mid, const String &spec) {
    if (mid <= 0 || cid.length() == 0 || spec.length() == 0) return;
    for (int i = 0; i < 8; i++) {
        if (tg_dl_cache[i].mid == mid && tg_dl_cache[i].cid == cid) {
            tg_dl_cache[i].spec = spec;
            return;
        }
    }
    tg_dl_cache[tg_dl_ring].cid = cid;
    tg_dl_cache[tg_dl_ring].mid = mid;
    tg_dl_cache[tg_dl_ring].spec = spec;
    tg_dl_ring = (tg_dl_ring + 1) % 8;
}

static void tg_set_photo_err(const char *msg) {
    snprintf(tg_photo_err_buf, sizeof(tg_photo_err_buf), "%s", msg ? msg : "");
}

static void tg_set_send_err(const char *msg) {
    snprintf(tg_send_err_buf, sizeof(tg_send_err_buf), "%s", msg ? msg : "");
}

#define TG_QUEUE_LEN 6
static TgIncomingEvent tg_in_q[TG_QUEUE_LEN];
static volatile int tg_q_head = 0;
static volatile int tg_q_tail = 0;

void load_telegram_app();

static String tg_extract_bot_token(const String &raw) {
    int colon = raw.indexOf(':');
    while (colon >= 6) {
        int ls = colon - 1;
        while (ls >= 0 && raw[ls] >= '0' && raw[ls] <= '9') ls--;
        ls++;
        int dlen = colon - ls;
        if (dlen >= 6 && dlen <= 13) {
            int re = colon + 1;
            while (re < (int)raw.length()) {
                char c = raw[re];
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-') {
                    re++;
                } else {
                    break;
                }
            }
            int rlen = re - (colon + 1);
            if (rlen >= 28 && rlen <= 56) {
                return raw.substring(ls, re);
            }
        }
        colon = raw.indexOf(':', colon + 1);
    }
    return "";
}

static bool tg_is_valid_token(const String &tok) {
    return tg_extract_bot_token(tok).length() >= 35;
}

static bool tg_try_read_token_file(fs::FS &fs, const char *path, String &out) {
    File f = fs.open(path, "r");
    if (!f || f.isDirectory()) {
        if (f) f.close();
        return false;
    }
    String s;
    s.reserve(256);
    while (f.available() && s.length() < 4096) {
        s += (char)f.read();
    }
    f.close();
    String tok = tg_extract_bot_token(s);
    if (tok.length() >= 35) {
        out = tok;
        return true;
    }
    return false;
}

static bool tg_scan_dir_for_token(fs::FS &fs, const String &dir_path, String &out, int depth = 0) {
    File dir = fs.open(dir_path);
    if (!dir || !dir.isDirectory()) {
        if (dir) dir.close();
        return false;
    }
    String files_chk[24];
    String dirs_chk[8];
    int fc = 0, dc = 0;

    File entry = dir.openNextFile();
    while (entry && (fc < 24 || dc < 8)) {
        String raw = String(entry.name());
        int sl = raw.lastIndexOf('/');
        String cname = (sl >= 0) ? raw.substring(sl + 1) : raw;
        bool is_d = entry.isDirectory();
        size_t sz = entry.size();
        entry.close();

        if (cname.length() > 0 && !cname.startsWith(".")) {
            String full = (dir_path == "/") ? ("/" + cname) : (dir_path + "/" + cname);
            if (is_d) {
                if (depth < 1 && dc < 8) dirs_chk[dc++] = full;
            } else if (sz >= 32 && sz <= 8192 && fc < 24) {
                files_chk[fc++] = full;
            }
        }
        entry = dir.openNextFile();
    }
    dir.close();

    for (int i = 0; i < fc; i++) {
        if (tg_try_read_token_file(fs, files_chk[i].c_str(), out)) return true;
    }
    for (int i = 0; i < dc; i++) {
        if (tg_scan_dir_for_token(fs, dirs_chk[i], out, depth + 1)) return true;
    }
    return false;
}

static String tg_clean_username(const String &raw) {
    String u = raw;
    u.trim();
    if (u.startsWith("https://t.me/")) u = u.substring(13);
    else if (u.startsWith("http://t.me/")) u = u.substring(12);
    else if (u.startsWith("t.me/")) u = u.substring(5);
    while (u.startsWith("@")) u = u.substring(1);
    String clean = "";
    for (size_t i = 0; i < u.length(); i++) {
        char c = u[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') {
            clean += c;
        } else {
            break;
        }
    }
    return clean;
}

static bool tg_is_numeric_id(const String &s) {
    if (s.length() == 0) return false;
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (i == 0 && c == '-') continue;
        if (c < '0' || c > '9') return false;
    }
    return true;
}

static void tg_save_history_lfs() {
    if (tg_mode != 0) return;
    init_internal_storage();
    if (!lfs_mounted) return;
    File f = LittleFS.open("/tg_hist_v2.txt", "w");
    if (!f) return;
    for (int i = 0; i < tg_chat_count; i++) {
        for (int m = 0; m < tg_chats[i].msg_count; m++) {
            String esc = tg_chats[i].msgs[m].text;
            esc.replace("\\", "\\\\");
            esc.replace("\n", "\\n");
            esc.replace("\r", "");
            esc.replace("\t", " ");
            f.printf("%d\t%d\t%s\n", i, tg_chats[i].msgs[m].from_me ? 1 : 0, esc.c_str());
        }
    }
    f.close();
}

static void tg_load_history_lfs() {
    if (tg_mode != 0 || tg_hist_loaded) return;
    init_internal_storage();
    if (!lfs_mounted) return;
    tg_hist_loaded = true;
    if (!LittleFS.exists("/tg_hist_v2.txt")) return;
    File f = LittleFS.open("/tg_hist_v2.txt", "r");
    if (!f) return;
    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.replace("\r", "");
        int t1 = line.indexOf('\t');
        int t2 = (t1 >= 0) ? line.indexOf('\t', t1 + 1) : -1;
        if (t1 > 0 && t2 > t1) {
            int cidx = line.substring(0, t1).toInt();
            bool me = (line.substring(t1 + 1, t2).toInt() != 0);
            String raw = line.substring(t2 + 1);
            String unesc;
            unesc.reserve(raw.length());
            for (size_t k = 0; k < raw.length(); k++) {
                if (raw[k] == '\\' && k + 1 < raw.length()) {
                    char nx = raw[++k];
                    if (nx == 'n') unesc += '\n';
                    else if (nx == '\\') unesc += '\\';
                    else unesc += nx;
                } else {
                    unesc += raw[k];
                }
            }
            if (cidx >= 0 && cidx < tg_chat_count && tg_chats[cidx].msg_count < TG_MAX_MSGS) {
                tg_chats[cidx].msgs[tg_chats[cidx].msg_count].from_me = me;
                tg_chats[cidx].msgs[tg_chats[cidx].msg_count].text = unesc;
                tg_chats[cidx].msg_count++;
            }
        }
    }
    f.close();
}

static void tg_save_contacts_nvs() {
    if (tg_mode != 0) return;
    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    wprefs.putInt("tg_cnt", tg_chat_count);
    for (int i = 0; i < tg_chat_count; i++) {
        String ki = String("tg_cid") + String(i);
        String kn = String("tg_cnm") + String(i);
        String ku = String("tg_usr") + String(i);
        String kc = String("tg_csn") + String(i);
        String kp = String("tg_pin") + String(i);
        wprefs.putString(ki.c_str(), tg_chats[i].chat_id);
        wprefs.putString(kn.c_str(), tg_chats[i].name);
        wprefs.putString(ku.c_str(), tg_chats[i].username);
        wprefs.putBool(kc.c_str(),   tg_chats[i].custom_name);
        wprefs.putBool(kp.c_str(),   tg_chats[i].pinned);
    }
    wprefs.end();
}

static bool tg_muted_loaded = false;
static String tg_muted_cache = "";

static void tg_ensure_muted_loaded() {
    if (tg_muted_loaded) return;
    Preferences wprefs;
    wprefs.begin("orbital_os", true);
    tg_muted_cache = wprefs.getString("tg_muted_ids", "");
    wprefs.end();
    tg_muted_loaded = true;
}

static bool tg_is_chat_muted_id(const String &cid) {
    if (cid.length() == 0) return false;
    tg_ensure_muted_loaded();
    String needle = String("|") + cid + String("|");
    return tg_muted_cache.indexOf(needle) >= 0;
}

static void tg_set_chat_muted_id(const String &cid, bool mute) {
    if (cid.length() == 0) return;
    tg_ensure_muted_loaded();
    String needle = String("|") + cid + String("|");
    bool has = (tg_muted_cache.indexOf(needle) >= 0);
    if (mute && !has) {
        if (tg_muted_cache.length() == 0) tg_muted_cache = "|";
        tg_muted_cache += cid + "|";
    } else if (!mute && has) {
        tg_muted_cache.replace(needle, "|");
        if (tg_muted_cache == "|") tg_muted_cache = "";
    } else {
        return;
    }
    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    wprefs.putString("tg_muted_ids", tg_muted_cache);
    wprefs.end();
}

static void tg_toggle_mute_chat(int idx) {
    if (idx < 0 || idx >= tg_chat_count) return;
    tg_chats[idx].muted = !tg_chats[idx].muted;
    tg_set_chat_muted_id(tg_chats[idx].chat_id, tg_chats[idx].muted);
}

static void tg_load_contacts_nvs() {
    if (tg_mode != 0) return;
    if (tg_chat_count > 0) {
        tg_load_history_lfs();
        return;
    }
    Preferences wprefs;
    wprefs.begin("orbital_os", true);
    int cnt = wprefs.getInt("tg_cnt", 0);
    if (cnt == 0) {
        String c0 = wprefs.getString("tg_cid0", "");
        String n0 = wprefs.getString("tg_cname0", "");
        if (c0.length() > 0) {
            tg_chats[0].chat_id = c0;
            tg_chats[0].username = c0.startsWith("@") ? c0.substring(1) : "";
            tg_chats[0].name = n0.length() > 0 ? n0 : c0;
            tg_chats[0].custom_name = false;
            tg_chats[0].pinned = false;
            tg_chats[0].muted = false;
            tg_chats[0].msg_count = 0;
            tg_chats[0].unread = false;
            tg_chats[0].can_write = true;
            tg_chat_count = 1;
        }
    } else {
        if (cnt > TG_MAX_CHATS) cnt = TG_MAX_CHATS;
        for (int i = 0; i < cnt; i++) {
            String ki = String("tg_cid") + String(i);
            String kn = String("tg_cnm") + String(i);
            String ku = String("tg_usr") + String(i);
            String kc = String("tg_csn") + String(i);
            String kp = String("tg_pin") + String(i);
            String ci = wprefs.getString(ki.c_str(), "");
            String cn = wprefs.getString(kn.c_str(), "");
            String cu = wprefs.getString(ku.c_str(), "");
            bool csn  = wprefs.getBool(kc.c_str(), false);
            bool pin  = wprefs.getBool(kp.c_str(), false);
            if (ci.length() > 0 || cu.length() > 0) {
                tg_chats[tg_chat_count].chat_id = ci.length() > 0 ? ci : (String("@") + cu);
                tg_chats[tg_chat_count].username = cu;
                tg_chats[tg_chat_count].name = cn.length() > 0 ? cn : (cu.length() > 0 ? (String("@") + cu) : ci);
                tg_chats[tg_chat_count].custom_name = csn;
                tg_chats[tg_chat_count].pinned = pin;
                tg_chats[tg_chat_count].muted = false;
                tg_chats[tg_chat_count].msg_count = 0;
                tg_chats[tg_chat_count].unread = false;
                tg_chats[tg_chat_count].can_write = true;
                tg_chat_count++;
            }
        }
    }
    wprefs.end();
    for (int i = 0; i < tg_chat_count; i++) {
        tg_chats[i].muted = tg_is_chat_muted_id(tg_chats[i].chat_id);
    }
    tg_load_history_lfs();
}

static void tg_sort_pinned_chats() {
    for (int i = 1; i < tg_chat_count; i++) {
        int j = i;
        while (j > 0 && !tg_chats[j - 1].pinned && tg_chats[j].pinned) {
            TgChat tmp = tg_chats[j - 1];
            tg_chats[j - 1] = tg_chats[j];
            tg_chats[j] = tmp;
            if (tg_open_chat == j) tg_open_chat = j - 1;
            else if (tg_open_chat == j - 1) tg_open_chat = j;
            j--;
        }
    }
    tg_save_contacts_nvs();
    tg_save_history_lfs();
}

static void tg_toggle_pin_chat(int idx) {
    if (idx < 0 || idx >= tg_chat_count) return;
    tg_chats[idx].pinned = !tg_chats[idx].pinned;
    tg_sort_pinned_chats();
}

static void tg_delete_chat(int idx) {
    if (idx < 0 || idx >= tg_chat_count) return;
    for (int i = idx + 1; i < tg_chat_count; i++) {
        tg_chats[i - 1] = tg_chats[i];
    }
    tg_chat_count--;
    if (tg_open_chat == idx) tg_open_chat = -1;
    else if (tg_open_chat > idx) tg_open_chat--;
    tg_save_contacts_nvs();
    tg_save_history_lfs();
}

// Находит чат по ID ИЛИ по @username (без учёта регистра!), уважая ручную подпись контакта (custom_name)!
static int tg_find_or_add_chat(const String &cid, const String &name, const String &uname = "") {
    String clean_u = tg_clean_username(uname);
    if (clean_u.length() == 0 && cid.startsWith("@")) {
        clean_u = tg_clean_username(cid);
    }
    if (cid.length() == 0 && clean_u.length() == 0) return -1;

    for (int i = 0; i < tg_chat_count; i++) {
        bool match_id = (cid.length() > 0 && tg_chats[i].chat_id.length() > 0 && tg_chats[i].chat_id == cid);
        bool match_usr = (clean_u.length() > 0 && tg_chats[i].username.length() > 0 &&
                          tg_chats[i].username.equalsIgnoreCase(clean_u));
        bool match_at = (clean_u.length() > 0 && tg_chats[i].chat_id.length() > 1 &&
                         tg_chats[i].chat_id.equalsIgnoreCase(String("@") + clean_u));

        if (match_id || match_usr || match_at) {
            bool changed = false;
            if ((tg_is_numeric_id(cid) || tg_chats[i].chat_id.length() == 0) && cid.length() > 0 && tg_chats[i].chat_id != cid) {
                tg_chats[i].chat_id = cid;
                changed = true;
            }
            if (clean_u.length() > 0 && tg_chats[i].username != clean_u) {
                tg_chats[i].username = clean_u;
                changed = true;
            }
            if (!tg_chats[i].custom_name && name.length() > 0 && !name.startsWith("@") &&
                (tg_chats[i].name.startsWith("@") || tg_chats[i].name == tg_chats[i].chat_id)) {
                tg_chats[i].name = name;
                changed = true;
            }
            if (changed) tg_save_contacts_nvs();
            return i;
        }
    }

    int idx = 0;
    if (tg_chat_count < TG_MAX_CHATS) {
        idx = tg_chat_count++;
    } else {
        // Не перезаписываем закреплённый чат при переполнении
        idx = TG_MAX_CHATS - 1;
        for (int k = TG_MAX_CHATS - 1; k >= 0; k--) {
            if (!tg_chats[k].pinned) { idx = k; break; }
        }
    }
    tg_chats[idx].chat_id = cid.length() > 0 ? cid : (String("@") + clean_u);
    tg_chats[idx].username = clean_u;
    tg_chats[idx].name = name.length() > 0 ? name : (clean_u.length() > 0 ? (String("@") + clean_u) : cid);
    tg_chats[idx].custom_name = false;
    tg_chats[idx].pinned = false;
    tg_chats[idx].muted = tg_is_chat_muted_id(tg_chats[idx].chat_id);
    tg_chats[idx].pending_msg = "";
    tg_chats[idx].msg_count = 0;
    tg_chats[idx].unread = false;
    tg_chats[idx].can_write = true;
    tg_save_contacts_nvs();
    tg_save_history_lfs();
    return idx;
}

static void tg_push_chat_msg(int chat_idx, bool from_me, const String &txt) {
    if (chat_idx < 0 || chat_idx >= tg_chat_count) return;
    TgChat &ch = tg_chats[chat_idx];
    if (ch.msg_count >= TG_MAX_MSGS) {
        for (int i = 1; i < TG_MAX_MSGS; i++) ch.msgs[i - 1] = ch.msgs[i];
        ch.msg_count = TG_MAX_MSGS - 1;
    }
    ch.msgs[ch.msg_count].from_me = from_me;
    ch.msgs[ch.msg_count].text = web_sanitize_utf8(txt);
    ch.msg_count++;
    tg_active_photo_msg = -1;
    tg_save_history_lfs();
}

static String tg_clean_bridge_url(String s) {
    s.trim();
    while (s.endsWith("/") || s.endsWith("\r") || s.endsWith("\n")) {
        s.remove(s.length() - 1);
    }
    if (s.length() > 0 && !s.startsWith("http://") && !s.startsWith("https://")) {
        s = String("http://") + s;
    }
    return s;
}

static bool tg_try_read_bridge_file(fs::FS &fs, const char *fpath, String &out) {
    File f = fs.open(fpath, "r");
    if (!f || f.isDirectory()) {
        if (f) f.close();
        return false;
    }
    String s = "";
    while (f.available() && s.length() < 256) {
        char c = (char)f.read();
        if (c == '\n' || c == '\r') {
            if (s.length() >= 7) break;
        } else {
            s += c;
        }
    }
    f.close();
    s = tg_clean_bridge_url(s);
    if (s.length() >= 10) {
        out = s;
        return true;
    }
    return false;
}

static String tg_device_id() {
    uint64_t mac = ESP.getEfuseMac();
    char buf[24];
    snprintf(buf, sizeof(buf), "LYMO-%04X%08X", (unsigned)((mac >> 32) & 0xFFFFu), (unsigned)(mac & 0xFFFFFFFFu));
    return String(buf);
}

static void tg_save_bridge_cfg() {
    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    wprefs.putInt("tg_mode", tg_mode);
    wprefs.putString("tg_burl", tg_bridge_url);
    wprefs.putString("tg_sess", tg_bridge_session);
    wprefs.end();
}

static void tg_load_bridge_cfg(bool force_sd = false) {
    static bool sd_checked = false;
    if (!tg_bridge_cfg_loaded) {
        tg_bridge_cfg_loaded = true;
        Preferences wprefs;
        wprefs.begin("orbital_os", true);
        tg_mode = wprefs.getInt("tg_mode", 1);
        tg_bridge_url = tg_clean_bridge_url(wprefs.getString("tg_burl", ""));
        tg_bridge_session = wprefs.getString("tg_sess", "");
        tg_bridge_session.trim();
        wprefs.end();
    }
    if (tg_bridge_url.length() >= 10 && !force_sd) return;
    if (force_sd) sd_checked = false;

    if (!sd_checked) {
        sd_checked = true;
        const char *bpaths[] = {"/tg_bridge.txt", "/tg_bridge.txt.txt", "/TG_BRIDGE.TXT"};
        if (force_sd) sd_mounted = false;
        if (!sd_mounted) mount_sd_card();
        if (sd_mounted) {
            begin_sd_bus();
            String found = "";
            for (int i = 0; i < 3; i++) {
                if (tg_try_read_bridge_file(SD, bpaths[i], found)) break;
            }
            restore_touch_bus();
            if (found.length() >= 10) {
                tg_bridge_url = found;
                tg_save_bridge_cfg();
                return;
            }
        }
        init_internal_storage();
        if (lfs_mounted) {
            String found = "";
            for (int i = 0; i < 3; i++) {
                if (tg_try_read_bridge_file(LittleFS, bpaths[i], found)) break;
            }
            if (found.length() >= 10) {
                tg_bridge_url = found;
                tg_save_bridge_cfg();
                return;
            }
        }
    }

    if (tg_bridge_url.length() < 10) {
        tg_bridge_url = "https://lymophone-tg-bridge.onrender.com";
    }
}

static void tg_save_bot_token(const String &raw_tok) {
    String clean = tg_extract_bot_token(raw_tok);
    if (clean.length() < 35) {
        clean = raw_tok;
        clean.trim();
    }
    tg_bot_token = clean;
    tg_token_loaded = tg_is_valid_token(tg_bot_token);
    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    wprefs.putString("tg_token", tg_bot_token);
    wprefs.end();
    Serial.printf("[Telegram] Saved Bot token (len=%u)\n", (unsigned)tg_bot_token.length());
}

static void tg_load_bot_token() {
    tg_load_contacts_nvs();
    Preferences wprefs;
    wprefs.begin("orbital_os", true);
    String saved = wprefs.getString("tg_token", "");
    wprefs.end();

    String clean_saved = tg_extract_bot_token(saved);
    if (clean_saved.length() >= 35) {
        tg_bot_token = clean_saved;
        tg_token_loaded = true;
    } else {
        tg_bot_token = "";
        tg_token_loaded = false;
    }

    if (tg_token_loaded && tg_sd_checked) return;

    const char *paths[] = {
        "/tg_token.txt",
        "/tg_token.txt.txt",
        "/telegram.txt",
        "/bot.txt",
        "/api.txt",
        "/TG_TOKEN.TXT"
    };

    if (!sd_mounted) mount_sd_card();
    if (sd_mounted) {
        tg_sd_checked = true;
        begin_sd_bus();
        String sd_tok = "";
        for (int i = 0; i < 6; i++) {
            if (tg_try_read_token_file(SD, paths[i], sd_tok)) break;
        }
        if (sd_tok.length() < 35) {
            tg_scan_dir_for_token(SD, "/", sd_tok, 0);
        }
        restore_touch_bus();

        if (sd_tok.length() >= 35) {
            if (sd_tok != tg_bot_token) tg_save_bot_token(sd_tok);
            return;
        }
    }

    if (!tg_token_loaded) {
        init_internal_storage();
        if (lfs_mounted) {
            String lfs_tok = "";
            for (int i = 0; i < 6; i++) {
                if (tg_try_read_token_file(LittleFS, paths[i], lfs_tok)) break;
            }
            if (lfs_tok.length() < 35) {
                tg_scan_dir_for_token(LittleFS, "/", lfs_tok, 0);
            }
            if (lfs_tok.length() >= 35) {
                tg_save_bot_token(lfs_tok);
            }
        }
    }
}

static int tg_skip_json_obj(const String &s, int brace_start) {
    int n = (int)s.length();
    int p = s.indexOf('{', brace_start);
    if (p < 0) return brace_start;
    int depth = 0;
    bool in_str = false;
    bool esc = false;
    for (int i = p; i < n; i++) {
        char c = s[i];
        if (in_str) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') in_str = false;
        } else {
            if (c == '"') in_str = true;
            else if (c == '{') depth++;
            else if (c == '}') {
                depth--;
                if (depth == 0) return i + 1;
            }
        }
    }
    return n;
}

static bool tg_stream_write_all(Client *c, const uint8_t *buf, size_t len) {
    if (!c || len == 0) return (len == 0);
    size_t off = 0;
    unsigned long t0 = millis();
    while (off < len) {
        size_t wr = c->write(buf + off, len - off);
        if (wr > 0) {
            off += wr;
            t0 = millis();
        } else {
            if (!c->connected() || millis() - t0 > 4500) return false;
            delay(10);
        }
    }
    return true;
}

static bool tg_bridge_parse_url(const String &url, bool &is_https, String &host, uint16_t &port, String &base_path, String &host_hdr) {
    String u = url;
    u.trim();
    is_https = u.startsWith("https://");
    int scheme_len = is_https ? 8 : (u.startsWith("http://") ? 7 : 0);
    if (scheme_len == 0) return false;
    String rest = u.substring(scheme_len);
    int sl = rest.indexOf('/');
    String hp = (sl >= 0) ? rest.substring(0, sl) : rest;
    base_path = (sl >= 0) ? rest.substring(sl) : "";
    while (base_path.endsWith("/")) base_path.remove(base_path.length() - 1);
    host_hdr = hp;
    int col = hp.indexOf(':');
    if (col > 0) {
        host = hp.substring(0, col);
        int p = hp.substring(col + 1).toInt();
        port = (p > 0 && p < 65536) ? (uint16_t)p : (is_https ? 443 : 80);
    } else {
        host = hp;
        port = is_https ? 443 : 80;
    }
    return host.length() > 0;
}

static bool tg_bridge_http_req(const char *method, const String &path, const String &body, String &resp_out, int &http_code_out, uint16_t timeout_ms = 5500) {
    resp_out = "";
    http_code_out = 0;
    if (tg_bridge_url.length() < 8 || WiFi.status() != WL_CONNECTED) return false;
    String url = tg_bridge_url + path;
    bool is_https = url.startsWith("https://");
    if (is_https) {
        unsigned long tw = millis();
        while (web_tls_busy && millis() - tw < 2500) delay(20);
        if (web_tls_busy) return false;
        web_tls_busy = true;
    }
    WiFi.setSleep(false);
    yield();
    bool ok = false;
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setTimeout(timeout_ms);
    if (is_https) {
        WiFiClientSecure *sc = new WiFiClientSecure();
        if (sc) {
            sc->setInsecure();
            sc->setHandshakeTimeout((timeout_ms <= 8000) ? 5 : 12);
            sc->setTimeout((timeout_ms + 999) / 1000);
            if (http.begin(*sc, url)) {
                http.addHeader("Accept-Encoding", "identity");
                http.addHeader("X-Device-Id", tg_device_id());
                if (tg_bridge_session.length() >= 16) {
                    http.addHeader("X-TG-Session", tg_bridge_session);
                }
                if (strcmp(method, "POST") == 0) {
                    http.addHeader("Content-Type", "application/json");
                    http_code_out = http.POST(body);
                } else {
                    http_code_out = http.GET();
                }
                if (http_code_out > 0) {
                    resp_out = http.getString();
                    ok = true;
                }
                http.end();
            }
            sc->stop();
            delete sc;
        }
        web_tls_busy = false;
    } else {
        WiFiClient wc;
        if (http.begin(wc, url)) {
            http.addHeader("Accept-Encoding", "identity");
            http.addHeader("X-Device-Id", tg_device_id());
            if (tg_bridge_session.length() >= 16) {
                http.addHeader("X-TG-Session", tg_bridge_session);
            }
            if (strcmp(method, "POST") == 0) {
                http.addHeader("Content-Type", "application/json");
                http_code_out = http.POST(body);
            } else {
                http_code_out = http.GET();
            }
            if (http_code_out > 0) {
                resp_out = http.getString();
                ok = true;
            }
            http.end();
        }
        wc.stop();
    }
    yield();
    return ok;
}

static bool tg_bridge_health_sync() {
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("GET", "/health", "", resp, code, 25000)) {
        tg_bridge_auth_ok = false;
        tg_bridge_status = web_tr("Bridge unreachable", "Сервер не отвечает", "Сервер не відповідає", "Bridge offline");
        return false;
    }
    if (code != 200) {
        tg_bridge_auth_ok = false;
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : (String("HTTP ") + String(code));
        return false;
    }
    tg_bridge_auth_ok = web_json_get_bool(resp, "authorized", false);
    String usr = "";
    web_json_get_str(resp, "user", usr, 0, NULL, 40);
    tg_bridge_user = web_sanitize_utf8(usr);
    bool need2fa = web_json_get_bool(resp, "need_2fa", false);
    String h = "";
    web_json_get_str(resp, "hint", h, 0, NULL, 48);
    tg_bridge_hint = web_sanitize_utf8(h);
    if (tg_bridge_auth_ok) {
        tg_bridge_status = "";
        tg_bridge_need_chats = true;
    } else if (need2fa) {
        tg_bridge_status = web_tr("2FA Cloud Password needed", "Требуется облачный пароль (2FA)", "Потрібен хмарний пароль", "2FA Passwort nötig");
    } else {
        tg_bridge_status = web_tr("Server OK. Sign in below", "Сервер на связи. Нажми Вход", "Сервер OK. Увійди нижче", "Server OK");
    }
    return true;
}

static void tg_bridge_auth_phone_sync(const String &phone) {
    String resp;
    int code = 0;
    String body = String("{\"phone\":\"") + web_escape_json(phone) + "\"}";
    if (!tg_bridge_http_req("POST", "/auth/phone", body, resp, code, 25000)) {
        tg_bridge_status = web_tr("No connection to Bridge", "Нет связи с сервером", "Немає зв'язку з сервером", "Keine Verbindung");
        tg_settings_open = true;
        return;
    }
    String st = "";
    web_json_get_str(resp, "status", st, 0, NULL, 24);
    if (st == "authorized") {
        tg_bridge_auth_ok = true;
        String usr = "", sess = "";
        web_json_get_str(resp, "user", usr, 0, NULL, 40);
        if (web_json_get_str(resp, "session", sess, 0, NULL, 600) && sess.length() >= 16) {
            tg_bridge_session = sess;
            tg_save_bridge_cfg();
        }
        tg_bridge_user = web_sanitize_utf8(usr);
        tg_bridge_status = "";
        tg_settings_open = false;
        tg_input_mode = 0;
        tg_bridge_need_chats = true;
    } else if (st == "code_sent") {
        tg_code_via = "";
        web_json_get_str(resp, "via", tg_code_via, 0, NULL, 24);
        tg_bridge_status = "";
        tg_settings_open = false;
        tg_input_mode = 7;
    } else {
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : "Phone error";
        tg_settings_open = true;
    }
}

static void tg_bridge_auth_code_sync(const String &ucode) {
    String resp;
    int code = 0;
    String body = String("{\"code\":\"") + web_escape_json(ucode) + "\"}";
    if (!tg_bridge_http_req("POST", "/auth/code", body, resp, code, 25000)) {
        tg_bridge_status = web_tr("No connection to Bridge", "Нет связи с сервером", "Немає зв'язку", "Keine Verbindung");
        tg_settings_open = true;
        return;
    }
    String st = "";
    web_json_get_str(resp, "status", st, 0, NULL, 24);
    if (st == "authorized") {
        tg_bridge_auth_ok = true;
        String usr = "", sess = "";
        web_json_get_str(resp, "user", usr, 0, NULL, 40);
        if (web_json_get_str(resp, "session", sess, 0, NULL, 600) && sess.length() >= 16) {
            tg_bridge_session = sess;
            tg_save_bridge_cfg();
        }
        tg_bridge_user = web_sanitize_utf8(usr);
        tg_bridge_status = "";
        tg_bridge_hint = "";
        tg_settings_open = false;
        tg_input_mode = 0;
        tg_bridge_need_chats = true;
    } else if (st == "2fa_required") {
        String h = "";
        web_json_get_str(resp, "hint", h, 0, NULL, 48);
        tg_bridge_hint = web_sanitize_utf8(h);
        tg_bridge_status = "";
        tg_settings_open = false;
        tg_input_mode = 8; // Переход на экран облачного пароля!
    } else {
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : "Wrong code";
        tg_settings_open = true;
    }
}

static void tg_bridge_auth_password_sync(const String &pwd) {
    String resp;
    int code = 0;
    String body = String("{\"password\":\"") + web_escape_json(pwd) + "\"}";
    if (!tg_bridge_http_req("POST", "/auth/password", body, resp, code, 25000)) {
        tg_bridge_status = web_tr("No connection to Bridge", "Нет связи с сервером", "Немає зв'язку", "Keine Verbindung");
        tg_settings_open = true;
        return;
    }
    String st = "";
    web_json_get_str(resp, "status", st, 0, NULL, 24);
    if (st == "authorized") {
        tg_bridge_auth_ok = true;
        String usr = "", sess = "";
        web_json_get_str(resp, "user", usr, 0, NULL, 40);
        if (web_json_get_str(resp, "session", sess, 0, NULL, 600) && sess.length() >= 16) {
            tg_bridge_session = sess;
            tg_save_bridge_cfg();
        }
        tg_bridge_user = web_sanitize_utf8(usr);
        tg_bridge_status = "";
        tg_bridge_hint = "";
        tg_settings_open = false;
        tg_input_mode = 0;
        tg_bridge_need_chats = true;
    } else {
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : "Wrong 2FA password";
        tg_settings_open = true;
    }
}

static void tg_bridge_auth_logout_sync() {
    String resp;
    int code = 0;
    tg_bridge_http_req("POST", "/auth/logout", "{}", resp, code, 8000);
    tg_bridge_session = "";
    tg_save_bridge_cfg();
    tg_bridge_auth_ok = false;
    tg_bridge_user = "";
    tg_bridge_hint = "";
    tg_bridge_last_id = 0;
    tg_chat_count = 0;
    tg_open_chat = -1;
    tg_qr_active = false;
    tg_qr_size = 0;
    tg_code_via = "";
    tg_bridge_status = web_tr("Logged out", "Вышел из аккаунта", "Вихід виконано", "Abgemeldet");
}

static int tg_hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static void tg_bridge_auth_qr_start_sync() {
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("POST", "/auth/qr/start", "{}", resp, code, 25000)) {
        tg_bridge_status = web_tr("No connection to Bridge", "Нет связи с сервером", "Немає зв'язку з сервером", "Keine Verbindung");
        tg_qr_active = true;
        tg_qr_size = 0;
        return;
    }
    String st = "";
    web_json_get_str(resp, "status", st, 0, NULL, 24);
    int sz = (int)web_json_get_i64(resp, "size", 0);
    String bits_hex = "";
    web_json_get_str(resp, "bits", bits_hex, 0, NULL, 600);
    if (st == "qr_ready" && sz >= 21 && sz <= 45) {
        int need_bytes = (sz * sz + 7) / 8;
        if (need_bytes <= (int)sizeof(tg_qr_bits) && (int)bits_hex.length() >= need_bytes * 2) {
            for (int i = 0; i < need_bytes; i++) {
                int hi = tg_hex_nibble(bits_hex[i * 2]);
                int lo = tg_hex_nibble(bits_hex[i * 2 + 1]);
                tg_qr_bits[i] = (uint8_t)(((hi >= 0 ? hi : 0) << 4) | (lo >= 0 ? lo : 0));
            }
            tg_qr_size = sz;
            tg_qr_active = true;
            tg_qr_last_poll_ms = millis();
            tg_bridge_status = "";
            return;
        }
    }
    String err = "";
    web_json_get_str(resp, "error", err, 0, NULL, 70);
    if (code == 404 && err.length() == 0) {
        err = web_tr("Update tg_bridge on Render!", "Обнови tg_bridge на сервере!", "Онови tg_bridge на сервері!", "tg_bridge updaten!");
    }
    tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : "QR error";
    tg_qr_active = true;
    tg_qr_size = 0;
}

static bool tg_bridge_auth_qr_poll_sync() {
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("GET", "/auth/qr/poll", "", resp, code, 8000)) {
        return false;
    }
    String st = "";
    web_json_get_str(resp, "status", st, 0, NULL, 24);
    if (st == "authorized") {
        tg_bridge_auth_ok = true;
        String usr = "", sess = "";
        web_json_get_str(resp, "user", usr, 0, NULL, 40);
        if (web_json_get_str(resp, "session", sess, 0, NULL, 600) && sess.length() >= 16) {
            tg_bridge_session = sess;
            tg_save_bridge_cfg();
        }
        tg_bridge_user = web_sanitize_utf8(usr);
        tg_bridge_status = "";
        tg_bridge_hint = "";
        tg_qr_active = false;
        tg_qr_size = 0;
        tg_settings_open = false;
        tg_input_mode = 0;
        tg_bridge_need_chats = true;
        return true;
    }
    if (st == "2fa_required") {
        String h = "";
        web_json_get_str(resp, "hint", h, 0, NULL, 48);
        tg_bridge_hint = web_sanitize_utf8(h);
        tg_bridge_status = "";
        tg_qr_active = false;
        tg_qr_size = 0;
        tg_settings_open = false;
        tg_input_mode = 8;
        return true;
    }
    if (st == "expired") {
        tg_qr_size = 0;
        tg_bridge_status = web_tr("Refreshing QR...", "Обновление QR...", "Оновлення QR...", "QR aktualisieren...");
        tg_bridge_action = 6;
        return true;
    }
    if (st == "error") {
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        tg_bridge_status = err.length() > 0 ? web_sanitize_utf8(err) : "QR error";
        tg_qr_size = 0;
        return true;
    }
    return false;
}

static bool tg_save_http_jpg_to_gallery(HTTPClient &http, bool &out_too_big, String &saved_spec) {
    out_too_big = false;
    saved_spec = "";
    int code = http.GET();
    if (code == 413) {
        out_too_big = true;
        return false;
    }
    if (code != 200) return false;
    int clen = http.getSize();
    if (clen > 24576) {
        out_too_big = true;
        return false;
    }
    const size_t MAX_JBUF = 24576;
    uint8_t *jbuf = (uint8_t *)malloc(MAX_JBUF);
    if (!jbuf) return false;

    WiFiClient *stream = http.getStreamPtr();
    size_t got = 0;
    unsigned long t0 = millis(), last_rx = t0;
    while (millis() - t0 < 7500 && got < MAX_JBUF) {
        int av = stream->available();
        if (av > 0) {
            int want = min(av, (int)(MAX_JBUF - got));
            if (clen > 0 && (int)got + want > clen) want = clen - (int)got;
            if (want <= 0) break;
            int rd = stream->readBytes(jbuf + got, want);
            if (rd > 0) {
                got += (size_t)rd;
                last_rx = millis();
                if (clen > 0 && (int)got >= clen) break;
            }
        } else {
            if (!http.connected() && !stream->available()) break;
            if (millis() - last_rx > 2500) break;
            lv_timer_handler();
            delay(5);
        }
    }

    bool soi_ok = false;
    for (size_t i = 0; i + 1 < got && i < 32; i++) {
        if (jbuf[i] == 0xFF && jbuf[i + 1] == 0xD8) { soi_ok = true; break; }
    }
    if (got >= 64 && soi_ok) {
        bool to_sd = false;
        String fname = "";
        if (alloc_gallery_save_slot("tg_photo", "jpg", to_sd, fname) &&
            write_bytes_to_media_file(to_sd, fname, jbuf, got)) {
            saved_spec = String(to_sd ? "sd:" : "int:") + fname;
        }
    }
    free(jbuf);
    return (saved_spec.length() > 0);
}

static String tg_bridge_download_photo_sync(const String &cid, int64_t mid, bool &out_too_big) {
    out_too_big = false;
    if (tg_bridge_url.length() < 8 || WiFi.status() != WL_CONNECTED) return "";

    char mid_buf[24];
    snprintf(mid_buf, sizeof(mid_buf), "%lld", (long long)mid);
    String url = tg_bridge_url + "/photo?chat_id=" + web_url_encode(cid, false) + "&msg_id=" + mid_buf;
    bool is_https = url.startsWith("https://");
    if (is_https) {
        unsigned long tw = millis();
        while (web_tls_busy && millis() - tw < 3000) delay(20);
        if (web_tls_busy) return "";
        web_tls_busy = true;
    }

    WiFi.setSleep(false);
    String saved_spec = "";
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setTimeout(7000);
    if (is_https) {
        WiFiClientSecure *sc = new WiFiClientSecure();
        if (sc) {
            sc->setInsecure();
            sc->setHandshakeTimeout(6);
            if (http.begin(*sc, url)) {
                http.addHeader("Accept-Encoding", "identity");
                http.addHeader("X-Device-Id", tg_device_id());
                if (tg_bridge_session.length() >= 16) http.addHeader("X-TG-Session", tg_bridge_session);
                tg_save_http_jpg_to_gallery(http, out_too_big, saved_spec);
                http.end();
            }
            sc->stop();
            delete sc;
        }
        web_tls_busy = false;
    } else {
        WiFiClient wc;
        if (http.begin(wc, url)) {
            http.addHeader("Accept-Encoding", "identity");
            http.addHeader("X-Device-Id", tg_device_id());
            if (tg_bridge_session.length() >= 16) http.addHeader("X-TG-Session", tg_bridge_session);
            tg_save_http_jpg_to_gallery(http, out_too_big, saved_spec);
            http.end();
        }
        wc.stop();
    }
    return saved_spec;
}

static bool tg_bridge_sync_chats_sync() {
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("GET", "/chats?limit=18", "", resp, code, 8000) || code != 200) {
        return false;
    }
    if (resp.indexOf("\"ok\":true") < 0) return false;
    int arr_p = resp.indexOf("\"chats\":[");
    if (arr_p < 0) return false;

    String open_cid = (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) ? tg_chats[tg_open_chat].chat_id : "";
    int pos = arr_p + 9;
    int dst = 0;
    while (dst < TG_MAX_CHATS) {
        int obj_s = resp.indexOf('{', pos);
        if (obj_s < 0) break;
        int obj_e = tg_skip_json_obj(resp, obj_s);
        if (obj_e <= obj_s) break;
        String blk = resp.substring(obj_s, obj_e);
        pos = obj_e;

        String cid = "", cname = "", cuname = "", clast = "";
        web_json_get_str(blk, "id", cid, 0, NULL, 32);
        if (cid.length() == 0) continue;
        web_json_get_str(blk, "name", cname, 0, NULL, 40);
        web_json_get_str(blk, "username", cuname, 0, NULL, 40);
        web_json_get_str(blk, "last", clast, 0, NULL, 64);
        bool cunread = web_json_get_bool(blk, "unread", false);
        bool cpin = web_json_get_bool(blk, "pinned", false);
        bool cwrite = web_json_get_bool(blk, "can_write", true);

        cname = web_sanitize_utf8(cname);
        cuname = tg_clean_username(cuname);
        clast = web_sanitize_utf8(clast);

        int found = -1;
        for (int j = dst; j < tg_chat_count; j++) {
            if (tg_chats[j].chat_id == cid) {
                found = j;
                break;
            }
        }
        if (found >= 0) {
            if (found != dst) {
                TgChat tmp = tg_chats[dst];
                tg_chats[dst] = tg_chats[found];
                tg_chats[found] = tmp;
            }
        } else {
            if (dst < tg_chat_count && tg_chat_count < TG_MAX_CHATS) {
                tg_chats[tg_chat_count] = tg_chats[dst];
                tg_chat_count++;
            } else if (dst >= tg_chat_count && tg_chat_count < TG_MAX_CHATS) {
                tg_chat_count++;
            }
            tg_chats[dst].msg_count = 0;
            tg_chats[dst].custom_name = false;
            tg_chats[dst].pending_msg = "";
        }

        tg_chats[dst].chat_id = cid;
        tg_chats[dst].username = cuname;
        if (!tg_chats[dst].custom_name && cname.length() > 0) tg_chats[dst].name = cname;
        else if (tg_chats[dst].name.length() == 0) tg_chats[dst].name = cname.length() > 0 ? cname : cid;
        tg_chats[dst].unread = cunread;
        tg_chats[dst].pinned = cpin;
        tg_chats[dst].can_write = cwrite;
        tg_chats[dst].muted = tg_is_chat_muted_id(cid);
        if (tg_chats[dst].msg_count == 0 && clast.length() > 0) {
            tg_chats[dst].msgs[0].from_me = false;
            tg_chats[dst].msgs[0].text = clast;
            tg_chats[dst].msg_count = 1;
        }
        dst++;
    }
    if (dst > 0) tg_chat_count = dst;
    tg_open_chat = -1;
    if (open_cid.length() > 0) {
        for (int i = 0; i < tg_chat_count; i++) {
            if (tg_chats[i].chat_id == open_cid) {
                tg_open_chat = i;
                break;
            }
        }
    }
    tg_save_contacts_nvs();
    tg_save_history_lfs();
    return true;
}

static bool tg_bridge_sync_msgs_sync(const String &cid) {
    if (cid.length() == 0) return false;
    String resp;
    int code = 0;
    int cidx = -1;
    for (int i = 0; i < tg_chat_count; i++) {
        if (tg_chats[i].chat_id == cid) {
            cidx = i;
            break;
        }
    }
    String path = String("/messages?chat_id=") + web_url_encode(cid, false) + "&limit=10";
    if (cidx >= 0 && tg_chats[cidx].username.length() > 0) {
        path += String("&username=") + web_url_encode(tg_chats[cidx].username, false);
    }
    if (!tg_bridge_http_req("GET", path, "", resp, code, 9000) || code != 200) {
        return false;
    }
    int arr_p = resp.indexOf("\"msgs\":[");
    if (arr_p < 0) return false;
    if (cidx < 0) return false;
    tg_chats[cidx].can_write = web_json_get_bool(resp, "can_write", tg_chats[cidx].can_write);

    int pos = arr_p + 8;
    int cnt = 0;
    while (cnt < TG_MAX_MSGS) {
        int obj_s = resp.indexOf('{', pos);
        if (obj_s < 0) break;
        int obj_e = tg_skip_json_obj(resp, obj_s);
        if (obj_e <= obj_s) break;
        String blk = resp.substring(obj_s, obj_e);
        pos = obj_e;

        int64_t mid = web_json_get_i64(blk, "id", 0);
        bool me = web_json_get_bool(blk, "me", false);
        bool has_ph = web_json_get_bool(blk, "photo", false);
        String txt = "";
        web_json_get_str(blk, "text", txt, 0, NULL, 240);
        txt = web_sanitize_utf8(txt);
        txt.trim();

        tg_chats[cidx].msgs[cnt].from_me = me;
        if (has_ph && mid > 0) {
            String cached = tg_dl_cache_find(cid, mid);
            if (cached.length() > 0) {
                tg_chats[cidx].msgs[cnt].text = String("[IMG:") + cached + "]" + (txt.length() > 0 ? (String("\n") + txt) : String(""));
            } else {
                tg_chats[cidx].msgs[cnt].text = String("[TGPH:") + String((long long)mid) + "]" + txt;
            }
        } else {
            tg_chats[cidx].msgs[cnt].text = txt.length() > 0 ? txt : String("...");
        }
        cnt++;
    }
    tg_chats[cidx].msg_count = cnt;
    tg_chats[cidx].unread = false;
    tg_active_photo_msg = -1;
    tg_save_history_lfs();
    return true;
}

static bool tg_bridge_poll_updates_sync() {
    char sbuf[24];
    snprintf(sbuf, sizeof(sbuf), "%lld", (long long)tg_bridge_last_id);
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("GET", String("/updates?since=") + sbuf, "", resp, code, 4500)) return false;
    if (code == 401) {
        tg_bridge_auth_ok = false;
        tg_bridge_status = "Session expired";
        return false;
    }
    if (code != 200 || resp.indexOf("\"ok\":true") < 0) return false;

    int64_t mx = web_json_get_i64(resp, "max_id", tg_bridge_last_id);
    bool first_sync = (tg_bridge_last_id == 0);
    if (mx > tg_bridge_last_id) tg_bridge_last_id = mx;
    if (first_sync) return false;

    int arr_p = resp.indexOf("\"items\":[");
    if (arr_p < 0) return false;
    int pos = arr_p + 9;
    bool got_any = false;

    while (true) {
        int obj_s = resp.indexOf('{', pos);
        if (obj_s < 0) break;
        int obj_e = tg_skip_json_obj(resp, obj_s);
        if (obj_e <= obj_s) break;
        String blk = resp.substring(obj_s, obj_e);
        pos = obj_e;

        int64_t mid = web_json_get_i64(blk, "id", 0);
        String cid = "", sender = "", uname = "", txt = "";
        web_json_get_str(blk, "chat_id", cid, 0, NULL, 32);
        web_json_get_str(blk, "sender", sender, 0, NULL, 40);
        web_json_get_str(blk, "username", uname, 0, NULL, 40);
        web_json_get_str(blk, "text", txt, 0, NULL, 240);
        bool has_ph = web_json_get_bool(blk, "photo", false);

        sender = web_sanitize_utf8(sender);
        uname = tg_clean_username(uname);
        txt = web_sanitize_utf8(txt);
        txt.trim();

        if (has_ph && mid > 0 && cid.length() > 0) {
            String cached = tg_dl_cache_find(cid, mid);
            if (cached.length() > 0) {
                txt = String("[IMG:") + cached + "]" + (txt.length() > 0 ? (String("\n") + txt) : String(""));
            } else {
                txt = String("[TGPH:") + String((long long)mid) + "]" + txt;
            }
        }

        if (cid.length() > 0 && txt.length() > 0) {
            int nxt = (tg_q_head + 1) % TG_QUEUE_LEN;
            if (nxt != tg_q_tail) {
                tg_in_q[tg_q_head].chat_id = cid;
                tg_in_q[tg_q_head].username = uname;
                tg_in_q[tg_q_head].sender = sender.length() > 0 ? sender : cid;
                tg_in_q[tg_q_head].text = txt;
                tg_in_q[tg_q_head].valid = true;
                tg_q_head = nxt;
                got_any = true;
            }
        }
    }
    return got_any;
}

static bool tg_bridge_send_msg_sync(const String &chat_id, const String &text, const String &uname = "") {
    tg_set_send_err("");
    String resp;
    int code = 0;
    String path = String("/send_msg?chat_id=") + web_url_encode(chat_id, false) +
                  "&text=" + web_url_encode(text, false);
    if (uname.length() > 0) {
        path += String("&username=") + web_url_encode(uname, false);
    }
    if (!tg_bridge_http_req("GET", path, "", resp, code, 15000)) {
        tg_set_send_err("Bridge timeout");
        return false;
    }
    if (code == 401) {
        tg_bridge_auth_ok = false;
        tg_set_send_err("Re-login needed");
        return false;
    }
    if (code != 200) {
        String err = "";
        web_json_get_str(resp, "error", err, 0, NULL, 70);
        err = web_sanitize_utf8(err);
        if (err.length() == 0) err = String("HTTP ") + String(code);
        tg_set_send_err(err.c_str());
        return false;
    }
    return true;
}

static bool tg_bridge_send_photo_sync(const char *chat_id) {
    if (tg_bridge_url.length() < 8 || WiFi.status() != WL_CONNECTED) {
        tg_set_photo_err("WiFi/Bridge");
        return false;
    }
    if (!LittleFS.exists("/tg_send.png")) {
        tg_set_photo_err("No PNG");
        return false;
    }
    size_t png_len = 0;
    {
        File pf = LittleFS.open("/tg_send.png", "r");
        if (!pf) { tg_set_photo_err("FS"); return false; }
        png_len = pf.size();
        pf.close();
    }
    if (png_len < 64) { tg_set_photo_err("Bad PNG"); return false; }

    bool is_https = false;
    String host, base_path, host_hdr;
    uint16_t port = 8088;
    if (!tg_bridge_parse_url(tg_bridge_url, is_https, host, port, base_path, host_hdr)) {
        tg_set_photo_err("Bad URL");
        return false;
    }
    if (is_https) {
        unsigned long tw = millis();
        while (web_tls_busy && millis() - tw < 4000) delay(25);
        if (web_tls_busy) { tg_set_photo_err("TLS busy"); return false; }
        web_tls_busy = true;
    }

    WiFi.setSleep(false);
    Client *cli = NULL;
    WiFiClientSecure *sc = NULL;
    WiFiClient *wc = NULL;
    if (is_https) {
        sc = new WiFiClientSecure();
        if (sc) {
            sc->setInsecure();
            sc->setHandshakeTimeout(8);
            sc->setTimeout(12);
            cli = sc;
        }
    } else {
        wc = new WiFiClient();
        if (wc) {
            wc->setTimeout(10);
            cli = wc;
        }
    }

    bool sent_ok = false;
    if (cli && cli->connect(host.c_str(), port)) {
        File pf = LittleFS.open("/tg_send.png", "r");
        if (!pf) {
            tg_set_photo_err("FS open");
        } else {
            String uq = tg_queued_photo_uname.length() > 0 ? (String("&username=") + web_url_encode(tg_queued_photo_uname, false)) : String("");
            String req = String("POST ") + base_path + "/send_photo?chat_id=" + web_url_encode(String(chat_id ? chat_id : ""), false) + uq + " HTTP/1.0\r\n"
                       + "Host: " + host_hdr + "\r\n"
                       + "X-Device-Id: " + tg_device_id() + "\r\n"
                       + (tg_bridge_session.length() >= 16 ? (String("X-TG-Session: ") + tg_bridge_session + "\r\n") : String(""))
                       + "Connection: close\r\n"
                       + "Content-Type: image/png\r\n"
                       + "Content-Length: " + String(png_len) + "\r\n\r\n";
            bool tx_ok = tg_stream_write_all(cli, (const uint8_t *)req.c_str(), req.length());
            while (tx_ok && pf.available()) {
                size_t rd = pf.read(tg_tx_chunk, sizeof(tg_tx_chunk));
                if (rd == 0) break;
                tx_ok = tg_stream_write_all(cli, tg_tx_chunk, rd);
            }
            pf.close();
            if (!tx_ok) {
                tg_set_photo_err("Upload fail");
            } else {
                unsigned long t0 = millis();
                while (!cli->available() && cli->connected() && millis() - t0 < 10000) delay(15);
                String st_ln = cli->readStringUntil('\n');
                if (st_ln.indexOf("200") >= 0) {
                    sent_ok = true;
                    tg_set_photo_err("");
                } else {
                    st_ln.trim();
                    tg_set_photo_err(st_ln.length() > 0 ? st_ln.c_str() : "Bridge err");
                }
            }
        }
        cli->stop();
    } else {
        tg_set_photo_err("Bridge offline");
    }
    if (sc) delete sc;
    if (wc) delete wc;
    if (is_https) web_tls_busy = false;
    return sent_ok;
}

static bool tg_bridge_resolve_username_sync(const String &uname, String &out_cid, String &out_name, String &out_uname) {
    String u = tg_clean_username(uname);
    if (u.length() < 3) return false;
    String resp;
    int code = 0;
    if (!tg_bridge_http_req("GET", String("/resolve?q=") + web_url_encode(u, false), "", resp, code, 6000) || code != 200) {
        return false;
    }
    if (resp.indexOf("\"ok\":true") < 0) return false;
    web_json_get_str(resp, "id", out_cid, 0, NULL, 32);
    web_json_get_str(resp, "name", out_name, 0, NULL, 40);
    out_name = web_sanitize_utf8(out_name);
    web_json_get_str(resp, "username", out_uname, 0, NULL, 40);
    out_uname = tg_clean_username(out_uname);
    return (out_cid.length() > 0);
}

static bool tg_api_send_message_sync(const String &chat_id, const String &text, const String &uname = "") {
    if (tg_mode == 1) return tg_bridge_send_msg_sync(chat_id, text, uname);
    if (!tg_is_valid_token(tg_bot_token) || WiFi.status() != WL_CONNECTED) return false;

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 4000) delay(25);
    if (web_tls_busy) return false;
    web_tls_busy = true;

    WiFi.setSleep(false);
    WiFiClientSecure *client = new WiFiClientSecure();
    if (!client) {
        web_tls_busy = false;
        return false;
    }
    client->setInsecure();
    client->setHandshakeTimeout(10);
    client->setTimeout(12);

    String target_id = chat_id;
    target_id.trim();
    if (!tg_is_numeric_id(target_id) && !target_id.startsWith("@")) {
        target_id = String("@") + target_id;
    }

    String payload = String("{\"chat_id\":\"") + web_escape_json(target_id) +
                     "\",\"text\":\"" + web_escape_json(text) + "\"}";

    int code = 0;
    {
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(12000);
        String url = String("https://api.telegram.org/bot") + tg_bot_token + "/sendMessage";
        if (http.begin(*client, url)) {
            http.addHeader("Content-Type", "application/json");
            http.addHeader("Accept-Encoding", "identity");
            code = http.POST(payload);
            if (code > 0) {
                http.getString();
            }
            http.end();
        }
    }
    client->stop();
    delete client;
    web_tls_busy = false;
    if ((code == 400 || code == 403) && target_id.startsWith("@")) {
        tg_send_need_start_hint = true;
    }
    return (code == 200);
}

// --- Кодирование 96x72 RGB888 спрайта в RFC-валидный PNG без сжатия (0 КБ словаря!) для sendPhoto ---
static uint32_t tg_crc32_calc(const uint8_t *data, size_t len, uint32_t crc = 0xFFFFFFFFu) {
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (-(int32_t)(crc & 1u)));
        }
    }
    return crc;
}

static void tg_put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xFF);
}

static bool tg_tls_write_all(WiFiClientSecure *c, const uint8_t *buf, size_t len) {
    if (!c || len == 0) return (len == 0);
    size_t off = 0;
    unsigned long t0 = millis();
    while (off < len) {
        size_t wr = c->write(buf + off, len - off);
        if (wr > 0) {
            off += wr;
            t0 = millis();
        } else {
            if (!c->connected() || millis() - t0 > 4500) return false;
            delay(10);
        }
    }
    return true;
}

// Построчное кодирование 80x60 картинки в LittleFS /tg_send.png (спрайт только в heap, статика в BSS -> минимум стека!)
static bool tg_prepare_outgoing_png_file(const String &spec) {
    gallery_cleanup();
    if (red_img_sprite) {
        red_img_sprite->deleteSprite();
        delete red_img_sprite;
        red_img_sprite = NULL;
    }
    if (tg_img_sprite) {
        tg_img_sprite->deleteSprite();
        delete tg_img_sprite;
        tg_img_sprite = NULL;
    }
    init_internal_storage();
    if (!lfs_mounted) { tg_set_photo_err("FS"); return false; }

    if (LittleFS.exists("/tmp_red.jpg")) LittleFS.remove("/tmp_red.jpg");

    bool is_sd = spec.startsWith("sd:");
    String path = is_sd ? spec.substring(3) : (spec.startsWith("int:") ? spec.substring(4) : spec);
    if (get_media_file_size(is_sd, path) > MAX_SAFE_IMAGE_BYTES) {
        tg_set_photo_err("Too big (>350KB)");
        return false;
    }

    const int PW = 80;
    const int PH = 60;
    lgfx::LGFX_Sprite *spr = new lgfx::LGFX_Sprite();
    if (!spr) {
        tg_set_photo_err("RAM");
        return false;
    }
    spr->setColorDepth(lgfx::rgb565_nonswapped);
    if (!spr->createSprite(PW, PH)) {
        delete spr;
        tg_set_photo_err("RAM");
        return false;
    }
    if (!render_image_file_to_sprite(is_sd, path, spr, PW, PH, 0x18181Bu)) {
        spr->deleteSprite();
        delete spr;
        tg_set_photo_err("Decode");
        return false;
    }

    File out = LittleFS.open("/tg_send.png", "w");
    if (!out) {
        spr->deleteSprite();
        delete spr;
        tg_set_photo_err("Flash full");
        return false;
    }

    const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    size_t wr_ok = out.write(sig, 8);

    // IHDR (25 байт)
    uint8_t ihdr[25];
    tg_put_be32(ihdr, 13);
    memcpy(ihdr + 4, "IHDR", 4);
    tg_put_be32(ihdr + 8, PW);
    tg_put_be32(ihdr + 12, PH);
    ihdr[16] = 8; ihdr[17] = 2; ihdr[18] = 0; ihdr[19] = 0; ihdr[20] = 0;
    tg_put_be32(ihdr + 21, ~tg_crc32_calc(ihdr + 4, 17));
    wr_ok += out.write(ihdr, 25);

    // IDAT заголовок + потоковый CRC32 + Adler32 (без malloc и без массивов на стеке!)
    const uint32_t raw_len = (uint32_t)PH * (1 + PW * 3); // 14,460 байт
    const uint32_t idat_len = 2 + 5 + raw_len + 4;        // 14,471 байт
    uint8_t len4[4];
    tg_put_be32(len4, idat_len);
    wr_ok += out.write(len4, 4);

    uint16_t r16 = (uint16_t)raw_len;
    uint16_t nr16 = (uint16_t)(~r16);
    uint8_t idat_hdr[11] = {
        'I','D','A','T',
        0x78, 0x01, 0x01,
        (uint8_t)(r16 & 0xFF), (uint8_t)(r16 >> 8),
        (uint8_t)(nr16 & 0xFF), (uint8_t)(nr16 >> 8)
    };
    uint32_t dcrc = tg_crc32_calc(idat_hdr, 11, 0xFFFFFFFFu);
    wr_ok += out.write(idat_hdr, 11);

    uint32_t s1 = 1, s2 = 0;
    const uint16_t *buf565 = (const uint16_t *)spr->getBuffer();
    for (int y = 0; y < PH; y++) {
        size_t q = 0;
        tg_png_scan[q++] = 0x00;
        s2 = (s2 + s1) % 65521u;
        for (int x = 0; x < PW; x++) {
            uint16_t px = buf565[y * PW + x];
            uint8_t r = (uint8_t)(((px >> 11) & 0x1F) * 255 / 31);
            uint8_t g = (uint8_t)(((px >> 5)  & 0x3F) * 255 / 63);
            uint8_t b = (uint8_t)((px         & 0x1F) * 255 / 31);
            tg_png_scan[q++] = r; s1 = (s1 + r) % 65521u; s2 = (s2 + s1) % 65521u;
            tg_png_scan[q++] = g; s1 = (s1 + g) % 65521u; s2 = (s2 + s1) % 65521u;
            tg_png_scan[q++] = b; s1 = (s1 + b) % 65521u; s2 = (s2 + s1) % 65521u;
        }
        dcrc = tg_crc32_calc(tg_png_scan, q, dcrc);
        wr_ok += out.write(tg_png_scan, q);
    }
    spr->deleteSprite();
    delete spr;

    uint8_t adler4[4];
    tg_put_be32(adler4, (s2 << 16) | s1);
    dcrc = tg_crc32_calc(adler4, 4, dcrc);
    wr_ok += out.write(adler4, 4);

    uint8_t crc4[4];
    tg_put_be32(crc4, ~dcrc);
    wr_ok += out.write(crc4, 4);

    const uint8_t iend[12] = {0,0,0,0,'I','E','N','D',0xAE,0x42,0x60,0x82};
    wr_ok += out.write(iend, 12);
    out.close();

    File chk = LittleFS.open("/tg_send.png", "r");
    size_t fsz = chk ? chk.size() : 0;
    if (chk) chk.close();
    if (wr_ok < 14000 || fsz < 14000) {
        tg_set_photo_err("Flash full");
        return false;
    }
    Serial.printf("[TG PNG] ready len=%u heap=%u\n", (unsigned)fsz, (unsigned)ESP.getFreeHeap());
    return true;
}

static bool tg_api_send_photo_sync(const char *chat_id) {
    if (tg_mode == 1) return tg_bridge_send_photo_sync(chat_id);
    if (!tg_is_valid_token(tg_bot_token) || WiFi.status() != WL_CONNECTED) {
        tg_set_photo_err("WiFi/Token");
        return false;
    }
    if (!LittleFS.exists("/tg_send.png")) {
        tg_set_photo_err("No PNG");
        return false;
    }

    size_t png_len = 0;
    {
        File pf = LittleFS.open("/tg_send.png", "r");
        if (!pf) { tg_set_photo_err("FS"); return false; }
        png_len = pf.size();
        pf.close(); // Закрываем файл ДО TLS handshake, чтобы не держать буферы FS в пике памяти!
    }
    if (png_len < 64) { tg_set_photo_err("Bad PNG"); return false; }

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 4500) delay(25);
    if (web_tls_busy) { tg_set_photo_err("TLS busy"); return false; }
    web_tls_busy = true;

    String target_id = String(chat_id ? chat_id : "");
    target_id.trim();
    if (!tg_is_numeric_id(target_id) && !target_id.startsWith("@")) {
        target_id = String("@") + target_id;
    }

    Serial.printf("[TG sendPhoto] start heap=%u blk=%u len=%u\n",
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMaxAllocHeap(),
                  (unsigned)png_len);

    WiFi.setSleep(false);
    WiFiClientSecure *client = new WiFiClientSecure();
    bool sent_ok = false;
    if (client) {
        client->setInsecure();
        client->setHandshakeTimeout(12);
        client->setTimeout(15);

        if (client->connect("api.telegram.org", 443)) {
            File pf = LittleFS.open("/tg_send.png", "r");
            if (!pf) {
                tg_set_photo_err("FS open");
            } else {
                String boundary = "----LymoPhoneTG77";
                String head_part = String("--") + boundary + "\r\n"
                                 + "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n"
                                 + target_id + "\r\n"
                                 + "--" + boundary + "\r\n"
                                 + "Content-Disposition: form-data; name=\"photo\"; filename=\"lymo_photo.png\"\r\n"
                                 + "Content-Type: image/png\r\n\r\n";
                String tail_part = String("\r\n--") + boundary + "--\r\n";
                size_t content_len = head_part.length() + png_len + tail_part.length();

                String req = String("POST /bot") + tg_bot_token + "/sendPhoto HTTP/1.0\r\n"
                           + "Host: api.telegram.org\r\n"
                           + "User-Agent: OrbitalOS-ESP32/2.0\r\n"
                           + "Connection: close\r\n"
                           + "Content-Type: multipart/form-data; boundary=" + boundary + "\r\n"
                           + "Content-Length: " + String(content_len) + "\r\n\r\n";

                bool tx_ok = tg_tls_write_all(client, (const uint8_t *)req.c_str(), req.length());
                if (tx_ok) tx_ok = tg_tls_write_all(client, (const uint8_t *)head_part.c_str(), head_part.length());

                // Стримим по 512 байт через статический буфер — 0 байт стека!
                while (tx_ok && pf.available()) {
                    size_t rd = pf.read(tg_tx_chunk, sizeof(tg_tx_chunk));
                    if (rd == 0) break;
                    tx_ok = tg_tls_write_all(client, tg_tx_chunk, rd);
                }
                pf.close();
                if (tx_ok) tx_ok = tg_tls_write_all(client, (const uint8_t *)tail_part.c_str(), tail_part.length());

                if (!tx_ok) {
                    tg_set_photo_err("Upload interrupted");
                    Serial.println("[TG sendPhoto] write interrupted!");
                } else {
                    unsigned long t0 = millis();
                    while (!client->available() && client->connected() && millis() - t0 < 12000) delay(15);
                    String status_ln = client->readStringUntil('\n');
                    status_ln.trim();

                    String resp_body = "";
                    resp_body.reserve(320);
                    unsigned long tr = millis();
                    while ((client->available() || client->connected()) && resp_body.length() < 300 && millis() - tr < 1500) {
                        if (client->available()) {
                            resp_body += (char)client->read();
                        } else {
                            delay(5);
                        }
                    }

                    Serial.printf("[TG sendPhoto] status=%s body=%s\n", status_ln.c_str(), resp_body.c_str());
                    if (status_ln.indexOf("200") >= 0) {
                        sent_ok = true;
                        tg_set_photo_err("");
                    } else if ((status_ln.indexOf("400") >= 0 || status_ln.indexOf("403") >= 0) && target_id.startsWith("@")) {
                        tg_send_need_start_hint = true;
                        tg_set_photo_err("");
                    } else {
                        String desc = "";
                        web_json_get_str(resp_body, "description", desc, 0, NULL, 120);
                        String err_s = desc.length() > 0 ? web_sanitize_utf8(desc) : (status_ln.length() > 0 ? status_ln : String("No response"));
                        tg_set_photo_err(err_s.c_str());
                    }
                }
            }
            client->stop();
        } else {
            tg_set_photo_err("TLS/RAM error");
            Serial.println("[TG sendPhoto] TLS connect failed!");
        }
        delete client;
    } else {
        tg_set_photo_err("RAM");
    }
    web_tls_busy = false;
    return sent_ok;
}

// Скачивание входящего фото по запросу с проверкой размера и сохранением на Flash или SD
static String tg_download_incoming_photo_sync(const String &file_id, bool &out_too_big) {
    out_too_big = false;
    if (file_id.length() < 8 || !tg_is_valid_token(tg_bot_token) || WiFi.status() != WL_CONNECTED) return "";

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 4000) delay(25);
    if (web_tls_busy) return "";
    web_tls_busy = true;

    String file_path = "";
    int64_t rsize = 0;
    WiFi.setSleep(false);
    WiFiClientSecure *client = new WiFiClientSecure();
    if (!client) {
        web_tls_busy = false;
        return "";
    }
    client->setInsecure();
    client->setHandshakeTimeout(8);
    client->setTimeout(8);

    {
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(7000);
        String url = String("https://api.telegram.org/bot") + tg_bot_token + "/getFile?file_id=" + web_url_encode(file_id, false);
        if (http.begin(*client, url)) {
            http.addHeader("Accept-Encoding", "identity");
            if (http.GET() == 200) {
                String js = http.getString();
                rsize = web_json_get_i64(js, "file_size", 0);
                web_json_get_str(js, "file_path", file_path, 0, NULL, 220);
            }
            http.end();
        }
    }
    client->stop();
    delete client;

    if (rsize > 4LL * 1024LL * 1024LL) {
        out_too_big = true;
        web_tls_busy = false;
        return "";
    }
    if (file_path.length() == 0) {
        web_tls_busy = false;
        return "";
    }

    String raw_tg_url = String("https://api.telegram.org/file/bot") + tg_bot_token + "/" + file_path;
    String proxy_url = String("http://wsrv.nl/?url=") + web_url_encode(raw_tg_url, false) +
                       "&w=128&h=96&fit=contain&cbg=182533&output=jpg&q=74";

    String saved_spec = "";
    {
        WiFiClient wc;
        HTTPClient http;
        http.useHTTP10(true);
        http.setReuse(false);
        http.setTimeout(8000);
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        if (http.begin(wc, proxy_url)) {
            http.addHeader("Accept-Encoding", "identity");
            bool dummy_big = false;
            tg_save_http_jpg_to_gallery(http, dummy_big, saved_spec);
            if (dummy_big) out_too_big = true;
            http.end();
        }
        wc.stop();
    }
    web_tls_busy = false;
    return saved_spec;
}
static void tg_api_poll_updates_sync() {
    if (!tg_is_valid_token(tg_bot_token) || WiFi.status() != WL_CONNECTED) return;
    if (web_tls_busy || gem_bg_running) return;
    web_tls_busy = true;

    WiFi.setSleep(false);
    WiFiClientSecure *client = new WiFiClientSecure();
    if (!client) {
        web_tls_busy = false;
        return;
    }
    client->setInsecure();
    client->setHandshakeTimeout(6);
    client->setTimeout(5);

    String resp = "";
    int code = 0;
    {
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(4000);
        String url = String("https://api.telegram.org/bot") + tg_bot_token + "/getUpdates?limit=6&timeout=0";
        if (tg_last_update_id > 0) {
            char off_buf[28];
            snprintf(off_buf, sizeof(off_buf), "%lld", (long long)(tg_last_update_id + 1));
            url += String("&offset=") + off_buf;
        }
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
    web_tls_busy = false;

    resp.trim();
    // КРИТИЧНО: если пакет оборвался по сети — НЕ двигаем tg_last_update_id, чтобы на следующем опросе дочитать без потерь!
    if (code != 200 || !resp.endsWith("}") || resp.indexOf("\"ok\":true") < 0) return;

    int pos = resp.indexOf("\"result\"");
    if (pos < 0) return;

    while (true) {
        int upos = resp.indexOf("\"update_id\":", pos);
        if (upos < 0) break;
        int next_u = resp.indexOf("\"update_id\":", upos + 12);
        int end_blk = (next_u > upos) ? next_u : (int)resp.length();

        int num_p = upos + 12;
        while (num_p < end_blk && resp[num_p] == ' ') num_p++;
        int64_t uid = strtoll(resp.c_str() + num_p, NULL, 10);
        if (uid > tg_last_update_id) tg_last_update_id = uid;

        String block = resp.substring(upos, end_blk);
        int cpos = block.indexOf("\"chat\":");
        if (cpos >= 0) {
            int chat_end = tg_skip_json_obj(block, cpos + 6);
            String chat_blk = block.substring(cpos, chat_end);

            int idp = chat_blk.indexOf("\"id\":");
            String cid = "";
            if (idp >= 0) {
                idp += 5;
                while (idp < (int)chat_blk.length() && chat_blk[idp] == ' ') idp++;
                while (idp < (int)chat_blk.length() && ((chat_blk[idp] >= '0' && chat_blk[idp] <= '9') || chat_blk[idp] == '-')) {
                    cid += chat_blk[idp++];
                }
            }

            String chat_type = "";
            web_json_get_str(chat_blk, "type", chat_type, 0, NULL, 24);

            String sender = "";
            if (!web_json_get_str(chat_blk, "title", sender, 0, NULL, 80)) {
                if (!web_json_get_str(chat_blk, "first_name", sender, 0, NULL, 80)) {
                    web_json_get_str(chat_blk, "username", sender, 0, NULL, 80);
                }
            }
            sender = web_sanitize_utf8(sender);

            String uname = "";
            web_json_get_str(chat_blk, "username", uname, 0, NULL, 60);
            if (uname.length() == 0 && (chat_type == "private" || chat_type.length() == 0)) {
                int fpos = block.indexOf("\"from\":");
                if (fpos >= 0 && fpos < cpos) {
                    int from_end = tg_skip_json_obj(block, fpos + 6);
                    if (from_end <= cpos) {
                        String from_blk = block.substring(fpos, from_end);
                        web_json_get_str(from_blk, "username", uname, 0, NULL, 60);
                    }
                }
            }
            uname = tg_clean_username(uname);

            int txt_search_from = chat_end;
            int rpl = block.indexOf("\"reply_to_message\":", chat_end);
            if (rpl >= 0) {
                txt_search_from = tg_skip_json_obj(block, rpl + 18);
            }

            String photo_fid = "";
            int ph_pos = block.indexOf("\"photo\":[", txt_search_from);
            if (ph_pos >= 0) {
                int ph_end = block.indexOf(']', ph_pos);
                if (ph_end < 0) ph_end = (int)block.length();
                int f1_end = ph_pos;
                String fid1 = "", fid2 = "";
                if (web_json_get_str(block, "file_id", fid1, ph_pos, &f1_end, 160)) {
                    photo_fid = fid1;
                    // Берём 2-й размер (~320px) если есть, чтобы картинка была чёткой!
                    if (f1_end < ph_end && web_json_get_str(block, "file_id", fid2, f1_end, NULL, 160)) {
                        if (fid2.length() >= 8) photo_fid = fid2;
                    }
                }
            }

            String mtxt = "";
            if (!web_json_get_str(block, "text", mtxt, txt_search_from, NULL, 4096)) {
                web_json_get_str(block, "caption", mtxt, txt_search_from, NULL, 4096);
            }
            mtxt = web_sanitize_utf8(mtxt);
            mtxt.trim();

            if (photo_fid.length() >= 8) {
                mtxt = String("[TGBPH:") + photo_fid + "]" + mtxt;
            } else if (mtxt.length() == 0) {
                if (block.indexOf("\"voice\":", txt_search_from) >= 0) mtxt = "[Voice]";
                else if (block.indexOf("\"sticker\":", txt_search_from) >= 0) mtxt = "[Sticker]";
            }

            if (cid.length() > 0 && mtxt.length() > 0) {
                if (mtxt == "/id") {
                    tg_api_send_message_sync(cid, String("Your Telegram Chat ID: ") + cid);
                }

                int nxt = (tg_q_head + 1) % TG_QUEUE_LEN;
                if (nxt != tg_q_tail) {
                    tg_in_q[tg_q_head].chat_id = cid;
                    tg_in_q[tg_q_head].username = uname;
                    tg_in_q[tg_q_head].sender = sender.length() > 0 ? sender : (uname.length() > 0 ? (String("@") + uname) : cid);
                    tg_in_q[tg_q_head].text = mtxt;
                    tg_in_q[tg_q_head].valid = true;
                    tg_q_head = nxt;
                }

                if (tg_ai_autoreply && gemini_is_valid_key(gem_api_key) && !mtxt.startsWith("[IMG:") && !mtxt.startsWith("[TGPH:") && !mtxt.startsWith("[TGBPH:")) {
                    String ai_ans = gemini_ask_api(mtxt);
                    if (ai_ans.length() > 0) {
                        tg_api_send_message_sync(cid, ai_ans);
                        int nxt2 = (tg_q_head + 1) % TG_QUEUE_LEN;
                        if (nxt2 != tg_q_tail) {
                            tg_in_q[tg_q_head].chat_id = cid;
                            tg_in_q[tg_q_head].sender = "__AI_SELF__";
                            tg_in_q[tg_q_head].text = String("[AI] ") + ai_ans;
                            tg_in_q[tg_q_head].valid = true;
                            tg_q_head = nxt2;
                        }
                    }
                }
            }
        }
        pos = end_blk;
    }
}

static bool tg_api_resolve_username_sync(const String &uname, String &out_cid, String &out_name, String &out_uname) {
    String u = tg_clean_username(uname);
    if (tg_mode == 1) return tg_bridge_resolve_username_sync(u, out_cid, out_name, out_uname);
    if (u.length() < 3 || !tg_is_valid_token(tg_bot_token) || WiFi.status() != WL_CONNECTED) return false;

    unsigned long tw = millis();
    while (web_tls_busy && millis() - tw < 1500) {
        lv_timer_handler();
        delay(20);
    }
    if (web_tls_busy) return false;
    web_tls_busy = true;

    bool ok = false;
    WiFi.setSleep(false);
    WiFiClientSecure *client = new WiFiClientSecure();
    if (client) {
        client->setInsecure();
        client->setHandshakeTimeout(5);
        client->setTimeout(5);
        {
            HTTPClient http;
            http.setReuse(false);
            http.setTimeout(4500);
            String url = String("https://api.telegram.org/bot") + tg_bot_token + "/getChat?chat_id=%40" + web_url_encode(u, false);
            if (http.begin(*client, url)) {
                http.addHeader("Accept-Encoding", "identity");
                if (http.GET() == 200) {
                    String resp = http.getString();
                    int rpos = resp.indexOf("\"result\":");
                    if (resp.indexOf("\"ok\":true") >= 0 && rpos >= 0) {
                        int rend = tg_skip_json_obj(resp, rpos + 8);
                        String res_blk = resp.substring(rpos, rend);
                        int idp = res_blk.indexOf("\"id\":");
                        if (idp >= 0) {
                            idp += 5;
                            while (idp < (int)res_blk.length() && res_blk[idp] == ' ') idp++;
                            while (idp < (int)res_blk.length() && ((res_blk[idp] >= '0' && res_blk[idp] <= '9') || res_blk[idp] == '-')) {
                                out_cid += res_blk[idp++];
                            }
                        }
                        if (!web_json_get_str(res_blk, "title", out_name, 0, NULL, 80)) {
                            web_json_get_str(res_blk, "first_name", out_name, 0, NULL, 80);
                        }
                        out_name = web_sanitize_utf8(out_name);
                        web_json_get_str(res_blk, "username", out_uname, 0, NULL, 60);
                        out_uname = tg_clean_username(out_uname);
                        if (out_cid.length() > 0) ok = true;
                    }
                }
                http.end();
            }
        }
        client->stop();
        delete client;
    }
    web_tls_busy = false;
    return ok;
}

static void tg_trigger_poll_now() {
    tg_poll_requested = true;
}

static void tg_send_message_async(const String &chat_id, const String &text, const String &uname = "") {
    if (text.length() == 0 || chat_id.length() == 0) return;
    tg_queued_msg_chat = chat_id;
    tg_queued_msg_uname = uname;
    tg_queued_msg_text = text;
    tg_set_send_err("");
    tg_has_queued_msg = true;
}

static void tg_send_photo_async(const String &chat_id, const String &spec, const String &uname = "") {
    if (spec.length() == 0 || chat_id.length() == 0) return;
    tg_queued_photo_chat = chat_id;
    tg_queued_photo_uname = uname;
    tg_queued_photo_spec = spec;
    tg_photo_err_buf[0] = '\0';
    tg_photo_sending = true;
    tg_has_queued_photo_prep = true;
}

static String tg_format_msg_preview(const String &raw) {
    if (raw.startsWith("[IMG:") || raw.startsWith("[TGPH:") || raw.startsWith("[TGBPH:")) {
        int brk = raw.indexOf(']');
        String cap = (brk >= 0 && brk + 1 < (int)raw.length()) ? raw.substring(brk + 1) : "";
        cap.trim();
        String ptag = web_tr("[Photo]", "[Фото]", "[Фото]", "[Foto]");
        return cap.length() > 0 ? (ptag + " " + cap) : ptag;
    }
    return raw;
}

static String tg_first_letter(const String &s) {
    if (s.length() == 0) return "?";
    uint8_t b0 = (uint8_t)s[0];
    if (b0 < 0x80) {
        char c = s[0];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        return String(c);
    }
    if ((b0 & 0xE0) == 0xC0 && s.length() >= 2) return s.substring(0, 2);
    if ((b0 & 0xF0) == 0xE0 && s.length() >= 3) return s.substring(0, 3);
    return "?";
}

static uint32_t tg_avatar_color(int idx) {
    static const uint32_t cols[6] = {
        0x3B82F6, 0x10B981, 0xF59E0B, 0x8B5CF6, 0xEC4899, 0x06B6D4
    };
    return cols[(idx < 0 ? 0 : idx) % 6];
}

static const char *TG_STICKERS[10] = {
    "^_^", "0_0", ">_<", "O_o", ":D",
    "<3",  "T_T", "B-)", "\\o/", "*_*"
};

static void telegram_loop_tick() {
    static bool first_init = false;
    if (!first_init) {
        first_init = true;
        tg_load_bridge_cfg(false);
        tg_load_contacts_nvs();
        Preferences wprefs;
        wprefs.begin("orbital_os", true);
        String saved = wprefs.getString("tg_token", "");
        wprefs.end();
        String cl = tg_extract_bot_token(saved);
        if (cl.length() >= 35) {
            tg_bot_token = cl;
            tg_token_loaded = true;
        }
        if (tg_mode == 1 && tg_bridge_session.length() >= 16) {
            tg_bridge_auth_ok = true;
        }
    }

    // Безопасная отложенная перерисовка Telegram вне LVGL LV_EVENT_* коллбэков (убирает вылеты при кликах!)
    if (tg_ui_dirty) {
        tg_ui_dirty = false;
        if (tg_screen_active) {
            load_telegram_app();
            return;
        }
    }

    bool ui_needs_refresh = false;
    bool force_auth_ui = false;

    // 0. Операции авторизации / синхронизации Personal Account (Bridge) на Core 1
    if (tg_bridge_action != 0 && !web_tls_busy && !ota_web_active && WiFi.status() == WL_CONNECTED) {
        int act = tg_bridge_action;
        String arg = tg_bridge_arg;
        tg_bridge_action = 0;
        tg_bridge_arg = "";
        lv_timer_handler();
        if (act == 1) tg_bridge_health_sync();
        else if (act == 2) tg_bridge_auth_phone_sync(arg);
        else if (act == 3) tg_bridge_auth_code_sync(arg);
        else if (act == 4) tg_bridge_auth_password_sync(arg);
        else if (act == 5) tg_bridge_auth_logout_sync();
        else if (act == 6) tg_bridge_auth_qr_start_sync();
        force_auth_ui = true;
    }

    if (tg_screen_active && tg_qr_active && tg_qr_size > 0 && !tg_bridge_auth_ok &&
        tg_bridge_action == 0 && !web_tls_busy && !ota_web_active && WiFi.status() == WL_CONNECTED &&
        (millis() - tg_qr_last_poll_ms >= 2500UL)) {
        tg_qr_last_poll_ms = millis();
        if (tg_bridge_auth_qr_poll_sync()) force_auth_ui = true;
    }

    if (tg_mode == 1 && tg_bridge_auth_ok && tg_bridge_need_chats && !web_tls_busy && !ota_web_active && WiFi.status() == WL_CONNECTED) {
        tg_bridge_need_chats = false;
        lv_timer_handler();
        if (tg_bridge_sync_chats_sync()) ui_needs_refresh = true;
    }

    if (tg_mode == 1 && tg_bridge_auth_ok && tg_bridge_need_msgs && !web_tls_busy && !ota_web_active && WiFi.status() == WL_CONNECTED) {
        String mc = tg_bridge_msgs_cid;
        tg_bridge_need_msgs = false;
        tg_bridge_msgs_cid = "";
        lv_timer_handler();
        if (tg_bridge_sync_msgs_sync(mc)) ui_needs_refresh = true;
    }

    // 1. Безопасная отправка текстового сообщения на Core 1 (избегает крашей Core 0 и гонок по стеку/куче!)
    if (tg_has_queued_msg && !tg_bg_busy && !web_tls_busy && !ota_web_active) {
        tg_has_queued_msg = false;
        String q_cid = tg_queued_msg_chat;
        String q_uname = tg_queued_msg_uname;
        String q_txt = tg_queued_msg_text;
        tg_queued_msg_chat = "";
        tg_queued_msg_uname = "";
        tg_queued_msg_text = "";

        lv_timer_handler();
        bool sent_ok = tg_api_send_message_sync(q_cid, q_txt, q_uname);
        if (sent_ok) {
            tg_last_poll_ms = 0;
            speaker_play_send();
        }
        if (!sent_ok && !tg_send_need_start_hint && tg_send_err_buf[0] != '\0') {
            int cidx = (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) ? tg_open_chat : -1;
            if (cidx >= 0) {
                tg_push_chat_msg(cidx, false, String(web_tr("[Send error] ", "[Ошибка отправки] ", "[Помилка надсилання] ", "[Sende-Fehler] ")) + tg_send_err_buf);
            }
            tg_send_err_buf[0] = '\0';
        }
        if (tg_send_need_start_hint) {
            tg_send_need_start_hint = false;
            int cidx = (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) ? tg_open_chat : tg_find_or_add_chat(q_cid, "", "");
            if (cidx >= 0 && cidx < tg_chat_count) {
                tg_chats[cidx].pending_msg = q_txt;
                tg_push_chat_msg(cidx, false, web_tr(
                    "[Telegram] Ask this @user to tap Start in your bot once - your message will send right after!",
                    "[Telegram] Попроси этот @юз 1 раз нажать Start у твоего бота - чат сразу свяжется и сообщение улетит!",
                    "[Telegram] Попроси цей @юз 1 раз натиснути Start у твоєму боті!",
                    "[Telegram] Dieser @user muss 1x Start in deinem Bot tippen!"
                ));
            }
        }
        ui_needs_refresh = true;
    }

    // 2. Безопасная подготовка и отправка фото строго на Core 1 (0 гонок между ядрами и без vTaskDelete краша!)
    if (tg_has_queued_photo_prep && !tg_bg_busy && !web_tls_busy && !ota_web_active) {
        tg_has_queued_photo_prep = false;
        tg_set_photo_err("");
        String prep_cid = tg_queued_photo_chat;
        String prep_spec = tg_queued_photo_spec;
        tg_queued_photo_chat = "";
        tg_queued_photo_spec = "";

        lv_timer_handler(); // Даём LVGL отрисовать "Отправка фото..." до сетевого запроса
        if (tg_prepare_outgoing_png_file(prep_spec)) {
            tg_api_send_photo_sync(prep_cid.c_str());
        } else {
            Serial.printf("[TG] Prep /tg_send.png fail: %s\n", tg_photo_err_buf);
        }
        tg_photo_sending = false;

        if (tg_send_need_start_hint) {
            tg_send_need_start_hint = false;
            int cidx = (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) ? tg_open_chat : tg_find_or_add_chat(prep_cid, "", "");
            if (cidx >= 0 && cidx < tg_chat_count) {
                tg_push_chat_msg(cidx, false, web_tr(
                    "[Telegram] Ask this @user to tap Start in your bot once - your photo will send after /start!",
                    "[Telegram] Попроси этот @юз 1 раз нажать Start у твоего бота!",
                    "[Telegram] Попроси цей @юз 1 раз натиснути Start у твоєму боті!",
                    "[Telegram] Dieser @user muss 1x Start in deinem Bot tippen!"
                ));
            }
        } else if (tg_photo_err_buf[0] != '\0') {
            String err_txt = String(tg_photo_err_buf);
            tg_photo_err_buf[0] = '\0';
            int cidx = (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) ? tg_open_chat : tg_find_or_add_chat(prep_cid, "", "");
            if (cidx >= 0 && cidx < tg_chat_count) {
                tg_push_chat_msg(cidx, false,
                    String(web_tr("[Photo error] ", "[Ошибка фото] ", "[Помилка фото] ", "[Foto-Fehler] ")) + err_txt);
            }
        }
        ui_needs_refresh = true;
    }

    // 2.5. Скачивание фото по кнопке "Скачать" на Core 1 (в выбранное хранилище Flash/SD!)
    if (tg_queued_dl_chat >= 0 && !web_tls_busy && !ota_web_active && WiFi.status() == WL_CONNECTED) {
        int dc = tg_queued_dl_chat;
        int dm = tg_queued_dl_msg;
        tg_queued_dl_chat = -1;
        tg_queued_dl_msg = -1;
        if (dc >= 0 && dc < tg_chat_count && dm >= 0 && dm < tg_chats[dc].msg_count) {
            tg_dl_in_progress = true;
            tg_dl_target_chat = dc;
            tg_dl_target_msg = dm;
            lv_timer_handler();

            String mraw = tg_chats[dc].msgs[dm].text;
            int brk = mraw.indexOf(']');
            if (brk > 5) {
                String cap = (brk + 1 < (int)mraw.length()) ? mraw.substring(brk + 1) : "";
                cap.trim();
                bool too_big = false;
                String spec = "";
                int64_t mid = 0;
                if (mraw.startsWith("[TGPH:")) {
                    mid = strtoll(mraw.substring(6, brk).c_str(), NULL, 10);
                    if (mid > 0) spec = tg_bridge_download_photo_sync(tg_chats[dc].chat_id, mid, too_big);
                } else if (mraw.startsWith("[TGBPH:")) {
                    String fid = mraw.substring(7, brk);
                    spec = tg_download_incoming_photo_sync(fid, too_big);
                }

                if (spec.length() > 0) {
                    if (mid > 0) tg_dl_cache_put(tg_chats[dc].chat_id, mid, spec);
                    tg_chats[dc].msgs[dm].text =
                        String("[IMG:") + spec + "]" + (cap.length() > 0 ? (String("\n") + cap) : String(""));
                    tg_active_photo_msg = dm;
                    tg_save_history_lfs();
                } else if (too_big) {
                    String bmsg = web_tr("[Photo >4MB - too large]", "[Фото >4МБ - слишком большой]", "[Фото >4МБ - завеликий]", "[Foto >4MB]");
                    tg_chats[dc].msgs[dm].text = cap.length() > 0 ? (bmsg + " " + cap) : bmsg;
                }
            }
            tg_dl_in_progress = false;
            tg_dl_target_chat = -1;
            tg_dl_target_msg = -1;
            ui_needs_refresh = true;
        }
    }

    if (tg_send_done_flag && !tg_photo_sending) {
        tg_send_done_flag = false;
        ui_needs_refresh = true;
    }

    while (tg_q_tail != tg_q_head) {
        TgIncomingEvent ev = tg_in_q[tg_q_tail];
        tg_q_tail = (tg_q_tail + 1) % TG_QUEUE_LEN;
        if (!ev.valid) continue;

        if (ev.sender == "__AI_SELF__") {
            int idx = tg_find_or_add_chat(ev.chat_id, "", ev.username);
            if (idx >= 0) {
                tg_push_chat_msg(idx, true, ev.text);
                ui_needs_refresh = true;
            }
        } else {
            int idx = tg_find_or_add_chat(ev.chat_id, ev.sender, ev.username);
            if (idx >= 0) {
                tg_push_chat_msg(idx, false, ev.text);
                if (tg_chats[idx].pending_msg.length() > 0 && tg_is_numeric_id(tg_chats[idx].chat_id)) {
                    String pm = tg_chats[idx].pending_msg;
                    tg_chats[idx].pending_msg = "";
                    tg_send_message_async(tg_chats[idx].chat_id, pm);
                }
                if (!(tg_screen_active && tg_open_chat == idx && tg_input_mode == 0)) {
                    tg_chats[idx].unread = true;
                    String clean_prev = tg_format_msg_preview(ev.text);
                    String preview = clean_prev.length() > 48 ? (clean_prev.substring(0, 45) + "...") : clean_prev;
                    if (!dnd_enabled && !tg_chats[idx].muted) {
                        push_telegram_lock_notification(tg_chats[idx].name, preview, idx);
                        show_telegram_toast_banner(tg_chats[idx].name, preview, idx);
                    }
                }
                ui_needs_refresh = true;
            }
        }
    }

    if (tg_screen_active && (force_auth_ui || (ui_needs_refresh && tg_input_mode == 0 && !tg_photo_picker_open && !tg_settings_open && !tg_qr_active))) {
        load_telegram_app();
    }

    // Быстрый безопасный опрос входящих на Core 1 в момент покоя экрана
    bool can_poll = false;
    if (!ota_web_active && !web_tls_busy && !gem_bg_running && !tg_ui_dirty &&
        !tg_has_queued_msg && !tg_has_queued_photo_prep && !tg_photo_sending &&
        !tg_dl_in_progress && tg_queued_dl_chat < 0 &&
        !tg_has_pending_photo && tg_bridge_action == 0 && WiFi.status() == WL_CONNECTED &&
        tg_input_mode == 0 && !tg_photo_picker_open && !tg_settings_open && !tg_qr_active) {
        can_poll = (tg_mode == 1) ? (tg_bridge_url.length() >= 8 && tg_bridge_auth_ok) : tg_token_loaded;
    }

    if (can_poll) {
        uint32_t idle_ms = lv_disp_get_inactive_time(NULL);
        bool is_cloud = tg_bridge_url.startsWith("https://");
        bool in_open = (tg_screen_active && tg_open_chat >= 0);
        unsigned long interval_ms = 25000UL;
        if (tg_mode == 1) {
            if (in_open) interval_ms = is_cloud ? 4500UL : 3000UL;
            else if (tg_screen_active) interval_ms = is_cloud ? 10000UL : 5000UL;
            else interval_ms = is_cloud ? 35000UL : 18000UL;
        } else {
            if (in_open) interval_ms = 5500UL;
            else if (tg_screen_active) interval_ms = 9000UL;
            else interval_ms = 22000UL;
        }
        unsigned long min_idle = tg_poll_requested ? 250UL : (in_open ? 900UL : (tg_screen_active ? 1600UL : 3500UL));

        if ((tg_poll_requested || (!dnd_enabled && (tg_last_poll_ms == 0 || millis() - tg_last_poll_ms >= interval_ms))) &&
            idle_ms >= min_idle) {
            tg_poll_requested = false;
            tg_last_poll_ms = millis();
            if (tg_mode == 1) {
                if (tg_chat_count == 0) {
                    if (millis() - tg_last_auto_chats_ms >= 15000UL) {
                        tg_last_auto_chats_ms = millis();
                        if (tg_bridge_sync_chats_sync() && tg_screen_active) {
                            load_telegram_app();
                        }
                    }
                } else if (tg_bridge_poll_updates_sync()) {
                    tg_request_ui_refresh();
                }
            } else {
                tg_api_poll_updates_sync();
            }
        }
    }
}

static void tg_qr_draw_cb(lv_event_t *e) {
    if (tg_qr_size < 21 || tg_qr_size > 45) return;
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
    if (!obj || !draw_ctx) return;

    int card_w = lv_area_get_width(&obj->coords);
    int cell = (card_w - 12) / tg_qr_size;
    if (cell < 2) cell = 2;
    int qr_px = cell * tg_qr_size;
    int ox = obj->coords.x1 + (card_w - qr_px) / 2;
    int oy = obj->coords.y1 + (card_w - qr_px) / 2;

    lv_draw_rect_dsc_t rdsc;
    lv_draw_rect_dsc_init(&rdsc);
    rdsc.bg_color = lv_color_hex(0x000000);
    rdsc.bg_opa = LV_OPA_COVER;

    for (int r = 0; r < tg_qr_size; r++) {
        int base = r * tg_qr_size;
        for (int c = 0; c < tg_qr_size; c++) {
            int idx = base + c;
            if ((tg_qr_bits[idx >> 3] >> (7 - (idx & 7))) & 1) {
                lv_area_t ca;
                ca.x1 = (lv_coord_t)(ox + c * cell);
                ca.y1 = (lv_coord_t)(oy + r * cell);
                ca.x2 = (lv_coord_t)(ca.x1 + cell - 1);
                ca.y2 = (lv_coord_t)(ca.y1 + cell - 1);
                lv_draw_rect(draw_ctx, &rdsc, &ca);
            }
        }
    }
}

void load_telegram_app() {
    tg_load_bridge_cfg(false);
    if (tg_mode == 1) {
        if (!tg_bridge_auth_ok && tg_bridge_session.length() >= 16) tg_bridge_auth_ok = true;
    } else {
        tg_load_contacts_nvs();
        tg_load_bot_token();
    }
    tg_ui_dirty = false;

    clear_app_container();
    tg_screen_active = true;
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    uint32_t tg_hdr_bg  = light_ui_mode ? 0x517DA2 : 0x17212B;
    uint32_t tg_wall_bg = light_ui_mode ? 0xC8D9EA : 0x0E1621;
    uint32_t tg_list_bg = light_ui_mode ? 0xFFFFFF : 0x17212B;
    uint32_t tg_div_col = light_ui_mode ? 0xE5E7EB : 0x0E1621;
    uint32_t tg_row_bg  = light_ui_mode ? 0xF1F5F9 : 0x202B36;
    uint32_t tg_in_bub  = light_ui_mode ? 0xFFFFFF : 0x182533;
    uint32_t tg_out_bub = light_ui_mode ? 0xEFFDDE : 0x2B5278;
    uint32_t tg_out_txt = light_ui_mode ? 0x18181B : 0xFFFFFF;
    uint32_t tg_in_txt  = light_ui_mode ? 0x18181B : 0xF4F4F5;
    uint32_t tg_chk_col = light_ui_mode ? 0x4FAE4E : 0x5EB5F7;

    // -1. Экран настроек Telegram (Переключатель Личный аккаунт / Бот, Bridge, вход + 2FA, AI)
    if (tg_settings_open) {
        create_back_header(app_container, web_tr("TG Settings", "Настройки TG", "Налашт. TG", "TG Setup"), [](lv_event_t *e) {
            tg_settings_open = false;
            tg_request_ui_refresh();
        });

        lv_obj_t *sc = lv_obj_create(app_container);
        lv_obj_set_size(sc, 224, 228);
        lv_obj_set_pos(sc, 8, 36);
        lv_obj_set_style_bg_color(sc, lv_color_hex(tg_list_bg), 0);
        lv_obj_set_style_border_width(sc, 0, 0);
        lv_obj_set_style_radius(sc, 10, 0);
        lv_obj_set_style_pad_all(sc, 8, 0);
        lv_obj_set_flex_flow(sc, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(sc, 7, 0);

        // Переключатель режима: Личный аккаунт (Bridge) vs Бот (BotFather)
        lv_obj_t *m_row = lv_obj_create(sc);
        lv_obj_set_size(m_row, 206, 30);
        lv_obj_set_style_bg_opa(m_row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(m_row, 0, 0);
        lv_obj_set_style_pad_all(m_row, 0, 0);
        lv_obj_clear_flag(m_row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *b_acc = lv_btn_create(m_row);
        lv_obj_set_size(b_acc, 100, 28);
        lv_obj_set_pos(b_acc, 0, 1);
        lv_obj_set_style_bg_color(b_acc, lv_color_hex(tg_mode == 1 ? 0x2AABEE : tg_row_bg), 0);
        lv_obj_set_style_radius(b_acc, 8, 0);
        lv_obj_set_style_shadow_width(b_acc, 0, 0);
        lv_obj_add_event_cb(b_acc, [](lv_event_t *e) {
            if (tg_mode != 1) {
                tg_mode = 1;
                tg_chat_count = 0;
                tg_open_chat = -1;
                tg_hist_loaded = true;
                tg_last_auto_chats_ms = 0;
                tg_save_bridge_cfg();
                tg_bridge_auth_ok = (tg_bridge_session.length() >= 16);
                if (tg_bridge_auth_ok) tg_bridge_need_chats = true;
                else if (tg_bridge_url.length() >= 8) tg_bridge_action = 1;
                tg_request_ui_refresh();
            }
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *al1 = lv_label_create(b_acc);
        lv_label_set_text(al1, web_tr("Account", "Аккаунт", "Акаунт", "Konto"));
        lv_obj_set_style_text_font(al1, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(al1, lv_color_hex(tg_mode == 1 ? 0xFFFFFF : tg_in_txt), 0);
        lv_obj_center(al1);

        lv_obj_t *b_bot = lv_btn_create(m_row);
        lv_obj_set_size(b_bot, 100, 28);
        lv_obj_set_pos(b_bot, 106, 1);
        lv_obj_set_style_bg_color(b_bot, lv_color_hex(tg_mode == 0 ? 0x2AABEE : tg_row_bg), 0);
        lv_obj_set_style_radius(b_bot, 8, 0);
        lv_obj_set_style_shadow_width(b_bot, 0, 0);
        lv_obj_add_event_cb(b_bot, [](lv_event_t *e) {
            if (tg_mode != 0) {
                tg_mode = 0;
                tg_chat_count = 0;
                tg_open_chat = -1;
                tg_hist_loaded = false;
                tg_sd_checked = false;
                tg_save_bridge_cfg();
                tg_load_bot_token();
                tg_load_contacts_nvs();
                if (tg_chat_count == 0) tg_last_update_id = 0;
                tg_poll_requested = true;
                tg_request_ui_refresh();
            }
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *bl1 = lv_label_create(b_bot);
        lv_label_set_text(bl1, web_tr("Bot", "Бот", "Бот", "Bot"));
        lv_obj_set_style_text_font(bl1, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(bl1, lv_color_hex(tg_mode == 0 ? 0xFFFFFF : tg_in_txt), 0);
        lv_obj_center(bl1);

        if (tg_mode == 1) {
            lv_obj_t *st_l = lv_label_create(sc);
            if (tg_bridge_auth_ok) {
                lv_label_set_text_fmt(st_l, "%s: %s",
                    web_tr("Connected", "Подключён", "Підключено", "Verbunden"),
                    tg_bridge_user.length() > 0 ? tg_bridge_user.c_str() : "OK");
                lv_obj_set_style_text_color(st_l, lv_color_hex(0x10B981), 0);
            } else if (tg_bridge_status.length() > 0) {
                lv_label_set_text(st_l, tg_bridge_status.c_str());
                lv_obj_set_style_text_color(st_l, lv_color_hex(0xF59E0B), 0);
            } else {
                lv_label_set_text(st_l, web_tr("Not signed in yet", "Вход не выполнен", "Не авторизовано", "Nicht angemeldet"));
                lv_obj_set_style_text_color(st_l, lv_color_hex(0xF59E0B), 0);
            }
            lv_label_set_long_mode(st_l, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(st_l, 204);
            lv_obj_set_style_text_font(st_l, &lv_font_montserrat_12, 0);

            lv_obj_t *b_url = lv_btn_create(sc);
            lv_obj_set_size(b_url, 206, 30);
            lv_obj_set_style_bg_color(b_url, lv_color_hex(tg_row_bg), 0);
            lv_obj_set_style_radius(b_url, 8, 0);
            lv_obj_set_style_shadow_width(b_url, 0, 0);
            lv_obj_add_event_cb(b_url, [](lv_event_t *e) {
                tg_settings_open = false;
                tg_input_mode = 5;
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *ul = lv_label_create(b_url);
            if (tg_bridge_url.length() >= 8) {
                lv_label_set_text_fmt(ul, "URL: %s", tg_bridge_url.c_str());
            } else {
                lv_label_set_text(ul, web_tr("Set Bridge URL (http://IP:8088)", "Сервер (http://IP:8088)", "Сервер (URL)", "Bridge-URL"));
            }
            lv_label_set_long_mode(ul, LV_LABEL_LONG_DOT);
            lv_obj_set_width(ul, 192);
            lv_obj_set_style_text_font(ul, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(ul, lv_color_hex(tg_in_txt), 0);
            lv_obj_center(ul);

            if (!tg_bridge_auth_ok) {
                lv_obj_t *b_qr = lv_btn_create(sc);
                lv_obj_set_size(b_qr, 206, 30);
                lv_obj_set_style_bg_color(b_qr, lv_color_hex(0x0D9488), 0);
                lv_obj_set_style_radius(b_qr, 8, 0);
                lv_obj_set_style_shadow_width(b_qr, 0, 0);
                lv_obj_add_event_cb(b_qr, [](lv_event_t *e) {
                    if (tg_bridge_url.length() < 8) {
                        tg_bridge_status = web_tr("Set Bridge URL first!", "Сначала укажи адрес сервера!", "Спочатку вкажи URL!", "Erst URL setzen!");
                        tg_request_ui_refresh();
                    } else {
                        tg_settings_open = false;
                        tg_qr_active = true;
                        tg_qr_size = 0;
                        tg_bridge_status = "";
                        tg_bridge_action = 6;
                        tg_request_ui_refresh();
                    }
                }, LV_EVENT_CLICKED, NULL);
                lv_obj_t *qrl = lv_label_create(b_qr);
                lv_label_set_text(qrl, web_tr("Sign In with QR Code", "Войти по QR-коду", "Увійти за QR-кодом", "Mit QR-Code anmelden"));
                lv_obj_set_style_text_font(qrl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(qrl, lv_color_hex(0xFFFFFF), 0);
                lv_obj_center(qrl);
            }

            lv_obj_t *b_auth = lv_btn_create(sc);
            lv_obj_set_size(b_auth, 206, 30);
            lv_obj_set_style_bg_color(b_auth, lv_color_hex(tg_bridge_auth_ok ? 0x991B1B : 0x2AABEE), 0);
            lv_obj_set_style_radius(b_auth, 8, 0);
            lv_obj_set_style_shadow_width(b_auth, 0, 0);
            lv_obj_add_event_cb(b_auth, [](lv_event_t *e) {
                if (tg_bridge_auth_ok) {
                    tg_bridge_action = 5;
                    tg_bridge_status = "Выход...";
                    tg_request_ui_refresh();
                } else if (tg_bridge_url.length() < 8) {
                    tg_bridge_status = web_tr("Set Bridge URL first!", "Сначала укажи адрес сервера!", "Спочатку вкажи URL!", "Erst URL setzen!");
                    tg_request_ui_refresh();
                } else {
                    tg_settings_open = false;
                    tg_qr_active = false;
                    tg_code_via = "";
                    tg_input_mode = 6;
                    tg_bridge_status = "";
                    tg_request_ui_refresh();
                }
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *aul = lv_label_create(b_auth);
            lv_label_set_text(aul, tg_bridge_auth_ok
                ? web_tr("Sign Out", "Выйти из аккаунта", "Вийти з акаунту", "Abmelden")
                : web_tr("Sign In with Phone", "Войти по номеру", "Увійти за номером", "Mit Telefon anmelden"));
            lv_obj_set_style_text_font(aul, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(aul, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(aul);

            if (!tg_bridge_auth_ok && tg_bridge_url.length() >= 8 &&
                (tg_bridge_hint.length() > 0 || tg_bridge_status.indexOf("2FA") >= 0)) {
                lv_obj_t *b_2fa = lv_btn_create(sc);
                lv_obj_set_size(b_2fa, 206, 28);
                lv_obj_set_style_bg_color(b_2fa, lv_color_hex(0x0F766E), 0);
                lv_obj_set_style_radius(b_2fa, 8, 0);
                lv_obj_set_style_shadow_width(b_2fa, 0, 0);
                lv_obj_add_event_cb(b_2fa, [](lv_event_t *e) {
                    tg_settings_open = false;
                    tg_input_mode = 8;
                    tg_request_ui_refresh();
                }, LV_EVENT_CLICKED, NULL);
                lv_obj_t *f2l = lv_label_create(b_2fa);
                lv_label_set_text(f2l, web_tr("Enter 2FA Cloud Password", "Ввести облачный пароль (2FA)", "Ввести пароль 2FA", "2FA-Passwort eingeben"));
                lv_obj_set_style_text_font(f2l, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(f2l, lv_color_hex(0xFFFFFF), 0);
                lv_obj_center(f2l);
            }

            lv_obj_t *b_chk = lv_btn_create(sc);
            lv_obj_set_size(b_chk, 206, 28);
            lv_obj_set_style_bg_color(b_chk, lv_color_hex(tg_row_bg), 0);
            lv_obj_set_style_radius(b_chk, 8, 0);
            lv_obj_set_style_shadow_width(b_chk, 0, 0);
            lv_obj_add_event_cb(b_chk, [](lv_event_t *e) {
                tg_bridge_action = 1;
                tg_bridge_status = web_tr("Checking...", "Проверка связи...", "Перевірка...", "Prüfe...");
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *ckl = lv_label_create(b_chk);
            lv_label_set_text(ckl, web_tr("Check Server Status", "Проверить связь с Bridge", "Перевірити сервер", "Status prüfen"));
            lv_obj_set_style_text_font(ckl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(ckl, lv_color_hex(0x38BDF8), 0);
            lv_obj_center(ckl);
        } else {
            lv_obj_t *st_l = lv_label_create(sc);
            lv_label_set_text_fmt(st_l, "Bot Token: %s", tg_is_valid_token(tg_bot_token) ? "OK (Active)" : "Not set");
            lv_obj_set_style_text_font(st_l, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(st_l, lv_color_hex(tg_is_valid_token(tg_bot_token) ? 0x10B981 : 0xF59E0B), 0);

            lv_obj_t *b_tok = lv_btn_create(sc);
            lv_obj_set_size(b_tok, 206, 32);
            lv_obj_set_style_bg_color(b_tok, lv_color_hex(0x2AABEE), 0);
            lv_obj_set_style_radius(b_tok, 8, 0);
            lv_obj_set_style_shadow_width(b_tok, 0, 0);
            lv_obj_add_event_cb(b_tok, [](lv_event_t *e) {
                tg_settings_open = false;
                tg_input_mode = 2;
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *tl = lv_label_create(b_tok);
            lv_label_set_text(tl, web_tr("Enter Bot Token / SD->Save", "Ввести токен / SD->Save", "Ввести токен / SD", "Bot-Token / SD"));
            lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(tl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(tl);
        }

        lv_obj_t *ai_row = lv_obj_create(sc);
        lv_obj_set_size(ai_row, 206, 36);
        lv_obj_set_style_bg_color(ai_row, lv_color_hex(tg_row_bg), 0);
        lv_obj_set_style_border_width(ai_row, 0, 0);
        lv_obj_set_style_radius(ai_row, 8, 0);
        lv_obj_set_style_pad_left(ai_row, 8, 0);
        lv_obj_set_style_pad_right(ai_row, 8, 0);
        lv_obj_clear_flag(ai_row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *ail = lv_label_create(ai_row);
        lv_label_set_text(ail, web_tr("Gemini AI Auto-Reply", "AI-автоответчик Gemini", "AI-автовідповідач", "KI-Antwort"));
        lv_obj_set_style_text_font(ail, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ail, lv_color_hex(tg_in_txt), 0);
        lv_obj_align(ail, LV_ALIGN_LEFT_MID, 0, 0);

        lv_obj_t *aisw = lv_switch_create(ai_row);
        lv_obj_set_size(aisw, 40, 20);
        if (tg_ai_autoreply) lv_obj_add_state(aisw, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(aisw, lv_color_hex(0x2AABEE), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_align(aisw, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_add_event_cb(aisw, [](lv_event_t *e) {
            tg_ai_autoreply = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        }, LV_EVENT_VALUE_CHANGED, NULL);

        load_photo_save_pref();
        lv_obj_t *sd_row = lv_obj_create(sc);
        lv_obj_set_size(sd_row, 206, 36);
        lv_obj_set_style_bg_color(sd_row, lv_color_hex(tg_row_bg), 0);
        lv_obj_set_style_border_width(sd_row, 0, 0);
        lv_obj_set_style_radius(sd_row, 8, 0);
        lv_obj_set_style_pad_left(sd_row, 8, 0);
        lv_obj_set_style_pad_right(sd_row, 8, 0);
        lv_obj_clear_flag(sd_row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *sdl = lv_label_create(sd_row);
        lv_label_set_text(sdl, web_tr("Save Photos to SD", "Сохранять фото на SD", "Зберігати фото на SD", "Fotos auf SD"));
        lv_obj_set_style_text_font(sdl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sdl, lv_color_hex(tg_in_txt), 0);
        lv_obj_align(sdl, LV_ALIGN_LEFT_MID, 0, 0);

        lv_obj_t *sdsw = lv_switch_create(sd_row);
        lv_obj_set_size(sdsw, 40, 20);
        if (photo_save_to_sd) lv_obj_add_state(sdsw, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(sdsw, lv_color_hex(0x2AABEE), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_align(sdsw, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_add_event_cb(sdsw, [](lv_event_t *e) {
            bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            set_photo_save_pref(on);
        }, LV_EVENT_VALUE_CHANGED, NULL);
        return;
    }

    // 0. Экран выбора фото для отправки в Telegram (из Галереи / LymoxPaint / SD)!
    if (tg_photo_picker_open && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
        create_back_header(app_container, web_tr("Send Photo", "Отправить фото", "Надіслати фото", "Foto senden"), [](lv_event_t *e) {
            tg_photo_picker_open = false;
            tg_request_ui_refresh();
        });

        seed_gallery_test_photos(false);
        collect_gallery_files();

        lv_obj_t *pbox = lv_obj_create(app_container);
        lv_obj_set_size(pbox, 224, 228);
        lv_obj_set_pos(pbox, 8, 36);
        lv_obj_set_style_bg_color(pbox, lv_color_hex(tg_list_bg), 0);
        lv_obj_set_style_border_width(pbox, 0, 0);
        lv_obj_set_style_radius(pbox, 10, 0);
        lv_obj_set_style_pad_all(pbox, 6, 0);
        lv_obj_set_style_pad_row(pbox, 5, 0);
        lv_obj_set_flex_flow(pbox, LV_FLEX_FLOW_COLUMN);

        if (g_gallery_count == 0) {
            lv_obj_t *el = lv_label_create(pbox);
            lv_label_set_text(el, web_tr("No photos in Gallery / Paint", "Нет фото в Галерее или LymoxPaint", "Немає фото", "Keine Fotos"));
            lv_label_set_long_mode(el, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(el, 206);
            lv_obj_set_style_text_font(el, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(el, lv_color_hex(web_text_sub()), 0);
            return;
        }

        for (int k = 0; k < g_gallery_count; k++) {
            uint32_t fsz = g_gallery_sizes[k];
            bool too_big = (fsz > MAX_SAFE_IMAGE_BYTES);
            lv_obj_t *rb = lv_btn_create(pbox);
            lv_obj_set_size(rb, 210, 34);
            lv_obj_set_style_bg_color(rb, lv_color_hex(tg_row_bg), 0);
            lv_obj_set_style_radius(rb, 8, 0);
            lv_obj_set_style_shadow_width(rb, 0, 0);
            lv_obj_set_style_pad_left(rb, 8, 0);
            lv_obj_set_style_pad_right(rb, 8, 0);
            lv_obj_add_event_cb(rb, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                if (idx >= 0 && idx < g_gallery_count && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
                    if (g_gallery_sizes[idx] > MAX_SAFE_IMAGE_BYTES) {
                        show_alert_popup(
                            web_tr("File Too Large", "Большой файл", "Великий файл", "Datei zu gross"),
                            web_tr("Max photo upload size is 350 KB.", "Макс. размер фото для отправки: 350 КБ.", "Макс. розмір фото: 350 КБ.", "Max. Groesse: 350 KB")
                        );
                        return;
                    }
                    String spec = g_gallery_paths[idx];
                    tg_push_chat_msg(tg_open_chat, true, String("[IMG:") + spec + "]");
                    tg_send_photo_async(tg_chats[tg_open_chat].chat_id, spec, tg_chats[tg_open_chat].username);
                }
                tg_photo_picker_open = false;
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)k);

            String pstr = g_gallery_paths[k];
            bool is_sd = pstr.startsWith("sd:");
            int sl = pstr.lastIndexOf('/');
            String short_n = (sl >= 0) ? pstr.substring(sl + 1) : pstr;
            unsigned kb = max(1u, (unsigned)((fsz + 512u) / 1024u));

            lv_obj_t *rl = lv_label_create(rb);
            if (too_big) {
                lv_label_set_text_fmt(rl, LV_SYMBOL_WARNING " %s (>350KB)", short_n.c_str());
            } else {
                lv_label_set_text_fmt(rl, LV_SYMBOL_IMAGE " %s (%s %uK)", short_n.c_str(), is_sd ? "SD" : "INT", kb);
            }
            lv_label_set_long_mode(rl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(rl, 194);
            lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(rl, lv_color_hex(too_big ? 0xFCA5A5 : tg_in_txt), 0);
            lv_obj_align(rl, LV_ALIGN_LEFT_MID, 0, 0);
        }
        return;
    }

    // 0B. Экран входа по QR-коду (сканировать в Telegram -> Настройки -> Устройства)
    if (tg_qr_active) {
        create_back_header(app_container, web_tr("QR Sign In", "QR Вход", "QR Вхід", "QR-Login"), [](lv_event_t *e) {
            tg_qr_active = false;
            tg_qr_size = 0;
            tg_request_ui_refresh();
        });

        lv_obj_t *qr_card = lv_obj_create(app_container);
        lv_obj_set_size(qr_card, 164, 164);
        lv_obj_align(qr_card, LV_ALIGN_TOP_MID, 0, 34);
        lv_obj_set_style_bg_color(qr_card, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(qr_card, 0, 0);
        lv_obj_set_style_radius(qr_card, 10, 0);
        lv_obj_set_style_pad_all(qr_card, 6, 0);
        lv_obj_clear_flag(qr_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        if (tg_qr_size >= 21 && tg_qr_size <= 45) {
            lv_obj_add_event_cb(qr_card, tg_qr_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
        } else {
            lv_obj_t *ql = lv_label_create(qr_card);
            lv_label_set_text(ql, tg_bridge_status.length() > 0
                ? tg_bridge_status.c_str()
                : web_tr("Loading QR...", "Загрузка QR...", "Завантаження QR...", "Lade QR..."));
            lv_label_set_long_mode(ql, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(ql, 146);
            lv_obj_set_style_text_align(ql, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(ql, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(ql, lv_color_hex(0x18181B), 0);
            lv_obj_center(ql);
        }

        lv_obj_t *hl = lv_label_create(app_container);
        lv_label_set_text(hl, web_tr("TG -> Settings -> Devices -> Link", "TG -> Настройки -> Устройства -> Подкл.", "TG -> Налашт. -> Пристрої -> Підкл.", "TG -> Geräte -> Verknüpfen"));
        lv_label_set_long_mode(hl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(hl, 224);
        lv_obj_set_style_text_align(hl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(hl, 8, 202);
        lv_obj_set_style_text_font(hl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(hl, lv_color_hex(web_text_sub()), 0);

        lv_obj_t *b_ref = lv_btn_create(app_container);
        lv_obj_set_size(b_ref, 106, 28);
        lv_obj_set_pos(b_ref, 10, 236);
        lv_obj_set_style_bg_color(b_ref, lv_color_hex(0x0D9488), 0);
        lv_obj_set_style_radius(b_ref, 8, 0);
        lv_obj_set_style_shadow_width(b_ref, 0, 0);
        lv_obj_add_event_cb(b_ref, [](lv_event_t *e) {
            tg_qr_size = 0;
            tg_bridge_status = "";
            tg_bridge_action = 6;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rfl = lv_label_create(b_ref);
        lv_label_set_text(rfl, web_tr("Refresh QR", "Обновить QR", "Оновити QR", "QR neu"));
        lv_obj_set_style_text_font(rfl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rfl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(rfl);

        lv_obj_t *b_ph = lv_btn_create(app_container);
        lv_obj_set_size(b_ph, 106, 28);
        lv_obj_set_pos(b_ph, 124, 236);
        lv_obj_set_style_bg_color(b_ph, lv_color_hex(0x2AABEE), 0);
        lv_obj_set_style_radius(b_ph, 8, 0);
        lv_obj_set_style_shadow_width(b_ph, 0, 0);
        lv_obj_add_event_cb(b_ph, [](lv_event_t *e) {
            tg_qr_active = false;
            tg_qr_size = 0;
            tg_code_via = "";
            tg_input_mode = 6;
            tg_bridge_status = "";
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *phl = lv_label_create(b_ph);
        lv_label_set_text(phl, web_tr("By Phone", "По номеру", "За номером", "Per Telefon"));
        lv_obj_set_style_text_font(phl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(phl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(phl);
        return;
    }

    // 1. Экраны ввода с клавиатурой (1=сообщение, 2=токен, 3=@юз, 4=контакт, 5=Bridge URL, 6=телефон, 7=код, 8=2FA пароль)
    if (tg_input_mode >= 1 && tg_input_mode <= 8) {
        const char *hdr_t = "Telegram";
        if (tg_input_mode == 1) hdr_t = web_tr("Message", "Сообщение", "Повідомлення", "Nachricht");
        else if (tg_input_mode == 2) hdr_t = "Bot Token";
        else if (tg_input_mode == 3) hdr_t = web_tr("Find @username", "Найти по @юз", "Знайти @юз", "@username suchen");
        else if (tg_input_mode == 4) hdr_t = web_tr("Contact Name", "Подписать контакт", "Підписати контакт", "Kontaktname");
        else if (tg_input_mode == 5) hdr_t = "Bridge URL";
        else if (tg_input_mode == 6) hdr_t = web_tr("Phone Number", "Номер телефона", "Номер телефону", "Telefon");
        else if (tg_input_mode == 7) hdr_t = web_tr("TG Code", "Код Telegram", "Код Telegram", "TG-Code");
        else if (tg_input_mode == 8) hdr_t = web_tr("2FA Password", "Облачный пароль", "Хмарний пароль", "2FA Passwort");

        create_back_header(app_container, hdr_t, [](lv_event_t *e) {
            int cur_m = tg_input_mode;
            tg_input_mode = 0;
            tg_ta = NULL;
            if (cur_m >= 5) tg_settings_open = true;
            tg_request_ui_refresh();
        });

        if (tg_input_mode == 2 || tg_input_mode == 5) {
            lv_obj_t *btn_sd = lv_btn_create(app_container);
            lv_obj_set_size(btn_sd, 74, 22);
            lv_obj_set_pos(btn_sd, 158, 5);
            lv_obj_set_style_bg_color(btn_sd, lv_color_hex(0x229ED9), 0);
            lv_obj_set_style_radius(btn_sd, 6, 0);
            lv_obj_set_style_shadow_width(btn_sd, 0, 0);
            lv_obj_add_event_cb(btn_sd, [](lv_event_t *e) {
                int m = tg_input_mode;
                tg_input_mode = 0;
                tg_ta = NULL;
                if (m == 5) {
                    tg_load_bridge_cfg(true);
                    if (tg_bridge_url.length() >= 8) tg_bridge_action = 1;
                    tg_settings_open = true;
                } else {
                    sd_mounted = false;
                    tg_sd_checked = false;
                    tg_load_bot_token();
                }
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *sdl = lv_label_create(btn_sd);
            lv_label_set_text(sdl, LV_SYMBOL_SD_CARD " SD->Save");
            lv_obj_set_style_text_font(sdl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(sdl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(sdl);
        }

        int ta_y = 36;
        if (tg_input_mode == 7 && tg_code_via.length() > 0) {
            lv_obj_t *vlbl = lv_label_create(app_container);
            lv_label_set_text_fmt(vlbl, "%s: %s",
                web_tr("Code sent via", "Код отправлен в", "Код надіслано в", "Code über"), tg_code_via.c_str());
            lv_label_set_long_mode(vlbl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(vlbl, 224);
            lv_obj_set_pos(vlbl, 8, 32);
            lv_obj_set_style_text_font(vlbl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(vlbl, lv_color_hex(0x38BDF8), 0);
            ta_y = 50;
        } else if (tg_input_mode == 8) {
            lv_obj_t *hlbl = lv_label_create(app_container);
            if (tg_bridge_hint.length() > 0) {
                lv_label_set_text_fmt(hlbl, "%s: %s",
                    web_tr("Hint", "Подсказка", "Підказка", "Hinweis"), tg_bridge_hint.c_str());
                lv_obj_set_style_text_color(hlbl, lv_color_hex(0x38BDF8), 0);
            } else {
                lv_label_set_text(hlbl, web_tr("Enter Telegram 2FA Cloud Password", "Введи облачный пароль (2FA)", "Введи хмарний пароль", "2FA Passwort eingeben"));
                lv_obj_set_style_text_color(hlbl, lv_color_hex(web_text_sub()), 0);
            }
            lv_label_set_long_mode(hlbl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(hlbl, 224);
            lv_obj_set_pos(hlbl, 8, 32);
            lv_obj_set_style_text_font(hlbl, &lv_font_montserrat_12, 0);
            ta_y = 50;
        }

        tg_ta = lv_textarea_create(app_container);
        lv_obj_set_size(tg_ta, 224, tg_input_mode == 8 ? 38 : 42);
        lv_obj_set_pos(tg_ta, 8, ta_y);
        lv_textarea_set_one_line(tg_ta, true);
        if (tg_input_mode == 4 && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
            lv_textarea_set_text(tg_ta, tg_chats[tg_open_chat].name.c_str());
        } else if (tg_input_mode == 5) {
            lv_textarea_set_text(tg_ta, tg_bridge_url.length() > 0 ? tg_bridge_url.c_str() : "http://");
        } else if (tg_input_mode == 6) {
            lv_textarea_set_text(tg_ta, "+");
        } else {
            lv_textarea_set_text(tg_ta, "");
        }

        const char *ph = "";
        if (tg_input_mode == 1) ph = web_tr("Write message...", "Написать сообщение...", "Написати повідомлення...", "Nachricht eingeben...");
        else if (tg_input_mode == 2) ph = tg_is_valid_token(tg_bot_token) ? "Token OK! Enter new or SD..." : "123456789:AAH... or SD->Save";
        else if (tg_input_mode == 3) ph = web_tr("@username (e.g. @alex)", "Введи @юз (напр. @alex)", "Введи @юз (напр. @alex)", "@username eingeben");
        else if (tg_input_mode == 4) ph = web_tr("Nickname (e.g. Bro)", "Как подписать? (напр. Бро)", "Ім'я контакту", "Spitzname");
        else if (tg_input_mode == 5) ph = "http://192.168.1.10:8088";
        else if (tg_input_mode == 6) ph = "+380... / +7...";
        else if (tg_input_mode == 7) ph = "12345";
        else if (tg_input_mode == 8) ph = web_tr("Cloud password...", "Облачный пароль...", "Хмарний пароль...", "Passwort...");
        lv_textarea_set_placeholder_text(tg_ta, ph);

        lv_obj_set_style_bg_color(tg_ta, lv_color_hex(web_card_bg()), 0);
        lv_obj_set_style_text_color(tg_ta, lv_color_hex(web_text_main()), 0);
        lv_obj_set_style_border_color(tg_ta, lv_color_hex(0x2AABEE), 0);

        lv_obj_t *kb = lv_keyboard_create(app_container);
        lv_obj_set_size(kb, 240, 174);
        lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_keyboard_set_textarea(kb, tg_ta);
        apply_keyboard_theme(kb);
        if (tg_input_mode == 2 || tg_input_mode == 3 || tg_input_mode == 5 || tg_input_mode == 8) {
            lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
        } else if (tg_input_mode == 6 || tg_input_mode == 7) {
            lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
        }

        lv_obj_add_event_cb(kb, [](lv_event_t *e) {
            String val = tg_ta ? String(lv_textarea_get_text(tg_ta)) : "";
            val.trim();
            int prev_m = tg_input_mode;
            tg_input_mode = 0;
            tg_ta = NULL;

            if (prev_m == 4) {
                if (val.length() > 0 && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
                    tg_chats[tg_open_chat].name = val;
                    tg_chats[tg_open_chat].custom_name = true;
                    tg_save_contacts_nvs();
                }
            } else if (prev_m == 5) {
                if (val.length() >= 7) {
                    tg_bridge_url = tg_clean_bridge_url(val);
                    tg_save_bridge_cfg();
                    tg_bridge_action = 1;
                    tg_bridge_status = web_tr("Checking server...", "Проверка сервера...", "Перевірка сервера...", "Prüfe...");
                }
                tg_settings_open = true;
            } else if (prev_m == 6) {
                if (val.length() >= 7) {
                    if (!val.startsWith("+")) val = String("+") + val;
                    tg_bridge_arg = val;
                    tg_bridge_action = 2;
                    tg_bridge_status = web_tr("Sending code...", "Отправка кода...", "Надсилання коду...", "Sende Code...");
                }
                tg_settings_open = true;
            } else if (prev_m == 7) {
                if (val.length() >= 4) {
                    tg_bridge_arg = val;
                    tg_bridge_action = 3;
                    tg_bridge_status = web_tr("Verifying code...", "Проверка кода...", "Перевірка коду...", "Prüfe Code...");
                }
                tg_settings_open = true;
            } else if (prev_m == 8) {
                if (val.length() > 0) {
                    tg_bridge_arg = val;
                    tg_bridge_action = 4;
                    tg_bridge_status = web_tr("Checking 2FA...", "Проверка 2FA...", "Перевірка 2FA...", "Prüfe 2FA...");
                }
                tg_settings_open = true;
            } else if (prev_m == 3) {
                if (val.length() > 0) {
                    if (tg_is_numeric_id(val)) {
                        tg_open_chat = tg_find_or_add_chat(val, val, "");
                    } else {
                        bool explicit_at = val.startsWith("@");
                        String u = tg_clean_username(val);
                        int found = -1;

                        for (int i = 0; i < tg_chat_count; i++) {
                            if ((u.length() > 0 && tg_chats[i].username.length() > 0 && tg_chats[i].username.equalsIgnoreCase(u)) ||
                                (u.length() > 0 && tg_chats[i].chat_id.equalsIgnoreCase(String("@") + u)) ||
                                tg_chats[i].name.equalsIgnoreCase(val)) {
                                found = i;
                                break;
                            }
                        }

                        if (found < 0 && !explicit_at) {
                            String vlow = val;
                            vlow.toLowerCase();
                            int match_cnt = 0, last_m = -1;
                            for (int i = 0; i < tg_chat_count; i++) {
                                String nlow = tg_chats[i].name;
                                String ulow = tg_chats[i].username;
                                nlow.toLowerCase();
                                ulow.toLowerCase();
                                if (nlow.indexOf(vlow) >= 0 || (ulow.length() > 0 && ulow.indexOf(vlow) >= 0)) {
                                    match_cnt++;
                                    last_m = i;
                                }
                            }
                            if (match_cnt == 1) found = last_m;
                        }

                        if (found >= 0) {
                            tg_open_chat = found;
                        } else if (u.length() >= 3) {
                            String r_cid = "", r_name = "", r_u = "";
                            if (tg_api_resolve_username_sync(u, r_cid, r_name, r_u)) {
                                String use_u = r_u.length() > 0 ? r_u : u;
                                String use_n = r_name.length() > 0 ? r_name : (String("@") + use_u);
                                tg_open_chat = tg_find_or_add_chat(r_cid, use_n, use_u);
                            } else {
                                String at_u = String("@") + u;
                                tg_open_chat = tg_find_or_add_chat(at_u, at_u, u);
                            }
                        }
                    }
                    if (tg_mode == 1 && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
                        tg_bridge_msgs_cid = tg_chats[tg_open_chat].chat_id;
                        tg_bridge_need_msgs = true;
                    }
                }
            } else if (prev_m == 2) {
                if (val.length() >= 30) tg_save_bot_token(val);
            } else if (prev_m == 1 && val.length() > 0 && tg_open_chat >= 0 && tg_open_chat < tg_chat_count && tg_chats[tg_open_chat].can_write) {
                tg_push_chat_msg(tg_open_chat, true, val);
                tg_send_message_async(tg_chats[tg_open_chat].chat_id, val, tg_chats[tg_open_chat].username);
            }
            tg_request_ui_refresh();
        }, LV_EVENT_READY, NULL);
        return;
    }

    // 2. Экран открытого диалога в фирменном стиле Telegram!
    if (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
        TgChat &ch = tg_chats[tg_open_chat];
        ch.unread = false;

        lv_obj_t *top = lv_obj_create(app_container);
        lv_obj_set_size(top, 240, 32);
        lv_obj_set_pos(top, 0, 0);
        lv_obj_set_style_bg_color(top, lv_color_hex(tg_hdr_bg), 0);
        lv_obj_set_style_border_width(top, 0, 0);
        lv_obj_set_style_radius(top, 0, 0);
        lv_obj_set_style_pad_all(top, 0, 0);
        lv_obj_clear_flag(top, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *b_back = lv_btn_create(top);
        lv_obj_set_size(b_back, 28, 26);
        lv_obj_set_pos(b_back, 2, 3);
        lv_obj_set_style_bg_opa(b_back, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(b_back, 0, 0);
        lv_obj_add_event_cb(b_back, [](lv_event_t *e) {
            tg_open_chat = -1;
            tg_sticker_open = false;
            tg_photo_picker_open = false;
            tg_active_photo_msg = -1;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *bl = lv_label_create(b_back);
        lv_label_set_text(bl, LV_SYMBOL_LEFT);
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(bl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(bl);

        lv_obj_t *av = lv_obj_create(top);
        lv_obj_set_size(av, 24, 24);
        lv_obj_set_pos(av, 31, 4);
        lv_obj_set_style_bg_color(av, lv_color_hex(tg_avatar_color(tg_open_chat)), 0);
        lv_obj_set_style_border_width(av, 0, 0);
        lv_obj_set_style_radius(av, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_pad_all(av, 0, 0);
        lv_obj_clear_flag(av, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *avl = lv_label_create(av);
        String init_ch = tg_first_letter(ch.name);
        lv_label_set_text(avl, init_ch.c_str());
        lv_obj_set_style_text_font(avl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(avl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(avl);

        lv_obj_t *nm_btn = lv_btn_create(top);
        lv_obj_set_size(nm_btn, 72, 28);
        lv_obj_set_pos(nm_btn, 57, 2);
        lv_obj_set_style_bg_opa(nm_btn, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(nm_btn, 0, 0);
        lv_obj_set_style_pad_all(nm_btn, 0, 0);
        lv_obj_add_event_cb(nm_btn, [](lv_event_t *e) {
            tg_sticker_open = false;
            tg_input_mode = 4;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);

        lv_obj_t *nm = lv_label_create(nm_btn);
        lv_label_set_text(nm, ch.name.c_str());
        lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
        lv_obj_set_width(nm, 72);
        lv_obj_set_pos(nm, 0, 0);
        lv_obj_set_style_text_font(nm, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(nm, lv_color_hex(0xFFFFFF), 0);

        lv_obj_t *st = lv_label_create(nm_btn);
        if (ch.muted) {
            lv_label_set_text(st, LV_SYMBOL_MUTE " DND");
            lv_obj_set_style_text_color(st, lv_color_hex(0xC4B5FD), 0);
        } else if (ch.username.length() > 0) {
            if (tg_mode == 1 || tg_is_numeric_id(ch.chat_id)) {
                lv_label_set_text_fmt(st, "@%s", ch.username.c_str());
                lv_obj_set_style_text_color(st, lv_color_hex(0x7DD3FC), 0);
            } else {
                lv_label_set_text_fmt(st, "@%s * /start?", ch.username.c_str());
                lv_obj_set_style_text_color(st, lv_color_hex(0xFBBF24), 0);
            }
        } else {
            lv_label_set_text(st, WiFi.status() == WL_CONNECTED ? (tg_mode == 1 ? "online" : "bot online") : "offline");
            lv_obj_set_style_text_color(st, lv_color_hex(0x7DD3FC), 0);
        }
        lv_label_set_long_mode(st, LV_LABEL_LONG_DOT);
        lv_obj_set_width(st, 72);
        lv_obj_set_pos(st, 0, 14);
        lv_obj_set_style_text_font(st, &lv_font_montserrat_12, 0);

        lv_obj_t *b_mute = lv_btn_create(top);
        lv_obj_set_size(b_mute, 24, 24);
        lv_obj_set_pos(b_mute, 133, 4);
        lv_obj_set_style_pad_all(b_mute, 0, 0);
        lv_obj_set_style_bg_color(b_mute, lv_color_hex(ch.muted ? 0x8B5CF6 : 0x334155), 0);
        lv_obj_set_style_radius(b_mute, 6, 0);
        lv_obj_set_style_shadow_width(b_mute, 0, 0);
        lv_obj_add_event_cb(b_mute, [](lv_event_t *e) {
            tg_toggle_mute_chat(tg_open_chat);
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *mtl = lv_label_create(b_mute);
        lv_label_set_text(mtl, ch.muted ? LV_SYMBOL_MUTE : LV_SYMBOL_BELL);
        lv_obj_set_style_text_font(mtl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(mtl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(mtl);

        lv_obj_t *b_pin = lv_btn_create(top);
        lv_obj_set_size(b_pin, 24, 24);
        lv_obj_set_pos(b_pin, 160, 4);
        lv_obj_set_style_pad_all(b_pin, 0, 0);
        lv_obj_set_style_bg_color(b_pin, lv_color_hex(ch.pinned ? 0xD97706 : 0x334155), 0);
        lv_obj_set_style_radius(b_pin, 6, 0);
        lv_obj_set_style_shadow_width(b_pin, 0, 0);
        lv_obj_add_event_cb(b_pin, [](lv_event_t *e) {
            tg_toggle_pin_chat(tg_open_chat);
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pnl = lv_label_create(b_pin);
        lv_label_set_text(pnl, "*");
        lv_obj_set_style_text_font(pnl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pnl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pnl);

        lv_obj_t *b_edt = lv_btn_create(top);
        lv_obj_set_size(b_edt, 24, 24);
        lv_obj_set_pos(b_edt, 187, 4);
        lv_obj_set_style_pad_all(b_edt, 0, 0);
        lv_obj_set_style_bg_color(b_edt, lv_color_hex(0x2AABEE), 0);
        lv_obj_set_style_radius(b_edt, 6, 0);
        lv_obj_set_style_shadow_width(b_edt, 0, 0);
        lv_obj_add_event_cb(b_edt, [](lv_event_t *e) {
            tg_sticker_open = false;
            tg_input_mode = 4;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *edl = lv_label_create(b_edt);
        lv_label_set_text(edl, LV_SYMBOL_EDIT);
        lv_obj_set_style_text_font(edl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(edl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(edl);

        lv_obj_t *b_del = lv_btn_create(top);
        lv_obj_set_size(b_del, 24, 24);
        lv_obj_set_pos(b_del, 214, 4);
        lv_obj_set_style_pad_all(b_del, 0, 0);
        lv_obj_set_style_bg_opa(b_del, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(b_del, 0, 0);
        lv_obj_add_event_cb(b_del, [](lv_event_t *e) {
            tg_delete_chat(tg_open_chat);
            tg_open_chat = -1;
            tg_sticker_open = false;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *dl = lv_label_create(b_del);
        lv_label_set_text(dl, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(dl, lv_color_hex(0xFCA5A5), 0);
        lv_obj_center(dl);

        int show_photo_idx = -1;
        if (tg_active_photo_msg >= 0 && tg_active_photo_msg < ch.msg_count &&
            ch.msgs[tg_active_photo_msg].text.startsWith("[IMG:")) {
            show_photo_idx = tg_active_photo_msg;
        } else {
            for (int m = ch.msg_count - 1; m >= 0; m--) {
                if (ch.msgs[m].text.startsWith("[IMG:")) {
                    show_photo_idx = m;
                    break;
                }
            }
        }

        int feed_h = tg_sticker_open ? 142 : 204;
        lv_obj_t *feed = lv_obj_create(app_container);
        lv_obj_set_size(feed, 240, feed_h);
        lv_obj_set_pos(feed, 0, 32);
        lv_obj_set_style_bg_color(feed, lv_color_hex(tg_wall_bg), 0);
        lv_obj_set_style_border_width(feed, 0, 0);
        lv_obj_set_style_radius(feed, 0, 0);
        lv_obj_set_style_pad_all(feed, 6, 0);
        lv_obj_set_style_pad_row(feed, 5, 0);
        lv_obj_set_flex_flow(feed, LV_FLEX_FLOW_COLUMN);

        if (ch.msg_count == 0) {
            lv_obj_t *em_pill = lv_obj_create(feed);
            lv_obj_set_width(em_pill, 196);
            lv_obj_set_height(em_pill, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(em_pill, lv_color_hex(tg_in_bub), 0);
            lv_obj_set_style_border_width(em_pill, 0, 0);
            lv_obj_set_style_radius(em_pill, 10, 0);
            lv_obj_set_style_pad_all(em_pill, 8, 0);
            lv_obj_clear_flag(em_pill, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *em = lv_label_create(em_pill);
            lv_label_set_text(em, web_tr(
                "No messages yet.\nTap Message, Photo or ^_^ below!",
                "Пока нет сообщений.\nНажми Сообщение, Фото или ^_^ снизу!",
                "Ще немає повідомлень.\nНатисни Повідомлення, Фото або ^_^!",
                "Noch keine Nachrichten."
            ));
            lv_label_set_long_mode(em, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(em, 178);
            lv_obj_set_style_text_font(em, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(em, lv_color_hex(tg_in_txt), 0);
        } else {
            for (int i = 0; i < ch.msg_count; i++) {
                bool me = ch.msgs[i].from_me;
                const String &mraw = ch.msgs[i].text;
                bool is_img = mraw.startsWith("[IMG:");
                bool is_undl_ph = mraw.startsWith("[TGPH:") || mraw.startsWith("[TGBPH:");

                lv_obj_t *row = lv_obj_create(feed);
                lv_obj_set_width(row, 224);
                lv_obj_set_height(row, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(row, 0, 0);
                lv_obj_set_style_pad_all(row, 0, 0);
                lv_obj_set_style_pad_column(row, 5, 0);
                lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(row, me ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

                auto make_photo_dl_side_btn = [&](bool ready_img) {
                    lv_obj_t *db = lv_btn_create(row);
                    lv_obj_set_size(db, ready_img ? 28 : 74, 28);
                    lv_obj_set_style_bg_color(db, lv_color_hex(ready_img ? 0x0F766E : 0x2AABEE), 0);
                    lv_obj_set_style_radius(db, 8, 0);
                    lv_obj_set_style_shadow_width(db, 0, 0);
                    lv_obj_set_style_pad_all(db, 0, 0);
                    lv_obj_add_event_cb(db, [](lv_event_t *e) {
                        int midx = (int)(intptr_t)lv_event_get_user_data(e);
                        if (tg_open_chat < 0 || tg_open_chat >= tg_chat_count || midx < 0 || midx >= tg_chats[tg_open_chat].msg_count) return;
                        String &tref = tg_chats[tg_open_chat].msgs[midx].text;
                        if (tref.startsWith("[IMG:")) {
                            int brk2 = tref.indexOf(']');
                            String sp = (brk2 > 5) ? tref.substring(5, brk2) : "";
                            bool src_sd = sp.startsWith("sd:");
                            String src_p = src_sd ? sp.substring(3) : (sp.startsWith("int:") ? sp.substring(4) : sp);
                            load_photo_save_pref();
                            if (photo_save_to_sd && !src_sd) {
                                bool dst_sd = false;
                                String dst_p = "";
                                if (alloc_gallery_save_slot("tg_photo", "jpg", dst_sd, dst_p) && dst_sd &&
                                    copy_media_file(false, src_p, true, dst_p)) {
                                    String msg_s = String("SD:") + dst_p;
                                    show_alert_popup(web_tr("Saved to SD", "Сохранено на SD", "Збережено на SD", "Auf SD gespeichert"), msg_s.c_str());
                                    return;
                                }
                            }
                            show_alert_popup(web_tr("Photo Saved", "Фото в Галерее", "Фото в Галереї", "Foto gespeichert"), sp.c_str());
                        } else {
                            tg_queued_dl_chat = tg_open_chat;
                            tg_queued_dl_msg = midx;
                            tg_request_ui_refresh();
                        }
                    }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

                    lv_obj_t *dlbl = lv_label_create(db);
                    bool busy_this = ((tg_dl_in_progress && tg_dl_target_chat == tg_open_chat && tg_dl_target_msg == i) ||
                                      (tg_queued_dl_chat == tg_open_chat && tg_queued_dl_msg == i));
                    if (ready_img) {
                        lv_label_set_text(dlbl, LV_SYMBOL_DOWNLOAD);
                    } else if (busy_this) {
                        lv_label_set_text(dlbl, "...");
                    } else {
                        lv_label_set_text_fmt(dlbl, LV_SYMBOL_DOWNLOAD " %s", web_tr("Get", "Скач.", "Скач.", "Laden"));
                    }
                    lv_obj_set_style_text_font(dlbl, &lv_font_montserrat_12, 0);
                    lv_obj_set_style_text_color(dlbl, lv_color_hex(0xFFFFFF), 0);
                    lv_obj_center(dlbl);
                };

                if (me && (is_img || is_undl_ph)) make_photo_dl_side_btn(is_img);

                lv_obj_t *bub = lv_obj_create(row);
                int b_w = is_img ? 116 : (is_undl_ph ? 136 : ((mraw.length() <= 6) ? 72 : 184));
                lv_obj_set_width(bub, b_w);
                lv_obj_set_height(bub, LV_SIZE_CONTENT);
                lv_obj_set_style_bg_color(bub, lv_color_hex(me ? tg_out_bub : tg_in_bub), 0);
                lv_obj_set_style_border_width(bub, 0, 0);
                lv_obj_set_style_radius(bub, 10, 0);
                lv_obj_set_style_pad_all(bub, 6, 0);
                lv_obj_set_flex_flow(bub, LV_FLEX_FLOW_COLUMN);
                lv_obj_set_style_pad_row(bub, 4, 0);
                lv_obj_clear_flag(bub, LV_OBJ_FLAG_SCROLLABLE);

                if (is_undl_ph) {
                    int brk = mraw.indexOf(']');
                    String cap = (brk >= 0 && brk + 1 < (int)mraw.length()) ? mraw.substring(brk + 1) : "";
                    cap.trim();

                    lv_obj_t *ph_lbl = lv_label_create(bub);
                    lv_label_set_text_fmt(ph_lbl, LV_SYMBOL_IMAGE " %s", web_tr("Photo", "Фото", "Фото", "Foto"));
                    lv_obj_set_style_text_font(ph_lbl, &lv_font_montserrat_12, 0);
                    lv_obj_set_style_text_color(ph_lbl, lv_color_hex(0x38BDF8), 0);

                    if (cap.length() > 0) {
                        lv_obj_t *cl = lv_label_create(bub);
                        lv_label_set_text(cl, cap.c_str());
                        lv_label_set_long_mode(cl, LV_LABEL_LONG_WRAP);
                        lv_obj_set_width(cl, b_w - 12);
                        lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
                        lv_obj_set_style_text_color(cl, lv_color_hex(me ? tg_out_txt : tg_in_txt), 0);
                    }
                } else if (is_img) {
                    int brk = mraw.indexOf(']');
                    String spec = (brk > 5) ? mraw.substring(5, brk) : "";
                    String cap = (brk >= 0 && brk + 1 < (int)mraw.length()) ? mraw.substring(brk + 1) : "";
                    cap.trim();

                    bool rendered_inline = false;
                    if (i == show_photo_idx && spec.length() > 0 && !tg_img_sprite &&
                        !tg_photo_sending && !tg_has_pending_photo && !tg_has_queued_photo_prep && !tg_has_queued_msg) {
                        const int TW = 96;
                        const int TH = 72;
                        bool is_sd = spec.startsWith("sd:");
                        String fp = is_sd ? spec.substring(3) : (spec.startsWith("int:") ? spec.substring(4) : spec);
                        tg_img_sprite = new lgfx::LGFX_Sprite();
                        tg_img_sprite->setColorDepth(lgfx::rgb565_nonswapped);
                        if (tg_img_sprite->createSprite(TW, TH) &&
                            render_image_file_to_sprite(is_sd, fp, tg_img_sprite, TW, TH, me ? tg_out_bub : tg_in_bub)) {
                            memset(&tg_img_dsc, 0, sizeof(tg_img_dsc));
                            tg_img_dsc.header.always_zero = 0;
                            tg_img_dsc.header.w = TW;
                            tg_img_dsc.header.h = TH;
                            tg_img_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
                            tg_img_dsc.data_size = (uint32_t)TW * TH * 2;
                            tg_img_dsc.data = (const uint8_t *)tg_img_sprite->getBuffer();

                            lv_obj_t *im = lv_img_create(bub);
                            lv_img_set_src(im, &tg_img_dsc);
                            rendered_inline = true;
                        } else {
                            if (tg_img_sprite) { tg_img_sprite->deleteSprite(); delete tg_img_sprite; tg_img_sprite = NULL; }
                        }
                    }

                    if (i == show_photo_idx && (tg_photo_sending || tg_has_pending_photo || tg_has_queued_photo_prep)) {
                        lv_obj_t *ph_lbl = lv_label_create(bub);
                        lv_label_set_text_fmt(ph_lbl, LV_SYMBOL_UPLOAD " %s", web_tr("Sending photo...", "Отправка фото...", "Надсилання фото...", "Sende Foto..."));
                        lv_label_set_long_mode(ph_lbl, LV_LABEL_LONG_WRAP);
                        lv_obj_set_width(ph_lbl, b_w - 12);
                        lv_obj_set_style_text_font(ph_lbl, &lv_font_montserrat_12, 0);
                        lv_obj_set_style_text_color(ph_lbl, lv_color_hex(0x38BDF8), 0);
                    } else if (!rendered_inline) {
                        lv_obj_add_flag(bub, LV_OBJ_FLAG_CLICKABLE);
                        lv_obj_add_event_cb(bub, [](lv_event_t *e) {
                            tg_active_photo_msg = (int)(intptr_t)lv_event_get_user_data(e);
                            tg_request_ui_refresh();
                        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

                        lv_obj_t *ph_lbl = lv_label_create(bub);
                        lv_label_set_text_fmt(ph_lbl, LV_SYMBOL_IMAGE " %s", web_tr("Tap to view photo", "Нажми показать фото", "Натисни показати фото", "Foto anzeigen"));
                        lv_label_set_long_mode(ph_lbl, LV_LABEL_LONG_WRAP);
                        lv_obj_set_width(ph_lbl, b_w - 12);
                        lv_obj_set_style_text_font(ph_lbl, &lv_font_montserrat_12, 0);
                        lv_obj_set_style_text_color(ph_lbl, lv_color_hex(0x38BDF8), 0);
                    }

                    if (cap.length() > 0) {
                        lv_obj_t *cl = lv_label_create(bub);
                        lv_label_set_text(cl, cap.c_str());
                        lv_label_set_long_mode(cl, LV_LABEL_LONG_WRAP);
                        lv_obj_set_width(cl, b_w - 12);
                        lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
                        lv_obj_set_style_text_color(cl, lv_color_hex(me ? tg_out_txt : tg_in_txt), 0);
                    }
                } else {
                    lv_obj_t *ml = lv_label_create(bub);
                    lv_label_set_text(ml, mraw.c_str());
                    lv_label_set_long_mode(ml, LV_LABEL_LONG_WRAP);
                    lv_obj_set_width(ml, b_w - 12);
                    lv_obj_set_style_text_font(ml, (mraw.length() <= 5) ? &lv_font_montserrat_16 : &lv_font_montserrat_12, 0);
                    lv_obj_set_style_text_color(ml, lv_color_hex(me ? tg_out_txt : tg_in_txt), 0);
                }

                if (me) {
                    lv_obj_t *chk = lv_label_create(bub);
                    lv_label_set_text(chk, LV_SYMBOL_OK LV_SYMBOL_OK);
                    lv_obj_set_width(chk, b_w - 12);
                    lv_obj_set_style_text_align(chk, LV_TEXT_ALIGN_RIGHT, 0);
                    lv_obj_set_style_text_font(chk, &lv_font_montserrat_12, 0);
                    lv_obj_set_style_text_color(chk, lv_color_hex(tg_chk_col), 0);
                }

                if (!me && (is_img || is_undl_ph)) make_photo_dl_side_btn(is_img);
            }
            lv_obj_update_layout(feed);
            lv_obj_scroll_to_y(feed, 9999, LV_ANIM_OFF);
        }

        if (!ch.can_write) tg_sticker_open = false;
        if (tg_sticker_open) {
            lv_obj_t *sp = lv_obj_create(app_container);
            lv_obj_set_size(sp, 240, 62);
            lv_obj_set_pos(sp, 0, 174);
            lv_obj_set_style_bg_color(sp, lv_color_hex(tg_list_bg), 0);
            lv_obj_set_style_border_color(sp, lv_color_hex(0x2AABEE), 0);
            lv_obj_set_style_border_width(sp, 1, 0);
            lv_obj_set_style_radius(sp, 0, 0);
            lv_obj_set_style_pad_all(sp, 3, 0);
            lv_obj_clear_flag(sp, LV_OBJ_FLAG_SCROLLABLE);

            for (int s = 0; s < 10; s++) {
                int col = s % 5;
                int rw  = s / 5;
                lv_obj_t *sb = lv_btn_create(sp);
                lv_obj_set_size(sb, 44, 25);
                lv_obj_set_pos(sb, 2 + col * 46, 1 + rw * 28);
                lv_obj_set_style_bg_color(sb, lv_color_hex(tg_row_bg), 0);
                lv_obj_set_style_radius(sb, 6, 0);
                lv_obj_set_style_shadow_width(sb, 0, 0);
                lv_obj_add_event_cb(sb, [](lv_event_t *e) {
                    int sidx = (int)(intptr_t)lv_event_get_user_data(e);
                    if (tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
                        String stk = String(TG_STICKERS[sidx]);
                        tg_push_chat_msg(tg_open_chat, true, stk);
                        tg_send_message_async(tg_chats[tg_open_chat].chat_id, stk, tg_chats[tg_open_chat].username);
                    }
                    tg_sticker_open = false;
                    tg_request_ui_refresh();
                }, LV_EVENT_CLICKED, (void *)(intptr_t)s);

                lv_obj_t *sl = lv_label_create(sb);
                lv_label_set_text(sl, TG_STICKERS[s]);
                lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(sl, lv_color_hex(tg_in_txt), 0);
                lv_obj_center(sl);
            }
        }

        lv_obj_t *cbar = lv_obj_create(app_container);
        lv_obj_set_size(cbar, 240, 34);
        lv_obj_set_pos(cbar, 0, 236);
        lv_obj_set_style_bg_color(cbar, lv_color_hex(tg_list_bg), 0);
        lv_obj_set_style_border_width(cbar, 0, 0);
        lv_obj_set_style_radius(cbar, 0, 0);
        lv_obj_set_style_pad_all(cbar, 0, 0);
        lv_obj_clear_flag(cbar, LV_OBJ_FLAG_SCROLLABLE);

        if (!ch.can_write) {
            lv_obj_t *rol = lv_label_create(cbar);
            lv_label_set_text_fmt(rol, LV_SYMBOL_EYE_OPEN " %s",
                web_tr("Channel (read-only)", "Канал (только чтение)", "Канал (лише читання)", "Kanal (nur lesen)"));
            lv_obj_set_style_text_font(rol, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(rol, lv_color_hex(web_text_sub()), 0);
            lv_obj_center(rol);
            return;
        }

        lv_obj_t *b_stk = lv_btn_create(cbar);
        lv_obj_set_size(b_stk, 36, 26);
        lv_obj_set_pos(b_stk, 3, 4);
        lv_obj_set_style_bg_color(b_stk, lv_color_hex(tg_sticker_open ? 0x2AABEE : tg_row_bg), 0);
        lv_obj_set_style_radius(b_stk, 13, 0);
        lv_obj_set_style_shadow_width(b_stk, 0, 0);
        lv_obj_add_event_cb(b_stk, [](lv_event_t *e) {
            tg_sticker_open = !tg_sticker_open;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *stkl = lv_label_create(b_stk);
        lv_label_set_text(stkl, "^_^");
        lv_obj_set_style_text_font(stkl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(stkl, lv_color_hex(tg_sticker_open ? 0xFFFFFF : tg_in_txt), 0);
        lv_obj_center(stkl);

        lv_obj_t *b_ph = lv_btn_create(cbar);
        lv_obj_set_size(b_ph, 30, 26);
        lv_obj_set_pos(b_ph, 42, 4);
        lv_obj_set_style_bg_color(b_ph, lv_color_hex(tg_row_bg), 0);
        lv_obj_set_style_radius(b_ph, 13, 0);
        lv_obj_set_style_shadow_width(b_ph, 0, 0);
        lv_obj_add_event_cb(b_ph, [](lv_event_t *e) {
            tg_sticker_open = false;
            tg_photo_picker_open = true;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *phl = lv_label_create(b_ph);
        lv_label_set_text(phl, LV_SYMBOL_IMAGE);
        lv_obj_set_style_text_font(phl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(phl, lv_color_hex(0x38BDF8), 0);
        lv_obj_center(phl);

        lv_obj_t *b_inp = lv_btn_create(cbar);
        lv_obj_set_size(b_inp, 128, 26);
        lv_obj_set_pos(b_inp, 75, 4);
        lv_obj_set_style_bg_color(b_inp, lv_color_hex(tg_row_bg), 0);
        lv_obj_set_style_radius(b_inp, 13, 0);
        lv_obj_set_style_shadow_width(b_inp, 0, 0);
        lv_obj_add_event_cb(b_inp, [](lv_event_t *e) {
            tg_sticker_open = false;
            tg_input_mode = 1;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *inpl = lv_label_create(b_inp);
        lv_label_set_text(inpl, web_tr("Message...", "Сообщение...", "Повідомлення...", "Nachricht..."));
        lv_obj_set_style_text_font(inpl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(inpl, lv_color_hex(web_text_sub()), 0);
        lv_obj_align(inpl, LV_ALIGN_LEFT_MID, 6, 0);

        lv_obj_t *b_snd = lv_btn_create(cbar);
        lv_obj_set_size(b_snd, 28, 28);
        lv_obj_set_pos(b_snd, 207, 3);
        lv_obj_set_style_bg_color(b_snd, lv_color_hex(0x2AABEE), 0);
        lv_obj_set_style_radius(b_snd, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_shadow_width(b_snd, 0, 0);
        lv_obj_set_style_pad_all(b_snd, 0, 0);
        lv_obj_add_event_cb(b_snd, [](lv_event_t *e) {
            tg_sticker_open = false;
            tg_input_mode = 1;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(b_snd, tg_plane_vector_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
        return;
    }

    // 3. Главный экран Telegram — фирменная чистая шапка, список чатов и синяя FAB-кнопка!
    lv_obj_t *mtop = lv_obj_create(app_container);
    lv_obj_set_size(mtop, 240, 34);
    lv_obj_set_pos(mtop, 0, 0);
    lv_obj_set_style_bg_color(mtop, lv_color_hex(tg_hdr_bg), 0);
    lv_obj_set_style_border_width(mtop, 0, 0);
    lv_obj_set_style_radius(mtop, 0, 0);
    lv_obj_set_style_pad_all(mtop, 0, 0);
    lv_obj_clear_flag(mtop, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *btn_menu = lv_btn_create(mtop);
    lv_obj_set_size(btn_menu, 32, 28);
    lv_obj_set_pos(btn_menu, 4, 3);
    lv_obj_set_style_bg_opa(btn_menu, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(btn_menu, 0, 0);
    lv_obj_add_event_cb(btn_menu, [](lv_event_t *e) {
        tg_settings_open = true;
        tg_request_ui_refresh();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *mnl = lv_label_create(btn_menu);
    lv_label_set_text(mnl, LV_SYMBOL_LIST);
    lv_obj_set_style_text_font(mnl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(mnl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(mnl);

    lv_obj_t *mt_lbl = lv_label_create(mtop);
    lv_label_set_text(mt_lbl, "Telegram");
    lv_obj_set_style_text_font(mt_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(mt_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(mt_lbl, 40, 7);

    bool tg_online = (tg_mode == 1) ? (tg_bridge_auth_ok && tg_bridge_url.length() >= 8) : tg_is_valid_token(tg_bot_token);
    lv_obj_t *sdot = lv_obj_create(mtop);
    lv_obj_set_size(sdot, 7, 7);
    lv_obj_set_pos(sdot, 122, 14);
    lv_obj_set_style_bg_color(sdot, lv_color_hex(tg_online ? (WiFi.status() == WL_CONNECTED ? 0x4ADE80 : 0x94A3B8) : 0xF59E0B), 0);
    lv_obj_set_style_border_width(sdot, 0, 0);
    lv_obj_set_style_radius(sdot, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(sdot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    if (tg_ai_autoreply) {
        lv_obj_t *aib = lv_label_create(mtop);
        lv_label_set_text(aib, "AI");
        lv_obj_set_style_text_font(aib, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(aib, lv_color_hex(0xC4B5FD), 0);
        lv_obj_set_pos(aib, 136, 10);
    } else if (tg_mode == 1) {
        lv_obj_t *mdb = lv_label_create(mtop);
        lv_label_set_text(mdb, "ME");
        lv_obj_set_style_text_font(mdb, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(mdb, lv_color_hex(0x7DD3FC), 0);
        lv_obj_set_pos(mdb, 134, 10);
    }

    lv_obj_t *btn_cfg = lv_btn_create(mtop);
    lv_obj_set_size(btn_cfg, 28, 26);
    lv_obj_set_pos(btn_cfg, 174, 4);
    lv_obj_set_style_bg_opa(btn_cfg, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(btn_cfg, 0, 0);
    lv_obj_add_event_cb(btn_cfg, [](lv_event_t *e) {
        tg_settings_open = true;
        tg_request_ui_refresh();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cfl = lv_label_create(btn_cfg);
    lv_label_set_text(cfl, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(cfl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(cfl, lv_color_hex(0xE2E8F0), 0);
    lv_obj_center(cfl);

    lv_obj_t *btn_ref = lv_btn_create(mtop);
    lv_obj_set_size(btn_ref, 28, 26);
    lv_obj_set_pos(btn_ref, 206, 4);
    lv_obj_set_style_bg_opa(btn_ref, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(btn_ref, 0, 0);
    lv_obj_add_event_cb(btn_ref, [](lv_event_t *e) {
        if (tg_mode == 1) {
            tg_bridge_need_chats = true;
            tg_poll_requested = true;
        } else {
            tg_trigger_poll_now();
        }
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rfl = lv_label_create(btn_ref);
    lv_label_set_text(rfl, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(rfl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(rfl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(rfl);

    lv_obj_t *box = lv_obj_create(app_container);
    lv_obj_set_size(box, 240, 236);
    lv_obj_set_pos(box, 0, 34);
    lv_obj_set_style_bg_color(box, lv_color_hex(tg_list_bg), 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_radius(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_pad_bottom(box, 48, 0);
    lv_obj_set_style_pad_row(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);

    if (tg_mode == 1 && !tg_bridge_auth_ok) {
        lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(box, 8, 0);

        lv_obj_t *info = lv_label_create(box);
        lv_label_set_text(info, web_tr(
            "Sign in to Personal Telegram.\nChoose QR Code (fastest, no SMS needed) or Phone Number:",
            "Вход в личный Telegram.\nВыбери вход по QR-коду (без SMS и кода) или по номеру телефона:",
            "Вхід у Telegram.\nОбери вхід за QR-кодом (без SMS) або за номером:",
            "Telegram-Anmeldung.\nQR-Code (ohne SMS) oder Telefonnummer wählen:"
        ));
        lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(info, 224);
        lv_obj_set_style_pad_top(info, 10, 0);
        lv_obj_set_style_pad_left(info, 10, 0);
        lv_obj_set_style_pad_right(info, 10, 0);
        lv_obj_set_style_text_font(info, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(info, lv_color_hex(web_text_sub()), 0);

        lv_obj_t *b_qr = lv_btn_create(box);
        lv_obj_set_size(b_qr, 208, 34);
        lv_obj_set_style_bg_color(b_qr, lv_color_hex(0x0D9488), 0);
        lv_obj_set_style_radius(b_qr, 10, 0);
        lv_obj_set_style_shadow_width(b_qr, 0, 0);
        lv_obj_add_event_cb(b_qr, [](lv_event_t *e) {
            if (tg_bridge_url.length() < 8) {
                tg_settings_open = true;
            } else {
                tg_qr_active = true;
                tg_qr_size = 0;
                tg_bridge_status = "";
                tg_bridge_action = 6;
            }
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *qrl = lv_label_create(b_qr);
        lv_label_set_text(qrl, web_tr("Sign In with QR Code", "Войти по QR-коду", "Увійти за QR-кодом", "Mit QR-Code anmelden"));
        lv_obj_set_style_text_font(qrl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(qrl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(qrl);

        lv_obj_t *b_go = lv_btn_create(box);
        lv_obj_set_size(b_go, 208, 34);
        lv_obj_set_style_bg_color(b_go, lv_color_hex(0x2AABEE), 0);
        lv_obj_set_style_radius(b_go, 10, 0);
        lv_obj_set_style_shadow_width(b_go, 0, 0);
        lv_obj_add_event_cb(b_go, [](lv_event_t *e) {
            if (tg_bridge_url.length() < 8) {
                tg_settings_open = true;
            } else {
                tg_qr_active = false;
                tg_code_via = "";
                tg_input_mode = 6;
                tg_bridge_status = "";
            }
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *gl = lv_label_create(b_go);
        lv_label_set_text(gl, web_tr("Sign In with Phone", "Войти по номеру", "Увійти за номером", "Mit Telefon anmelden"));
        lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(gl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(gl);

        lv_obj_t *b_set = lv_btn_create(box);
        lv_obj_set_size(b_set, 208, 28);
        lv_obj_set_style_bg_color(b_set, lv_color_hex(tg_row_bg), 0);
        lv_obj_set_style_radius(b_set, 8, 0);
        lv_obj_set_style_shadow_width(b_set, 0, 0);
        lv_obj_add_event_cb(b_set, [](lv_event_t *e) {
            tg_settings_open = true;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *sl = lv_label_create(b_set);
        lv_label_set_text(sl, web_tr("Server / Bot Settings", "Настройки / Сервер / Бот", "Налаштування / Сервер", "Einstellungen"));
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sl, lv_color_hex(tg_in_txt), 0);
        lv_obj_center(sl);
        return;
    }

    if (tg_mode == 0 && !tg_is_valid_token(tg_bot_token)) {
        lv_obj_t *info = lv_label_create(box);
        lv_label_set_text(info, web_tr(
            "Telegram on LymoPhone!\n\nBot Mode: @BotFather -> token in tg_token.txt (or Gear icon)\nOr switch to Personal Account in Settings!",
            "Telegram на LymoPhone!\n\nБот: @BotFather -> токен в tg_token.txt (или шестерёнка)\nЛибо войди в личный аккаунт через Настройки!",
            "Telegram на LymoPhone!\n\nБот: @BotFather -> tg_token.txt\nАбо увійди в акаунт у Налаштуваннях!",
            "Telegram auf LymoPhone!\n\n@BotFather Token oder Konto in Einstellungen!"
        ));
        lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(info, 224);
        lv_obj_set_style_pad_all(info, 8, 0);
        lv_obj_set_style_text_font(info, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(info, lv_color_hex(web_text_sub()), 0);

        lv_obj_t *b_go = lv_btn_create(box);
        lv_obj_set_size(b_go, 208, 32);
        lv_obj_set_style_bg_color(b_go, lv_color_hex(0x2AABEE), 0);
        lv_obj_set_style_radius(b_go, 10, 0);
        lv_obj_set_style_shadow_width(b_go, 0, 0);
        lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_event_cb(b_go, [](lv_event_t *e) {
            tg_settings_open = true;
            tg_request_ui_refresh();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *gl = lv_label_create(b_go);
        lv_label_set_text(gl, web_tr("Open TG Settings", "Открыть настройки (Вход)", "Відкрити налаштування", "TG Einstellungen"));
        lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(gl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(gl);
        return;
    }

    if (tg_mode == 1 && tg_bridge_auth_ok && tg_chat_count == 0 && (millis() - tg_last_auto_chats_ms >= 15000UL)) {
        tg_bridge_need_chats = true;
    }

    if (tg_chat_count == 0) {
        lv_obj_t *wt = lv_label_create(box);
        lv_label_set_text(wt, tg_mode == 1
            ? web_tr("Signed in!\nTap Refresh (top right) or blue pencil button below!",
                     "Аккаунт подключён!\nНажми обновить сверху справа или синюю кнопку ниже!",
                     "Акаунт підключено!\nНатисни оновити зверху!",
                     "Verbunden! Oben rechts aktualisieren.")
            : web_tr("Bot is online!\n\nTap the blue pencil button below to write by @username, or send '/start' to your bot!",
                     "Бот на связи!\n\nНажми синюю круглую кнопку внизу справа, чтобы найти по @юз, или напиши боту '/start'!",
                     "Бот онлайн!\n\nНатисни синю кнопку знизу справа для пошуку за @юз!",
                     "Bot online!\n\nTippe den blauen Button unten rechts!"));
        lv_label_set_long_mode(wt, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(wt, 224);
        lv_obj_set_style_pad_all(wt, 10, 0);
        lv_obj_set_style_text_font(wt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wt, lv_color_hex(0x2AABEE), 0);
    } else {
        for (int i = 0; i < tg_chat_count; i++) {
            lv_obj_t *card = lv_obj_create(box);
            lv_obj_set_size(card, 240, 60);
            lv_obj_set_style_bg_color(card, lv_color_hex(tg_chats[i].pinned ? tg_row_bg : tg_list_bg), 0);
            lv_obj_set_style_border_color(card, lv_color_hex(tg_div_col), 0);
            lv_obj_set_style_border_side(card, LV_BORDER_SIDE_BOTTOM, 0);
            lv_obj_set_style_border_width(card, 1, 0);
            lv_obj_set_style_radius(card, 0, 0);
            lv_obj_set_style_pad_all(card, 0, 0);
            lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *open_area = lv_btn_create(card);
            lv_obj_set_size(open_area, 240, 58);
            lv_obj_set_pos(open_area, 0, 0);
            lv_obj_set_style_bg_opa(open_area, LV_OPA_TRANSP, 0);
            lv_obj_set_style_bg_color(open_area, lv_color_hex(tg_row_bg), LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(open_area, LV_OPA_COVER, LV_STATE_PRESSED);
            lv_obj_set_style_shadow_width(open_area, 0, 0);
            lv_obj_set_style_radius(open_area, 0, 0);
            lv_obj_set_style_pad_all(open_area, 0, 0);
            lv_obj_add_event_cb(open_area, [](lv_event_t *e) {
                tg_open_chat = (int)(intptr_t)lv_event_get_user_data(e);
                tg_input_mode = 0;
                tg_sticker_open = false;
                tg_photo_picker_open = false;
                tg_active_photo_msg = -1;
                if (tg_mode == 1 && tg_open_chat >= 0 && tg_open_chat < tg_chat_count) {
                    tg_bridge_msgs_cid = tg_chats[tg_open_chat].chat_id;
                    tg_bridge_need_msgs = true;
                }
                tg_request_ui_refresh();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

            lv_obj_t *av = lv_obj_create(open_area);
            lv_obj_set_size(av, 42, 42);
            lv_obj_set_pos(av, 8, 8);
            lv_obj_set_style_bg_color(av, lv_color_hex(tg_avatar_color(i)), 0);
            lv_obj_set_style_border_width(av, 0, 0);
            lv_obj_set_style_radius(av, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_pad_all(av, 0, 0);
            lv_obj_clear_flag(av, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

            lv_obj_t *avl = lv_label_create(av);
            String init_ch = tg_first_letter(tg_chats[i].name);
            lv_label_set_text(avl, init_ch.c_str());
            lv_obj_set_style_text_font(avl, &lv_font_montserrat_16, 0);
            lv_obj_set_style_text_color(avl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(avl);

            lv_obj_t *nl = lv_label_create(open_area);
            if (tg_chats[i].pinned) {
                lv_label_set_text_fmt(nl, "* %s", tg_chats[i].name.c_str());
            } else {
                lv_label_set_text(nl, tg_chats[i].name.c_str());
            }
            int nl_w = 172;
            if (!tg_chats[i].can_write) nl_w -= 24;
            if (tg_chats[i].muted) nl_w -= 20;
            lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
            lv_obj_set_size(nl, nl_w, 18);
            lv_obj_set_pos(nl, 58, 9);
            lv_obj_set_style_text_font(nl, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(nl, lv_color_hex(tg_in_txt), 0);

            if (!tg_chats[i].can_write) {
                lv_obj_t *chl = lv_label_create(open_area);
                lv_label_set_text(chl, "CH");
                lv_obj_set_style_text_font(chl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(chl, lv_color_hex(web_text_sub()), 0);
                lv_obj_align(chl, LV_ALIGN_TOP_RIGHT, -8, 10);
            }
            if (tg_chats[i].muted) {
                lv_obj_t *mlbl = lv_label_create(open_area);
                lv_label_set_text(mlbl, LV_SYMBOL_MUTE);
                lv_obj_set_style_text_font(mlbl, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(mlbl, lv_color_hex(0x8B5CF6), 0);
                lv_obj_align(mlbl, LV_ALIGN_TOP_RIGHT, !tg_chats[i].can_write ? -30 : -10, 10);
            }

            if (tg_chats[i].unread) {
                lv_obj_t *udot = lv_obj_create(open_area);
                lv_obj_set_size(udot, 10, 10);
                lv_obj_set_pos(udot, 222, 34);
                lv_obj_set_style_bg_color(udot, lv_color_hex(tg_chats[i].muted ? 0x71717A : 0x2AABEE), 0);
                lv_obj_set_style_border_width(udot, 0, 0);
                lv_obj_set_style_radius(udot, LV_RADIUS_CIRCLE, 0);
                lv_obj_clear_flag(udot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            }

            String last_m = "";
            bool last_from_me = false;
            if (tg_chats[i].msg_count > 0) {
                const TgMsg &lm = tg_chats[i].msgs[tg_chats[i].msg_count - 1];
                last_from_me = lm.from_me;
                String clean_l = tg_format_msg_preview(lm.text);
                last_m = lm.from_me ? (String(LV_SYMBOL_OK " ") + clean_l) : clean_l;
            } else if (tg_chats[i].username.length() > 0) {
                last_m = String("@") + tg_chats[i].username;
            } else {
                last_m = tg_chats[i].chat_id;
            }
            last_m.replace("\n", " ");
            last_m.replace("\r", " ");
            last_m.trim();

            lv_obj_t *pl = lv_label_create(open_area);
            lv_label_set_text(pl, last_m.c_str());
            lv_label_set_long_mode(pl, LV_LABEL_LONG_DOT);
            lv_obj_set_size(pl, tg_chats[i].unread ? 160 : 172, 16);
            lv_obj_set_pos(pl, 58, 33);
            lv_obj_set_style_text_font(pl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(pl, lv_color_hex((tg_chats[i].unread && !tg_chats[i].muted) ? 0x2AABEE : (last_from_me ? tg_chk_col : web_text_sub())), 0);
        }
    }

    lv_obj_t *fab = lv_btn_create(app_container);
    lv_obj_set_size(fab, 42, 42);
    lv_obj_set_pos(fab, 188, 220);
    lv_obj_set_style_bg_color(fab, lv_color_hex(0x2AABEE), 0);
    lv_obj_set_style_bg_color(fab, lv_color_hex(0x229ED9), LV_STATE_PRESSED);
    lv_obj_set_style_radius(fab, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_color(fab, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_width(fab, 8, 0);
    lv_obj_set_style_shadow_opa(fab, LV_OPA_40, 0);
    lv_obj_add_event_cb(fab, [](lv_event_t *e) {
        tg_new_contact_name = "";
        tg_input_mode = 3;
        tg_request_ui_refresh();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *fabl = lv_label_create(fab);
    lv_label_set_text(fabl, LV_SYMBOL_EDIT);
    lv_obj_set_style_text_font(fabl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(fabl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(fabl);
}
