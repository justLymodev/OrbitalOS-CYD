#pragma once
#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>
#include <SPI.h>
#include <Preferences.h>
#include <lvgl.h>

// Пины microSD на плате ESP32-2432S028 (CYD)
#define SD_CS_PIN   5
#define SD_SCK_PIN  18
#define SD_MISO_PIN 19
#define SD_MOSI_PIN 23

// Пины тачскрина XPT2046 на той же шине VSPI
#define TOUCH_SCK_PIN  25
#define TOUCH_MISO_PIN 39
#define TOUCH_MOSI_PIN 32
#define TOUCH_CS_PIN   33

static SPIClass sd_spi(VSPI);
static bool sd_mounted = false;
static bool lfs_mounted = false;
static bool use_sd_storage = false; // false = Internal (LittleFS), true = SD Card
static String current_dir = "/";

static lv_obj_t *files_list_cont = NULL;
static lv_obj_t *files_status_lbl = NULL;
static lv_obj_t *files_path_lbl = NULL;
static lv_obj_t *storage_switch_lbl = NULL;

// Внешние объекты из src/main.cpp
extern lv_obj_t *app_container;
extern bool light_ui_mode;
extern int current_lang;
extern Preferences prefs;
extern void clear_app_container();
extern void set_settings_bg(bool enable);
extern void load_home_screen();
extern void apply_keyboard_theme(lv_obj_t *kb);
extern void show_alert_popup(const char *title, const char *msg);

#ifndef MAX_SAFE_IMAGE_BYTES
#define MAX_SAFE_IMAGE_BYTES (350UL * 1024UL)
#endif
#define MAX_SAFE_TEXT_BYTES  (64UL * 1024UL)

static inline const char* fs_tr(const char *en, const char *ru, const char *uk, const char *de) {
    if (current_lang == 1) return ru;
    if (current_lang == 2) return uk;
    if (current_lang == 3) return de;
    return en;
}

// Прототипы
void load_files_app();
void open_gallery_at_path(bool is_sd, const String &full_path);
void render_directory(const String &path);
void open_text_viewer(const String &filepath, const String &filename);
void open_text_editor(const String &filepath, const String &filename);
void open_name_input_dialog(const char *title_txt, const char *initial_val, int action_mode, const String &target_path);
void open_item_options_modal(const String &full_path, const String &clean_name, bool is_dir);

void begin_sd_bus() {
    pinMode(TOUCH_CS_PIN, OUTPUT);
    digitalWrite(TOUCH_CS_PIN, HIGH);
    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);
    sd_spi.end();
    sd_spi.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
}

void restore_touch_bus() {
    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);
    sd_spi.end();
    sd_spi.begin(TOUCH_SCK_PIN, TOUCH_MISO_PIN, TOUCH_MOSI_PIN, TOUCH_CS_PIN);
}

void init_internal_storage() {
    if (!lfs_mounted) {
        if (LittleFS.begin(true)) {
            lfs_mounted = true;
            // Создадим пару базовых папок и приветственный файл при первом старте
            if (!LittleFS.exists("/Notes")) {
                LittleFS.mkdir("/Notes");
                File f = LittleFS.open("/Notes/welcome.txt", "w");
                if (f) {
                    f.println("Welcome to OrbitalOS!");
                    f.println("Internal Flash Storage is active.");
                    f.close();
                }
            }
        }
    }
}

bool mount_sd_card() {
    begin_sd_bus();
    if (sd_mounted) {
        SD.end();
        sd_mounted = false;
    }
    if (SD.begin(SD_CS_PIN, sd_spi, 4000000)) {
        if (SD.cardType() != CARD_NONE) {
            sd_mounted = true;
            restore_touch_bus();
            return true;
        }
    }
    sd_mounted = false;
    restore_touch_bus();
    return false;
}

fs::FS& active_fs() {
    if (use_sd_storage) return SD;
    return LittleFS;
}

void start_fs_op() {
    if (use_sd_storage) begin_sd_bus();
}

void end_fs_op() {
    if (use_sd_storage) restore_touch_bus();
}

inline size_t fs_get_file_size(const String &filepath) {
    start_fs_op();
    File f = active_fs().open(filepath, "r");
    size_t sz = (f && !f.isDirectory()) ? (size_t)f.size() : 0;
    if (f) f.close();
    end_fs_op();
    return sz;
}

String format_size(uint64_t bytes) {
    if (bytes < 1024) return String((uint32_t)bytes) + " B";
    if (bytes < 1024 * 1024) return String((uint32_t)(bytes / 1024)) + " KB";
    return String((float)bytes / (1024.0f * 1024.0f), 1) + " MB";
}

bool is_text_file(const String &name) {
    String lower = name;
    lower.toLowerCase();
    return lower.endsWith(".txt") || lower.endsWith(".log") ||
           lower.endsWith(".json") || lower.endsWith(".csv") ||
           lower.endsWith(".ini") || lower.endsWith(".md") ||
           lower.endsWith(".cfg") || lower.endsWith(".h") ||
           lower.endsWith(".cpp") || lower.endsWith(".py");
}

// Рекурсивное удаление папки или файла
void delete_recursive(fs::FS &fs, const String &path) {
    File f = fs.open(path);
    if (!f) return;
    if (!f.isDirectory()) {
        f.close();
        fs.remove(path);
        return;
    }
    File entry = f.openNextFile();
    while (entry) {
        String raw = String(entry.name());
        int sl = raw.lastIndexOf('/');
        String cname = (sl >= 0) ? raw.substring(sl + 1) : raw;
        String child_path = (path == "/") ? ("/" + cname) : (path + "/" + cname);
        bool dir = entry.isDirectory();
        entry.close();
        if (dir) {
            delete_recursive(fs, child_path);
        } else {
            fs.remove(child_path);
        }
        entry = f.openNextFile();
    }
    f.close();
    fs.rmdir(path);
}

// --- ПРОСМОТР И РЕДАКТИРОВАНИЕ ТЕКСТОВОГО ФАЙЛА ---
static lv_obj_t *fs_edit_ta = NULL;
static String fs_edit_path = "";
static String fs_edit_name = "";

static int fs_autodetect_keys(const String &raw) {
    int found_mask = 0; // bit 1 = Gemini, bit 2 = Telegram

    // 1. Поиск ключа Gemini (AQ.... или AIza...)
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
        if (k.length() >= 28) {
            Preferences wprefs;
            wprefs.begin("orbital_os", false);
            wprefs.putString("gemini_key", k);
            wprefs.end();
            Serial.printf("[FilesApp] Auto-saved Gemini API key (len=%u)\n", (unsigned)k.length());
            found_mask |= 1;
        }
    }

    // 2. Поиск токена Telegram бота (<6..12 цифр>:<30..50 символов>)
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
                String tok = raw.substring(ls, re);
                Preferences wprefs;
                wprefs.begin("orbital_os", false);
                wprefs.putString("tg_token", tok);
                wprefs.end();
                Serial.printf("[FilesApp] Auto-saved Telegram Bot token (len=%u)\n", (unsigned)tok.length());
                found_mask |= 2;
                break;
            }
        }
        colon = raw.indexOf(':', colon + 1);
    }

    return found_mask;
}

static void save_active_text_file() {
    if (!fs_edit_ta || fs_edit_path.length() == 0) return;
    const char *txt = lv_textarea_get_text(fs_edit_ta);
    start_fs_op();
    File f = active_fs().open(fs_edit_path, "w");
    if (f) {
        if (txt) f.print(txt);
        f.close();
    }
    end_fs_op();
    if (txt) fs_autodetect_keys(String(txt));
}

void open_text_editor(const String &filepath, const String &filename) {
    if (fs_get_file_size(filepath) > MAX_SAFE_TEXT_BYTES) {
        show_alert_popup(
            fs_tr("File Too Large", "Большой файл", "Великий файл", "Datei zu gross"),
            fs_tr("Max editable text file is 64 KB.", "Макс. размер текстового файла: 64 КБ.", "Макс. розмір файлу: 64 КБ.", "Max. Groesse: 64 KB")
        );
        return;
    }
    fs_edit_path = filepath;
    fs_edit_name = filename;
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back_btn = lv_btn_create(app_container);
    lv_obj_set_size(back_btn, 58, 26);
    lv_obj_set_pos(back_btn, 8, 4);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(light_ui_mode ? 0xE4E4E7 : 0x27272A), 0);
    lv_obj_set_style_radius(back_btn, 4, 0);
    lv_obj_set_style_shadow_width(back_btn, 0, 0);
    lv_obj_add_event_cb(back_btn, [](lv_event_t *e) {
        fs_edit_ta = NULL;
        open_text_viewer(fs_edit_path, fs_edit_name);
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bl = lv_label_create(back_btn);
    lv_label_set_text(bl, fs_tr("Back", "Назад", "Назад", "Zurück"));
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(light_ui_mode ? 0x18181B : 0xFFFFFF), 0);
    lv_obj_center(bl);

    lv_obj_t *title = lv_label_create(app_container);
    lv_label_set_text(title, filename.c_str());
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_width(title, 102);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(light_ui_mode ? 0x18181B : 0xE4E4E7), 0);
    lv_obj_set_pos(title, 70, 9);

    lv_obj_t *save_btn = lv_btn_create(app_container);
    lv_obj_set_size(save_btn, 56, 26);
    lv_obj_set_pos(save_btn, 176, 4);
    lv_obj_set_style_bg_color(save_btn, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_radius(save_btn, 4, 0);
    lv_obj_set_style_shadow_width(save_btn, 0, 0);
    lv_obj_add_event_cb(save_btn, [](lv_event_t *e) {
        save_active_text_file();
        fs_edit_ta = NULL;
        open_text_viewer(fs_edit_path, fs_edit_name);
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *sl = lv_label_create(save_btn);
    lv_label_set_text_fmt(sl, LV_SYMBOL_OK " %s", fs_tr("Save", "Сохр.", "Збер.", "Speich."));
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(sl);

    String content = "";
    start_fs_op();
    File f = active_fs().open(filepath);
    if (f) {
        size_t max_read = 2048;
        while (f.available() && content.length() < max_read) {
            char c = (char)f.read();
            if (c != '\r') content += c;
        }
        f.close();
    }
    end_fs_op();

    fs_edit_ta = lv_textarea_create(app_container);
    lv_obj_set_size(fs_edit_ta, 224, 86);
    lv_obj_set_pos(fs_edit_ta, 8, 34);
    lv_textarea_set_max_length(fs_edit_ta, 2048);
    lv_textarea_set_placeholder_text(fs_edit_ta, "Write file text...");
    lv_textarea_set_text(fs_edit_ta, content.c_str());
    lv_obj_set_style_bg_color(fs_edit_ta, lv_color_hex(light_ui_mode ? 0xFFFFFF : 0x141416), 0);
    lv_obj_set_style_text_color(fs_edit_ta, lv_color_hex(light_ui_mode ? 0x18181B : 0xF4F4F5), 0);
    lv_obj_set_style_border_color(fs_edit_ta, lv_color_hex(light_ui_mode ? 0xD4D4D8 : 0x3F3F46), 0);
    lv_obj_set_style_border_width(fs_edit_ta, 1, 0);
    lv_obj_set_style_text_font(fs_edit_ta, &lv_font_montserrat_12, 0);

    lv_obj_t *kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 146);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, fs_edit_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        save_active_text_file();
        fs_edit_ta = NULL;
        open_text_viewer(fs_edit_path, fs_edit_name);
    }, LV_EVENT_READY, NULL);
}

void open_text_viewer(const String &filepath, const String &filename) {
    if (fs_get_file_size(filepath) > MAX_SAFE_TEXT_BYTES) {
        show_alert_popup(
            fs_tr("File Too Large", "Большой файл", "Великий файл", "Datei zu gross"),
            fs_tr("Max text file size is 64 KB.", "Макс. размер текстового файла: 64 КБ.", "Макс. розмір файлу: 64 КБ.", "Max. Groesse: 64 KB")
        );
        return;
    }
    fs_edit_path = filepath;
    fs_edit_name = filename;
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back_btn = lv_btn_create(app_container);
    lv_obj_set_size(back_btn, 58, 26);
    lv_obj_set_pos(back_btn, 8, 4);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_radius(back_btn, 4, 0);
    lv_obj_set_style_shadow_width(back_btn, 0, 0);
    lv_obj_add_event_cb(back_btn, [](lv_event_t *e) { load_files_app(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bl = lv_label_create(back_btn);
    lv_label_set_text(bl, fs_tr("Back", "Назад", "Назад", "Zurück"));
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(bl);

    lv_obj_t *title = lv_label_create(app_container);
    lv_label_set_text(title, filename.c_str());
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_width(title, 102);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(light_ui_mode ? 0x18181B : 0xE4E4E7), 0);
    lv_obj_set_pos(title, 70, 9);

    lv_obj_t *edit_btn = lv_btn_create(app_container);
    lv_obj_set_size(edit_btn, 56, 26);
    lv_obj_set_pos(edit_btn, 176, 4);
    lv_obj_set_style_bg_color(edit_btn, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(edit_btn, 4, 0);
    lv_obj_set_style_shadow_width(edit_btn, 0, 0);
    lv_obj_add_event_cb(edit_btn, [](lv_event_t *e) {
        open_text_editor(fs_edit_path, fs_edit_name);
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *el = lv_label_create(edit_btn);
    lv_label_set_text_fmt(el, LV_SYMBOL_EDIT " %s", fs_tr("Edit", "Изм.", "Ред.", "Bearb."));
    lv_obj_set_style_text_font(el, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(el, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(el);

    lv_obj_t *txt_box = lv_obj_create(app_container);
    lv_obj_set_size(txt_box, 224, 230);
    lv_obj_set_pos(txt_box, 8, 34);
    lv_obj_set_style_bg_color(txt_box, lv_color_hex(light_ui_mode ? 0xFFFFFF : 0x141416), 0);
    lv_obj_set_style_border_color(txt_box, lv_color_hex(light_ui_mode ? 0xD4D4D8 : 0x3F3F46), 0);
    lv_obj_set_style_border_width(txt_box, 1, 0);
    lv_obj_set_style_radius(txt_box, 6, 0);
    lv_obj_set_style_pad_all(txt_box, 8, 0);

    String content = "";
    start_fs_op();
    File f = active_fs().open(filepath);
    if (!f) {
        content = "Error: Failed to open file.";
    } else {
        size_t max_read = 2048;
        while (f.available() && content.length() < max_read) {
            char c = (char)f.read();
            if (c != '\r') content += c;
        }
        if (f.available()) content += "\n\n... [Truncated at 2KB]";
        f.close();
    }
    end_fs_op();

    int saved_mask = fs_autodetect_keys(content);
    if (saved_mask != 0) {
        lv_label_set_text(title, (saved_mask & 2) ? "[TG SAVED!]" : "[API SAVED!]");
        lv_obj_set_style_text_color(title, lv_color_hex(0x22C55E), 0);
    }

    lv_obj_t *lbl = lv_label_create(txt_box);
    lv_label_set_text(lbl, content.length() > 0 ? content.c_str() : "(Empty file)");
    lv_obj_set_width(lbl, 204);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(light_ui_mode ? 0x18181B : 0xD4D4D8), 0);
}

// --- ЭКРАН ВВОДА ИМЕНИ (action_mode: 1=New File, 2=New Folder, 3=Rename) ---
static lv_obj_t *fs_name_ta = NULL;
static int pending_fs_action = 0;
static String pending_target_path = "";

void open_name_input_dialog(const char *title_txt, const char *initial_val, int action_mode, const String &target_path) {
    pending_fs_action = action_mode;
    pending_target_path = target_path;

    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *cancel_btn = lv_btn_create(app_container);
    lv_obj_set_size(cancel_btn, 72, 26);
    lv_obj_set_pos(cancel_btn, 8, 4);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_radius(cancel_btn, 4, 0);
    lv_obj_set_style_shadow_width(cancel_btn, 0, 0);
    lv_obj_add_event_cb(cancel_btn, [](lv_event_t *e) { load_files_app(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *cl = lv_label_create(cancel_btn);
    lv_label_set_text(cl, "Cancel");
    lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
    lv_obj_center(cl);

    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text(hdr, title_txt);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_RIGHT, -10, 8);

    fs_name_ta = lv_textarea_create(app_container);
    lv_obj_set_size(fs_name_ta, 224, 34);
    lv_obj_set_pos(fs_name_ta, 8, 36);
    lv_textarea_set_one_line(fs_name_ta, true);
    lv_textarea_set_text(fs_name_ta, initial_val);
    lv_obj_set_style_bg_color(fs_name_ta, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_text_color(fs_name_ta, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_color(fs_name_ta, lv_color_hex(0x52525B), 0);

    lv_obj_t *kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 190);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, fs_name_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        String name_str = String(lv_textarea_get_text(fs_name_ta));
        name_str.trim();
        if (name_str.length() > 0 && name_str.indexOf('/') < 0) {
            String new_full = (current_dir == "/") ? ("/" + name_str) : (current_dir + "/" + name_str);
            start_fs_op();
            if (pending_fs_action == 1) {
                // Создать новый файл
                File f = active_fs().open(new_full, "w");
                if (f) {
                    f.println("Created in OrbitalOS");
                    f.close();
                }
            } else if (pending_fs_action == 2) {
                // Создать новую папку
                active_fs().mkdir(new_full);
            } else if (pending_fs_action == 3) {
                // Переименовать
                if (pending_target_path != new_full) {
                    active_fs().rename(pending_target_path, new_full);
                }
            }
            end_fs_op();
        }
        load_files_app();
    }, LV_EVENT_READY, NULL);
}

// --- МОДАЛЬНОЕ МЕНЮ ДЕЙСТВИЙ С ФАЙЛОМ/ПАПКОЙ (Rename / Delete) ---
struct ItemActionData {
    String full_path;
    String clean_name;
    bool is_dir;
};

void open_item_options_modal(const String &full_path, const String &clean_name, bool is_dir) {
    lv_obj_t *overlay = lv_obj_create(app_container);
    lv_obj_set_size(overlay, 240, 270);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_70, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(overlay);
    lv_obj_set_size(card, 196, is_dir ? 148 : 184);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0x52525B), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_pad_all(card, 8, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl = lv_label_create(card);
    lv_label_set_text(lbl, clean_name.c_str());
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl, 176);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(lbl, LV_ALIGN_TOP_MID, 0, 0);

    ItemActionData *data = new ItemActionData{full_path, clean_name, is_dir};
    int btn_y = 26;

    if (!is_dir) {
        lv_obj_t *btn_ed = lv_btn_create(card);
        lv_obj_set_size(btn_ed, 176, 32);
        lv_obj_set_pos(btn_ed, 2, btn_y);
        lv_obj_set_style_bg_color(btn_ed, lv_color_hex(0x2563EB), 0);
        lv_obj_set_style_radius(btn_ed, 8, 0);
        lv_obj_set_style_shadow_width(btn_ed, 0, 0);
        lv_obj_add_event_cb(btn_ed, [](lv_event_t *e) {
            ItemActionData *d = (ItemActionData *)lv_event_get_user_data(e);
            String p = d->full_path;
            String n = d->clean_name;
            delete d;
            open_text_editor(p, n);
        }, LV_EVENT_CLICKED, data);

        lv_obj_t *le = lv_label_create(btn_ed);
        lv_label_set_text(le, LV_SYMBOL_EDIT " Edit Text");
        lv_obj_set_style_text_font(le, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(le, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(le);
        btn_y += 38;
    }

    // Кнопка Rename
    lv_obj_t *btn_ren = lv_btn_create(card);
    lv_obj_set_size(btn_ren, 176, 32);
    lv_obj_set_pos(btn_ren, 2, btn_y);
    lv_obj_set_style_bg_color(btn_ren, lv_color_hex(0x3F3F46), 0);
    lv_obj_set_style_radius(btn_ren, 8, 0);
    lv_obj_set_style_shadow_width(btn_ren, 0, 0);
    lv_obj_add_event_cb(btn_ren, [](lv_event_t *e) {
        ItemActionData *d = (ItemActionData *)lv_event_get_user_data(e);
        String p = d->full_path;
        String n = d->clean_name;
        delete d;
        open_name_input_dialog("Rename", n.c_str(), 3, p);
    }, LV_EVENT_CLICKED, data);

    lv_obj_t *lr = lv_label_create(btn_ren);
    lv_label_set_text(lr, LV_SYMBOL_EDIT " Rename");
    lv_obj_set_style_text_font(lr, &lv_font_montserrat_12, 0);
    lv_obj_center(lr);
    btn_y += 38;

    // Кнопка Delete
    lv_obj_t *btn_del = lv_btn_create(card);
    lv_obj_set_size(btn_del, 176, 32);
    lv_obj_set_pos(btn_del, 2, btn_y);
    lv_obj_set_style_bg_color(btn_del, lv_color_hex(0x7F1D1D), 0);
    lv_obj_set_style_radius(btn_del, 8, 0);
    lv_obj_set_style_shadow_width(btn_del, 0, 0);
    lv_obj_add_event_cb(btn_del, [](lv_event_t *e) {
        ItemActionData *d = (ItemActionData *)lv_event_get_user_data(e);
        start_fs_op();
        delete_recursive(active_fs(), d->full_path);
        end_fs_op();
        delete d;
        load_files_app();
    }, LV_EVENT_CLICKED, data);

    lv_obj_t *ld = lv_label_create(btn_del);
    lv_label_set_text(ld, LV_SYMBOL_TRASH " Delete");
    lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ld, lv_color_hex(0xFECACA), 0);
    lv_obj_center(ld);
    btn_y += 38;

    // Кнопка Close
    lv_obj_t *btn_cls = lv_btn_create(card);
    lv_obj_set_size(btn_cls, 176, 26);
    lv_obj_set_pos(btn_cls, 2, btn_y);
    lv_obj_set_style_bg_color(btn_cls, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_radius(btn_cls, 8, 0);
    lv_obj_set_style_shadow_width(btn_cls, 0, 0);
    lv_obj_add_event_cb(btn_cls, [](lv_event_t *e) {
        ItemActionData *d = (ItemActionData *)lv_event_get_user_data(e);
        delete d;
        load_files_app();
    }, LV_EVENT_CLICKED, data);

    lv_obj_t *lc = lv_label_create(btn_cls);
    lv_label_set_text(lc, "Close");
    lv_obj_set_style_text_font(lc, &lv_font_montserrat_12, 0);
    lv_obj_center(lc);
}

// --- ОТРИСОВКА СПИСКА ФАЙЛОВ ---
void render_directory(const String &path) {
    if (!files_list_cont) return;
    lv_obj_clean(files_list_cont);
    current_dir = path;

    if (files_path_lbl) {
        lv_label_set_text_fmt(files_path_lbl, "%s:%s", use_sd_storage ? "SD" : "INT", current_dir.c_str());
    }

    if (use_sd_storage && !sd_mounted) {
        lv_obj_t *err = lv_label_create(files_list_cont);
        lv_label_set_text(err, "No SD Card detected.\nTap 'Internal' or insert SD.");
        lv_obj_set_style_text_font(err, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(err, lv_color_hex(0xFCA5A5), 0);
        return;
    }

    if (current_dir != "/") {
        lv_obj_t *up_btn = lv_btn_create(files_list_cont);
        lv_obj_set_size(up_btn, 208, 28);
        lv_obj_set_style_bg_color(up_btn, lv_color_hex(0x323238), 0);
        lv_obj_set_style_radius(up_btn, 6, 0);
        lv_obj_set_style_shadow_width(up_btn, 0, 0);
        lv_obj_add_event_cb(up_btn, [](lv_event_t *e) {
            int last_slash = current_dir.lastIndexOf('/');
            String parent = (last_slash <= 0) ? "/" : current_dir.substring(0, last_slash);
            render_directory(parent);
        }, LV_EVENT_CLICKED, NULL);

        lv_obj_t *ul = lv_label_create(up_btn);
        lv_label_set_text(ul, LV_SYMBOL_LEFT "  .. (Up)");
        lv_obj_set_style_text_font(ul, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ul, lv_color_hex(0xFACC15), 0);
        lv_obj_align(ul, LV_ALIGN_LEFT_MID, 0, 0);
    }

    start_fs_op();
    File root = active_fs().open(current_dir);
    if (!root || !root.isDirectory()) {
        end_fs_op();
        lv_obj_t *err = lv_label_create(files_list_cont);
        lv_label_set_text(err, "Cannot open directory.");
        lv_obj_set_style_text_color(err, lv_color_hex(0xFCA5A5), 0);
        return;
    }

    int count = 0;
    File entry = root.openNextFile();
    while (entry && count < 30) {
        String raw_name = String(entry.name());
        int slash = raw_name.lastIndexOf('/');
        String clean_name = (slash >= 0) ? raw_name.substring(slash + 1) : raw_name;

        if (!clean_name.startsWith(".") && clean_name != "System Volume Information") {
            bool is_dir = entry.isDirectory();
            uint64_t fsize = is_dir ? 0 : entry.size();

            // Строка элемента (слева кнопка открытия, справа кнопка '...')
            lv_obj_t *row = lv_obj_create(files_list_cont);
            lv_obj_set_size(row, 208, 32);
            lv_obj_set_style_bg_color(row, lv_color_hex(0x27272A), 0);
            lv_obj_set_style_border_width(row, 0, 0);
            lv_obj_set_style_radius(row, 6, 0);
            lv_obj_set_style_pad_all(row, 0, 0);
            lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

            String full_path = (current_dir == "/") ? ("/" + clean_name) : (current_dir + "/" + clean_name);

            lv_obj_t *open_btn = lv_btn_create(row);
            lv_obj_set_size(open_btn, 174, 32);
            lv_obj_align(open_btn, LV_ALIGN_LEFT_MID, 0, 0);
            lv_obj_set_style_bg_opa(open_btn, LV_OPA_TRANSP, 0);
            lv_obj_set_style_bg_color(open_btn, lv_color_hex(0x3F3F46), LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(open_btn, LV_OPA_COVER, LV_STATE_PRESSED);
            lv_obj_set_style_shadow_width(open_btn, 0, 0);
            lv_obj_set_style_pad_left(open_btn, 6, 0);

            char *path_copy = strdup(full_path.c_str());
            if (is_dir) {
                lv_obj_add_event_cb(open_btn, [](lv_event_t *e) {
                    char *p = (char *)lv_event_get_user_data(e);
                    String next_p(p);
                    render_directory(next_p);
                }, LV_EVENT_CLICKED, path_copy);
            } else if (is_text_file(clean_name)) {
                lv_obj_add_event_cb(open_btn, [](lv_event_t *e) {
                    char *p = (char *)lv_event_get_user_data(e);
                    String fp(p);
                    int s = fp.lastIndexOf('/');
                    String fn = (s >= 0) ? fp.substring(s + 1) : fp;
                    open_text_viewer(fp, fn);
                }, LV_EVENT_CLICKED, path_copy);
            } else {
                String low_n = clean_name;
                low_n.toLowerCase();
                if (low_n.endsWith(".bmp") || low_n.endsWith(".jpg") || low_n.endsWith(".jpeg")) {
                    lv_obj_add_event_cb(open_btn, [](lv_event_t *e) {
                        char *p = (char *)lv_event_get_user_data(e);
                        String fp(p);
                        if (fs_get_file_size(fp) > MAX_SAFE_IMAGE_BYTES) {
                            show_alert_popup(
                                fs_tr("File Too Large", "Большой файл", "Великий файл", "Datei zu gross"),
                                fs_tr("Max image size is 350 KB.", "Макс. размер фото: 350 КБ.", "Макс. розмір фото: 350 КБ.", "Max. Bildgroesse: 350 KB")
                            );
                            return;
                        }
                        open_gallery_at_path(use_sd_storage, fp);
                    }, LV_EVENT_CLICKED, path_copy);
                }
            }
            lv_obj_add_event_cb(open_btn, [](lv_event_t *e) {
                free(lv_event_get_user_data(e));
            }, LV_EVENT_DELETE, path_copy);

            lv_obj_t *nl = lv_label_create(open_btn);
            lv_label_set_text_fmt(nl, "%s %s", is_dir ? LV_SYMBOL_DIRECTORY : LV_SYMBOL_FILE, clean_name.c_str());
            lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(nl, is_dir ? 160 : 114);
            lv_obj_set_style_text_font(nl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(nl, is_dir ? lv_color_hex(0x93C5FD) : lv_color_hex(0xF4F4F5), 0);
            lv_obj_align(nl, LV_ALIGN_LEFT_MID, 0, 0);

            if (!is_dir) {
                lv_obj_t *sz = lv_label_create(open_btn);
                lv_label_set_text(sz, format_size(fsize).c_str());
                lv_obj_set_style_text_font(sz, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(sz, lv_color_hex(0xA1A1AA), 0);
                lv_obj_align(sz, LV_ALIGN_RIGHT_MID, -2, 0);
            }

            // Кнопка опций "..." (Rename / Delete)
            ItemActionData *opt_data = new ItemActionData{full_path, clean_name, is_dir};
            lv_obj_t *opt_btn = lv_btn_create(row);
            lv_obj_set_size(opt_btn, 32, 32);
            lv_obj_align(opt_btn, LV_ALIGN_RIGHT_MID, 0, 0);
            lv_obj_set_style_bg_color(opt_btn, lv_color_hex(0x323238), 0);
            lv_obj_set_style_radius(opt_btn, 6, 0);
            lv_obj_set_style_shadow_width(opt_btn, 0, 0);
            lv_obj_add_event_cb(opt_btn, [](lv_event_t *e) {
                ItemActionData *d = (ItemActionData *)lv_event_get_user_data(e);
                open_item_options_modal(d->full_path, d->clean_name, d->is_dir);
            }, LV_EVENT_CLICKED, opt_data);
            lv_obj_add_event_cb(opt_btn, [](lv_event_t *e) {
                delete (ItemActionData *)lv_event_get_user_data(e);
            }, LV_EVENT_DELETE, opt_data);

            lv_obj_t *ol = lv_label_create(opt_btn);
            lv_label_set_text(ol, "...");
            lv_obj_set_style_text_font(ol, &lv_font_montserrat_12, 0);
            lv_obj_center(ol);

            count++;
        }
        entry = root.openNextFile();
    }
    root.close();
    end_fs_op();

    if (count == 0) {
        lv_obj_t *empty = lv_label_create(files_list_cont);
        lv_label_set_text(empty, "Folder is empty.");
        lv_obj_set_style_text_color(empty, lv_color_hex(0xA1A1AA), 0);
    }
}

// --- ГЛАВНЫЙ ЭКРАН FILES ---
void load_files_app() {
    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    init_internal_storage();
    if (use_sd_storage && !sd_mounted) {
        mount_sd_card();
    }

    // Верхняя строка: Заголовок + Кнопки "+ File", "+ Dir", Переключатель "INT / SD"
    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text(hdr, fs_tr("Files", "Файлы", "Файли", "Dateien"));
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(light_ui_mode ? 0x18181B : 0xFFFFFF), 0);
    lv_obj_set_pos(hdr, 8, 6);

    // Кнопка "+ File"
    lv_obj_t *btn_new_f = lv_btn_create(app_container);
    lv_obj_set_size(btn_new_f, 52, 24);
    lv_obj_set_pos(btn_new_f, 54, 4);
    lv_obj_set_style_bg_color(btn_new_f, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_radius(btn_new_f, 6, 0);
    lv_obj_set_style_shadow_width(btn_new_f, 0, 0);
    lv_obj_add_event_cb(btn_new_f, [](lv_event_t *e) {
        open_name_input_dialog("New File", "note.txt", 1, "");
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *nfl = lv_label_create(btn_new_f);
    lv_label_set_text(nfl, "+File");
    lv_obj_set_style_text_font(nfl, &lv_font_montserrat_12, 0);
    lv_obj_center(nfl);

    // Кнопка "+ Dir"
    lv_obj_t *btn_new_d = lv_btn_create(app_container);
    lv_obj_set_size(btn_new_d, 48, 24);
    lv_obj_set_pos(btn_new_d, 110, 4);
    lv_obj_set_style_bg_color(btn_new_d, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_radius(btn_new_d, 6, 0);
    lv_obj_set_style_shadow_width(btn_new_d, 0, 0);
    lv_obj_add_event_cb(btn_new_d, [](lv_event_t *e) {
        open_name_input_dialog("New Folder", "Folder", 2, "");
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *ndl = lv_label_create(btn_new_d);
    lv_label_set_text(ndl, "+Dir");
    lv_obj_set_style_text_font(ndl, &lv_font_montserrat_12, 0);
    lv_obj_center(ndl);

    // Кнопка переключения хранилища (Internal <-> SD)
    lv_obj_t *btn_stor = lv_btn_create(app_container);
    lv_obj_set_size(btn_stor, 70, 24);
    lv_obj_align(btn_stor, LV_ALIGN_TOP_RIGHT, -8, 4);
    lv_obj_set_style_bg_color(btn_stor, use_sd_storage ? lv_color_hex(0x1E3A8A) : lv_color_hex(0x3F3F46), 0);
    lv_obj_set_style_radius(btn_stor, 6, 0);
    lv_obj_set_style_shadow_width(btn_stor, 0, 0);
    lv_obj_add_event_cb(btn_stor, [](lv_event_t *e) {
        use_sd_storage = !use_sd_storage;
        current_dir = "/";
        if (use_sd_storage) mount_sd_card();
        load_files_app();
    }, LV_EVENT_CLICKED, NULL);

    storage_switch_lbl = lv_label_create(btn_stor);
    lv_label_set_text(storage_switch_lbl, use_sd_storage ? "SD Card" : fs_tr("Internal", "Память", "Пам'ять", "Intern"));
    lv_obj_set_style_text_font(storage_switch_lbl, &lv_font_montserrat_12, 0);
    lv_obj_center(storage_switch_lbl);

    // Инфо-панель объёма и пути
    lv_obj_t *info_card = lv_obj_create(app_container);
    lv_obj_set_size(info_card, 224, 38);
    lv_obj_set_pos(info_card, 8, 30);
    lv_obj_set_style_bg_color(info_card, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_border_width(info_card, 0, 0);
    lv_obj_set_style_radius(info_card, 8, 0);
    lv_obj_set_style_pad_all(info_card, 0, 0);
    lv_obj_clear_flag(info_card, LV_OBJ_FLAG_SCROLLABLE);

    files_status_lbl = lv_label_create(info_card);
    if (!use_sd_storage) {
        size_t tot = LittleFS.totalBytes() / 1024;
        size_t usd = LittleFS.usedBytes() / 1024;
        lv_label_set_text_fmt(files_status_lbl, LV_SYMBOL_DRIVE " Internal: %u / %u KB", (unsigned)usd, (unsigned)tot);
        lv_obj_set_style_text_color(files_status_lbl, lv_color_hex(0x4ADE80), 0);
    } else if (sd_mounted) {
        begin_sd_bus();
        uint64_t total_mb = SD.cardSize() / (1024 * 1024);
        uint64_t used_mb  = SD.usedBytes() / (1024 * 1024);
        restore_touch_bus();
        lv_label_set_text_fmt(files_status_lbl, LV_SYMBOL_SD_CARD " SD Card: %llu / %llu MB", used_mb, total_mb);
        lv_obj_set_style_text_color(files_status_lbl, lv_color_hex(0x4ADE80), 0);
    } else {
        lv_label_set_text(files_status_lbl, LV_SYMBOL_SD_CARD " SD Not Found (Tap Internal)");
        lv_obj_set_style_text_color(files_status_lbl, lv_color_hex(0xFCA5A5), 0);
    }
    lv_obj_set_style_text_font(files_status_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(files_status_lbl, 8, 4);

    files_path_lbl = lv_label_create(info_card);
    lv_label_set_text_fmt(files_path_lbl, "%s:%s", use_sd_storage ? "SD" : "INT", current_dir.c_str());
    lv_obj_set_style_text_font(files_path_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(files_path_lbl, lv_color_hex(0xA1A1AA), 0);
    lv_obj_set_pos(files_path_lbl, 8, 20);

    // Список файлов
    files_list_cont = lv_obj_create(app_container);
    lv_obj_set_size(files_list_cont, 224, 192);
    lv_obj_set_pos(files_list_cont, 8, 72);
    lv_obj_set_style_bg_color(files_list_cont, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_color(files_list_cont, lv_color_hex(0x3F3F46), 0);
    lv_obj_set_style_border_width(files_list_cont, 1, 0);
    lv_obj_set_style_radius(files_list_cont, 8, 0);
    lv_obj_set_style_pad_all(files_list_cont, 6, 0);
    lv_obj_set_style_pad_row(files_list_cont, 4, 0);
    lv_obj_set_flex_flow(files_list_cont, LV_FLEX_FLOW_COLUMN);

    render_directory(current_dir);
}