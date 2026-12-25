#pragma once
#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <lvgl.h>
#include <math.h>
#include "FilesApp.h"

extern lv_obj_t *app_container;
extern bool light_ui_mode;
extern int current_lang;
extern void clear_app_container();
extern void set_settings_bg(bool enable);
extern bool is_gallery_pin_set();
extern void open_gallery_pin_action();
extern bool request_gallery_unlock_for_path(bool is_sd, const String &full_path);

static lgfx::LGFX_Sprite *g_view_sprite = NULL;
static lv_img_dsc_t g_view_img_dsc;

#define MAX_GALLERY_ITEMS 24
static int g_gallery_index = 0;
static String g_gallery_paths[MAX_GALLERY_ITEMS];
static uint32_t g_gallery_sizes[MAX_GALLERY_ITEMS];
static int g_gallery_count = 0;
static bool photo_save_to_sd = false;
static bool photo_pref_loaded = false;
static uint8_t gal_flash_ring = 0;

static inline const char* gal_tr(const char *en, const char *ru, const char *uk, const char *de) {
    if (current_lang == 1) return ru;
    if (current_lang == 2) return uk;
    if (current_lang == 3) return de;
    return en;
}

inline void gallery_cleanup() {
    if (g_view_sprite) {
        g_view_sprite->deleteSprite();
        delete g_view_sprite;
        g_view_sprite = NULL;
    }
}

inline void load_photo_save_pref() {
    if (photo_pref_loaded) return;
    photo_pref_loaded = true;
    Preferences wp;
    wp.begin("orbital_os", true);
    photo_save_to_sd = wp.getBool("photo_sd", false);
    wp.end();
}

inline void set_photo_save_pref(bool to_sd) {
    photo_save_to_sd = to_sd;
    photo_pref_loaded = true;
    Preferences wp;
    wp.begin("orbital_os", false);
    wp.putBool("photo_sd", to_sd);
    wp.end();
    if (to_sd && !sd_mounted) mount_sd_card();
}

inline size_t get_media_file_size(bool is_sd, const String &path) {
    if (is_sd) {
        if (!sd_mounted && !mount_sd_card()) return 0;
        begin_sd_bus();
    } else {
        init_internal_storage();
        if (!lfs_mounted) return 0;
    }
    fs::FS &fs = is_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    size_t sz = 0;
    File f = fs.open(path, "r");
    if (f && !f.isDirectory()) sz = (size_t)f.size();
    if (f) f.close();
    if (is_sd) restore_touch_bus();
    return sz;
}

inline bool alloc_gallery_save_slot(const char *prefix, const char *ext, bool &out_is_sd, String &out_path) {
    load_photo_save_pref();
    bool try_sd = photo_save_to_sd && (sd_mounted || mount_sd_card());
    char buf[48];
    if (try_sd) {
        begin_sd_bus();
        if (!SD.exists("/Gallery")) SD.mkdir("/Gallery");
        for (int idx = 1; idx <= 999; idx++) {
            snprintf(buf, sizeof(buf), "/Gallery/%s_%03d.%s", prefix, idx, ext);
            if (!SD.exists(buf)) break;
        }
        restore_touch_bus();
        out_is_sd = true;
        out_path = String(buf);
        return true;
    }
    init_internal_storage();
    if (!lfs_mounted) return false;
    if (!LittleFS.exists("/Gallery")) LittleFS.mkdir("/Gallery");
    size_t free_b = (LittleFS.totalBytes() > LittleFS.usedBytes()) ? (LittleFS.totalBytes() - LittleFS.usedBytes()) : 0;
    bool picked = false;
    if (free_b >= 40000) {
        for (int idx = 0; idx < 8; idx++) {
            snprintf(buf, sizeof(buf), "/Gallery/%s_%d.%s", prefix, idx, ext);
            if (!LittleFS.exists(buf)) { picked = true; break; }
        }
    }
    if (!picked) {
        snprintf(buf, sizeof(buf), "/Gallery/%s_%d.%s", prefix, (int)(gal_flash_ring % 6), ext);
        gal_flash_ring = (gal_flash_ring + 1) % 6;
    }
    out_is_sd = false;
    out_path = String(buf);
    return true;
}

inline bool write_bytes_to_media_file(bool to_sd, const String &path, const uint8_t *data, size_t len) {
    if (!data || len == 0) return false;
    if (to_sd) {
        if (!sd_mounted && !mount_sd_card()) return false;
        begin_sd_bus();
    } else {
        init_internal_storage();
        if (!lfs_mounted) return false;
    }
    fs::FS &fs = to_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    if (!fs.exists("/Gallery")) fs.mkdir("/Gallery");
    File f = fs.open(path, "w");
    size_t wr = 0;
    if (f) {
        wr = f.write(data, len);
        f.close();
    }
    if (to_sd) restore_touch_bus();
    return (wr == len);
}

inline bool copy_media_file(bool src_sd, const String &src_path, bool dst_sd, const String &dst_path) {
    size_t sz = get_media_file_size(src_sd, src_path);
    if (sz == 0 || sz > MAX_SAFE_IMAGE_BYTES) return false;
    bool need_sd = (src_sd || dst_sd);
    if (need_sd) {
        if (!sd_mounted && !mount_sd_card()) return false;
        begin_sd_bus();
    }
    init_internal_storage();
    fs::FS &sfs = src_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    fs::FS &dfs = dst_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    if (!dfs.exists("/Gallery")) dfs.mkdir("/Gallery");
    File sf_h = sfs.open(src_path, "r");
    if (!sf_h) {
        if (need_sd) restore_touch_bus();
        return false;
    }
    File df_h = dfs.open(dst_path, "w");
    if (!df_h) {
        sf_h.close();
        if (need_sd) restore_touch_bus();
        return false;
    }
    uint8_t buf[512];
    size_t total_wr = 0;
    while (sf_h.available()) {
        size_t r = sf_h.read(buf, sizeof(buf));
        if (r == 0) break;
        total_wr += df_h.write(buf, r);
    }
    sf_h.close();
    df_h.close();
    if (need_sd) restore_touch_bus();
    return (total_wr == sz);
}

inline bool pt_in_tri(float px, float py, float x0, float y0, float x1, float y1, float x2, float y2) {
    float d1 = (px - x1) * (y0 - y1) - (x0 - x1) * (py - y1);
    float d2 = (px - x2) * (y1 - y2) - (x1 - x2) * (py - y2);
    float d3 = (px - x0) * (y2 - y0) - (x2 - x0) * (py - y0);
    bool has_neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    bool has_pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(has_neg && has_pos);
}

static inline uint16_t pack_rgb565_le(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | ((uint16_t)b >> 3);
}

// Записывает компактный стандартный 16-bit RGB565 BMP (70 байт заголовок + пиксели построчно, 0 КБ ОЗУ!)
static bool write_procedural_bmp(fs::FS &fs, const char *path, int w, int h, int art_id) {
    File f = fs.open(path, "w");
    if (!f) return false;

    uint32_t row_bytes = (uint32_t)((w * 2 + 3) & ~3);
    uint32_t img_bytes = row_bytes * (uint32_t)h;
    uint32_t file_size = 70 + img_bytes;

    uint8_t hdr[70];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    memcpy(hdr + 2, &file_size, 4);
    uint32_t data_off = 70;
    memcpy(hdr + 10, &data_off, 4);
    uint32_t dib_sz = 56; // BITMAPV3INFOHEADER для масок RGB565
    memcpy(hdr + 14, &dib_sz, 4);
    int32_t bw = w, bh = h; // снизу вверх (стандарт Windows BMP)
    memcpy(hdr + 18, &bw, 4);
    memcpy(hdr + 22, &bh, 4);
    uint16_t planes = 1, bpp = 16;
    memcpy(hdr + 26, &planes, 2);
    memcpy(hdr + 28, &bpp, 2);
    uint32_t comp = 3; // BI_BITFIELDS
    memcpy(hdr + 30, &comp, 4);
    memcpy(hdr + 34, &img_bytes, 4);
    uint32_t rmask = 0xF800u, gmask = 0x07E0u, bmask = 0x001Fu, amask = 0x0000u;
    memcpy(hdr + 54, &rmask, 4);
    memcpy(hdr + 58, &gmask, 4);
    memcpy(hdr + 62, &bmask, 4);
    memcpy(hdr + 66, &amask, 4);
    f.write(hdr, sizeof(hdr));

    uint8_t line[320];
    for (int row = h - 1; row >= 0; row--) {
        int y = row;
        memset(line, 0, row_bytes);
        for (int x = 0; x < w; x++) {
            uint8_t r = 0, g = 0, b = 0;
            float fx = (float)x / (float)w;
            float fy = (float)y / (float)h;

            if (art_id == 0) {
                // 1. Cyber Sunset (ретро-синтвейв закат + сетка)
                if (fy < 0.62f) {
                    float t = fy / 0.62f;
                    r = (uint8_t)(24 + t * 185);
                    g = (uint8_t)(10 + t * 38);
                    b = (uint8_t)(68 + (1.0f - fabsf(t - 0.5f) * 2.0f) * 110);
                    // Полосатое неоновое солнце
                    float dx = (float)(x - w / 2);
                    float dy = (float)(y - (int)(h * 0.42f));
                    float dist = sqrtf(dx * dx + dy * dy);
                    if (dist < 24.0f && ((y % 5) != 0 || y < (int)(h * 0.38f))) {
                        float st = (y - (h * 0.42f - 24.0f)) / 48.0f;
                        r = 255;
                        g = (uint8_t)constrain((int)(220 - st * 140), 40, 240);
                        b = (uint8_t)constrain((int)(40 + st * 90), 20, 150);
                    }
                    // Силуэт гор
                    int mh = (int)(h * 0.62f - 10.0f * fabsf(sinf(fx * 9.5f)) - 6.0f * cosf(fx * 17.0f));
                    if (y >= mh) { r = 18; g = 10; b = 36; }
                } else {
                    // Неоновая сетка горизонта
                    r = 14; g = 8; b = 32;
                    float gy = (fy - 0.62f) / 0.38f;
                    bool hline = (((int)(sqrtf(gy) * 14.0f * 4.0f)) % 4 == 0);
                    float px = (fx - 0.5f) / (gy + 0.12f);
                    bool vline = (fabsf(px * 6.0f - roundf(px * 6.0f)) < 0.09f);
                    if (hline || vline) { r = 236; g = 56; b = 188; }
                }
            } else if (art_id == 1) {
                // 2. Orbital Space (планета с кольцом в туманности)
                r = (uint8_t)(8 + fy * 18);
                g = (uint8_t)(12 + fx * 24);
                b = (uint8_t)(30 + (1.0f - fy) * 42);
                // Звёзды
                uint32_t hsh = (uint32_t)(x * 73856093u ^ y * 19349663u);
                if ((hsh % 97u) == 0) { r = 230; g = 240; b = 255; }
                float cx = x - w * 0.50f;
                float cy = y - h * 0.48f;
                // Задняя часть кольца
                float rx = cx * 0.94f + cy * 0.34f;
                float ry = (-cx * 0.34f + cy * 0.94f) * 3.1f;
                float rdist = sqrtf(rx * rx + ry * ry);
                float pdist = sqrtf(cx * cx + cy * cy);
                if (rdist >= 23.0f && rdist <= 34.0f && cy < 0) {
                    r = 96; g = 185; b = 245;
                }
                if (pdist < 18.0f) {
                    float shade = constrain((18.0f - sqrtf((cx + 6)*(cx + 6) + (cy + 6)*(cy + 6))) / 26.0f + 0.35f, 0.15f, 1.0f);
                    r = (uint8_t)(56 * shade);
                    g = (uint8_t)(142 * shade);
                    b = (uint8_t)(235 * shade);
                }
                // Передняя дуга кольца
                if (rdist >= 23.0f && rdist <= 34.0f && cy >= 0) {
                    r = 145; g = 220; b = 255;
                }
            } else if (art_id == 2) {
                // 3. Aurora Peaks (северное сияние и отражение в озере)
                bool water = (fy >= 0.72f);
                float sy = water ? (0.72f - (fy - 0.72f) * 1.4f) : fy;
                r = 8; g = (uint8_t)(18 + sy * 22); b = (uint8_t)(36 + sy * 35);
                float wave = sinf(fx * 8.0f + sy * 4.0f) * 0.5f + 0.5f;
                if (sy > 0.08f && sy < 0.48f) {
                    float band = expf(-powf((sy - (0.22f + wave * 0.12f)) * 9.5f, 2.0f));
                    g = (uint8_t)constrain((int)(g + band * 195), 0, 255);
                    b = (uint8_t)constrain((int)(b + band * 130), 0, 255);
                    r = (uint8_t)constrain((int)(r + band * 35), 0, 255);
                }
                float peak = 0.72f - 0.24f * (1.0f - fabsf(fx - 0.35f) * 2.4f);
                float peak2 = 0.72f - 0.20f * (1.0f - fabsf(fx - 0.72f) * 2.8f);
                float mp = min(peak, peak2);
                if (!water && fy >= mp) {
                    bool snow = (fy < mp + 0.06f);
                    r = snow ? 210 : 28;
                    g = snow ? 228 : 42;
                    b = snow ? 245 : 64;
                }
                if (water && (y % 2 == 0)) { r = (uint8_t)(r * 0.75f); g = (uint8_t)(g * 0.8f); }
            } else {
                // 4. Lymo Neon Emblem (фирменный знак Lymo в кибер-призме)
                r = (uint8_t)(16 + fx * 28);
                g = (uint8_t)(16 + fy * 20);
                b = (uint8_t)(28 + (1.0f - fx) * 40);
                float sx = (float)(x - 12) * 96.0f / (float)(w - 24);
                float sy = (float)y * 96.0f / (float)h;
                bool in_top   = pt_in_tri(sx, sy, 18, 34, 66, 12, 54, 34) || pt_in_tri(sx, sy, 54, 34, 66, 12, 61, 22);
                bool in_ray   = pt_in_tri(sx, sy, 54, 34, 86, 34, 52, 38);
                bool in_lower = pt_in_tri(sx, sy, 14, 38, 52, 38, 14, 84);
                if (in_top) { r = 56; g = 189; b = 248; }
                else if (in_ray) { r = 167; g = 139; b = 250; }
                else if (in_lower) { r = 228; g = 228; b = 238; }
            }

            uint16_t px565 = pack_rgb565_le(r, g, b);
            line[x * 2]     = (uint8_t)(px565 & 0xFF);
            line[x * 2 + 1] = (uint8_t)(px565 >> 8);
        }
        f.write(line, row_bytes);
    }
    f.close();
    return true;
}

inline void seed_gallery_test_photos(bool force_recreate = false) {
    init_internal_storage();
    if (!lfs_mounted) return;

    Preferences wprefs;
    wprefs.begin("orbital_os", false);
    bool seeded = wprefs.getBool("gal_seed_v2", false);
    if (!seeded || force_recreate) {
        if (!LittleFS.exists("/Gallery")) LittleFS.mkdir("/Gallery");
        if (force_recreate || !LittleFS.exists("/Gallery/cyber_sunset.bmp"))
            write_procedural_bmp(LittleFS, "/Gallery/cyber_sunset.bmp", 120, 90, 0);
        if (force_recreate || !LittleFS.exists("/Gallery/orbital_space.bmp"))
            write_procedural_bmp(LittleFS, "/Gallery/orbital_space.bmp", 120, 90, 1);
        if (force_recreate || !LittleFS.exists("/Gallery/aurora_peaks.bmp"))
            write_procedural_bmp(LittleFS, "/Gallery/aurora_peaks.bmp", 120, 90, 2);
        if (force_recreate || !LittleFS.exists("/Gallery/lymo_neon.bmp"))
            write_procedural_bmp(LittleFS, "/Gallery/lymo_neon.bmp", 120, 90, 3);
        wprefs.putBool("gal_seed_v2", true);
    }
    wprefs.end();
}

inline void ensure_test_gallery_image() {
    seed_gallery_test_photos(false);
}

// Универсальный рендер BMP (4/8/16/24/32 бит) и JPG/JPEG в LGFX_Sprite с автомасштабированием!
// Работает и в Галерее, и в пузырях фоток Telegram!
inline bool render_image_file_to_sprite(bool is_sd, const String &path, lgfx::LGFX_Sprite *spr, int dst_w, int dst_h, uint32_t bg_hex) {
    if (!spr) return false;
    if (is_sd) {
        if (!sd_mounted && !mount_sd_card()) return false;
        begin_sd_bus();
    } else {
        init_internal_storage();
    }

    fs::FS &fs = is_sd ? (fs::FS &)SD : (fs::FS &)LittleFS;
    File f = fs.open(path, "r");
    if (!f || f.isDirectory()) {
        if (f) f.close();
        if (is_sd) restore_touch_bus();
        return false;
    }
    if ((size_t)f.size() > MAX_SAFE_IMAGE_BYTES) {
        f.close();
        if (is_sd) restore_touch_bus();
        return false;
    }

    spr->fillSprite(bg_hex);
    String low = path;
    low.toLowerCase();
    bool ok = false;

    if (low.endsWith(".bmp")) {
        uint8_t hdr[54];
        if (f.read(hdr, 54) == 54 && hdr[0] == 'B' && hdr[1] == 'M') {
            uint32_t data_off = 0, dib_sz = 0, comp = 0;
            int32_t bw = 0, bh = 0;
            uint16_t bpp = 0;
            memcpy(&data_off, hdr + 10, 4);
            memcpy(&dib_sz,   hdr + 14, 4);
            memcpy(&bw,       hdr + 18, 4);
            memcpy(&bh,       hdr + 22, 4);
            memcpy(&bpp,      hdr + 28, 2);
            memcpy(&comp,     hdr + 30, 4);

            bool top_down = (bh < 0);
            int src_w = bw;
            int src_h = top_down ? -bh : bh;

            if (src_w > 0 && src_w <= 480 && src_h > 0 && src_h <= 480 &&
                (bpp == 4 || bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32)) {

                uint32_t pal[16];
                memset(pal, 0, sizeof(pal));
                if (bpp == 4) {
                    f.seek(14 + dib_sz);
                    for (int i = 0; i < 16; i++) {
                        uint8_t bgra[4] = {0, 0, 0, 0};
                        f.read(bgra, 4);
                        pal[i] = ((uint32_t)bgra[2] << 16) | ((uint32_t)bgra[1] << 8) | bgra[0];
                    }
                }

                // Масштабирование с сохранением пропорций по центру спрайта
                float sc = min((float)dst_w / (float)src_w, (float)dst_h / (float)src_h);
                int rw = max(1, (int)(src_w * sc));
                int rh = max(1, (int)(src_h * sc));
                int ox = (dst_w - rw) / 2;
                int oy = (dst_h - rh) / 2;

                uint32_t row_stride = ((uint32_t)(src_w * bpp + 31) / 32) * 4;
                uint8_t *row_buf = (uint8_t *)malloc(row_stride);
                if (row_buf) {
                    int last_sy = -1;
                    for (int dy = 0; dy < rh; dy++) {
                        int sy = (dy * src_h) / rh;
                        int file_row = top_down ? sy : (src_h - 1 - sy);
                        if (file_row != last_sy) {
                            f.seek(data_off + (uint32_t)file_row * row_stride);
                            f.read(row_buf, row_stride);
                            last_sy = file_row;
                        }
                        for (int dx = 0; dx < rw; dx++) {
                            int sx = (dx * src_w) / rw;
                            uint8_t r = 0, g = 0, b = 0;
                            if (bpp == 24 || bpp == 32) {
                                int p = sx * (bpp / 8);
                                b = row_buf[p];
                                g = row_buf[p + 1];
                                r = row_buf[p + 2];
                            } else if (bpp == 16) {
                                uint16_t v = (uint16_t)row_buf[sx * 2] | ((uint16_t)row_buf[sx * 2 + 1] << 8);
                                if (comp == 3) {
                                    r = (uint8_t)(((v >> 11) & 0x1F) * 255 / 31);
                                    g = (uint8_t)(((v >> 5)  & 0x3F) * 255 / 63);
                                    b = (uint8_t)((v         & 0x1F) * 255 / 31);
                                } else {
                                    r = (uint8_t)(((v >> 10) & 0x1F) * 255 / 31);
                                    g = (uint8_t)(((v >> 5)  & 0x1F) * 255 / 31);
                                    b = (uint8_t)((v         & 0x1F) * 255 / 31);
                                }
                            } else if (bpp == 4) {
                                uint8_t nib = (sx & 1) ? (row_buf[sx / 2] & 0x0F) : (row_buf[sx / 2] >> 4);
                                uint32_t c = pal[nib & 0x0F];
                                r = (c >> 16) & 0xFF;
                                g = (c >> 8) & 0xFF;
                                b = c & 0xFF;
                            }
                            spr->drawPixel(ox + dx, oy + dy, spr->color888(r, g, b));
                        }
                    }
                    free(row_buf);
                    ok = true;
                }
            }
        }
    } else if (low.endsWith(".jpg") || low.endsWith(".jpeg")) {
        size_t fsz = f.size();
        if (fsz >= 32 && fsz <= 98304) {
            uint8_t *jbuf = (uint8_t *)malloc(fsz);
            if (jbuf) {
                size_t rd = f.read(jbuf, fsz);
                int soi = -1;
                for (size_t i = 0; i + 1 < rd && i < 64; i++) {
                    if (jbuf[i] == 0xFF && jbuf[i + 1] == 0xD8) { soi = (int)i; break; }
                }
                if (soi >= 0 && rd - (size_t)soi >= 32) {
                    int jpg_w = 0, jpg_h = 0;
                    size_t pos = (size_t)soi + 2;
                    while (pos + 4 < rd) {
                        while (pos < rd && jbuf[pos] != 0xFF) pos++;
                        while (pos < rd && jbuf[pos] == 0xFF) pos++;
                        if (pos >= rd) break;
                        uint8_t mk = jbuf[pos++];
                        if (mk == 0xD9 || mk == 0xDA) break;
                        if (mk == 0x00 || mk == 0x01 || (mk >= 0xD0 && mk <= 0xD8)) continue;
                        if (pos + 2 > rd) break;
                        uint16_t seg_len = ((uint16_t)jbuf[pos] << 8) | jbuf[pos + 1];
                        if (seg_len < 2 || pos + seg_len > rd) break;
                        if ((mk == 0xC0 || mk == 0xC1 || mk == 0xC2) && seg_len >= 7) {
                            jpg_h = ((int)jbuf[pos + 3] << 8) | jbuf[pos + 4];
                            jpg_w = ((int)jbuf[pos + 5] << 8) | jbuf[pos + 6];
                            break;
                        }
                        pos += seg_len;
                    }
                    if (jpg_w > 0 && jpg_h > 0) {
                        float sc = min((float)dst_w / (float)jpg_w, (float)dst_h / (float)jpg_h);
                        int rw = max(1, (int)(jpg_w * sc));
                        int rh = max(1, (int)(jpg_h * sc));
                        int ox = max(0, (dst_w - rw) / 2);
                        int oy = max(0, (dst_h - rh) / 2);
                        ok = spr->drawJpg(jbuf + soi, rd - (size_t)soi, ox, oy, dst_w, dst_h, 0, 0, sc, sc);
                    } else {
                        ok = spr->drawJpg(jbuf + soi, rd - (size_t)soi, 0, 0, dst_w, dst_h);
                    }
                }
                free(jbuf);
            }
        }
    }

    f.close();
    if (is_sd) restore_touch_bus();
    return ok;
}

static bool is_supported_gallery_ext(const String &name) {
    String low = name;
    low.toLowerCase();
    return low.endsWith(".bmp") || low.endsWith(".jpg") || low.endsWith(".jpeg");
}

static void scan_gallery_folder(fs::FS &fs, const char *prefix, const char *dir_path) {
    if (!fs.exists(dir_path)) return;
    File root = fs.open(dir_path);
    if (!root || !root.isDirectory()) {
        if (root) root.close();
        return;
    }
    File file = root.openNextFile();
    while (file && g_gallery_count < MAX_GALLERY_ITEMS) {
        if (!file.isDirectory()) {
            String raw = String(file.name());
            int sl = raw.lastIndexOf('/');
            String cname = (sl >= 0) ? raw.substring(sl + 1) : raw;
            if (!cname.startsWith(".") && !cname.startsWith("tmp_") && !cname.startsWith("tg_send") && is_supported_gallery_ext(cname)) {
                String full = (strcmp(dir_path, "/") == 0) ? (String("/") + cname) : (String(dir_path) + "/" + cname);
                String entry_str = String(prefix) + full;
                bool dup = false;
                for (int i = 0; i < g_gallery_count; i++) {
                    if (g_gallery_paths[i] == entry_str) { dup = true; break; }
                }
                if (!dup) {
                    g_gallery_sizes[g_gallery_count] = (uint32_t)file.size();
                    g_gallery_paths[g_gallery_count] = entry_str;
                    g_gallery_count++;
                }
            }
        }
        file.close();
        file = root.openNextFile();
    }
    root.close();
}

inline void collect_gallery_files() {
    g_gallery_count = 0;
    init_internal_storage();
    if (lfs_mounted) {
        scan_gallery_folder(LittleFS, "int:", "/Gallery");
        scan_gallery_folder(LittleFS, "int:", "/Paint");
        scan_gallery_folder(LittleFS, "int:", "/");
    }
    if (sd_mounted) {
        begin_sd_bus();
        scan_gallery_folder(SD, "sd:", "/Paint");
        scan_gallery_folder(SD, "sd:", "/Gallery");
        scan_gallery_folder(SD, "sd:", "/");
        restore_touch_bus();
    }
    if (g_gallery_index >= g_gallery_count) g_gallery_index = max(0, g_gallery_count - 1);
}

inline void delete_current_gallery_item() {
    if (g_gallery_count <= 0) return;
    String cur = g_gallery_paths[g_gallery_index];
    if (cur.startsWith("int:")) {
        String p = cur.substring(4);
        if (LittleFS.exists(p)) LittleFS.remove(p);
    } else if (cur.startsWith("sd:") && sd_mounted) {
        String p = cur.substring(3);
        begin_sd_bus();
        if (SD.exists(p)) SD.remove(p);
        restore_touch_bus();
    }
}

inline void load_gallery_app();

inline void open_gallery_at_path_unlocked(bool is_sd, const String &full_path) {
    collect_gallery_files();
    String target = String(is_sd ? "sd:" : "int:") + full_path;
    for (int i = 0; i < g_gallery_count; i++) {
        if (g_gallery_paths[i] == target) {
            g_gallery_index = i;
            break;
        }
    }
    load_gallery_app();
}

void open_gallery_at_path(bool is_sd, const String &full_path) {
    if (request_gallery_unlock_for_path(is_sd, full_path)) return;
    open_gallery_at_path_unlocked(is_sd, full_path);
}

inline void load_gallery_app() {
    load_photo_save_pref();
    seed_gallery_test_photos(false);
    collect_gallery_files();

    clear_app_container();
    set_settings_bg(true);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    uint32_t bg_c   = light_ui_mode ? 0xF4F4F5 : 0x1E1E21;
    uint32_t card_c = light_ui_mode ? 0xFFFFFF : 0x27272A;
    uint32_t btn_c  = light_ui_mode ? 0xE4E4E7 : 0x3F3F46;
    uint32_t fg_c   = light_ui_mode ? 0x18181B : 0xF4F4F5;
    uint32_t sub_c  = light_ui_mode ? 0x52525B : 0xA1A1AA;

    lv_obj_set_style_bg_color(app_container, lv_color_hex(bg_c), 0);

    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text_fmt(hdr, "%s (%d/%d)",
                          gal_tr("Gallery", "Галерея", "Галерея", "Galerie"),
                          g_gallery_count > 0 ? (g_gallery_index + 1) : 0, g_gallery_count);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(fg_c), 0);
    lv_label_set_long_mode(hdr, LV_LABEL_LONG_DOT);
    lv_obj_set_width(hdr, 92);
    lv_obj_set_pos(hdr, 8, 6);

    bool gal_pin_on = is_gallery_pin_set();
    lv_obj_t *pin_b = lv_btn_create(app_container);
    lv_obj_set_size(pin_b, 26, 24);
    lv_obj_set_pos(pin_b, 102, 4);
    lv_obj_set_style_bg_color(pin_b, lv_color_hex(gal_pin_on ? 0x2563EB : btn_c), 0);
    lv_obj_set_style_radius(pin_b, 6, 0);
    lv_obj_set_style_shadow_width(pin_b, 0, 0);
    lv_obj_add_event_cb(pin_b, [](lv_event_t *e) {
        open_gallery_pin_action();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *pin_l = lv_label_create(pin_b);
    lv_label_set_text(pin_l, LV_SYMBOL_EYE_CLOSE);
    lv_obj_set_style_text_font(pin_l, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pin_l, lv_color_hex(gal_pin_on ? 0xFFFFFF : fg_c), 0);
    lv_obj_center(pin_l);

    lv_obj_t *del_b = lv_btn_create(app_container);
    lv_obj_set_size(del_b, 30, 24);
    lv_obj_set_pos(del_b, 132, 4);
    lv_obj_set_style_bg_color(del_b, lv_color_hex(0xB91C1C), 0);
    lv_obj_set_style_radius(del_b, 6, 0);
    lv_obj_set_style_shadow_width(del_b, 0, 0);
    lv_obj_add_event_cb(del_b, [](lv_event_t *e) {
        delete_current_gallery_item();
        load_gallery_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *dl = lv_label_create(del_b);
    lv_label_set_text(dl, LV_SYMBOL_TRASH);
    lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(dl);

    lv_obj_t *prev_b = lv_btn_create(app_container);
    lv_obj_set_size(prev_b, 30, 24);
    lv_obj_set_pos(prev_b, 166, 4);
    lv_obj_set_style_bg_color(prev_b, lv_color_hex(btn_c), 0);
    lv_obj_set_style_radius(prev_b, 6, 0);
    lv_obj_set_style_shadow_width(prev_b, 0, 0);
    lv_obj_add_event_cb(prev_b, [](lv_event_t *e) {
        if (g_gallery_count > 0) {
            g_gallery_index = (g_gallery_index - 1 + g_gallery_count) % g_gallery_count;
            load_gallery_app();
        }
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *pl = lv_label_create(prev_b);
    lv_label_set_text(pl, "<");
    lv_obj_set_style_text_color(pl, lv_color_hex(fg_c), 0);
    lv_obj_center(pl);

    lv_obj_t *next_b = lv_btn_create(app_container);
    lv_obj_set_size(next_b, 32, 24);
    lv_obj_set_pos(next_b, 200, 4);
    lv_obj_set_style_bg_color(next_b, lv_color_hex(btn_c), 0);
    lv_obj_set_style_radius(next_b, 6, 0);
    lv_obj_set_style_shadow_width(next_b, 0, 0);
    lv_obj_add_event_cb(next_b, [](lv_event_t *e) {
        if (g_gallery_count > 0) {
            g_gallery_index = (g_gallery_index + 1) % g_gallery_count;
            load_gallery_app();
        }
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *nl = lv_label_create(next_b);
    lv_label_set_text(nl, ">");
    lv_obj_set_style_text_color(nl, lv_color_hex(fg_c), 0);
    lv_obj_center(nl);

    lv_obj_t *frame = lv_obj_create(app_container);
    lv_obj_set_size(frame, 224, 184);
    lv_obj_set_pos(frame, 8, 34);
    lv_obj_set_style_bg_color(frame, lv_color_hex(card_c), 0);
    lv_obj_set_style_border_width(frame, 0, 0);
    lv_obj_set_style_radius(frame, 10, 0);
    lv_obj_set_style_pad_all(frame, 4, 0);
    lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);

    if (g_gallery_count == 0) {
        lv_obj_t *emp = lv_label_create(frame);
        lv_label_set_text(emp, gal_tr("No photos in Gallery", "В галерее пока нет фото", "У галереї немає фото", "Keine Bilder"));
        lv_obj_set_style_text_font(emp, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(emp, lv_color_hex(sub_c), 0);
        lv_obj_align(emp, LV_ALIGN_CENTER, 0, -16);

        lv_obj_t *rest_b = lv_btn_create(frame);
        lv_obj_set_size(rest_b, 148, 30);
        lv_obj_align(rest_b, LV_ALIGN_CENTER, 0, 18);
        lv_obj_set_style_bg_color(rest_b, lv_color_hex(0x2563EB), 0);
        lv_obj_set_style_radius(rest_b, 8, 0);
        lv_obj_add_event_cb(rest_b, [](lv_event_t *e) {
            seed_gallery_test_photos(true);
            load_gallery_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rest_b);
        lv_label_set_text(rl, gal_tr("Restore Test Photos", "Вернуть тестовые фото", "Повернути тестові фото", "Testbilder laden"));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(rl);
    } else {
        String cur = g_gallery_paths[g_gallery_index];
        bool is_sd = cur.startsWith("sd:");
        String clean_p = is_sd ? cur.substring(3) : cur.substring(4);

        const int VIEW_W = 148;
        const int VIEW_H = 110; // 148*110*2 = 32,560 байт — всегда влезает в непрерывный блок кучи!
        g_view_sprite = new lgfx::LGFX_Sprite();
        g_view_sprite->setColorDepth(lgfx::rgb565_nonswapped);
        bool rendered = false;
        if (g_view_sprite->createSprite(VIEW_W, VIEW_H)) {
            rendered = render_image_file_to_sprite(is_sd, clean_p, g_view_sprite, VIEW_W, VIEW_H, card_c);
        }
        if (rendered) {
            memset(&g_view_img_dsc, 0, sizeof(g_view_img_dsc));
            g_view_img_dsc.header.always_zero = 0;
            g_view_img_dsc.header.w = VIEW_W;
            g_view_img_dsc.header.h = VIEW_H;
            g_view_img_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
            g_view_img_dsc.data_size = (uint32_t)VIEW_W * VIEW_H * 2;
            g_view_img_dsc.data = (const uint8_t *)g_view_sprite->getBuffer();

            lv_obj_t *img = lv_img_create(frame);
            lv_img_set_src(img, &g_view_img_dsc);
            lv_obj_align(img, LV_ALIGN_CENTER, 0, -10);

            int sl = clean_p.lastIndexOf('/');
            String short_n = (sl >= 0) ? clean_p.substring(sl + 1) : clean_p;
            lv_obj_t *cap = lv_label_create(frame);
            lv_label_set_text_fmt(cap, "%s (%s)", short_n.c_str(), is_sd ? "SD" : "Flash");
            lv_obj_set_style_text_font(cap, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(cap, lv_color_hex(sub_c), 0);
            lv_obj_align(cap, LV_ALIGN_BOTTOM_MID, 0, -2);
        } else {
            gallery_cleanup();
            size_t bad_sz = get_media_file_size(is_sd, clean_p);
            const char *err_s = (bad_sz > MAX_SAFE_IMAGE_BYTES)
                ? gal_tr("File too large (>350 KB)", "Файл слишком большой (>350 КБ)", "Файл завеликий (>350 КБ)", "Zu gross (>350 KB)")
                : gal_tr("Cannot decode", "Формат не прочитан", "Не вдалося відкрити", "Fehler");
            lv_obj_t *info = lv_label_create(frame);
            lv_label_set_text_fmt(info, "%s\n(%s)", clean_p.c_str(), err_s);
            lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(info, 200);
            lv_obj_set_style_text_font(info, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(info, lv_color_hex(fg_c), 0);
            lv_obj_center(info);
        }
    }

    lv_obj_t *foot = lv_obj_create(app_container);
    lv_obj_set_size(foot, 224, 34);
    lv_obj_set_pos(foot, 8, 224);
    lv_obj_set_style_bg_color(foot, lv_color_hex(card_c), 0);
    lv_obj_set_style_border_width(foot, 0, 0);
    lv_obj_set_style_radius(foot, 8, 0);
    lv_obj_set_style_pad_left(foot, 8, 0);
    lv_obj_set_style_pad_right(foot, 6, 0);
    lv_obj_clear_flag(foot, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *fl = lv_label_create(foot);
    if (g_gallery_count > 0) {
        lv_label_set_text(fl, g_gallery_paths[g_gallery_index].c_str());
    } else {
        lv_label_set_text(fl, gal_tr("Empty", "Пусто", "Порожньо", "Leer"));
    }
    lv_label_set_long_mode(fl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(fl, 94);
    lv_obj_set_style_text_font(fl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(fl, lv_color_hex(sub_c), 0);
    lv_obj_align(fl, LV_ALIGN_LEFT_MID, 0, 0);

    // Куда сохранять скачанные и новые фото (Flash или SD-карта)
    lv_obj_t *stor_b = lv_btn_create(foot);
    lv_obj_set_size(stor_b, 58, 22);
    lv_obj_align(stor_b, LV_ALIGN_RIGHT_MID, -52, 0);
    lv_obj_set_style_bg_color(stor_b, lv_color_hex(photo_save_to_sd ? 0x2563EB : btn_c), 0);
    lv_obj_set_style_radius(stor_b, 6, 0);
    lv_obj_set_style_shadow_width(stor_b, 0, 0);
    lv_obj_add_event_cb(stor_b, [](lv_event_t *e) {
        set_photo_save_pref(!photo_save_to_sd);
        load_gallery_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *stl = lv_label_create(stor_b);
    lv_label_set_text(stl, photo_save_to_sd ? LV_SYMBOL_SD_CARD " SD" : LV_SYMBOL_DRIVE " INT");
    lv_obj_set_style_text_font(stl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(stl, lv_color_hex(photo_save_to_sd ? 0xFFFFFF : fg_c), 0);
    lv_obj_center(stl);

    // Кнопка быстрого восстановления демо-фоток
    lv_obj_t *seed_b = lv_btn_create(foot);
    lv_obj_set_size(seed_b, 48, 22);
    lv_obj_align(seed_b, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(seed_b, lv_color_hex(btn_c), 0);
    lv_obj_set_style_radius(seed_b, 6, 0);
    lv_obj_set_style_shadow_width(seed_b, 0, 0);
    lv_obj_add_event_cb(seed_b, [](lv_event_t *e) {
        seed_gallery_test_photos(true);
        load_gallery_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sbl = lv_label_create(seed_b);
    lv_label_set_text(sbl, "+Demo");
    lv_obj_set_style_text_font(sbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sbl, lv_color_hex(fg_c), 0);
    lv_obj_center(sbl);
}
