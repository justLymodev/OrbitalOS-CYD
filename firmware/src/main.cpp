#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <esp_sleep.h>
#include <sys/time.h>
#include <time.h>
#include <math.h>
#include <lvgl.h>
#include "UiFonts.h"
#include "LGFX_CYD.hpp"

void speaker_play_click();
void speaker_play_notif();
void speaker_play_unlock();
void speaker_play_error();
void speaker_play_send();
void speaker_play_charge();
void speaker_play_game_pop();
void speaker_play_game_jump();
void speaker_play_game_over();
void speaker_play_game_win();

#include "FilesApp.h"
#include "GalleryApp.h"
#include "GamesPack.h"
#include "WebApps.h"
#include "ProApps.h"

LGFX tft;
Preferences prefs;
bool dnd_enabled = false;
bool ota_web_active = false;
static WebServer *ota_server = NULL;
static lv_obj_t *ota_bar = NULL;
static lv_obj_t *ota_status_lbl = NULL;
static size_t ota_written_bytes = 0;
static size_t ota_total_bytes = 0;
static bool ota_reboot_pending = false;
static unsigned long ota_reboot_at_ms = 0;

static const uint16_t screenWidth  = 240;
static const uint16_t screenHeight = 320;

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[screenWidth * 18];

// Экраны и глобальные элементы
static lv_obj_t *boot_screen;
static lv_obj_t *boot_bar;
static lv_obj_t *boot_status_lbl;
static lv_obj_t *lock_screen;
static lv_obj_t *desktop_screen;
static lv_obj_t *aod_screen;
static lv_obj_t *torch_screen;
static lv_obj_t *desktop_topbar;
static lv_obj_t *desktop_wifi_icon = NULL;
static lv_obj_t *lock_wifi_icon = NULL;
static lv_obj_t *desktop_status_time_lbl = NULL;
static lv_obj_t *lock_status_time_lbl = NULL;
static lv_obj_t *desktop_bat_pct_lbl = NULL;
static lv_obj_t *desktop_bat_fill = NULL;
static lv_obj_t *desktop_bat_bolt = NULL;
static lv_obj_t *lock_bat_pct_lbl = NULL;
static lv_obj_t *lock_bat_fill = NULL;
static lv_obj_t *lock_bat_bolt = NULL;
static lv_obj_t *bat_app_pct_lbl = NULL;
static lv_obj_t *bat_app_bar = NULL;
static lv_obj_t *bat_app_info_lbl = NULL;
static lv_obj_t *bat_app_mode_lbl = NULL;
static lv_obj_t *bat_app_chg_btn = NULL;
static lv_obj_t *bat_app_chg_lbl = NULL;

#define BAT_ADC_PIN_34 34
#define BAT_ADC_PIN_35 35
#define BAT_DIVIDER_RATIO 2.0f
#define BAT_CAPACITY_MAH 1000.0f
enum BatteryMode { BAT_MODE_IO34 = 0, BAT_MODE_IO35 = 1, BAT_MODE_EST = 2 };
static int bat_mode = BAT_MODE_IO34;
static uint32_t bat_last_mv34 = 0;
static uint32_t bat_last_mv35 = 0;
static float bat_mah = BAT_CAPACITY_MAH;
static float bat_saved_mah = BAT_CAPACITY_MAH;
static int bat_percent = 100;
static float bat_voltage = 4.20f;
static float bat_current_ma = 120.0f;
static bool bat_charging = false;
static bool bat_auto_charging = false;
static bool bat_manual_charging = false;
static bool bat_adc_detected = false;
static float bat_v_fast = 0.0f;
static float bat_chg_ir_v = 0.115f;
static float bat_raw_ring[6] = {0};
static int bat_raw_ring_idx = 0;
static float bat_volt_history[30] = {0};
static int bat_volt_hist_idx = 0;
static bool bat_volt_hist_full = false;
static unsigned long bat_slew_ms = 0;
static int bat_saved_hw_pct = -1;
static unsigned long bat_last_nvs_save_ms = 0;
static unsigned long bat_last_calc_ms = 0;

#define SPEAKER_DAC_PIN 26
#define SPEAKER_EN_PIN 4  // E32R28T FM8002E/SC8002B Amp Enable (LOW=ON, HIGH=SHUTDOWN)
static bool sound_enabled = true;
static int sound_volume = 80; // 0..100%
static void speaker_silence();
static void speaker_play_tone(int freq_hz, int dur_ms, bool force = false, bool manage_amp = true);
static lv_obj_t *qp_snd_ico = NULL;
static lv_obj_t *quick_panel_time_lbl = NULL;
static lv_obj_t *quick_panel_date_lbl = NULL;
static lv_obj_t *desktop_bottom_bar;
static lv_obj_t *desktop_bottom_pill;
static lv_obj_t *lock_bottom_bar;
static lv_obj_t *lock_bottom_pill;
static lv_obj_t *quick_panel = NULL;
static lv_obj_t *lock_time_lbl;
static lv_obj_t *lock_date_lbl;
static lv_obj_t *lock_day_lbl;
static lv_obj_t *lock_notif_card = NULL;
static lv_obj_t *lock_notif_title = NULL;
static lv_obj_t *lock_notif_body = NULL;
static lv_obj_t *home_time_lbl;
static lv_obj_t *aod_time_lbl;
static lv_obj_t *aod_date_lbl;
lv_obj_t *app_container;
static lv_obj_t *wifi_list_box = NULL;

static bool is_locked = true;
static bool is_aod = false;
static bool is_torch = false;
static bool aod_auto_enabled = false;
static int aod_idle_sec = 30; // 15..120s, default 30s
static unsigned long last_activity_ms = 0;
int home_page = 0;

// Состояния настроек (сохраняются в NVS)
static int current_brightness = 200;
static int current_theme = 0;       // 0=Graphite, 1=Crimson, 2=Violet, 3=Silver
bool light_ui_mode = false;         // false = Dark UI, true = Light UI
static int icon_style_mode = 0;     // 0 = Dark Icons, 1 = Soft Color Icons, 2 = Wallpaper Match
enum AppLanguage { LANG_EN = 0, LANG_RU = 1, LANG_UK = 2, LANG_DE = 3 };
int current_lang = LANG_EN;  // 0=EN, 1=RU, 2=UK, 3=DE

enum LangKey {
    TR_SETTINGS = 0,
    TR_ABOUT_PHONE,
    TR_WIFI,
    TR_DISPLAY,
    TR_WALLPAPERS,
    TR_BATTERY,
    TR_DATE_TIME,
    TR_LANGUAGES,
    TR_ABOUT_LYMO,
    TR_SYS_MONITOR,
    TR_ACTIVE,
    TR_BRIGHTNESS,
    TR_UI_LIGHT,
    TR_UI_DARK,
    TR_ICON_STYLE,
    TR_ICON_DARK,
    TR_ICON_SOFT,
    TR_ICON_WALL,
    TR_AUTO_AOD,
    TR_AOD_FULL,
    TR_WALLPAPERS_THEME,
    TR_EXT_POWER,
    TR_NOTES,
    TR_CALENDAR,
    TR_CLOCK,
    TR_ADD_NOTE,
    TR_NEW_NOTE,
    TR_DAY_NOTE,
    TR_PIN,
    TR_UNPIN,
    TR_EDIT,
    TR_MESSAGES,
    TR_NO_MESSAGES,
    TR_NEW_MESSAGE,
    TR_SCORE,
    TR_BEST,
    TR_START_FLAPPY,
    TR_FLAP_TAP,
    TR_GAME_OVER_FLAPPY,
    TR_LOCK,
    TR_TORCH,
    TR_SECURITY,
    TR_SAVED_NETS,
    TR_POWER_OFF,
    TR_BACK,
    TR_RESCAN,
    TR_CONNECT,
    TR_POWER_SAVER,
    TR_YEAR,
    TR_MONTH,
    TR_DAY,
    TR_HOUR,
    TR_MINUTE,
    TR_APPLY,
    TR_SYNC,
    TR_CLEAN_RAM,
    TR_RAM_CLEANED,
    TR_NET_STATUS,
    TR_ALARM,
    TR_TIMER,
    TR_WATCH,
    TR_ALARM_ON,
    TR_ALARM_OFF,
    TR_START,
    TR_PAUSE,
    TR_RESET,
    TR_CLEAR,
    TR_ASSISTANT,
    TR_TYPE_CMD,
    TR_NEXT_HOURS,
    TR_CLOUD,
    TR_RAIN,
    TR_SNAKE,
    TR_PLAY,
    TR_RESET_REC,
    TR_MAIN_MENU,
    TR_PLAYING,
    TR_GAME_OVER,
    TR_RECORD,
    TR_DICE,
    TR_VALUE,
    TR_ROLLS,
    TR_ROLL_DICE,
    TR_NEW,
    TR_NO_MOVES,
    TR_SECRET_MSG,
    TR_BREAKER,
    TR_LEVEL,
    TR_LIVES,
    TR_YOU_WIN,
    TR_TAP_LAUNCH,
    TR_KEY_COUNT
};

static const char *TR_TABLE[TR_KEY_COUNT][4] = {
    /* TR_SETTINGS */         {"Settings", "Настройки", "Налаштування", "Einstellungen"},
    /* TR_ABOUT_PHONE */      {"About Phone", "О телефоне", "Про телефон", "Über das Gerät"},
    /* TR_WIFI */             {"WI-FI", "WI-FI", "WI-FI", "WLAN"},
    /* TR_DISPLAY */          {"Display", "Экран", "Дисплей", "Display"},
    /* TR_WALLPAPERS */       {"Wallpapers", "Обои", "Шпалери", "Hintergrund"},
    /* TR_BATTERY */          {"Battery", "Батарея", "Батарея", "Akku"},
    /* TR_DATE_TIME */        {"Date & Time", "Дата и время", "Дата і час", "Datum & Zeit"},
    /* TR_LANGUAGES */        {"Languages", "Языки", "Мови", "Sprachen"},
    /* TR_ABOUT_LYMO */       {"About Lymo", "О Lymo", "Про Lymo", "Über Lymo"},
    /* TR_SYS_MONITOR */      {"System Monitor", "Монитор системы", "Монітор системи", "Systemmonitor"},
    /* TR_ACTIVE */           {"Active", "Выбран", "Обрано", "Aktiv"},
    /* TR_BRIGHTNESS */       {"Brightness", "Яркость", "Яскравість", "Helligkeit"},
    /* TR_UI_LIGHT */         {"UI Theme: Light", "Тема: Светлая", "Тема: Світла", "Design: Hell"},
    /* TR_UI_DARK */          {"UI Theme: Dark", "Тема: Темная", "Тема: Темна", "Design: Dunkel"},
    /* TR_ICON_STYLE */       {"Home Icons Style", "Стиль иконок", "Стиль іконок", "Symbol-Stil"},
    /* TR_ICON_DARK */        {"Dark", "Темн.", "Темні", "Dunkel"},
    /* TR_ICON_SOFT */        {"Soft", "Мягк.", "М'які", "Sanft"},
    /* TR_ICON_WALL */        {"Wall", "Обои", "Шпал.", "Wand"},
    /* TR_AUTO_AOD */         {"Auto AOD Idle", "Авто AOD", "Авто AOD", "Auto-AOD"},
    /* TR_AOD_FULL */         {"Always-On Display (AOD)", "Всегда включен (AOD)", "Завжди увімкн. (AOD)", "Always-On Display"},
    /* TR_WALLPAPERS_THEME */ {"Wallpapers & Theme", "Обои и тема", "Шпалери та тема", "Hintergrund & Design"},
    /* TR_EXT_POWER */        {"External Power", "Внешнее питание", "Зовнішнє живлення", "Netzbetrieb"},
    /* TR_NOTES */            {"Notes", "Заметки", "Нотатки", "Notizen"},
    /* TR_CALENDAR */         {"Calendar", "Календарь", "Календар", "Kalender"},
    /* TR_CLOCK */            {"Clock", "Часы", "Годинник", "Uhr"},
    /* TR_ADD_NOTE */         {"+ Note", "+ Заметка", "+ Нотатка", "+ Notiz"},
    /* TR_NEW_NOTE */         {"New Note", "Новая заметка", "Нова нотатка", "Neue Notiz"},
    /* TR_DAY_NOTE */         {"Day Note", "Заметка дня", "Нотатка дня", "Tagesnotiz"},
    /* TR_PIN */              {"Pin", "Закр.", "Закр.", "Pin"},
    /* TR_UNPIN */            {"Unpin", "Откр.", "Відкр.", "Lösen"},
    /* TR_EDIT */             {"Edit", "Изм.", "Ред.", "Bearb."},
    /* TR_MESSAGES */         {"Messages", "Сообщения", "Повідомлення", "Nachrichten"},
    /* TR_NO_MESSAGES */      {"No messages", "Нет сообщений", "Немає повідомлень", "Keine Nachrichten"},
    /* TR_NEW_MESSAGE */      {"Lymo  •  New Message", "Lymo  •  Новое сообщение", "Lymo  •  Нове повідомлення", "Lymo  •  Neue Nachricht"},
    /* TR_SCORE */            {"Score", "Счет", "Рах.", "Punkte"},
    /* TR_BEST */             {"Best", "Рекорд", "Рекорд", "Rekord"},
    /* TR_START_FLAPPY */     {"START FLAPPY", "СТАРТ FLAPPY", "СТАРТ FLAPPY", "FLAPPY START"},
    /* TR_FLAP_TAP */         {"FLAP (Tap)", "ВЗМАХ (Тап)", "ПОЛІТ (Тап)", "FLIEGEN (Tap)"},
    /* TR_GAME_OVER_FLAPPY */ {"Game Over - Tap field to restart", "Игра окончена - Тап для рестарта", "Гру закінчено - Тап для рестарту", "Game Over - Tippen zum Neustart"},
    /* TR_LOCK */             {"Lock", "Блокир.", "Блокув.", "Sperren"},
    /* TR_TORCH */            {"Torch", "Фонарь", "Ліхтар", "Taschenl."},
    /* TR_SECURITY */         {"Security & PIN", "Пароль / PIN", "Пароль / PIN", "Sicherheit & PIN"},
    /* TR_SAVED_NETS */       {"Saved", "Сохран.", "Збереж.", "Gespeich."},
    /* TR_POWER_OFF */        {"Power Off", "Выключить", "Вимкнути", "Ausschalten"},
    /* TR_BACK */             {"Back", "Назад", "Назад", "Zurück"},
    /* TR_RESCAN */           {"Rescan", "Поиск", "Пошук", "Suchen"},
    /* TR_CONNECT */          {"Connect", "Подкл.", "Підкл.", "Verbind."},
    /* TR_POWER_SAVER */      {"Power Saver Mode", "Энергосбережение", "Енергозбереження", "Energiesparmodus"},
    /* TR_YEAR */             {"Year", "Год", "Рік", "Jahr"},
    /* TR_MONTH */            {"Month", "Месяц", "Місяць", "Monat"},
    /* TR_DAY */              {"Day", "День", "День", "Tag"},
    /* TR_HOUR */             {"Hour", "Часы", "Години", "Stunde"},
    /* TR_MINUTE */           {"Minute", "Минуты", "Хвилини", "Minute"},
    /* TR_APPLY */            {"Apply", "Примен.", "Застос.", "Anwend."},
    /* TR_SYNC */             {"Sync", "Синхр.", "Синхр.", "Sync"},
    /* TR_CLEAN_RAM */        {"Clean RAM", "Очистить ОЗУ", "Очистити ОЗП", "RAM leeren"},
    /* TR_RAM_CLEANED */      {"RAM Cleaned", "ОЗУ очищено", "ОЗП очищено", "RAM geleert"},
    /* TR_NET_STATUS */       {"NETWORK STATUS", "СТАТУС СЕТИ", "СТАТУС МЕРЕЖІ", "NETZWERKSTATUS"},
    /* TR_ALARM */            {"Alarm", "Будил.", "Будил.", "Wecker"},
    /* TR_TIMER */            {"Timer", "Таймер", "Таймер", "Timer"},
    /* TR_WATCH */            {"Watch", "Секунд.", "Секунд.", "Stoppuhr"},
    /* TR_ALARM_ON */         {"Alarm Active", "Будильник ВКЛ", "Будильник УВІМК", "Wecker EIN"},
    /* TR_ALARM_OFF */        {"Alarm Off", "Будильник ВЫКЛ", "Будильник ВИМК", "Wecker AUS"},
    /* TR_START */            {"START", "СТАРТ", "СТАРТ", "START"},
    /* TR_PAUSE */            {"PAUSE", "ПАУЗА", "ПАУЗА", "PAUSE"},
    /* TR_RESET */            {"RESET", "СБРОС", "СКИД", "RESET"},
    /* TR_CLEAR */            {"Clear", "Сброс", "Очист.", "Lösch."},
    /* TR_ASSISTANT */        {"Assistant Chat", "Чат Ассистента", "Чат Асистента", "Assistent-Chat"},
    /* TR_TYPE_CMD */         {"Type command...", "Введите команду...", "Введіть команду...", "Befehl eingeben..."},
    /* TR_NEXT_HOURS */       {"Next Hours (Temp / Rain)", "Ближ. часы (Темп / Дождь)", "Найбл. години (Темп / Дощ)", "Nächste Std. (Temp / Regen)"},
    /* TR_CLOUD */            {"Cloud", "Облака", "Хмари", "Wolken"},
    /* TR_RAIN */             {"Rain", "Дождь", "Дощ", "Regen"},
    /* TR_SNAKE */            {"Snake", "Змейка", "Змійка", "Snake"},
    /* TR_PLAY */             {"Play", "Играть", "Грати", "Spielen"},
    /* TR_RESET_REC */        {"Reset Record", "Сбросить рекорд", "Скинути рекорд", "Rekord löschen"},
    /* TR_MAIN_MENU */        {"Main Menu", "Главное меню", "Головне меню", "Hauptmenü"},
    /* TR_PLAYING */          {"Playing", "В игре", "У грі", "Läuft"},
    /* TR_GAME_OVER */        {"Game Over", "Игра окончена", "Гру закінчено", "Game Over"},
    /* TR_RECORD */           {"Record", "Рекорд", "Рекорд", "Rekord"},
    /* TR_DICE */             {"Dice", "Кубик", "Кубик", "Würfel"},
    /* TR_VALUE */            {"Value", "Выпало", "Випало", "Wert"},
    /* TR_ROLLS */            {"Rolls", "Бросков", "Кидків", "Würfe"},
    /* TR_ROLL_DICE */        {"Roll Dice", "Бросить кубик", "Кинути кубик", "Würfeln"},
    /* TR_NEW */              {"New", "Нов.", "Нов.", "Neu"},
    /* TR_NO_MOVES */         {"No moves", "Нет ходов", "Немає ходів", "Kein Zug"},
    /* TR_SECRET_MSG */       {"Oh! You found our secret!", "О! Ты раскрыл наш секрет!", "О! Ти розкрив наш секрет!", "Oh! Du hast unser Geheimnis entdeckt!"},
    /* TR_BREAKER */          {"Breaker", "Арканоид", "Арканоїд", "Breaker"},
    /* TR_LEVEL */            {"Lvl", "Ур", "Рів", "Lvl"},
    /* TR_LIVES */            {"HP", "Жизни", "Життя", "LP"},
    /* TR_YOU_WIN */          {"YOU WIN! Tap to replay", "ПОБЕДА! Тап - заново", "ПЕРЕМОГА! Тап - знову", "GEWONNEN! Tippen"},
    /* TR_TAP_LAUNCH */       {"Drag pad / Tap to start", "Двигай пальцем / Тап", "Рухай пальцем / Тап", "Ziehen / Tippen"}
};

static const char* tr(LangKey key) {
    int l = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
    return TR_TABLE[key][l];
}

static const char *DAYS_LONG[4][7] = {
    {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
    {"Воскресенье", "Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота"},
    {"Неділя", "Понеділок", "Вівторок", "Середа", "Четвер", "П'ятниця", "Субота"},
    {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"}
};

static const char *WDAYS_SHORT[4][7] = {
    {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"},
    {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"},
    {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Нд"},
    {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"}
};

static const char *MONTHS_SHORT[4][12] = {
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
    {"Янв", "Фев", "Мар", "Апр", "Май", "Июн", "Июл", "Авг", "Сен", "Окт", "Ноя", "Дек"},
    {"Січ", "Лют", "Бер", "Кві", "Тра", "Чер", "Лип", "Сер", "Вер", "Жов", "Лис", "Гру"},
    {"Jan", "Feb", "Mär", "Apr", "Mai", "Jun", "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"}
};
static bool wifi_enabled = true;
static bool power_save = false;
static bool time_synced = false;
static bool ntp_synced = false;
static String saved_ssid = "";
static String saved_pass = "";
static String selected_ssid = "";

// Многосетевое хранилище Wi-Fi
#define MAX_SAVED_WIFI 6
static String saved_ssids[MAX_SAVED_WIFI];
static String saved_passes[MAX_SAVED_WIFI];
static int saved_wifi_count = 0;

// Блокировка телефона (4-PIN / 6-PIN / 3x3 Pattern) + Безопасность
bool phone_pin_enabled = false;
String phone_pin_code = "";
static int sec_lock_type = 0;           // 0=4-PIN, 1=6-PIN, 2=3x3 Pattern
static bool sec_cooldown_enabled = true;
static bool sec_wipe_10_enabled = false;
static bool sec_hide_sms_lock = false;
static bool sec_applock_enabled = false;
static bool sec_gemini_lock = false;
static String guest_pin_code = "";
static String gallery_pin_code = "";
static bool gallery_pin_from_gallery = false;
static bool gal_pending_has_path = false;
static bool gal_pending_is_sd = false;
static String gal_pending_path = "";
bool is_guest_mode = false;
static int pin_fail_count = 0;
static int pin_total_fails = 0;
static bool general_reset_confirm = false;
static unsigned long pin_lockout_until_ms = 0;
static int pending_unlock_app_id = 0;   // 0=unlock phone, 2=Files, 3=Notes, 5=Gallery, 8=Messages
static int pin_screen_mode = 0;         // 0=unlock, 1=set owner PIN/pattern, 2=set guest PIN, 3=set gallery PIN, 4=unlock gallery
static lv_obj_t *pin_screen = NULL;
static lv_obj_t *pin_dots_lbl = NULL;
static lv_obj_t *pin_msg_lbl = NULL;
static lv_obj_t *pat_btns[9] = {NULL};
static String pin_entry = "";
static bool pin_is_setup_mode = false;

// Ручная дата и время
int dt_year  = 2026;
int dt_month = 11;
int dt_day   = 22;
int dt_hour  = 21;
int dt_min   = 36;

// --- СОСТОЯНИЯ LYMOXIDEA (Notes + Calendar + Clock) ---
static int idea_main_tab = 0; // 0=Notes, 1=Calendar, 2=Clock
static int idea_clock_sub = 0; // 0=Alarm, 1=Timer, 2=Watch

#define MAX_IDEA_NOTES 5
static String note_titles[MAX_IDEA_NOTES];
static String note_bodies[MAX_IDEA_NOTES];
static uint8_t note_colors[MAX_IDEA_NOTES];
static bool note_done[MAX_IDEA_NOTES];
static bool note_pinned[MAX_IDEA_NOTES];
static int note_count = 0;
static int active_note_idx = 0;
static lv_obj_t *idea_title_ta = NULL;
static lv_obj_t *idea_body_ta = NULL;

static int cal_year = 2026;
static int cal_month = 11;
static int cal_sel_day = 22;
int cal_pinned_day = 22;
int cal_pinned_month = 11;
int cal_pinned_year = 2026;
bool cal_has_pin = false;
static String cal_day_desc = "";
static lv_obj_t *cal_desc_ta = NULL;
static int cal_pending_month_delta = 0;
static lv_timer_t *cal_nav_timer = NULL;

// --- 7-Й СЛОТ: CALCULATOR + MINI-GAME ---
static double calc_acc = 0.0;
static char calc_op = 0;
static bool calc_reset_next = true;
static String calc_input_str = "0";
static lv_obj_t *calc_expr_lbl = NULL;
static lv_obj_t *calc_val_lbl = NULL;

#define SNAKE_COLS 14
#define SNAKE_ROWS 11
#define SNAKE_MAX_LEN 154
static int snake_best_score = 0;
static int snake_score = 0;
static bool snake_playing = false;
static bool snake_game_over = false;
static int snake_dir_x = 1;
static int snake_dir_y = 0;
static int snake_next_dx = 1;
static int snake_next_dy = 0;
static int snake_x[SNAKE_MAX_LEN];
static int snake_y[SNAKE_MAX_LEN];
static int snake_len = 3;
static int snake_food_x = 9;
static int snake_food_y = 5;
static unsigned long snake_last_step_ms = 0;
static lv_timer_t *snake_loop_timer = NULL;
static lv_color_t *snake_board_buf = NULL;
static lv_obj_t *snake_canvas = NULL;
static lv_obj_t *snake_score_lbl = NULL;
static lv_obj_t *snake_best_lbl = NULL;
static lv_obj_t *snake_status_lbl = NULL;

// --- ВТОРАЯ ВКЛАДКА РАБОЧЕГО СТОЛА, СЛОТ 2: DICE ---
static int dice_val_1 = 4;
static int dice_val_2 = 6;
static int dice_rolls_count = 0;
static int dice_last_sum = 10;
static lv_obj_t *dice_canvas_1 = NULL;
static lv_obj_t *dice_canvas_2 = NULL;
static lv_obj_t *dice_sum_lbl = NULL;
static lv_obj_t *dice_rolls_lbl = NULL;

// --- ВТОРАЯ ВКЛАДКА РАБОЧЕГО СТОЛА, СЛОТ 3: 2048 ---
static int g2048_grid[4][4];
static int g2048_score = 0;
static int g2048_best = 0;
static bool g2048_over = false;
static lv_obj_t *g2048_cells[4][4];
static lv_obj_t *g2048_cell_lbls[4][4];
static lv_obj_t *g2048_score_lbl = NULL;
static lv_obj_t *g2048_best_lbl = NULL;
static lv_obj_t *g2048_status_lbl = NULL;

// --- ВТОРАЯ ВКЛАДКА РАБОЧЕГО СТОЛА, СЛОТ 4: FLAPPY BIRD ---
static int flappy_score = 0;
static int flappy_best = 0;
static bool flappy_running = false;
static bool flappy_dead = false;
static bool flappy_in_game = false;
static float flappy_y = 65.0f;
static float flappy_vy = 0.0f;
static int pipe_x = 185;
static int pipe_gap_y = 55;
static bool pipe_scored = false;
static lv_timer_t *flappy_timer = NULL;
static lv_obj_t *flappy_stage = NULL;
static lv_obj_t *flappy_bird_obj = NULL;
static lv_obj_t *flappy_pipe_top = NULL;
static lv_obj_t *flappy_pipe_bot = NULL;
static lv_obj_t *flappy_score_lbl = NULL;
static lv_obj_t *flappy_best_lbl = NULL;

// --- ВТОРАЯ ВКЛАДКА РАБОЧЕГО СТОЛА, СЛОТ 5: ORBITAL BREAKER (ARKANOID) ---
#define BRK_COLS 6
#define BRK_ROWS 4
static int brk_score = 0;
static int brk_best = 0;
static int brk_lives = 3;
static int brk_level = 1;
static bool brk_running = false;
static bool brk_over = false;
static bool brk_won = false;
static bool brk_in_game = false;
static float brk_pad_x = 86.0f;
static float brk_ball_x = 108.0f;
static float brk_ball_y = 136.0f;
static float brk_ball_vx = 2.6f;
static float brk_ball_vy = -2.8f;
static uint8_t brk_hp[BRK_ROWS][BRK_COLS];
static lv_timer_t *brk_timer = NULL;
static lv_obj_t *brk_stage = NULL;
static lv_obj_t *brk_pad_obj = NULL;
static lv_obj_t *brk_ball_obj = NULL;
static lv_obj_t *brk_bricks[BRK_ROWS][BRK_COLS];
static lv_obj_t *brk_hud_lbl = NULL;
static lv_obj_t *brk_best_lbl = NULL;
static lv_obj_t *brk_msg_lbl = NULL;

static bool alarm_enabled = false;
static int alarm_hour = 7;
static int alarm_min = 30;
static int alarm_last_triggered_min = -1;
static bool alarm_ringing = false;

static int timer_rem_sec = 60;
static bool timer_running = false;

static bool sw_running = false;
static unsigned long sw_start_ms = 0;
static unsigned long sw_elapsed_ms = 0;

static lv_obj_t *clock_display_lbl = NULL;
static lv_obj_t *alarm_popup = NULL;

// --- АССИСТЕНТ (4-й слот) ---
#define MAX_CHAT_MSGS 8
static String chat_lines[MAX_CHAT_MSGS];
static bool chat_is_user[MAX_CHAT_MSGS];
static int chat_count = 0;
static lv_obj_t *cmd_input_ta = NULL;
static lv_obj_t *chat_feed_box = NULL;

// --- СООБЩЕНИЯ (8-й слот, контакт Lymo) ---
#define MAX_LYMO_MSGS 10
static String lymo_msgs[MAX_LYMO_MSGS];
static String lymo_msg_times[MAX_LYMO_MSGS];
static int lymo_msg_count = 0;
static bool lymo_in_thread = false;
static bool lymo_unread = false;
static bool lymo_muted = false;
static unsigned long next_lymo_msg_ms = 0;
static lv_obj_t *msg_banner_toast = NULL;
static lv_timer_t *msg_toast_timer = NULL;

// --- ПОГОДА (6-й слот) ---
static bool weather_auto_mode = true;
static bool weather_fetched_once = false;
static int weather_city_idx = 0; // 0=Kyiv, 1=Uman, 2=Lviv, 3=Odesa, 4=Kharkiv, 5=Warsaw, 6=Berlin
String w_loc_name = "Kyiv";
int w_temp_now = 4;
static int w_feels_now = 2;
static int w_hum_now = 65;
static String w_sky_now = "Partly Cloudy";
static int w_cloud_pct = 45;
static int w_rain_now = 20;
static int w_wind_kmh = 12;
static int w_code_now = 2;
static int w_cached_key = -99;
static unsigned long w_last_fetch_ms = 0;
static float w_auto_lat = 0.0f;
static float w_auto_lon = 0.0f;
static String w_auto_city = "";
static int w_h_temp[4]  = {4, 3, 2, 1};
static int w_h_cloud[4] = {45, 60, 75, 80};
static int w_h_rain[4]  = {20, 35, 50, 40};
static int w_h_code[4]  = {2, 3, 61, 3};

// Элементы System Monitor
static lv_timer_t *res_mon_timer = NULL;
static lv_obj_t *rm_ram_bar = NULL;
static lv_obj_t *rm_ram_lbl = NULL;
static lv_obj_t *rm_cpu_lbl = NULL;
static lv_obj_t *rm_wifi_lbl = NULL;
static lv_obj_t *rm_time_lbl = NULL;

struct ThemePalette {
    uint32_t bg_top;
    uint32_t bg_bot;
    uint32_t icon_top;
    uint32_t icon_bot;
    uint32_t icon_border;
    uint32_t icon_fg;
    uint32_t bar_bg;
    uint32_t pill_fg;
    uint32_t panel_bg;
    uint32_t panel_border;
};

struct UiSurfacePalette {
    uint32_t app_bg;
    uint32_t card_bg;
    uint32_t card_press;
    uint32_t bar_bg;
    uint32_t text_main;
    uint32_t text_sub;
    uint32_t btn_bg;
    uint32_t border_col;
};

UiSurfacePalette get_ui_palette() {
    if (light_ui_mode) {
        return {0xF4F4F5, 0xFFFFFF, 0xE4E4E7, 0xE4E4E7, 0x18181B, 0x52525B, 0xE4E4E7, 0xD4D4D8};
    }
    return {0x1E1E21, 0x27272A, 0x3A3A40, 0x141416, 0xF4F4F5, 0xA1A1AA, 0x3F3F46, 0x3F3F46};
}

ThemePalette get_theme_palette() {
    if (current_theme == 1) {
        return {0x451414, 0x1A0606, 0x5C1B1B, 0x2E0B0B, 0x991B1B, 0xFECACA, 0x2A0C0C, 0xF87171, 0x260B0B, 0x7F1D1D};
    }
    if (current_theme == 2) {
        return {0x261B3A, 0x0E0918, 0x3B285C, 0x1D1330, 0x6D28D9, 0xDDD6FE, 0x1A112E, 0xA78BFA, 0x191129, 0x5B21B6};
    }
    if (current_theme == 3) {
        return {0xD4D4D8, 0x71717A, 0xF4F4F5, 0xA1A1AA, 0xFFFFFF, 0x18181B, 0x3F3F46, 0xFFFFFF, 0x27272A, 0x71717A};
    }
    return {0x3A3A3E, 0x161618, 0x343438, 0x1E1E22, 0x52525B, 0xD4D4D8, 0x222226, 0xA1A1AA, 0x18181B, 0x3F3F46};
}

uint32_t get_sys_accent_col() {
    if (current_theme == 1) return 0xDC2626;
    if (current_theme == 2) return 0x7C3AED;
    if (current_theme == 3) return 0x52525B;
    return 0x3B82F6;
}

void get_soft_icon_colors(int slot_id, uint32_t &top_c, uint32_t &bot_c, uint32_t &fg_c) {
    switch (slot_id) {
        case 1:  top_c = 0x3B4A5E; bot_c = 0x242E3B; fg_c = 0xDCE8F7; break;
        case 2:  top_c = 0x5A4A36; bot_c = 0x382E22; fg_c = 0xF5E8D3; break;
        case 3:  top_c = 0x365448; bot_c = 0x21362E; fg_c = 0xD7F0E5; break;
        case 4:  top_c = 0x4A3D5C; bot_c = 0x2F263B; fg_c = 0xEAE0F7; break;
        case 5:  top_c = 0x593B42; bot_c = 0x382529; fg_c = 0xF7DCE2; break;
        case 6:  top_c = 0x364D57; bot_c = 0x213037; fg_c = 0xD7ECF5; break;
        case 7:  top_c = 0x47543A; bot_c = 0x2C3524; fg_c = 0xE6F2D9; break;
        case 8:  top_c = 0x3D4F63; bot_c = 0x23303E; fg_c = 0xDBEAFE; break;
        case 9:  top_c = 0x2D5A3F; bot_c = 0x1A3826; fg_c = 0xD1FAE5; break;
        case 10: top_c = 0x5C4338; bot_c = 0x3A2922; fg_c = 0xFED7AA; break;
        case 11: top_c = 0x5E4E2E; bot_c = 0x3B311B; fg_c = 0xFEF3C7; break;
        case 12: top_c = 0x2E5466; bot_c = 0x1B3542; fg_c = 0xE0F2FE; break;
        case 13: top_c = 0x593855; bot_c = 0x382236; fg_c = 0xF5D0FE; break;
        case 14: top_c = 0x3A3D66; bot_c = 0x232542; fg_c = 0xE0E7FF; break;
        case 15: top_c = 0x2F5959; bot_c = 0x1B3838; fg_c = 0xCCFBF1; break;
        case 16: top_c = 0x5E383B; bot_c = 0x3B2124; fg_c = 0xFEE2E2; break;
        case 17: top_c = 0x633E2E; bot_c = 0x3D2419; fg_c = 0xFFEDD5; break;
        case 18: top_c = 0x475569; bot_c = 0x293340; fg_c = 0xF1F5F9; break;
        case 19: top_c = 0x3F3A6B; bot_c = 0x252245; fg_c = 0xEDE9FE; break;
        case 20: top_c = 0x29526B; bot_c = 0x173242; fg_c = 0xE0F2FE; break;
        case 21: top_c = 0x2E594E; bot_c = 0x1B3831; fg_c = 0xD1FAE5; break;
        case 22: top_c = 0x3B5934; bot_c = 0x23381E; fg_c = 0xDCFCE7; break;
        case 23: top_c = 0x5E4B2C; bot_c = 0x3B2E1A; fg_c = 0xFEF08A; break;
        default: top_c = 0x5C3859; bot_c = 0x382036; fg_c = 0xFCE7F3; break;
    }
}

// --- Многоязычная клавиатура с верхним рядом цифр (1-0) и режимом значков (1#) ---
// Порядок переключения раскладок: EN -> RU -> UK -> EN
static int kb_active_lang = 0; // 0 = EN, 1 = RU, 2 = UK

static const char *kb_map_en_lo[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
    "ABC", "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "EN", " ", ".", LV_SYMBOL_OK, ""
};

static const char *kb_map_en_up[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
    "abc", "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "EN", " ", ".", LV_SYMBOL_OK, ""
};

static const char *kb_map_ru_lo[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "й", "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "х", "\n",
    "ф", "ы", "в", "а", "п", "р", "о", "л", "д", "ж", "э", "\n",
    "АБВ", "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "RU", " ", ".", LV_SYMBOL_OK, ""
};

static const char *kb_map_ru_up[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Й", "Ц", "У", "К", "Е", "Н", "Г", "Ш", "Щ", "З", "Х", "\n",
    "Ф", "Ы", "В", "А", "П", "Р", "О", "Л", "Д", "Ж", "Э", "\n",
    "абв", "Я", "Ч", "С", "М", "И", "Т", "Ь", "Б", "Ю", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "RU", " ", ".", LV_SYMBOL_OK, ""
};

static const char *kb_map_uk_lo[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "й", "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "х", "\n",
    "ф", "і", "в", "а", "п", "р", "о", "л", "д", "ж", "є", "\n",
    "АБВ", "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "UK", " ", "ї", LV_SYMBOL_OK, ""
};

static const char *kb_map_uk_up[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Й", "Ц", "У", "К", "Е", "Н", "Г", "Ш", "Щ", "З", "Х", "\n",
    "Ф", "І", "В", "А", "П", "Р", "О", "Л", "Д", "Ж", "Є", "\n",
    "абв", "Я", "Ч", "С", "М", "И", "Т", "Ь", "Б", "Ю", LV_SYMBOL_BACKSPACE, "\n",
    "1#", "UK", " ", "Ї", LV_SYMBOL_OK, ""
};

static const char *kb_map_spec[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "\n",
    "-", "_", "=", "+", "/", "\\", ":", ";", "?", "\n",
    "\"", "'", ",", ".", "[", "]", "<", ">", LV_SYMBOL_BACKSPACE, "\n",
    "ABC", "LNG", " ", LV_SYMBOL_NEW_LINE, LV_SYMBOL_OK, ""
};

// Флаги CLICK_TRIG | NO_REPEAT гарантируют срабатывание строго при отпускании пальца,
// без двойных нажатий, без фантомной подсветки кнопок и без крашей при закрытии клавиатуры!
static const lv_btnmatrix_ctrl_t KB_KEY = (lv_btnmatrix_ctrl_t)(1 | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
static const lv_btnmatrix_ctrl_t KB_MOD = (lv_btnmatrix_ctrl_t)(2 | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT | LV_BTNMATRIX_CTRL_CHECKED);
static const lv_btnmatrix_ctrl_t KB_BSP = (lv_btnmatrix_ctrl_t)(2 | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_CHECKED);
static const lv_btnmatrix_ctrl_t KB_SPC = (lv_btnmatrix_ctrl_t)(4 | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);

static const lv_btnmatrix_ctrl_t kb_ctrl_en[] = {
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_MOD, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_BSP,
    KB_MOD, KB_MOD, KB_SPC, KB_KEY, KB_MOD
};

static const lv_btnmatrix_ctrl_t kb_ctrl_cyr[] = {
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY,
    KB_MOD, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_KEY, KB_BSP,
    KB_MOD, KB_MOD, KB_SPC, KB_KEY, KB_MOD
};

static void orbital_kb_apply_lang_mode(lv_obj_t *kb, bool upper) {
    if (kb_active_lang == 1) {
        lv_keyboard_set_mode(kb, upper ? LV_KEYBOARD_MODE_USER_2 : LV_KEYBOARD_MODE_USER_1);
    } else if (kb_active_lang == 2) {
        lv_keyboard_set_mode(kb, upper ? LV_KEYBOARD_MODE_USER_4 : LV_KEYBOARD_MODE_USER_3);
    } else {
        lv_keyboard_set_mode(kb, upper ? LV_KEYBOARD_MODE_TEXT_UPPER : LV_KEYBOARD_MODE_TEXT_LOWER);
    }
    lv_btnmatrix_set_selected_btn(kb, LV_BTNMATRIX_BTN_NONE);
    lv_obj_clear_state(kb, LV_STATE_PRESSED);
}

static void orbital_kb_ready_async_cb(void *user_data) {
    lv_obj_t *kb = (lv_obj_t *)user_data;
    if (!kb || !lv_obj_is_valid(kb)) return;
    lv_obj_t *ta = lv_keyboard_get_textarea(kb);
    lv_res_t res = lv_event_send(kb, LV_EVENT_READY, NULL);
    if (res != LV_RES_OK) return;
    if (ta && lv_obj_is_valid(ta)) {
        lv_event_send(ta, LV_EVENT_READY, NULL);
    }
}

static void orbital_kb_event_cb(lv_event_t *e) {
    lv_obj_t *kb = lv_event_get_target(e);
    uint16_t btn_id = lv_btnmatrix_get_selected_btn(kb);
    if (btn_id == LV_BTNMATRIX_BTN_NONE) return;
    const char *txt = lv_btnmatrix_get_btn_text(kb, btn_id);
    if (!txt) return;

    lv_keyboard_mode_t mode = lv_keyboard_get_mode(kb);
    if (strcmp(txt, "1#") == 0) {
        lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_SPECIAL);
        lv_btnmatrix_set_selected_btn(kb, LV_BTNMATRIX_BTN_NONE);
        lv_obj_clear_state(kb, LV_STATE_PRESSED);
        return;
    }
    if (strcmp(txt, "ABC") == 0) {
        if (mode == LV_KEYBOARD_MODE_SPECIAL) {
            orbital_kb_apply_lang_mode(kb, false);
        } else {
            orbital_kb_apply_lang_mode(kb, true);
        }
        return;
    }
    if (strcmp(txt, "abc") == 0 || strcmp(txt, "абв") == 0) {
        orbital_kb_apply_lang_mode(kb, false);
        return;
    }
    if (strcmp(txt, "АБВ") == 0) {
        orbital_kb_apply_lang_mode(kb, true);
        return;
    }
    // Цикл переключения языков строго по порядку: EN -> RU -> UK -> EN
    if (strcmp(txt, "EN") == 0) {
        kb_active_lang = 1; // был EN -> включаем RU
        orbital_kb_apply_lang_mode(kb, false);
        return;
    }
    if (strcmp(txt, "RU") == 0) {
        kb_active_lang = 2; // был RU -> включаем UK
        orbital_kb_apply_lang_mode(kb, false);
        return;
    }
    if (strcmp(txt, "UK") == 0) {
        kb_active_lang = 0; // был UK -> включаем EN
        orbital_kb_apply_lang_mode(kb, false);
        return;
    }
    if (strcmp(txt, "LNG") == 0) {
        kb_active_lang = (kb_active_lang + 1) % 3;
        orbital_kb_apply_lang_mode(kb, false);
        return;
    }

    lv_obj_t *ta = lv_keyboard_get_textarea(kb);
    if (strcmp(txt, LV_SYMBOL_OK) == 0) {
        // Отправляем LV_EVENT_READY асинхронно на следующем тике LVGL,
        // чтобы удаление клавиатуры при смене экрана никогда не вызывало перезагрузку!
        lv_async_call(orbital_kb_ready_async_cb, kb);
        return;
    }
    if (!ta) return;

    if (strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
        lv_textarea_del_char(ta);
    } else if (strcmp(txt, LV_SYMBOL_NEW_LINE) == 0) {
        lv_textarea_add_char(ta, '\n');
    } else {
        lv_textarea_add_text(ta, txt);
    }
}

void apply_keyboard_theme(lv_obj_t *kb) {
    if (!kb) return;

    // Подключаем раскладки EN / RU / UK с верхним рядом цифр 1-0 и режимом 1#
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, kb_map_en_lo, kb_ctrl_en);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, kb_map_en_up, kb_ctrl_en);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_1,     kb_map_ru_lo, kb_ctrl_cyr);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_2,     kb_map_ru_up, kb_ctrl_cyr);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_3,     kb_map_uk_lo, kb_ctrl_cyr);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_4,     kb_map_uk_up, kb_ctrl_cyr);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_SPECIAL,    kb_map_spec,  kb_ctrl_en);

    lv_obj_remove_event_cb(kb, lv_keyboard_def_event_cb);
    lv_obj_remove_event_cb(kb, orbital_kb_event_cb);
    lv_obj_add_event_cb(kb, orbital_kb_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Стартовый язык клавиатуры соответствует языку системы
    if (current_lang == 1) kb_active_lang = 1;
    else if (current_lang == 2) kb_active_lang = 2;
    else kb_active_lang = 0;
    orbital_kb_apply_lang_mode(kb, false);

    lv_obj_set_style_text_font(kb, &lv_font_montserrat_12, LV_PART_ITEMS);
    lv_obj_set_style_pad_row(kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_column(kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(kb, 2, LV_PART_MAIN);

    if (light_ui_mode) {
        lv_obj_set_style_bg_color(kb, lv_color_hex(0xE4E4E7), LV_PART_MAIN);
        lv_obj_set_style_bg_color(kb, lv_color_hex(0xFFFFFF), LV_PART_ITEMS);
        lv_obj_set_style_bg_color(kb, lv_color_hex(0xD4D4D8), LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_text_color(kb, lv_color_hex(0x18181B), LV_PART_ITEMS);
        lv_obj_set_style_border_color(kb, lv_color_hex(0xD4D4D8), LV_PART_ITEMS);
        lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    } else {
        lv_obj_set_style_bg_color(kb, lv_color_hex(0x18181B), LV_PART_MAIN);
        lv_obj_set_style_bg_color(kb, lv_color_hex(0x27272A), LV_PART_ITEMS);
        lv_obj_set_style_bg_color(kb, lv_color_hex(0x3F3F46), LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_text_color(kb, lv_color_hex(0xF4F4F5), LV_PART_ITEMS);
        lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
    }
}

// --- Драйвер вывода экрана (DMA) ---
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.writePixelsDMA((lgfx::rgb565_t *)&color_p->full, w * h);
    tft.endWrite();
    lv_disp_flush_ready(disp);
}

// --- АВТОПОДБОР И ПРОФИЛИ РЕВИЗИИ ЭКРАНА CYD (РОДНОЙ ILI9341 + РОДНОЙ ST7789) ---
static int cyd_disp_profile = 0;
static bool cyd_touch_mirror_x = false;

static const char *cyd_profile_name(int p) {
    switch (p) {
        case 1: return "ST7789 (USB-C)";
        case 2: return "ST7789 Inv";
        case 3: return "ST7789 RGB";
        case 4: return "ST7789 Inv+RGB";
        default: return "ILI9341 (CYD v1)";
    }
}

static void configure_cyd_panel_hw(int prof) {
    cyd_disp_profile = (prof >= 0 && prof < 5) ? prof : 0;
    bool use_st = (cyd_disp_profile >= 1);
    bool inv = (cyd_disp_profile == 2 || cyd_disp_profile == 4);
    bool rgb = (cyd_disp_profile == 3 || cyd_disp_profile == 4);
    cyd_touch_mirror_x = false;
    tft.selectPanel(use_st, inv, rgb);
}

void show_lymo_toast_banner(const String &text);

static void switch_cyd_profile_and_reboot(int next_prof) {
    cyd_disp_profile = (next_prof >= 0 && next_prof < 5) ? next_prof : 0;
    prefs.putInt("cyd_prof_v2", cyd_disp_profile);
    delay(120);
    ESP.restart();
}

// --- Драйвер чтения тачскрина ---
void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    uint16_t touchX, touchY;
    bool touched = tft.getTouch(&touchX, &touchY);
    if (!touched) {
        data->state = LV_INDEV_STATE_REL;
    } else {
        if (cyd_touch_mirror_x) {
            touchX = (touchX < screenWidth) ? (screenWidth - 1 - touchX) : 0;
        }
        data->state = LV_INDEV_STATE_PR;
        data->point.x = touchX;
        data->point.y = touchY;
        last_activity_ms = millis();
    }
}

// Прототипы
void load_home_screen();
void load_settings_app();
void load_general_app();
void load_ota_update_app();
void ota_stop_web_server();
void load_about_phone_app();
void load_wifi_app();
void load_wifi_password_screen(const char *ssid);
void load_display_app();
void load_sound_app();
void load_wallpapers_app();
void load_battery_app();
void load_datetime_app();
void load_about_lymo_app();
void load_resource_monitor_app();
void load_languages_app();
void load_saved_wifi_app();
void load_security_app();
void open_pin_screen(bool setup_mode);
void load_saved_wifi_nvs();
void save_wifi_network_nvs(const String &ssid, const String &pass);
void delete_saved_wifi_nvs(int idx);
int find_saved_wifi_idx(const String &ssid);
void connect_to_wifi_now(const String &ssid, const String &pass);
void load_lymox_idea_app();
void load_idea_note_editor(int idx);
void load_assistant_app();
void load_calculator_app();
void load_snake_app();
void load_dice_app();
void load_2048_app();
void load_flappy_app();
static void brk_reset_game();
void load_breaker_app();
void check_auto_aod();
void load_weather_app();
void load_messages_app();
void show_alert_popup(const char *title, const char *msg);
void unlock_device();
void lock_device();
void enter_aod();
void exit_aod();
void enter_torch();
void exit_torch();
void shutdown_device();
void apply_wallpaper_theme();
void toggle_quick_panel();
void close_quick_panel();
void run_wifi_scan_now();
void apply_manual_datetime(int yr, int mo, int dy, int hr, int mn);
void sync_clock_labels();
void update_wifi_status_icons();
void update_lock_notification_card();
void push_lymo_incoming(const String &text);
void show_lymo_toast_banner(const String &text);
void show_telegram_toast_banner(const String &sender, const String &preview, int chat_idx);
void apply_preset_weather(int idx);
bool fetch_wifi_location_weather();
static void calc_format_double(double v, char *out, size_t len);
static double calc_eval_binary(double a, double b, char op);

void clear_app_container() {
    close_quick_panel();
    if (res_mon_timer) {
        lv_timer_del(res_mon_timer);
        res_mon_timer = NULL;
    }
    rm_ram_bar = NULL;
    wifi_list_box = NULL;
    clock_display_lbl = NULL;
    idea_title_ta = NULL;
    idea_body_ta = NULL;
    if (cal_nav_timer) {
        lv_timer_del(cal_nav_timer);
        cal_nav_timer = NULL;
    }
    cal_pending_month_delta = 0;
    cal_desc_ta = NULL;
    calc_expr_lbl = NULL;
    calc_val_lbl = NULL;
    if (snake_loop_timer) {
        lv_timer_del(snake_loop_timer);
        snake_loop_timer = NULL;
    }
    snake_playing = false;
    snake_canvas = NULL;
    bat_app_pct_lbl = NULL;
    bat_app_bar = NULL;
    bat_app_info_lbl = NULL;
    bat_app_mode_lbl = NULL;
    bat_app_chg_btn = NULL;
    bat_app_chg_lbl = NULL;
    if (snake_board_buf) {
        free(snake_board_buf);
        snake_board_buf = NULL;
    }
    snake_score_lbl = NULL;
    snake_best_lbl = NULL;
    snake_status_lbl = NULL;
    dice_canvas_1 = NULL;
    dice_canvas_2 = NULL;
    dice_sum_lbl = NULL;
    dice_rolls_lbl = NULL;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            g2048_cells[r][c] = NULL;
            g2048_cell_lbls[r][c] = NULL;
        }
    }
    g2048_score_lbl = NULL;
    g2048_best_lbl = NULL;
    g2048_status_lbl = NULL;
    if (flappy_timer) {
        lv_timer_del(flappy_timer);
        flappy_timer = NULL;
    }
    flappy_running = false;
    flappy_stage = NULL;
    flappy_bird_obj = NULL;
    flappy_pipe_top = NULL;
    flappy_pipe_bot = NULL;
    flappy_score_lbl = NULL;
    flappy_best_lbl = NULL;
    if (brk_timer) {
        lv_timer_del(brk_timer);
        brk_timer = NULL;
    }
    brk_running = false;
    brk_stage = NULL;
    brk_pad_obj = NULL;
    brk_ball_obj = NULL;
    brk_hud_lbl = NULL;
    brk_best_lbl = NULL;
    brk_msg_lbl = NULL;
    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            brk_bricks[r][c] = NULL;
        }
    }
    ota_stop_web_server();
    cmd_input_ta = NULL;
    chat_feed_box = NULL;
    lv_obj_clean(app_container);
    games_pack_cleanup();
    web_apps_cleanup();
    gallery_cleanup();
    pro_apps_cleanup();
    home_time_lbl = NULL;
}

void set_settings_bg(bool enable) {
    ThemePalette pal = get_theme_palette();
    UiSurfacePalette ui = get_ui_palette();

    if (enable) {
        if (desktop_screen) {
            lv_obj_set_style_bg_color(desktop_screen, lv_color_hex(ui.app_bg), 0);
            lv_obj_set_style_bg_grad_color(desktop_screen, lv_color_hex(ui.app_bg), 0);
        }
        lv_obj_set_style_bg_opa(app_container, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(app_container, lv_color_hex(ui.app_bg), 0);
        lv_obj_set_style_bg_color(desktop_topbar, lv_color_hex(ui.bar_bg), 0);
        lv_obj_set_style_bg_opa(desktop_topbar, LV_OPA_COVER, 0);
        if (desktop_bottom_bar) lv_obj_set_style_bg_color(desktop_bottom_bar, lv_color_hex(ui.bar_bg), 0);
        if (desktop_bottom_pill) lv_obj_set_style_bg_color(desktop_bottom_pill, lv_color_hex(light_ui_mode ? 0x52525B : 0x71717A), 0);
    } else {
        if (desktop_screen) {
            lv_obj_set_style_bg_color(desktop_screen, lv_color_hex(pal.bg_top), 0);
            lv_obj_set_style_bg_grad_color(desktop_screen, lv_color_hex(pal.bg_bot), 0);
        }
        lv_obj_set_style_bg_opa(app_container, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(desktop_topbar, LV_OPA_TRANSP, 0);
        if (desktop_bottom_bar) {
            lv_obj_set_style_bg_color(desktop_bottom_bar, lv_color_hex(pal.bar_bg), 0);
            lv_obj_set_style_bg_color(desktop_bottom_bar, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
        }
        if (desktop_bottom_pill) {
            lv_obj_set_style_bg_color(desktop_bottom_pill, lv_color_hex(pal.pill_fg), 0);
        }
    }
}

void update_wifi_status_icons() {
    lv_color_t col;
    if (WiFi.status() == WL_CONNECTED) {
        col = light_ui_mode ? lv_color_hex(0x18181B) : lv_color_hex(0xFFFFFF);
    } else {
        col = lv_color_hex(0x71717A);
    }
    if (desktop_wifi_icon) lv_obj_set_style_text_color(desktop_wifi_icon, col, 0);
    if (lock_wifi_icon)    lv_obj_set_style_text_color(lock_wifi_icon, col, 0);

    lv_color_t dt_col = (light_ui_mode || (!home_time_lbl && light_ui_mode) || (home_time_lbl && current_theme == 3))
                        ? lv_color_hex(0x18181B) : lv_color_hex(0xE4E4E7);
    lv_color_t lk_col = (current_theme == 3) ? lv_color_hex(0x18181B) : lv_color_hex(0xE4E4E7);
    if (desktop_status_time_lbl) lv_obj_set_style_text_color(desktop_status_time_lbl, dt_col, 0);
    if (lock_status_time_lbl)    lv_obj_set_style_text_color(lock_status_time_lbl, lk_col, 0);
}

void shutdown_device() {
    close_quick_panel();
    for (int b = current_brightness; b >= 0; b -= 20) {
        tft.setBrightness(b);
        delay(18);
    }
    tft.setBrightness(0);
    tft.fillScreen(TFT_BLACK);
    tft.sleep();

    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);

    esp_sleep_enable_ext0_wakeup(GPIO_NUM_36, 0);
    esp_deep_sleep_start();
}

// --- ЛОГОТИП LYMO ---
void draw_lymo_wing_logo(lv_obj_t *parent, int x, int y, uint32_t bg_hex = 0x27272A) {
    static lv_color_t cbuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR(36, 36)];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, cbuf, 36, 36, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(canvas, x, y);
    lv_canvas_fill_bg(canvas, lv_color_hex(bg_hex), LV_OPA_COVER);

    lv_draw_rect_dsc_t poly_dsc;
    lv_draw_rect_dsc_init(&poly_dsc);
    poly_dsc.bg_opa = LV_OPA_COVER;

    poly_dsc.bg_color = lv_color_hex(0xB4B4B8);
    lv_point_t top_wing[] = { {1, 10}, {24, 0}, {22, 4}, {19, 10} };
    lv_canvas_draw_polygon(canvas, top_wing, 4, &poly_dsc);

    poly_dsc.bg_color = lv_color_hex(0xA8A8AD);
    lv_point_t right_ray[] = { {19, 10}, {35, 10}, {18, 12} };
    lv_canvas_draw_polygon(canvas, right_ray, 3, &poly_dsc);

    poly_dsc.bg_color = lv_color_hex(0x8E8E93);
    lv_point_t bot_upper[] = { {0, 12}, {18, 12}, {10, 23}, {0, 23} };
    lv_canvas_draw_polygon(canvas, bot_upper, 4, &poly_dsc);

    poly_dsc.bg_color = lv_color_hex(0x52525B);
    lv_point_t bot_lower[] = { {0, 23}, {10, 23}, {0, 35} };
    lv_canvas_draw_polygon(canvas, bot_lower, 3, &poly_dsc);
}

static uint32_t get_icon_cutout_color(uint32_t fg_col) {
    uint8_t r = (fg_col >> 16) & 0xFF;
    uint8_t g = (fg_col >> 8) & 0xFF;
    uint8_t b = fg_col & 0xFF;
    return ((r + g + b) < 384) ? 0xFFFFFF : 0x18181B;
}

// --- ИКОНКА БЛОКНОТИКА БЕЗ КВАДРАТНОГО ФОНА ---
void draw_notepad_icon(lv_obj_t *parent, uint32_t fg_col) {
    static lv_color_t nbuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(24, 24)];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, nbuf, 24, 24, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_center(canvas);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_color = lv_color_hex(fg_col);
    rect_dsc.bg_opa = LV_OPA_COVER;
    rect_dsc.radius = 2;
    lv_canvas_draw_rect(canvas, 6, 3, 13, 18, &rect_dsc);

    lv_draw_rect_dsc_t line_dsc;
    lv_draw_rect_dsc_init(&line_dsc);
    line_dsc.bg_color = lv_color_hex(get_icon_cutout_color(fg_col));
    line_dsc.bg_opa = LV_OPA_COVER;
    lv_canvas_draw_rect(canvas, 9, 7, 7, 2, &line_dsc);
    lv_canvas_draw_rect(canvas, 9, 11, 7, 2, &line_dsc);
    lv_canvas_draw_rect(canvas, 9, 15, 5, 2, &line_dsc);

    lv_canvas_draw_rect(canvas, 3, 6, 3, 2, &rect_dsc);
    lv_canvas_draw_rect(canvas, 3, 11, 3, 2, &rect_dsc);
    lv_canvas_draw_rect(canvas, 3, 16, 3, 2, &rect_dsc);
}

// --- ИКОНКА АССИСТЕНТА (чат с двумя глазками — без общего буфера, не меняет цвет!) ---
void draw_assistant_icon(lv_obj_t *parent, uint32_t fg_col, bool center_mode = true, int x = 0, int y = 0) {
    lv_obj_t *wrap = lv_obj_create(parent);
    lv_obj_set_size(wrap, 24, 24);
    if (center_mode) {
        lv_obj_center(wrap);
    } else {
        lv_obj_set_pos(wrap, x, y);
    }
    lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wrap, 0, 0);
    lv_obj_set_style_pad_all(wrap, 0, 0);
    lv_obj_clear_flag(wrap, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *bub = lv_obj_create(wrap);
    lv_obj_set_size(bub, 20, 14);
    lv_obj_set_pos(bub, 2, 3);
    lv_obj_set_style_bg_color(bub, lv_color_hex(fg_col), 0);
    lv_obj_set_style_border_width(bub, 0, 0);
    lv_obj_set_style_radius(bub, 5, 0);
    lv_obj_set_style_pad_all(bub, 0, 0);
    lv_obj_clear_flag(bub, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *tail = lv_obj_create(wrap);
    lv_obj_set_size(tail, 5, 5);
    lv_obj_set_pos(tail, 6, 15);
    lv_obj_set_style_bg_color(tail, lv_color_hex(fg_col), 0);
    lv_obj_set_style_border_width(tail, 0, 0);
    lv_obj_set_style_radius(tail, 1, 0);
    lv_obj_clear_flag(tail, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    uint32_t eye_c = get_icon_cutout_color(fg_col);
    lv_obj_t *e1 = lv_obj_create(bub);
    lv_obj_set_size(e1, 3, 5);
    lv_obj_set_pos(e1, 5, 4);
    lv_obj_set_style_bg_color(e1, lv_color_hex(eye_c), 0);
    lv_obj_set_style_border_width(e1, 0, 0);
    lv_obj_set_style_radius(e1, 1, 0);
    lv_obj_clear_flag(e1, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *e2 = lv_obj_create(bub);
    lv_obj_set_size(e2, 3, 5);
    lv_obj_set_pos(e2, 12, 4);
    lv_obj_set_style_bg_color(e2, lv_color_hex(eye_c), 0);
    lv_obj_set_style_border_width(e2, 0, 0);
    lv_obj_set_style_radius(e2, 1, 0);
    lv_obj_clear_flag(e2, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// --- ИКОНКА ПОГОДЫ (солнце + облачко) ---
void draw_weather_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    static lv_color_t wbuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(24, 24)];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, wbuf, 24, 24, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_center(canvas);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);

    lv_draw_rect_dsc_t sun_dsc;
    lv_draw_rect_dsc_init(&sun_dsc);
    sun_dsc.bg_color = lv_color_hex((fg_col == 0x18181B) ? 0xF59E0B : 0xFACC15);
    sun_dsc.bg_opa = LV_OPA_COVER;
    sun_dsc.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, 12, 3, 9, 9, &sun_dsc);

    lv_draw_rect_dsc_t cld_dsc;
    lv_draw_rect_dsc_init(&cld_dsc);
    cld_dsc.bg_color = lv_color_hex(fg_col);
    cld_dsc.bg_opa = LV_OPA_COVER;
    cld_dsc.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, 6, 8, 9, 9, &cld_dsc);
    lv_canvas_draw_rect(canvas, 3, 12, 7, 7, &cld_dsc);
    lv_canvas_draw_rect(canvas, 11, 11, 8, 8, &cld_dsc);
    cld_dsc.radius = 3;
    lv_canvas_draw_rect(canvas, 5, 13, 12, 6, &cld_dsc);
}

// --- ИКОНКА КАЛЬКУЛЯТОРА (7-й слот) ---
void draw_calculator_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    static lv_color_t cbuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(24, 24)];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, cbuf, 24, 24, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_center(canvas);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);

    uint32_t cutout_col = get_icon_cutout_color(fg_col);

    lv_draw_rect_dsc_t body_dsc;
    lv_draw_rect_dsc_init(&body_dsc);
    body_dsc.bg_color = lv_color_hex(fg_col);
    body_dsc.bg_opa = LV_OPA_COVER;
    body_dsc.radius = 3;
    lv_canvas_draw_rect(canvas, 5, 2, 14, 20, &body_dsc);

    lv_draw_rect_dsc_t scr_dsc;
    lv_draw_rect_dsc_init(&scr_dsc);
    scr_dsc.bg_color = lv_color_hex(cutout_col);
    scr_dsc.bg_opa = LV_OPA_COVER;
    scr_dsc.radius = 1;
    lv_canvas_draw_rect(canvas, 7, 4, 10, 4, &scr_dsc);

    lv_draw_rect_dsc_t key_dsc;
    lv_draw_rect_dsc_init(&key_dsc);
    key_dsc.bg_color = lv_color_hex(cutout_col);
    key_dsc.bg_opa = LV_OPA_COVER;
    key_dsc.radius = 1;
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 3; c++) {
            lv_canvas_draw_rect(canvas, 7 + c * 3, 10 + r * 3, 2, 2, &key_dsc);
        }
    }
    lv_draw_rect_dsc_init(&key_dsc);
    key_dsc.bg_color = lv_color_hex(0x2563EB);
    key_dsc.bg_opa = LV_OPA_COVER;
    key_dsc.radius = 1;
    lv_canvas_draw_rect(canvas, 7, 16, 10, 4, &key_dsc);
}

// --- ИКОНКА ЗМЕЙКИ (2-я вкладка рабочего стола, 1-й слот) ---
void draw_snake_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    static lv_color_t sbuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(24, 24)];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, sbuf, 24, 24, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_center(canvas);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);

    lv_draw_rect_dsc_t seg_dsc;
    lv_draw_rect_dsc_init(&seg_dsc);
    seg_dsc.bg_color = lv_color_hex(0x22C55E);
    seg_dsc.bg_opa = LV_OPA_COVER;
    seg_dsc.radius = 2;
    lv_canvas_draw_rect(canvas, 4,  15, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 8,  15, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 12, 15, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 12, 11, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 8,  11, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 4,  11, 4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 4,  7,  4, 4, &seg_dsc);
    lv_canvas_draw_rect(canvas, 8,  7,  4, 4, &seg_dsc);

    lv_draw_rect_dsc_init(&seg_dsc);
    seg_dsc.bg_color = lv_color_hex(0x4ADE80);
    seg_dsc.bg_opa = LV_OPA_COVER;
    seg_dsc.radius = 2;
    lv_canvas_draw_rect(canvas, 12, 7, 4, 4, &seg_dsc);

    lv_draw_rect_dsc_t food_dsc;
    lv_draw_rect_dsc_init(&food_dsc);
    food_dsc.bg_color = lv_color_hex(0xEF4444);
    food_dsc.bg_opa = LV_OPA_COVER;
    food_dsc.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, 17, 5, 4, 4, &food_dsc);
}

// --- ИКОНКА ОДНОЙ КОСТИ / DICE (2-я вкладка рабочего стола, 2-й слот) ---
void draw_dice_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *die = lv_obj_create(parent);
    lv_obj_set_size(die, 20, 20);
    lv_obj_center(die);
    lv_obj_set_style_bg_color(die, lv_color_hex(0xF4F4F5), 0);
    lv_obj_set_style_border_color(die, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(die, 1, 0);
    lv_obj_set_style_radius(die, 4, 0);
    lv_obj_set_style_pad_all(die, 0, 0);
    lv_obj_clear_flag(die, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    auto make_pip = [&](int px, int py) {
        lv_obj_t *p = lv_obj_create(die);
        lv_obj_set_size(p, 3, 3);
        lv_obj_set_pos(p, px, py);
        lv_obj_set_style_bg_color(p, lv_color_hex(0x18181B), 0);
        lv_obj_set_style_border_width(p, 0, 0);
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_pad_all(p, 0, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    };
    make_pip(4, 4);
    make_pip(12, 4);
    make_pip(8, 8);
    make_pip(4, 12);
    make_pip(12, 12);
}

// --- ИКОНКА 2048 (2-я вкладка рабочего стола, 3-й слот) ---
void draw_2048_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, "2048");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    uint32_t col2048 = (icon_style_mode == 2 && current_theme == 3) ? 0xB45309 : 0xFBBF24;
    lv_obj_set_style_text_color(lbl, lv_color_hex(col2048), 0);
    lv_obj_center(lbl);
    lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
}

// --- ИКОНКА FLAPPY (2-я вкладка рабочего стола, 4-й слот) ---
void draw_flappy_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *bird = lv_obj_create(parent);
    lv_obj_set_size(bird, 16, 14);
    lv_obj_center(bird);
    lv_obj_set_style_bg_color(bird, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_border_color(bird, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(bird, 1, 0);
    lv_obj_set_style_radius(bird, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(bird, 0, 0);
    lv_obj_clear_flag(bird, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// --- ИКОНКА ORBITAL BREAKER / АРКАНОИД (2-я вкладка, 5-й слот) ---
void draw_breaker_home_icon(lv_obj_t *parent, uint32_t fg_col) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 24, 24);
    lv_obj_center(box);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    uint32_t bcols[3] = {0xEF4444, 0xFACC15, 0x22C55E};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *br = lv_obj_create(box);
        lv_obj_set_size(br, 6, 4);
        lv_obj_set_pos(br, 2 + i * 7, 3);
        lv_obj_set_style_bg_color(br, lv_color_hex(bcols[i]), 0);
        lv_obj_set_style_border_width(br, 0, 0);
        lv_obj_set_style_radius(br, 1, 0);
        lv_obj_clear_flag(br, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_t *ball = lv_obj_create(box);
    lv_obj_set_size(ball, 5, 5);
    lv_obj_set_pos(ball, 10, 11);
    lv_obj_set_style_bg_color(ball, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_color(ball, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(ball, 1, 0);
    lv_obj_set_style_radius(ball, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(ball, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *pad = lv_obj_create(box);
    lv_obj_set_size(pad, 16, 4);
    lv_obj_set_pos(pad, 4, 18);
    lv_obj_set_style_bg_color(pad, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_width(pad, 0, 0);
    lv_obj_set_style_radius(pad, 2, 0);
    lv_obj_clear_flag(pad, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

// --- ЛОГОТИП ORBITAL OS ---
void draw_orbital_os_logo(lv_obj_t *parent, int x, int y, bool center_in_parent = false) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 64, 56);
    if (center_in_parent) {
        lv_obj_align(box, LV_ALIGN_CENTER, 0, -48);
    } else {
        lv_obj_set_pos(box, x, y);
    }
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *orbit = lv_arc_create(box);
    lv_obj_set_size(orbit, 48, 48);
    lv_obj_center(orbit);
    lv_arc_set_bg_angles(orbit, 0, 360);
    lv_arc_set_angles(orbit, 25, 315);
    lv_obj_remove_style(orbit, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(orbit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(orbit, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(orbit, lv_color_hex(0x3F3F46), LV_PART_MAIN);
    lv_obj_set_style_arc_width(orbit, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(orbit, lv_color_hex(0xE4E4E7), LV_PART_INDICATOR);

    lv_obj_t *planet = lv_obj_create(box);
    lv_obj_set_size(planet, 24, 24);
    lv_obj_center(planet);
    lv_obj_set_style_radius(planet, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(planet, lv_color_hex(0xA1A1AA), 0);
    lv_obj_set_style_bg_grad_color(planet, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_bg_grad_dir(planet, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_color(planet, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(planet, 1, 0);

    lv_obj_t *sat = lv_obj_create(box);
    lv_obj_set_size(sat, 6, 6);
    lv_obj_align(sat, LV_ALIGN_TOP_RIGHT, -10, 7);
    lv_obj_set_style_radius(sat, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(sat, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(sat, 0, 0);
}

// --- ЭКРАН ЗАГРУЗКИ ORBITAL OS ---
void build_boot_screen() {
    boot_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(boot_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(boot_screen, lv_color_hex(0x0E0E10), 0);
    lv_obj_set_style_bg_grad_color(boot_screen, lv_color_hex(0x1C1C20), 0);
    lv_obj_set_style_bg_grad_dir(boot_screen, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(boot_screen, 0, 0);

    draw_orbital_os_logo(boot_screen, 0, 0, true);

    lv_obj_t *title = lv_label_create(boot_screen);
    lv_label_set_text(title, "OrbitalOS");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -4);

    lv_obj_t *sub = lv_label_create(boot_screen);
    lv_label_set_text(sub, "LYMO PROTOTYPES");
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sub, lv_color_hex(0x71717A), 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, 16);

    boot_bar = lv_bar_create(boot_screen);
    lv_obj_set_size(boot_bar, 156, 6);
    lv_obj_align(boot_bar, LV_ALIGN_CENTER, 0, 52);
    lv_bar_set_range(boot_bar, 0, 100);
    lv_bar_set_value(boot_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(boot_bar, lv_color_hex(0x27272A), LV_PART_MAIN);
    lv_obj_set_style_bg_color(boot_bar, lv_color_hex(0xF4F4F5), LV_PART_INDICATOR);
    lv_obj_set_style_radius(boot_bar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(boot_bar, 3, LV_PART_INDICATOR);

    boot_status_lbl = lv_label_create(boot_screen);
    lv_label_set_text(boot_status_lbl, "Starting kernel...");
    lv_obj_set_style_text_font(boot_status_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(boot_status_lbl, lv_color_hex(0xA1A1AA), 0);
    lv_obj_align(boot_status_lbl, LV_ALIGN_CENTER, 0, 70);
}

void update_boot_progress(int percent, const char *status_text, int smooth_ms = 120) {
    if (boot_status_lbl) lv_label_set_text(boot_status_lbl, status_text);
    if (boot_bar) lv_bar_set_value(boot_bar, percent, LV_ANIM_ON);
    unsigned long start = millis();
    while (millis() - start < (unsigned long)smooth_ms) {
        lv_timer_handler();
        delay(5);
    }
}

// --- РЕЖИМ AOD ---
void enter_aod() {
    close_quick_panel();
    if (is_aod) return;
    is_aod = true;
    tft.setBrightness(12);
    lv_scr_load(aod_screen);
}

void exit_aod() {
    if (!is_aod) return;
    last_activity_ms = millis();
    is_aod = false;
    tft.setBrightness(power_save ? 60 : current_brightness);
    lv_scr_load(is_locked ? lock_screen : desktop_screen);
}

void build_aod_screen() {
    aod_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(aod_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(aod_screen, lv_color_hex(0x000000), 0);
    lv_obj_set_style_border_width(aod_screen, 0, 0);

    aod_time_lbl = lv_label_create(aod_screen);
    lv_label_set_text(aod_time_lbl, "21:36");
    lv_obj_set_style_text_font(aod_time_lbl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(aod_time_lbl, lv_color_hex(0xA1A1AA), 0);
    lv_obj_align(aod_time_lbl, LV_ALIGN_CENTER, 0, -14);

    aod_date_lbl = lv_label_create(aod_screen);
    lv_label_set_text(aod_date_lbl, "22.11");
    lv_obj_set_style_text_font(aod_date_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(aod_date_lbl, lv_color_hex(0x52525B), 0);
    lv_obj_align(aod_date_lbl, LV_ALIGN_CENTER, 0, 22);

    lv_obj_t *hint = lv_label_create(aod_screen);
    lv_label_set_text(hint, "Tap to wake");
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x3F3F46), 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -14);

    lv_obj_add_event_cb(aod_screen, [](lv_event_t *e) { exit_aod(); }, LV_EVENT_CLICKED, NULL);
}

// --- ФОНАРИК ---
void enter_torch() {
    close_quick_panel();
    if (is_torch) return;
    is_torch = true;
    tft.setBrightness(255);
    lv_scr_load(torch_screen);
}

void exit_torch() {
    if (!is_torch) return;
    is_torch = false;
    tft.setBrightness(power_save ? 60 : current_brightness);
    lv_scr_load(is_locked ? lock_screen : desktop_screen);
}

void build_torch_screen() {
    torch_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(torch_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(torch_screen, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(torch_screen, 0, 0);

    lv_obj_t *lbl = lv_label_create(torch_screen);
    lv_label_set_text(lbl, "Tap to turn off torch");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0x52525B), 0);
    lv_obj_align(lbl, LV_ALIGN_BOTTOM_MID, 0, -18);

    lv_obj_add_event_cb(torch_screen, [](lv_event_t *e) { exit_torch(); }, LV_EVENT_CLICKED, NULL);
}

// --- ВЫЕЗЖАЮЩАЯ ВЕРХНЯЯ ПАНЕЛЬ ЗАДАЧ ---
void close_quick_panel() {
    if (quick_panel != NULL) {
        lv_obj_del(quick_panel);
        quick_panel = NULL;
    }
    qp_snd_ico = NULL;
    quick_panel_time_lbl = NULL;
    quick_panel_date_lbl = NULL;
}

void toggle_quick_panel() {
    if (quick_panel != NULL) {
        close_quick_panel();
        return;
    }

    ThemePalette pal = get_theme_palette();

    quick_panel = lv_obj_create(desktop_screen);
#ifndef ORBITAL_CYD_LITE
    lv_obj_set_size(quick_panel, 224, 256);
    const int qp_yoff = 36;
#else
    lv_obj_set_size(quick_panel, 224, 222);
    const int qp_yoff = 0;
#endif
    lv_obj_align(quick_panel, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_bg_color(quick_panel, lv_color_hex(pal.panel_bg), 0);
    lv_obj_set_style_border_color(quick_panel, lv_color_hex(pal.panel_border), 0);
    lv_obj_set_style_border_width(quick_panel, 1, 0);
    lv_obj_set_style_radius(quick_panel, 14, 0);
    lv_obj_set_style_pad_all(quick_panel, 8, 0);
    lv_obj_clear_flag(quick_panel, LV_OBJ_FLAG_SCROLLABLE);

    // Время и дата вверху панели управления
    lv_obj_t *qp_hdr = lv_obj_create(quick_panel);
    lv_obj_set_size(qp_hdr, 206, 22);
    lv_obj_set_pos(qp_hdr, 0, 0);
    lv_obj_set_style_bg_opa(qp_hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(qp_hdr, 0, 0);
    lv_obj_set_style_pad_all(qp_hdr, 0, 0);
    lv_obj_clear_flag(qp_hdr, LV_OBJ_FLAG_SCROLLABLE);

    quick_panel_time_lbl = lv_label_create(qp_hdr);
    lv_label_set_text(quick_panel_time_lbl, "21:36");
    lv_obj_set_style_text_font(quick_panel_time_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(quick_panel_time_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(quick_panel_time_lbl, LV_ALIGN_LEFT_MID, 2, 0);

    quick_panel_date_lbl = lv_label_create(qp_hdr);
    lv_label_set_text(quick_panel_date_lbl, "22.11.2026");
    lv_obj_set_style_text_font(quick_panel_date_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(quick_panel_date_lbl, lv_color_hex(pal.pill_fg), 0);
    lv_obj_align(quick_panel_date_lbl, LV_ALIGN_RIGHT_MID, -2, 0);

    lv_obj_t *br_box = lv_obj_create(quick_panel);
    lv_obj_set_size(br_box, 206, 30);
    lv_obj_set_pos(br_box, 0, 26);
    lv_obj_set_style_bg_color(br_box, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_border_width(br_box, 0, 0);
    lv_obj_set_style_radius(br_box, 10, 0);
    lv_obj_clear_flag(br_box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *br_ico = lv_label_create(br_box);
    lv_label_set_text(br_ico, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_color(br_ico, lv_color_hex(pal.pill_fg), 0);
    lv_obj_align(br_ico, LV_ALIGN_LEFT_MID, -4, 0);

    lv_obj_t *br_slider = lv_slider_create(br_box);
    lv_obj_set_size(br_slider, 152, 8);
    lv_obj_align(br_slider, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_slider_set_range(br_slider, 15, 255);
    lv_slider_set_value(br_slider, current_brightness, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(br_slider, lv_color_hex(0x3F3F46), LV_PART_MAIN);
    lv_obj_set_style_bg_color(br_slider, lv_color_hex(pal.pill_fg), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(br_slider, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(br_slider, [](lv_event_t *e) {
        current_brightness = lv_slider_get_value(lv_event_get_target(e));
        tft.setBrightness(current_brightness);
        prefs.putInt("bright", current_brightness);
    }, LV_EVENT_VALUE_CHANGED, NULL);

#ifndef ORBITAL_CYD_LITE
    lv_obj_t *snd_box = lv_obj_create(quick_panel);
    lv_obj_set_size(snd_box, 206, 30);
    lv_obj_set_pos(snd_box, 0, 60);
    lv_obj_set_style_bg_color(snd_box, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_border_width(snd_box, 0, 0);
    lv_obj_set_style_radius(snd_box, 10, 0);
    lv_obj_clear_flag(snd_box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *snd_btn = lv_btn_create(snd_box);
    lv_obj_set_size(snd_btn, 26, 22);
    lv_obj_align(snd_btn, LV_ALIGN_LEFT_MID, -8, 0);
    lv_obj_set_style_bg_opa(snd_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(snd_btn, 0, 0);
    lv_obj_set_style_pad_all(snd_btn, 0, 0);

    qp_snd_ico = lv_label_create(snd_btn);
    bool snd_active = (sound_enabled && sound_volume > 0);
    lv_label_set_text(qp_snd_ico, snd_active ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_MUTE);
    lv_obj_set_style_text_color(qp_snd_ico, lv_color_hex(snd_active ? pal.pill_fg : 0xF87171), 0);
    lv_obj_center(qp_snd_ico);

    lv_obj_add_event_cb(snd_btn, [](lv_event_t *e) {
        sound_enabled = !sound_enabled;
        prefs.putBool("snd_on", sound_enabled);
        if (qp_snd_ico && lv_obj_is_valid(qp_snd_ico)) {
            ThemePalette p = get_theme_palette();
            bool on = (sound_enabled && sound_volume > 0);
            lv_label_set_text(qp_snd_ico, on ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_MUTE);
            lv_obj_set_style_text_color(qp_snd_ico, lv_color_hex(on ? p.pill_fg : 0xF87171), 0);
        }
        if (sound_enabled) speaker_play_tone(880, 45, false);
        else speaker_silence();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *snd_sl = lv_slider_create(snd_box);
    lv_obj_set_size(snd_sl, 152, 8);
    lv_obj_align(snd_sl, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_slider_set_range(snd_sl, 0, 100);
    lv_slider_set_value(snd_sl, sound_volume, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(snd_sl, lv_color_hex(0x3F3F46), LV_PART_MAIN);
    lv_obj_set_style_bg_color(snd_sl, lv_color_hex(pal.pill_fg), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(snd_sl, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(snd_sl, [](lv_event_t *e) {
        sound_volume = lv_slider_get_value(lv_event_get_target(e));
        if (sound_volume > 0 && !sound_enabled) sound_enabled = true;
        if (qp_snd_ico && lv_obj_is_valid(qp_snd_ico)) {
            ThemePalette p = get_theme_palette();
            bool on = (sound_enabled && sound_volume > 0);
            lv_label_set_text(qp_snd_ico, on ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_MUTE);
            lv_obj_set_style_text_color(qp_snd_ico, lv_color_hex(on ? p.pill_fg : 0xF87171), 0);
        }
    }, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(snd_sl, [](lv_event_t *e) {
        prefs.putInt("snd_vol", sound_volume);
        prefs.putBool("snd_on", sound_enabled);
        if (sound_volume > 0) speaker_play_tone(1000, 45, true);
    }, LV_EVENT_RELEASED, NULL);
#endif

    lv_obj_t *btn_aod = lv_btn_create(quick_panel);
    lv_obj_set_size(btn_aod, 99, 30);
    lv_obj_set_pos(btn_aod, 0, 60 + qp_yoff);
    lv_obj_set_style_bg_color(btn_aod, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_bg_color(btn_aod, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_aod, 10, 0);
    lv_obj_set_style_shadow_width(btn_aod, 0, 0);
    lv_obj_add_event_cb(btn_aod, [](lv_event_t *e) { enter_aod(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *la = lv_label_create(btn_aod);
    lv_label_set_text(la, LV_SYMBOL_EYE_CLOSE " AOD");
    lv_obj_set_style_text_font(la, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(la, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(la);

    lv_obj_t *btn_torch = lv_btn_create(quick_panel);
    lv_obj_set_size(btn_torch, 99, 30);
    lv_obj_set_pos(btn_torch, 107, 60 + qp_yoff);
    lv_obj_set_style_bg_color(btn_torch, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_bg_color(btn_torch, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_torch, 10, 0);
    lv_obj_set_style_shadow_width(btn_torch, 0, 0);
    lv_obj_add_event_cb(btn_torch, [](lv_event_t *e) { enter_torch(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *lt = lv_label_create(btn_torch);
    lv_label_set_text_fmt(lt, LV_SYMBOL_CHARGE " %s", tr(TR_TORCH));
    lv_obj_set_style_text_font(lt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lt, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lt);

    lv_obj_t *btn_set = lv_btn_create(quick_panel);
    lv_obj_set_size(btn_set, 99, 30);
    lv_obj_set_pos(btn_set, 0, 95 + qp_yoff);
    lv_obj_set_style_bg_color(btn_set, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_bg_color(btn_set, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_set, 10, 0);
    lv_obj_set_style_shadow_width(btn_set, 0, 0);
    lv_obj_add_event_cb(btn_set, [](lv_event_t *e) {
        close_quick_panel();
        load_settings_app();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *ls = lv_label_create(btn_set);
    lv_label_set_text_fmt(ls, LV_SYMBOL_SETTINGS " %s", tr(TR_SETTINGS));
    lv_obj_set_style_text_font(ls, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ls, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(ls);

    lv_obj_t *btn_lock = lv_btn_create(quick_panel);
    lv_obj_set_size(btn_lock, 99, 30);
    lv_obj_set_pos(btn_lock, 107, 95 + qp_yoff);
    lv_obj_set_style_bg_color(btn_lock, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_bg_color(btn_lock, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_lock, 10, 0);
    lv_obj_set_style_shadow_width(btn_lock, 0, 0);
    lv_obj_add_event_cb(btn_lock, [](lv_event_t *e) {
        close_quick_panel();
        lock_device();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *ll = lv_label_create(btn_lock);
    lv_label_set_text(ll, tr(TR_LOCK));
    lv_obj_set_style_text_font(ll, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ll, lv_color_hex(0xE4E4E7), 0);
    lv_obj_center(ll);

    lv_obj_t *pwr_row = lv_obj_create(quick_panel);
    lv_obj_set_size(pwr_row, 206, 32);
    lv_obj_set_pos(pwr_row, 0, 130 + qp_yoff);
    lv_obj_set_style_bg_color(pwr_row, lv_color_hex(0x2B1618), 0);
    lv_obj_set_style_border_color(pwr_row, lv_color_hex(0x522227), 0);
    lv_obj_set_style_border_width(pwr_row, 1, 0);
    lv_obj_set_style_radius(pwr_row, 10, 0);
    lv_obj_clear_flag(pwr_row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *pwr_lbl = lv_label_create(pwr_row);
    lv_label_set_text_fmt(pwr_lbl, LV_SYMBOL_POWER " %s", tr(TR_POWER_OFF));
    lv_obj_set_style_text_font(pwr_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pwr_lbl, lv_color_hex(0xFCA5A5), 0);
    lv_obj_align(pwr_lbl, LV_ALIGN_LEFT_MID, -2, 0);

    lv_obj_t *pwr_sw = lv_switch_create(pwr_row);
    lv_obj_set_size(pwr_sw, 42, 20);
    lv_obj_align(pwr_sw, LV_ALIGN_RIGHT_MID, 2, 0);
    lv_obj_add_state(pwr_sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(pwr_sw, lv_color_hex(0xEF4444), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(pwr_sw, [](lv_event_t *e) {
        if (!lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED)) {
            shutdown_device();
        }
    }, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *dnd_row = lv_obj_create(quick_panel);
    lv_obj_set_size(dnd_row, 206, 32);
    lv_obj_set_pos(dnd_row, 0, 167 + qp_yoff);
    lv_obj_set_style_bg_color(dnd_row, lv_color_hex(pal.icon_bot), 0);
    lv_obj_set_style_border_width(dnd_row, 0, 0);
    lv_obj_set_style_radius(dnd_row, 10, 0);
    lv_obj_clear_flag(dnd_row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dnd_lbl = lv_label_create(dnd_row);
    lv_label_set_text_fmt(dnd_lbl, LV_SYMBOL_MUTE " %s",
        (current_lang == LANG_RU) ? "Не беспокоить" : (current_lang == LANG_UK) ? "Не турбувати" :
        (current_lang == LANG_DE) ? "Nicht stoeren" : "Do Not Disturb");
    lv_obj_set_style_text_font(dnd_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dnd_lbl, lv_color_hex(0xE4E4E7), 0);
    lv_obj_align(dnd_lbl, LV_ALIGN_LEFT_MID, -2, 0);

    lv_obj_t *dnd_sw = lv_switch_create(dnd_row);
    lv_obj_set_size(dnd_sw, 42, 20);
    lv_obj_align(dnd_sw, LV_ALIGN_RIGHT_MID, 2, 0);
    if (dnd_enabled) lv_obj_add_state(dnd_sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(dnd_sw, lv_color_hex(0x8B5CF6), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(dnd_sw, [](lv_event_t *e) {
        dnd_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        prefs.putBool("dnd", dnd_enabled);
        update_lock_notification_card();
        if (!dnd_enabled) speaker_play_click();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    sync_clock_labels();
}

// --- СИСТЕМА БАТАРЕИ 1000 mAh LiPo (GPIO 35 ADC + УМНЫЙ СЧЁТЧИК ЁМКОСТИ) ---
int lipo_voltage_to_percent(float v) {
    static const float v_pts[11] = {3.30f, 3.52f, 3.64f, 3.71f, 3.77f, 3.83f, 3.90f, 3.98f, 4.05f, 4.12f, 4.20f};
    static const int   p_pts[11] = {0,     7,     16,    28,    40,    52,    64,    75,    84,    92,    100};
    if (v <= v_pts[0]) return 0;
    if (v >= v_pts[10]) return 100;
    for (int i = 0; i < 10; i++) {
        if (v >= v_pts[i] && v <= v_pts[i + 1]) {
            float t = (v - v_pts[i]) / (v_pts[i + 1] - v_pts[i]);
            return constrain((int)roundf(p_pts[i] + t * (p_pts[i + 1] - p_pts[i])), 0, 100);
        }
    }
    return 100;
}

uint32_t battery_read_pin_mv(int pin, uint32_t *out_spread = NULL) {
    uint32_t samples[20];
    for (int i = 0; i < 20; i++) {
        samples[i] = analogReadMilliVolts(pin);
        delayMicroseconds(120);
    }
    // Sort 20 samples & average middle 12 (drops Wi-Fi TX ADC spikes completely!)
    for (int i = 0; i < 19; i++) {
        for (int j = i + 1; j < 20; j++) {
            if (samples[j] < samples[i]) {
                uint32_t tmp = samples[i];
                samples[i] = samples[j];
                samples[j] = tmp;
            }
        }
    }
    if (out_spread) {
        *out_spread = samples[16] - samples[3];
    }
    uint32_t sum_mv = 0;
    for (int i = 4; i < 16; i++) sum_mv += samples[i];
    return (sum_mv + 6) / 12;
}

bool battery_using_adc() {
    return (bat_mode == BAT_MODE_IO34 || bat_mode == BAT_MODE_IO35);
}

void battery_save_nvs() {
    int mah_x10 = constrain((int)roundf(bat_mah * 10.0f), 0, (int)(BAT_CAPACITY_MAH * 10.0f));
    bat_saved_mah = bat_mah;
    prefs.putInt("bat_mah_v3", mah_x10);
}

void battery_sync_ui() {
    uint32_t fill_hex = bat_charging ? 0x22C55E : (bat_percent <= 15 ? 0xEF4444 : (bat_percent <= 30 ? 0xF59E0B : 0xE4E4E7));
    int fill_w = constrain((bat_percent * 20 + 50) / 100, 1, 20);
    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d%%", bat_percent);

    auto apply_bar = [&](lv_obj_t *pct_lbl, lv_obj_t *fill_obj, lv_obj_t *bolt_obj) {
        if (pct_lbl) lv_label_set_text(pct_lbl, pct_buf);
        if (fill_obj) {
            lv_obj_set_width(fill_obj, fill_w);
            lv_obj_set_style_bg_color(fill_obj, lv_color_hex(fill_hex), 0);
        }
        if (bolt_obj) {
            if (bat_charging) lv_obj_clear_flag(bolt_obj, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(bolt_obj, LV_OBJ_FLAG_HIDDEN);
        }
    };

    apply_bar(lock_bat_pct_lbl, lock_bat_fill, lock_bat_bolt);
    apply_bar(desktop_bat_pct_lbl, desktop_bat_fill, desktop_bat_bolt);

    if (bat_app_pct_lbl) {
        char top_buf[56];
        int mah_x10 = constrain((int)roundf(bat_mah * 10.0f), 0, (int)(BAT_CAPACITY_MAH * 10.0f));
        int mah_w = mah_x10 / 10;
        int mah_f = mah_x10 % 10;
        if (bat_charging) {
            if (bat_percent >= 100 && mah_x10 >= 9995) {
                snprintf(top_buf, sizeof(top_buf), "100%%  " LV_SYMBOL_CHARGE " Full (1000.0 mAh)");
            } else {
                snprintf(top_buf, sizeof(top_buf), "%d%%  " LV_SYMBOL_CHARGE " (%d.%d mAh)", bat_percent, mah_w, mah_f);
            }
            lv_label_set_text(bat_app_pct_lbl, top_buf);
            lv_obj_set_style_text_color(bat_app_pct_lbl, lv_color_hex(0x22C55E), 0);
        } else {
            uint32_t tc = (bat_percent <= 15) ? 0xEF4444 : (bat_percent <= 30 ? 0xF59E0B : 0x38BDF8);
            snprintf(top_buf, sizeof(top_buf), "%d%%  (%d.%d mAh)", bat_percent, mah_w, mah_f);
            lv_label_set_text(bat_app_pct_lbl, top_buf);
            lv_obj_set_style_text_color(bat_app_pct_lbl, lv_color_hex(tc), 0);
        }
    }
    if (bat_app_bar) {
        lv_bar_set_value(bat_app_bar, bat_percent, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bat_app_bar, lv_color_hex(fill_hex), LV_PART_INDICATOR);
    }
    if (bat_app_info_lbl) {
        char info_buf[64];
        int v_centi = constrain((int)roundf(bat_voltage * 100.0f), 0, 500);
        int v_whole = v_centi / 100;
        int v_frac = v_centi % 100;
        if (bat_charging) {
            float need = fmaxf(0.0f, BAT_CAPACITY_MAH - bat_mah);
            int rem_min = constrain((int)roundf((need / 450.0f) * 60.0f), 0, 600);
            snprintf(info_buf, sizeof(info_buf), "%d.%02dV | +450mA | Full ~%dh %dm",
                     v_whole, v_frac, rem_min / 60, rem_min % 60);
        } else {
            int cur_ma = constrain((int)roundf(bat_current_ma), 40, 500);
            int rem_min = constrain((int)roundf((bat_mah / (float)cur_ma) * 60.0f), 0, 1440);
            snprintf(info_buf, sizeof(info_buf), "%d.%02dV | -%dmA | ~%dh %dm left",
                     v_whole, v_frac, cur_ma, rem_min / 60, rem_min % 60);
        }
        lv_label_set_text(bat_app_info_lbl, info_buf);
    }
    if (bat_app_mode_lbl) {
        char m_buf[64];
        if (bat_mode == BAT_MODE_IO34) {
            snprintf(m_buf, sizeof(m_buf), "BAT Pin34 (%lumV)%s",
                     (unsigned long)bat_last_mv34, bat_adc_detected ? " [LIVE]" : " [Auto]");
        } else if (bat_mode == BAT_MODE_IO35) {
            snprintf(m_buf, sizeof(m_buf), "BAT Pin35 (%lumV)%s",
                     (unsigned long)bat_last_mv35, bat_adc_detected ? " [LIVE]" : " [Auto]");
        } else {
            snprintf(m_buf, sizeof(m_buf), "1000mAh Smart (34:%lumV)", (unsigned long)bat_last_mv34);
        }
        lv_label_set_text(bat_app_mode_lbl, m_buf);
    }
    if (bat_app_chg_btn && bat_app_chg_lbl) {
        lv_obj_set_style_bg_color(bat_app_chg_btn, lv_color_hex(bat_charging ? 0x16A34A : 0x27272A), 0);
        lv_label_set_text(bat_app_chg_lbl, bat_charging ? LV_SYMBOL_CHARGE " Charging" : LV_SYMBOL_CHARGE " Charge");
    }
}

void battery_init() {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    pinMode(BAT_ADC_PIN_34, INPUT);
    pinMode(BAT_ADC_PIN_35, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(BAT_ADC_PIN_34, ADC_11db);
    analogSetPinAttenuation(BAT_ADC_PIN_35, ADC_11db);

    bat_mode = prefs.getInt("bat_mode_v4", BAT_MODE_IO34);
    if (bat_mode < 0 || bat_mode > 2) bat_mode = BAT_MODE_IO34;

    int saved_x10 = prefs.getInt("bat_mah_v3", (int)(BAT_CAPACITY_MAH * 10.0f));
    if (saved_x10 < 10 || saved_x10 > (int)(BAT_CAPACITY_MAH * 10.0f)) {
        saved_x10 = (int)(BAT_CAPACITY_MAH * 10.0f);
    }
    bat_mah = saved_x10 / 10.0f;
    bat_saved_mah = bat_mah;
    bat_last_calc_ms = millis();
    bat_last_nvs_save_ms = millis();

    bat_saved_hw_pct = prefs.getInt("bat_pct_hw", -1);
    bat_slew_ms = millis();

    uint32_t sp34 = 0, sp35 = 0;
    bat_last_mv34 = battery_read_pin_mv(BAT_ADC_PIN_34, &sp34);
    bat_last_mv35 = battery_read_pin_mv(BAT_ADC_PIN_35, &sp35);

    bat_adc_detected = false;
    bat_auto_charging = false;
    if (battery_using_adc()) {
        int active_pin = (bat_mode == BAT_MODE_IO34) ? BAT_ADC_PIN_34 : BAT_ADC_PIN_35;
        uint32_t mv = (active_pin == BAT_ADC_PIN_34) ? bat_last_mv34 : bat_last_mv35;
        uint32_t sp = (active_pin == BAT_ADC_PIN_34) ? sp34 : sp35;
        float v_init = (mv / 1000.0f) * BAT_DIVIDER_RATIO;
        if (v_init >= 2.55f && v_init <= 4.65f && sp <= 220) {
            bat_adc_detected = true;
            bat_v_fast = constrain(v_init, 3.00f, 4.35f);
            bat_voltage = bat_v_fast;
            int raw_pct = lipo_voltage_to_percent(bat_v_fast);

            // Если телефон перезагрузился прямо на зарядке, напряжение завышено на ~0.11V (+13%):
            if (bat_v_fast >= 4.185f) {
                bat_auto_charging = true;
            } else if (bat_saved_hw_pct >= 1 && bat_saved_hw_pct <= 98 &&
                       raw_pct >= bat_saved_hw_pct + 6 && raw_pct <= bat_saved_hw_pct + 18) {
                bat_auto_charging = true;
            }

            if (bat_auto_charging && bat_saved_hw_pct >= 1 && abs(raw_pct - bat_saved_hw_pct) <= 18) {
                bat_percent = bat_saved_hw_pct;
            } else {
                float taper = constrain((4.21f - bat_v_fast) / 0.13f, 0.0f, 1.0f);
                float v_ocv = bat_auto_charging ? (bat_v_fast - bat_chg_ir_v * taper) : bat_v_fast;
                bat_percent = lipo_voltage_to_percent(v_ocv);
                bat_saved_hw_pct = bat_percent;
                prefs.putInt("bat_pct_hw", bat_percent);
            }
            bat_mah = BAT_CAPACITY_MAH * (bat_percent / 100.0f);
            bat_charging = bat_auto_charging || bat_manual_charging;
        }
    }
    if (!bat_adc_detected) {
        bat_percent = constrain((int)floorf((bat_mah / BAT_CAPACITY_MAH) * 100.0f + 0.06f), 1, 100);
        bat_voltage = 3.30f + 0.90f * (bat_mah / BAT_CAPACITY_MAH);
        bat_v_fast = bat_voltage;
        bat_charging = bat_manual_charging;
    }
    for (int i = 0; i < 6; i++) bat_raw_ring[i] = bat_v_fast;
    bat_raw_ring_idx = 0;
    for (int i = 0; i < 30; i++) bat_volt_history[i] = bat_v_fast;
    bat_volt_hist_idx = 0;
    bat_volt_hist_full = true;
}

void battery_update_tick() {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    unsigned long now_ms = millis();
    float dt_sec = 1.0f;
    if (bat_last_calc_ms != 0) {
        unsigned long elapsed_ms = now_ms - bat_last_calc_ms;
        dt_sec = constrain(elapsed_ms / 1000.0f, 0.05f, 30.0f);
    }
    bat_last_calc_ms = now_ms;

    int eff_bri = power_save ? min(current_brightness, 60) : current_brightness;
    float screen_ma = is_aod ? 25.0f : (is_torch ? 115.0f : ((eff_bri / 255.0f) * 95.0f));
    float wifi_ma = (WiFi.status() == WL_CONNECTED) ? 55.0f : (wifi_enabled ? 20.0f : 0.0f);
    bat_current_ma = 65.0f + screen_ma + wifi_ma;

    uint32_t sp34 = 0, sp35 = 0;
    bat_last_mv34 = battery_read_pin_mv(BAT_ADC_PIN_34, &sp34);
    if (bat_mode == BAT_MODE_IO35 || bat_app_mode_lbl != NULL) {
        bat_last_mv35 = battery_read_pin_mv(BAT_ADC_PIN_35, &sp35);
    }

    bat_adc_detected = false;
    if (battery_using_adc()) {
        uint32_t mv = (bat_mode == BAT_MODE_IO34) ? bat_last_mv34 : bat_last_mv35;
        uint32_t sp = (bat_mode == BAT_MODE_IO34) ? sp34 : sp35;
        float v_raw = (mv / 1000.0f) * BAT_DIVIDER_RATIO;
        if (v_raw >= 2.55f && v_raw <= 4.65f && sp <= 240) {
            bat_adc_detected = true;
            float v_clamped = constrain(v_raw, 3.00f, 4.35f);
            if (bat_v_fast < 2.5f) bat_v_fast = v_clamped;
            else bat_v_fast = bat_v_fast * 0.55f + v_clamped * 0.45f;

            // 1) Детектор мгновенного скачка при подключении/отключении USB (~0.10..0.13V за 5 сек)
            float v_5s_ago = bat_raw_ring[bat_raw_ring_idx];
            bat_raw_ring[bat_raw_ring_idx] = bat_v_fast;
            bat_raw_ring_idx = (bat_raw_ring_idx + 1) % 6;
            float dv_5s = bat_v_fast - v_5s_ago;

            // 2) Медленный тренд за 30 секунд (на случай включения уже с кабелем)
            float v_30s_ago = bat_volt_history[bat_volt_hist_idx];
            bat_volt_history[bat_volt_hist_idx] = bat_v_fast;
            bat_volt_hist_idx = (bat_volt_hist_idx + 1) % 30;
            float dv_30s = bat_v_fast - v_30s_ago;

            if (!bat_auto_charging) {
                if (dv_5s >= 0.048f) {
                    bat_auto_charging = true;
                    bat_chg_ir_v = constrain(dv_5s, 0.075f, 0.165f);
                    bat_slew_ms = now_ms; // Фиксируем процент без скачка при втыкании кабеля!
                } else if (bat_v_fast >= 4.185f || dv_30s >= 0.022f) {
                    bat_auto_charging = true;
                    bat_slew_ms = now_ms;
                }
            } else {
                if (dv_5s <= -0.048f) {
                    bat_auto_charging = false;
                    bat_slew_ms = now_ms; // Фиксируем процент без провала при вынимании кабеля!
                } else if (bat_v_fast < 4.10f && dv_30s <= -0.028f) {
                    bat_auto_charging = false;
                    bat_slew_ms = now_ms;
                }
            }

            bat_charging = bat_auto_charging || bat_manual_charging;
            static bool prev_bat_charging = false;
            if (bat_charging && !prev_bat_charging && millis() > 5000UL) {
                speaker_play_charge();
            }
            prev_bat_charging = bat_charging;
            bat_voltage = bat_v_fast;

            // 3) Компенсация внутреннего сопротивления аккумулятора (IR drop/rise ~0.115V)
            float v_ocv = bat_v_fast;
            if (bat_charging) {
                float taper = constrain((4.21f - bat_v_fast) / 0.13f, 0.0f, 1.0f);
                v_ocv = bat_v_fast - (bat_chg_ir_v * taper);
            }
            int target_pct = lipo_voltage_to_percent(v_ocv);

            // 4) Плавный монотонный фильтр смартфона: никаких резких скачков +/-13%!
            // На зарядке процент может только плавно расти (не быстрее 1% в 35 сек),
            // без зарядки — только плавно снижаться (не быстрее 1% в 35 сек).
            if (bat_charging) {
                if (target_pct > bat_percent && (now_ms - bat_slew_ms >= 35000UL)) {
                    bat_percent++;
                    bat_slew_ms = now_ms;
                }
            } else {
                if (target_pct < bat_percent && (now_ms - bat_slew_ms >= 35000UL)) {
                    bat_percent--;
                    bat_slew_ms = now_ms;
                }
            }
            bat_percent = constrain(bat_percent, 1, 100);
            bat_mah = BAT_CAPACITY_MAH * (bat_percent / 100.0f);

            if (abs(bat_percent - bat_saved_hw_pct) >= 2 && (now_ms - bat_last_nvs_save_ms >= 30000UL)) {
                bat_saved_hw_pct = bat_percent;
                bat_last_nvs_save_ms = now_ms;
                prefs.putInt("bat_pct_hw", bat_percent);
                battery_save_nvs();
            }
        }
    }
    if (!bat_adc_detected) {
        // Нет физического делителя на GPIO 35 -> интегрируем реальное время dt_sec!
        if (bat_manual_charging) {
            bat_mah = fminf(BAT_CAPACITY_MAH, bat_mah + (450.0f * dt_sec / 3600.0f));
            bat_charging = true;
        } else {
            bat_mah = fmaxf(1.0f, bat_mah - (bat_current_ma * dt_sec / 3600.0f));
            bat_charging = false;
        }
        // 999.4 mAh -> 99% сразу после 0.6 mAh разряда, чтобы не висело долго на 100%!
        bat_percent = constrain((int)floorf((bat_mah / BAT_CAPACITY_MAH) * 100.0f + 0.06f), 1, 100);
        bat_voltage = 3.30f + 0.90f * (bat_mah / BAT_CAPACITY_MAH);

        if (now_ms - bat_last_nvs_save_ms >= 20000UL && fabsf(bat_mah - bat_saved_mah) >= 0.4f) {
            bat_last_nvs_save_ms = now_ms;
            battery_save_nvs();
        }
    }

    battery_sync_ui();
}

// --- ОБЩИЙ СТАТУС-БАР ---
lv_obj_t* create_status_bar(lv_obj_t *parent, bool has_shade, lv_obj_t **out_wifi_lbl, lv_obj_t **out_time_lbl = NULL,
                            lv_obj_t **out_bat_pct = NULL, lv_obj_t **out_bat_fill = NULL, lv_obj_t **out_bat_bolt = NULL) {
    lv_obj_t *topbar = lv_obj_create(parent);
    lv_obj_set_size(topbar, 240, 24);
    lv_obj_align(topbar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(topbar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(topbar, 0, 0);
    lv_obj_set_style_radius(topbar, 0, 0);
    lv_obj_set_style_pad_all(topbar, 0, 0);
    lv_obj_clear_flag(topbar, LV_OBJ_FLAG_SCROLLABLE);

    if (has_shade) {
        lv_obj_add_event_cb(topbar, [](lv_event_t *e) { toggle_quick_panel(); }, LV_EVENT_CLICKED, NULL);
    }

    lv_obj_t *wifi_lbl = lv_label_create(topbar);
    lv_label_set_text(wifi_lbl, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(wifi_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(wifi_lbl, lv_color_hex(0x71717A), 0);
    lv_obj_align(wifi_lbl, LV_ALIGN_LEFT_MID, 10, 1);
    if (out_wifi_lbl) *out_wifi_lbl = wifi_lbl;

    lv_obj_t *st_time = lv_label_create(topbar);
    lv_label_set_text(st_time, "21:36");
    lv_obj_set_style_text_font(st_time, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(st_time, lv_color_hex(0xE4E4E7), 0);
    lv_obj_align(st_time, LV_ALIGN_LEFT_MID, 30, 1);
    if (out_time_lbl) *out_time_lbl = st_time;

    if (has_shade) {
        lv_obj_t *grab = lv_obj_create(topbar);
        lv_obj_set_size(grab, 24, 3);
        lv_obj_align(grab, LV_ALIGN_CENTER, 0, 1);
        lv_obj_set_style_bg_color(grab, lv_color_hex(0x71717A), 0);
        lv_obj_set_style_border_width(grab, 0, 0);
        lv_obj_set_style_radius(grab, 2, 0);
    }

#ifndef ORBITAL_CYD_LITE
    lv_obj_t *bat_tip = lv_obj_create(topbar);
    lv_obj_set_size(bat_tip, 2, 5);
    lv_obj_align(bat_tip, LV_ALIGN_RIGHT_MID, -10, 1);
    lv_obj_set_style_bg_color(bat_tip, lv_color_hex(0xA1A1AA), 0);
    lv_obj_set_style_border_width(bat_tip, 0, 0);
    lv_obj_set_style_radius(bat_tip, 1, 0);
    lv_obj_clear_flag(bat_tip, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *bat_body = lv_obj_create(topbar);
    lv_obj_set_size(bat_body, 24, 12);
    lv_obj_align_to(bat_body, bat_tip, LV_ALIGN_OUT_LEFT_MID, -1, 0);
    lv_obj_set_style_bg_opa(bat_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(bat_body, lv_color_hex(0xA1A1AA), 0);
    lv_obj_set_style_border_width(bat_body, 1, 0);
    lv_obj_set_style_radius(bat_body, 3, 0);
    lv_obj_set_style_pad_all(bat_body, 0, 0);
    lv_obj_clear_flag(bat_body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *bat_fill = lv_obj_create(bat_body);
    lv_obj_set_size(bat_fill, 20, 8);
    lv_obj_align(bat_fill, LV_ALIGN_LEFT_MID, 1, 0);
    lv_obj_set_style_bg_color(bat_fill, lv_color_hex(0xE4E4E7), 0);
    lv_obj_set_style_border_width(bat_fill, 0, 0);
    lv_obj_set_style_radius(bat_fill, 1, 0);
    lv_obj_clear_flag(bat_fill, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *bolt = lv_label_create(bat_body);
    lv_label_set_text(bolt, LV_SYMBOL_CHARGE);
    lv_obj_set_style_text_font(bolt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bolt, lv_color_hex(0x09090B), 0);
    lv_obj_center(bolt);
    lv_obj_add_flag(bolt, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *bat_pct = lv_label_create(topbar);
    lv_label_set_text(bat_pct, "100%");
    lv_obj_set_width(bat_pct, 36);
    lv_obj_set_style_text_align(bat_pct, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(bat_pct, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bat_pct, lv_color_hex(0xE4E4E7), 0);
    lv_obj_align_to(bat_pct, bat_body, LV_ALIGN_OUT_LEFT_MID, -4, 0);

    if (out_bat_pct) *out_bat_pct = bat_pct;
    if (out_bat_fill) *out_bat_fill = bat_fill;
    if (out_bat_bolt) *out_bat_bolt = bolt;
#else
    if (out_bat_pct) *out_bat_pct = NULL;
    if (out_bat_fill) *out_bat_fill = NULL;
    if (out_bat_bolt) *out_bat_bolt = NULL;
#endif

    return topbar;
}

// --- НИЖНЯЯ ПАНЕЛЬ ДОМОЙ ---
void create_bottom_pill_bar(lv_obj_t *parent, lv_event_cb_t click_cb, lv_obj_t **out_bar, lv_obj_t **out_pill) {
    ThemePalette pal = get_theme_palette();

    lv_obj_t *nav_btn = lv_btn_create(parent);
    lv_obj_set_size(nav_btn, 240, 26);
    lv_obj_align(nav_btn, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(nav_btn, lv_color_hex(pal.bar_bg), 0);
    lv_obj_set_style_bg_color(nav_btn, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(nav_btn, 0, 0);
    lv_obj_set_style_radius(nav_btn, 0, 0);
    lv_obj_set_style_shadow_width(nav_btn, 0, 0);
    lv_obj_set_style_pad_all(nav_btn, 0, 0);
    lv_obj_add_event_cb(nav_btn, click_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *pill = lv_obj_create(nav_btn);
    lv_obj_set_size(pill, 58, 7);
    lv_obj_center(pill);
    lv_obj_set_style_bg_color(pill, lv_color_hex(pal.pill_fg), 0);
    lv_obj_set_style_border_width(pill, 0, 0);
    lv_obj_set_style_radius(pill, 4, 0);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE);

    if (out_bar) *out_bar = nav_btn;
    if (out_pill) *out_pill = pill;
}

// --- ХЕЛПЕР: Кнопка "Back" ---
lv_obj_t* create_back_header(lv_obj_t *parent, const char *title_text, lv_event_cb_t custom_back_cb = NULL) {
    UiSurfacePalette ui = get_ui_palette();

    lv_obj_t *back_btn = lv_btn_create(parent);
    lv_obj_set_size(back_btn, 76, 26);
    lv_obj_set_pos(back_btn, 8, 4);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(back_btn, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(back_btn, light_ui_mode ? 1 : 0, 0);
    lv_obj_set_style_radius(back_btn, 4, 0);
    lv_obj_set_style_shadow_width(back_btn, 0, 0);
    lv_obj_add_event_cb(back_btn, [](lv_event_t *e) { speaker_play_click(); }, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(back_btn, custom_back_cb ? custom_back_cb : [](lv_event_t *e) { load_settings_app(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, tr(TR_BACK));
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(back_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(back_lbl);

    if (title_text != NULL) {
        lv_obj_t *hdr = lv_label_create(parent);
        lv_label_set_text(hdr, title_text);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
        lv_obj_align(hdr, LV_ALIGN_TOP_RIGHT, -12, 8);
    }
    return back_btn;
}

// --- ХЕЛПЕР: Чистый заголовок главного экрана приложения (без кнопки Назад) ---
lv_obj_t* create_app_header(lv_obj_t *parent, const char *title_text) {
    UiSurfacePalette ui = get_ui_palette();
    if (title_text == NULL) return NULL;
    lv_obj_t *hdr = lv_label_create(parent);
    lv_label_set_text(hdr, title_text);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(hdr, 10, 6);
    return hdr;
}

// --- 1. ABOUT PHONE ---
static int about_logo_taps = 0;

void load_about_phone_app() {
    about_logo_taps = 0;
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();

    lv_obj_add_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(app_container, LV_DIR_VER);

    create_back_header(app_container, NULL, [](lv_event_t *e) { general_reset_confirm = false; load_general_app(); });

    lv_obj_t *dev_card = lv_obj_create(app_container);
    lv_obj_set_size(dev_card, 224, 44);
    lv_obj_set_pos(dev_card, 8, 34);
    lv_obj_set_style_bg_color(dev_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(dev_card, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(dev_card, 1, 0);
    lv_obj_set_style_radius(dev_card, 4, 0);
    lv_obj_set_style_pad_all(dev_card, 0, 0);
    lv_obj_clear_flag(dev_card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *phone_ico = lv_obj_create(dev_card);
    lv_obj_set_size(phone_ico, 18, 32);
    lv_obj_set_pos(phone_ico, 10, 5);
    lv_obj_set_style_bg_color(phone_ico, lv_color_hex(ui.bar_bg), 0);
    lv_obj_set_style_border_color(phone_ico, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_style_border_width(phone_ico, 1, 0);
    lv_obj_set_style_radius(phone_ico, 2, 0);

    lv_obj_t *dev_title = lv_label_create(dev_card);
#ifdef ORBITAL_CYD_LITE
    lv_label_set_text(dev_title, "ESP32 CYD Edition");
#else
    lv_label_set_text(dev_title, "LymoPhone PROTO-1");
#endif
    lv_obj_set_style_text_font(dev_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(dev_title, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(dev_title, 38, 6);

    lv_obj_t *dev_sub = lv_label_create(dev_card);
    lv_label_set_text(dev_sub, "Project Armagedon");
    lv_obj_set_style_text_font(dev_sub, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dev_sub, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(dev_sub, 38, 23);

    lv_obj_t *about_hdr = lv_label_create(app_container);
    lv_label_set_text(about_hdr, tr(TR_ABOUT_PHONE));
    lv_obj_set_style_text_font(about_hdr, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(about_hdr, lv_color_hex(ui.text_main), 0);
    lv_obj_align(about_hdr, LV_ALIGN_TOP_MID, 0, 82);

    auto make_spec_card = [&](int y, const char *line1, const char *line2, const char *sym, uint32_t sym_col) {
        lv_obj_t *c = lv_obj_create(app_container);
        lv_obj_set_size(c, 224, 38);
        lv_obj_set_pos(c, 8, y);
        lv_obj_set_style_bg_color(c, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(c, lv_color_hex(ui.border_col), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_radius(c, 3, 0);
        lv_obj_set_style_pad_all(c, 0, 0);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *l1 = lv_label_create(c);
        lv_label_set_text(l1, line1);
        lv_obj_set_style_text_font(l1, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l1, lv_color_hex(ui.text_main), 0);
        lv_obj_set_pos(l1, 8, 5);

        lv_obj_t *l2 = lv_label_create(c);
        lv_label_set_text(l2, line2);
        lv_obj_set_style_text_font(l2, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l2, lv_color_hex(ui.text_sub), 0);
        lv_obj_set_pos(l2, 8, 20);

        lv_obj_t *ic = lv_label_create(c);
        lv_label_set_text(ic, sym);
        lv_obj_set_style_text_font(ic, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(ic, lv_color_hex(sym_col), 0);
        lv_obj_align(ic, LV_ALIGN_RIGHT_MID, -12, 0);
    };

    make_spec_card(108, "Processor: ESP32",      "Dual-Core 240MHz", LV_SYMBOL_CHARGE,       0xD97706);
    make_spec_card(150, "Screen: TFT ILI9341",  "2.8\" 240x320",    LV_SYMBOL_IMAGE,        ui.text_main);
    make_spec_card(192, "Memory: 520KB SRAM",   "4MB SPI Flash",    LV_SYMBOL_SD_CARD,      ui.text_main);
    make_spec_card(234, "Board: ESP32-2432S028","1000 mAh LiPo + USB-C", LV_SYMBOL_BATTERY_FULL, ui.text_sub);

    lv_obj_t *ver_card = lv_obj_create(app_container);
    lv_obj_set_size(ver_card, 224, 76);
    lv_obj_set_pos(ver_card, 8, 276);
    lv_obj_set_style_bg_color(ver_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(ver_card, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(ver_card, 1, 0);
    lv_obj_set_style_radius(ver_card, 3, 0);
    lv_obj_set_style_pad_all(ver_card, 0, 0);
    lv_obj_clear_flag(ver_card, LV_OBJ_FLAG_SCROLLABLE);

    draw_orbital_os_logo(ver_card, 4, 2, false);

    // Пасхалка: 5 нажатий на логотип OrbitalOS
    lv_obj_t *logo_hit = lv_obj_create(ver_card);
    lv_obj_set_size(logo_hit, 68, 62);
    lv_obj_set_pos(logo_hit, 2, 0);
    lv_obj_set_style_bg_opa(logo_hit, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(logo_hit, 0, 0);
    lv_obj_add_flag(logo_hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(logo_hit, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(logo_hit, [](lv_event_t *e) {
        about_logo_taps++;
        if (about_logo_taps >= 5) {
            about_logo_taps = 0;
            String secret = String(tr(TR_SECRET_MSG));
            push_lymo_incoming(secret);
            show_lymo_toast_banner(secret);
        }
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *os_logo = lv_label_create(ver_card);
    lv_label_set_text(os_logo, "OrbitalOS");
    lv_obj_set_style_text_font(os_logo, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(os_logo, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(os_logo, 8, 56);

    lv_obj_t *v1 = lv_label_create(ver_card);
    lv_label_set_text(v1, "OrbitalOS Version:\n2.0 (RELEASE)");
    lv_obj_set_style_text_font(v1, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(v1, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(v1, 78, 7);

    lv_obj_t *v2 = lv_label_create(ver_card);
    lv_label_set_text(v2, "UI & Kernel:\nLVGL 8.3 / FreeRTOS");
    lv_obj_set_style_text_font(v2, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(v2, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(v2, 78, 38);
}

// --- 2. WI-FI ---
static lv_obj_t *wifi_pwd_ta;

int find_saved_wifi_idx(const String &ssid) {
    for (int i = 0; i < saved_wifi_count; i++) {
        if (saved_ssids[i] == ssid) return i;
    }
    return -1;
}

void save_saved_wifi_table_nvs() {
    prefs.putInt("wf_cnt", saved_wifi_count);
    for (int i = 0; i < saved_wifi_count; i++) {
        char ks[12], kp[12];
        snprintf(ks, sizeof(ks), "wf_s%d", i);
        snprintf(kp, sizeof(kp), "wf_p%d", i);
        prefs.putString(ks, saved_ssids[i]);
        prefs.putString(kp, saved_passes[i]);
    }
}

void load_saved_wifi_nvs() {
    int raw_cnt = prefs.getInt("wf_cnt", 0);
    if (raw_cnt < 0) raw_cnt = 0;
    if (raw_cnt > MAX_SAVED_WIFI) raw_cnt = MAX_SAVED_WIFI;
    saved_wifi_count = 0;
    for (int i = 0; i < raw_cnt; i++) {
        char ks[12], kp[12];
        snprintf(ks, sizeof(ks), "wf_s%d", i);
        snprintf(kp, sizeof(kp), "wf_p%d", i);
        String s = prefs.getString(ks, "");
        String p = prefs.getString(kp, "");
        s.trim();
        if (s.length() > 0 && find_saved_wifi_idx(s) < 0) {
            saved_ssids[saved_wifi_count]  = s;
            saved_passes[saved_wifi_count] = p;
            saved_wifi_count++;
        }
    }
    // Миграция старой единственной сети, если список пуст
    if (saved_wifi_count == 0 && saved_ssid.length() > 0) {
        saved_ssids[0] = saved_ssid;
        saved_passes[0] = saved_pass;
        saved_wifi_count = 1;
        save_saved_wifi_table_nvs();
    }
}

void save_wifi_network_nvs(const String &ssid_in, const String &pass_in) {
    // Локальные копии, чтобы сдвиг массива не затирал ссылки!
    String ssid = ssid_in;
    String pass = pass_in;
    ssid.trim();
    if (ssid.length() == 0) return;
    int idx = find_saved_wifi_idx(ssid);
    if (idx >= 0) {
        for (int i = idx; i > 0; i--) {
            saved_ssids[i] = saved_ssids[i - 1];
            saved_passes[i] = saved_passes[i - 1];
        }
        saved_ssids[0] = ssid;
        saved_passes[0] = pass;
    } else {
        int lim = min(saved_wifi_count, MAX_SAVED_WIFI - 1);
        for (int i = lim; i > 0; i--) {
            saved_ssids[i] = saved_ssids[i - 1];
            saved_passes[i] = saved_passes[i - 1];
        }
        saved_ssids[0] = ssid;
        saved_passes[0] = pass;
        if (saved_wifi_count < MAX_SAVED_WIFI) saved_wifi_count++;
    }
    saved_ssid = ssid;
    saved_pass = pass;
    prefs.putString("ssid", saved_ssid);
    prefs.putString("pass", saved_pass);
    save_saved_wifi_table_nvs();
}

void delete_saved_wifi_nvs(int idx) {
    if (idx < 0 || idx >= saved_wifi_count) return;
    for (int i = idx; i < saved_wifi_count - 1; i++) {
        saved_ssids[i] = saved_ssids[i + 1];
        saved_passes[i] = saved_passes[i + 1];
    }
    saved_wifi_count--;
    if (saved_wifi_count > 0) {
        saved_ssid = saved_ssids[0];
        saved_pass = saved_passes[0];
    } else {
        saved_ssid = "";
        saved_pass = "";
    }
    prefs.putString("ssid", saved_ssid);
    prefs.putString("pass", saved_pass);
    save_saved_wifi_table_nvs();
}

void connect_to_wifi_now(const String &ssid_in, const String &pass_in) {
    String ssid = ssid_in;
    String pass = pass_in;
    save_wifi_network_nvs(ssid, pass);
    wifi_enabled = true;
    prefs.putBool("wifi_on", true);

    ntp_synced = false;
    weather_fetched_once = false;
    if (WiFi.getMode() == WIFI_OFF) {
        WiFi.mode(WIFI_STA);
        delay(40);
    }
    WiFi.disconnect(false);
    WiFi.begin(ssid.c_str(), pass.c_str());

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 4500) {
        lv_timer_handler();
        delay(20);
    }
    if (WiFi.status() == WL_CONNECTED) {
        configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");
        time_synced = true;
        ntp_synced = true;
        if (weather_auto_mode) fetch_wifi_location_weather();
    }
    update_wifi_status_icons();
}

void load_saved_wifi_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, tr(TR_SAVED_NETS), [](lv_event_t *e) { load_wifi_app(); });

    lv_obj_t *list = lv_obj_create(app_container);
    lv_obj_set_size(list, 224, 226);
    lv_obj_set_pos(list, 8, 36);
    lv_obj_set_style_bg_color(list, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 10, 0);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_style_pad_row(list, 5, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

    if (saved_wifi_count == 0) {
        lv_obj_t *empty = lv_label_create(list);
        lv_label_set_text(empty, (current_lang == LANG_RU) ? "Нет сохраненных сетей." :
                                 (current_lang == LANG_UK) ? "Немає збережених мереж." :
                                 (current_lang == LANG_DE) ? "Keine gespeicherten Netze." : "No saved networks yet.");
        lv_obj_set_style_text_font(empty, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(empty, lv_color_hex(ui.text_sub), 0);
        return;
    }

    for (int i = 0; i < saved_wifi_count; i++) {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_size(row, 210, 44);
        lv_obj_set_style_bg_color(row, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_pad_all(row, 4, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *conn_btn = lv_btn_create(row);
        lv_obj_set_size(conn_btn, 174, 36);
        lv_obj_align(conn_btn, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_bg_opa(conn_btn, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(conn_btn, 0, 0);
        lv_obj_set_style_pad_all(conn_btn, 2, 0);
        lv_obj_add_event_cb(conn_btn, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx >= 0 && idx < saved_wifi_count) {
                connect_to_wifi_now(saved_ssids[idx], saved_passes[idx]);
                load_wifi_app();
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        bool is_cur = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == saved_ssids[i]);
        lv_obj_t *sl = lv_label_create(conn_btn);
        lv_label_set_text_fmt(sl, LV_SYMBOL_WIFI " %s", saved_ssids[i].c_str());
        lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT);
        lv_obj_set_width(sl, 168);
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sl, lv_color_hex(is_cur ? 0x16A34A : ui.text_main), 0);
        lv_obj_set_pos(sl, 0, 0);

        lv_obj_t *pl = lv_label_create(conn_btn);
        if (saved_passes[i].length() > 0) {
            lv_label_set_text_fmt(pl, "Pass: %s", saved_passes[i].c_str());
        } else {
            lv_label_set_text(pl, "Pass: (open)");
        }
        lv_label_set_long_mode(pl, LV_LABEL_LONG_DOT);
        lv_obj_set_width(pl, 168);
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(ui.text_sub), 0);
        lv_obj_set_pos(pl, 0, 16);

        lv_obj_t *del_b = lv_btn_create(row);
        lv_obj_set_size(del_b, 26, 30);
        lv_obj_align(del_b, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_style_bg_color(del_b, lv_color_hex(0xB91C1C), 0);
        lv_obj_set_style_radius(del_b, 6, 0);
        lv_obj_set_style_shadow_width(del_b, 0, 0);
        lv_obj_set_style_pad_all(del_b, 0, 0);
        lv_obj_add_event_cb(del_b, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            delete_saved_wifi_nvs(idx);
            load_saved_wifi_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *dl = lv_label_create(del_b);
        lv_label_set_text(dl, "X");
        lv_obj_set_style_text_font(dl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(dl);
    }
}

void populate_wifi_list(int n) {
    if (!wifi_list_box) return;
    lv_obj_clean(wifi_list_box);
    UiSurfacePalette ui = get_ui_palette();

    if (n <= 0) {
        lv_obj_t *none_lbl = lv_label_create(wifi_list_box);
        lv_label_set_text(none_lbl, "No 2.4GHz networks found.\nCheck router (2.4GHz only)\nor tap Rescan.");
        lv_obj_set_style_text_font(none_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(none_lbl, lv_color_hex(0xDC2626), 0);
        return;
    }

    auto add_ap_btn = [&](const String &ssid, int rssi, int saved_idx) {
        lv_obj_t *net_btn = lv_btn_create(wifi_list_box);
        lv_obj_set_size(net_btn, 206, 28);
        lv_obj_set_style_bg_color(net_btn, lv_color_hex(saved_idx >= 0 ? (light_ui_mode ? 0xDBEAFE : 0x1E3A5F) : ui.btn_bg), 0);
        lv_obj_set_style_radius(net_btn, 8, 0);
        lv_obj_set_style_shadow_width(net_btn, 0, 0);

        char *ssid_copy = strdup(ssid.c_str());
        if (saved_idx >= 0) {
            lv_obj_add_event_cb(net_btn, [](lv_event_t *e) {
                char *s = (char *)lv_event_get_user_data(e);
                int si = find_saved_wifi_idx(String(s));
                if (si >= 0) {
                    connect_to_wifi_now(saved_ssids[si], saved_passes[si]);
                    load_wifi_app();
                } else {
                    load_wifi_password_screen(s);
                }
            }, LV_EVENT_CLICKED, ssid_copy);
        } else {
            lv_obj_add_event_cb(net_btn, [](lv_event_t *e) {
                char *s = (char *)lv_event_get_user_data(e);
                load_wifi_password_screen(s);
            }, LV_EVENT_CLICKED, ssid_copy);
        }
        lv_obj_add_event_cb(net_btn, [](lv_event_t *e) {
            free(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ssid_copy);

        lv_obj_t *nl = lv_label_create(net_btn);
        bool is_cur = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid);
        if (saved_idx >= 0) {
            lv_label_set_text_fmt(nl, LV_SYMBOL_OK " %s (%d)", ssid.c_str(), rssi);
        } else {
            lv_label_set_text_fmt(nl, LV_SYMBOL_WIFI " %s (%d)", ssid.c_str(), rssi);
        }
        lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
        lv_obj_set_width(nl, 190);
        lv_obj_set_style_text_font(nl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(nl, is_cur ? lv_color_hex(0x16A34A) : lv_color_hex(ui.text_main), 0);
        lv_obj_align(nl, LV_ALIGN_LEFT_MID, 0, 0);
    };

    int added = 0;
    String shown_ssids[12];
    int shown_cnt = 0;
    auto already_shown = [&](const String &s) -> bool {
        for (int k = 0; k < shown_cnt; k++) if (shown_ssids[k] == s) return true;
        return false;
    };

    // 1) Сначала показываем сохранённые сети, которые сейчас раздаются рядом
    bool showed_saved_hdr = false;
    for (int i = 0; i < n && added < 8; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0 || already_shown(ssid)) continue;
        int si = find_saved_wifi_idx(ssid);
        if (si >= 0) {
            if (!showed_saved_hdr) {
                lv_obj_t *sh = lv_label_create(wifi_list_box);
                lv_label_set_text(sh, (current_lang == LANG_RU) ? "Сохраненные (рядом):" :
                                      (current_lang == LANG_UK) ? "Збережені (поруч):" :
                                      (current_lang == LANG_DE) ? "Gespeichert (aktiv):" : "Saved (Available):");
                lv_obj_set_style_text_font(sh, &lv_font_montserrat_12, 0);
                lv_obj_set_style_text_color(sh, lv_color_hex(0x2563EB), 0);
                showed_saved_hdr = true;
            }
            if (shown_cnt < 12) shown_ssids[shown_cnt++] = ssid;
            add_ap_btn(ssid, WiFi.RSSI(i), si);
            added++;
        }
    }

    // 2) Затем все остальные найденные точки доступа
    bool showed_other_hdr = false;
    for (int i = 0; i < n && added < 10; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0 || already_shown(ssid)) continue;
        if (find_saved_wifi_idx(ssid) >= 0) continue;
        if (showed_saved_hdr && !showed_other_hdr) {
            lv_obj_t *oh = lv_label_create(wifi_list_box);
            lv_label_set_text(oh, (current_lang == LANG_RU) ? "Другие сети:" :
                                  (current_lang == LANG_UK) ? "Інші мережі:" :
                                  (current_lang == LANG_DE) ? "Andere Netze:" : "Other Networks:");
            lv_obj_set_style_text_font(oh, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(oh, lv_color_hex(ui.text_sub), 0);
            showed_other_hdr = true;
        }
        if (shown_cnt < 12) shown_ssids[shown_cnt++] = ssid;
        add_ap_btn(ssid, WiFi.RSSI(i), -1);
        added++;
    }

    if (added == 0) {
        lv_obj_t *none_lbl = lv_label_create(wifi_list_box);
        lv_label_set_text(none_lbl, "Only hidden APs found.");
        lv_obj_set_style_text_font(none_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(none_lbl, lv_color_hex(ui.text_sub), 0);
    }
}

void run_wifi_scan_now() {
    if (!wifi_enabled || !wifi_list_box) return;
    UiSurfacePalette ui = get_ui_palette();

    lv_obj_clean(wifi_list_box);
    lv_obj_t *sl = lv_label_create(wifi_list_box);
    lv_label_set_text(sl, "Scanning 2.4GHz...");
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(ui.text_sub), 0);
    lv_timer_handler();

    WiFi.scanDelete();
    if (WiFi.getMode() == WIFI_OFF) {
        WiFi.mode(WIFI_STA);
        delay(50);
    }
    WiFi.disconnect(false);
    delay(50);

    int n = WiFi.scanNetworks(false, false, false, 250);
    if (n <= 0) {
        delay(100);
        n = WiFi.scanNetworks(false, true, false, 300);
    }

    populate_wifi_list(n);
}

void load_wifi_password_screen(const char *ssid) {
    selected_ssid = String(ssid);
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, "Connect", [](lv_event_t *e) { load_wifi_app(); });

    lv_obj_t *lbl = lv_label_create(app_container);
    lv_label_set_text_fmt(lbl, "Wi-Fi: %s", selected_ssid.c_str());
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(lbl, 10, 34);

    wifi_pwd_ta = lv_textarea_create(app_container);
    lv_obj_set_size(wifi_pwd_ta, 224, 34);
    lv_obj_set_pos(wifi_pwd_ta, 8, 52);
    lv_textarea_set_one_line(wifi_pwd_ta, true);
    lv_textarea_set_placeholder_text(wifi_pwd_ta, "Enter password...");
    int si = find_saved_wifi_idx(selected_ssid);
    if (si >= 0 && saved_passes[si].length() > 0) {
        lv_textarea_set_text(wifi_pwd_ta, saved_passes[si].c_str());
    } else if (selected_ssid == saved_ssid && saved_pass.length() > 0) {
        lv_textarea_set_text(wifi_pwd_ta, saved_pass.c_str());
    }
    lv_obj_set_style_bg_color(wifi_pwd_ta, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_text_color(wifi_pwd_ta, lv_color_hex(ui.text_main), 0);
    lv_obj_set_style_border_color(wifi_pwd_ta, lv_color_hex(ui.border_col), 0);

    lv_obj_t *kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 175);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, wifi_pwd_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        const char *pwd = lv_textarea_get_text(wifi_pwd_ta);
        connect_to_wifi_now(selected_ssid, String(pwd));
        load_wifi_app();
    }, LV_EVENT_READY, NULL);
}

void load_wifi_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    create_back_header(app_container, tr(TR_WIFI));

    lv_obj_t *card = lv_obj_create(app_container);
    lv_obj_set_size(card, 224, 38);
    lv_obj_set_pos(card, 8, 34);
    lv_obj_set_style_bg_color(card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl = lv_label_create(card);
    if (WiFi.status() == WL_CONNECTED) {
        lv_label_set_text_fmt(lbl, "Connected: %s", WiFi.SSID().c_str());
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x16A34A), 0);
    } else if (wifi_enabled && saved_ssid.length() > 0) {
        lv_label_set_text_fmt(lbl, "Saved: %s", saved_ssid.c_str());
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xD97706), 0);
    } else {
        lv_label_set_text(lbl, "Wi-Fi Radio");
        lv_obj_set_style_text_color(lbl, lv_color_hex(ui.text_main), 0);
    }
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl, 145);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *sw = lv_switch_create(card);
    if (wifi_enabled) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sw, [](lv_event_t *e) {
        wifi_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        prefs.putBool("wifi_on", wifi_enabled);
        if (!wifi_enabled) {
            WiFi.scanDelete();
            WiFi.disconnect(true);
            WiFi.mode(WIFI_OFF);
        } else {
            ntp_synced = false;
            WiFi.mode(WIFI_STA);
            WiFi.setSleep(false);
            if (saved_ssid.length() > 0) {
                WiFi.begin(saved_ssid.c_str(), saved_pass.c_str());
            }
        }
        update_wifi_status_icons();
        load_wifi_app();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    // Отдельный раздел сохранённых сетей + кнопка Rescan
    lv_obj_t *saved_btn = lv_btn_create(app_container);
    lv_obj_set_size(saved_btn, 110, 24);
    lv_obj_set_pos(saved_btn, 8, 76);
    lv_obj_set_style_bg_color(saved_btn, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(saved_btn, 6, 0);
    lv_obj_set_style_shadow_width(saved_btn, 0, 0);
    lv_obj_add_event_cb(saved_btn, [](lv_event_t *e) {
        load_saved_wifi_app();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *svl = lv_label_create(saved_btn);
    lv_label_set_text_fmt(svl, LV_SYMBOL_LIST " %s (%d)", tr(TR_SAVED_NETS), saved_wifi_count);
    lv_obj_set_style_text_font(svl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(svl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(svl);

    lv_obj_t *rescan_btn = lv_btn_create(app_container);
    lv_obj_set_size(rescan_btn, 110, 24);
    lv_obj_set_pos(rescan_btn, 122, 76);
    lv_obj_set_style_bg_color(rescan_btn, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_radius(rescan_btn, 6, 0);
    lv_obj_set_style_shadow_width(rescan_btn, 0, 0);
    lv_obj_add_event_cb(rescan_btn, [](lv_event_t *e) {
        if (wifi_enabled) {
            run_wifi_scan_now();
        }
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *rsl = lv_label_create(rescan_btn);
    lv_label_set_text_fmt(rsl, LV_SYMBOL_REFRESH " %s", tr(TR_RESCAN));
    lv_obj_set_style_text_font(rsl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rsl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(rsl);

    wifi_list_box = lv_obj_create(app_container);
    lv_obj_set_size(wifi_list_box, 224, 160);
    lv_obj_set_pos(wifi_list_box, 8, 104);
    lv_obj_set_style_bg_color(wifi_list_box, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(wifi_list_box, 0, 0);
    lv_obj_set_style_radius(wifi_list_box, 12, 0);
    lv_obj_set_style_pad_all(wifi_list_box, 6, 0);
    lv_obj_set_style_pad_row(wifi_list_box, 4, 0);
    lv_obj_set_flex_flow(wifi_list_box, LV_FLEX_FLOW_COLUMN);

    if (!wifi_enabled) {
        lv_obj_t *off_lbl = lv_label_create(wifi_list_box);
        lv_label_set_text(off_lbl, "Wi-Fi is turned off.");
        lv_obj_set_style_text_color(off_lbl, lv_color_hex(ui.text_sub), 0);
    } else {
        int cached = WiFi.scanComplete();
        if (cached > 0) {
            populate_wifi_list(cached);
        } else {
            run_wifi_scan_now();
        }
    }
}

// --- 3. DISPLAY ---
void load_display_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();

    lv_obj_add_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(app_container, LV_DIR_VER);
    create_back_header(app_container, tr(TR_DISPLAY));

    lv_obj_t *bcard = lv_obj_create(app_container);
    lv_obj_set_size(bcard, 224, 62);
    lv_obj_set_pos(bcard, 8, 34);
    lv_obj_set_style_bg_color(bcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(bcard, 0, 0);
    lv_obj_set_style_radius(bcard, 10, 0);
    lv_obj_set_style_pad_all(bcard, 8, 0);
    lv_obj_clear_flag(bcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *sun_ico = lv_obj_create(bcard);
    lv_obj_set_size(sun_ico, 16, 16);
    lv_obj_align(sun_ico, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_opa(sun_ico, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sun_ico, 0, 0);
    lv_obj_set_style_pad_all(sun_ico, 0, 0);
    lv_obj_clear_flag(sun_ico, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *sun_core = lv_obj_create(sun_ico);
    lv_obj_set_size(sun_core, 8, 8);
    lv_obj_center(sun_core);
    lv_obj_set_style_bg_color(sun_core, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_border_width(sun_core, 0, 0);
    lv_obj_set_style_radius(sun_core, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(sun_core, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    auto add_ray = [&](int rx, int ry, int rw, int rh) {
        lv_obj_t *r = lv_obj_create(sun_ico);
        lv_obj_set_size(r, rw, rh);
        lv_obj_set_pos(r, rx, ry);
        lv_obj_set_style_bg_color(r, lv_color_hex(0xFACC15), 0);
        lv_obj_set_style_border_width(r, 0, 0);
        lv_obj_set_style_radius(r, 1, 0);
        lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    };
    add_ray(7, 0, 2, 3);
    add_ray(7, 13, 2, 3);
    add_ray(0, 7, 3, 2);
    add_ray(13, 7, 3, 2);

    lv_obj_t *blbl = lv_label_create(bcard);
    lv_label_set_text(blbl, tr(TR_BRIGHTNESS));
    lv_obj_set_style_text_font(blbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(blbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(blbl, LV_ALIGN_TOP_LEFT, 20, 1);

    lv_obj_t *slider = lv_slider_create(bcard);
    lv_obj_set_width(slider, 204);
    lv_slider_set_range(slider, 15, 255);
    lv_slider_set_value(slider, current_brightness, LV_ANIM_OFF);
    lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_add_event_cb(slider, [](lv_event_t *e) {
        current_brightness = lv_slider_get_value(lv_event_get_target(e));
        tft.setBrightness(current_brightness);
        prefs.putInt("bright", current_brightness);
    }, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *tcard = lv_obj_create(app_container);
    lv_obj_set_size(tcard, 224, 40);
    lv_obj_set_pos(tcard, 8, 102);
    lv_obj_set_style_bg_color(tcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(tcard, 0, 0);
    lv_obj_set_style_radius(tcard, 10, 0);
    lv_obj_set_style_pad_left(tcard, 8, 0);
    lv_obj_set_style_pad_right(tcard, 8, 0);
    lv_obj_clear_flag(tcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *tlbl = lv_label_create(tcard);
    lv_label_set_text(tlbl, light_ui_mode ? tr(TR_UI_LIGHT) : tr(TR_UI_DARK));
    lv_obj_set_style_text_font(tlbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(tlbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(tlbl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *tsw = lv_switch_create(tcard);
    if (light_ui_mode) lv_obj_add_state(tsw, LV_STATE_CHECKED);
    lv_obj_align(tsw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(tsw, [](lv_event_t *e) {
        light_ui_mode = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        prefs.putBool("light_ui", light_ui_mode);
        update_wifi_status_icons();
        load_display_app();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *icard = lv_obj_create(app_container);
    lv_obj_set_size(icard, 224, 62);
    lv_obj_set_pos(icard, 8, 148);
    lv_obj_set_style_bg_color(icard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(icard, 0, 0);
    lv_obj_set_style_radius(icard, 10, 0);
    lv_obj_set_style_pad_all(icard, 6, 0);
    lv_obj_clear_flag(icard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *ilbl = lv_label_create(icard);
    lv_label_set_text(ilbl, tr(TR_ICON_STYLE));
    lv_obj_set_style_text_font(ilbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ilbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(ilbl, LV_ALIGN_TOP_LEFT, 2, 0);

    const char *modes[3] = {tr(TR_ICON_DARK), tr(TR_ICON_SOFT), tr(TR_ICON_WALL)};
    for (int m = 0; m < 3; m++) {
        lv_obj_t *mb = lv_btn_create(icard);
        lv_obj_set_size(mb, 66, 26);
        lv_obj_set_pos(mb, 2 + m * 71, 22);
        lv_obj_set_style_bg_color(mb, lv_color_hex(icon_style_mode == m ? 0x2563EB : ui.btn_bg), 0);
        lv_obj_set_style_radius(mb, 6, 0);
        lv_obj_set_style_shadow_width(mb, 0, 0);
        lv_obj_add_event_cb(mb, [](lv_event_t *e) {
            icon_style_mode = (int)(intptr_t)lv_event_get_user_data(e);
            prefs.putInt("icon_mode", icon_style_mode);
            load_display_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)m);

        lv_obj_t *ml = lv_label_create(mb);
        lv_label_set_text(ml, modes[m]);
        lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ml, lv_color_hex(icon_style_mode == m ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(ml);
    }

    lv_obj_t *acard = lv_obj_create(app_container);
    lv_obj_set_size(acard, 224, 68);
    lv_obj_set_pos(acard, 8, 214);
    lv_obj_set_style_bg_color(acard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(acard, 0, 0);
    lv_obj_set_style_radius(acard, 10, 0);
    lv_obj_set_style_pad_all(acard, 6, 0);
    lv_obj_clear_flag(acard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *auto_lbl = lv_label_create(acard);
    lv_label_set_text(auto_lbl, tr(TR_AUTO_AOD));
    lv_obj_set_style_text_font(auto_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(auto_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(auto_lbl, LV_ALIGN_TOP_LEFT, 4, 3);

    lv_obj_t *auto_sw = lv_switch_create(acard);
    lv_obj_set_size(auto_sw, 40, 20);
    if (aod_auto_enabled || power_save) lv_obj_add_state(auto_sw, LV_STATE_CHECKED);
    lv_obj_align(auto_sw, LV_ALIGN_TOP_RIGHT, -2, 1);
    lv_obj_add_event_cb(auto_sw, [](lv_event_t *e) {
        aod_auto_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        prefs.putBool("aod_auto", aod_auto_enabled);
        last_activity_ms = millis();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *t_minus = lv_btn_create(acard);
    lv_obj_set_size(t_minus, 56, 24);
    lv_obj_set_pos(t_minus, 4, 30);
    lv_obj_set_style_bg_color(t_minus, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_radius(t_minus, 6, 0);
    lv_obj_set_style_shadow_width(t_minus, 0, 0);
    lv_obj_add_event_cb(t_minus, [](lv_event_t *e) {
        aod_idle_sec = max(10, aod_idle_sec - 10);
        prefs.putInt("aod_sec", aod_idle_sec);
        last_activity_ms = millis();
        load_display_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *tml = lv_label_create(t_minus);
    lv_label_set_text(tml, "-10s");
    lv_obj_set_style_text_font(tml, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(tml, lv_color_hex(ui.text_main), 0);
    lv_obj_center(tml);

    lv_obj_t *t_val_lbl = lv_label_create(acard);
    lv_label_set_text_fmt(t_val_lbl, "%ds", aod_idle_sec);
    lv_obj_set_style_text_font(t_val_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t_val_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(t_val_lbl, 86, 33);

    lv_obj_t *t_plus = lv_btn_create(acard);
    lv_obj_set_size(t_plus, 56, 24);
    lv_obj_set_pos(t_plus, 152, 30);
    lv_obj_set_style_bg_color(t_plus, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_radius(t_plus, 6, 0);
    lv_obj_set_style_shadow_width(t_plus, 0, 0);
    lv_obj_add_event_cb(t_plus, [](lv_event_t *e) {
        aod_idle_sec = min(180, aod_idle_sec + 10);
        prefs.putInt("aod_sec", aod_idle_sec);
        last_activity_ms = millis();
        load_display_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *tpl = lv_label_create(t_plus);
    lv_label_set_text(tpl, "+10s");
    lv_obj_set_style_text_font(tpl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(tpl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(tpl);

    lv_obj_t *aod_card = lv_btn_create(app_container);
    lv_obj_set_size(aod_card, 224, 30);
    lv_obj_set_pos(aod_card, 8, 286);
    lv_obj_set_style_bg_color(aod_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_radius(aod_card, 10, 0);
    lv_obj_set_style_shadow_width(aod_card, 0, 0);
    lv_obj_add_event_cb(aod_card, [](lv_event_t *e) { enter_aod(); }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *albl = lv_label_create(aod_card);
    lv_label_set_text(albl, tr(TR_AOD_FULL));
    lv_obj_set_style_text_font(albl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(albl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(albl);

    lv_obj_t *rev_btn = lv_btn_create(app_container);
    lv_obj_set_size(rev_btn, 224, 34);
    lv_obj_set_pos(rev_btn, 8, 322);
    lv_obj_set_style_bg_color(rev_btn, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(rev_btn, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(rev_btn, 1, 0);
    lv_obj_set_style_radius(rev_btn, 10, 0);
    lv_obj_set_style_shadow_width(rev_btn, 0, 0);
    lv_obj_add_event_cb(rev_btn, [](lv_event_t *e) {
        switch_cyd_profile_and_reboot((cyd_disp_profile + 1) % 5);
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *rlbl = lv_label_create(rev_btn);
    lv_label_set_text_fmt(rlbl, "Panel: %s", cyd_profile_name(cyd_disp_profile));
    lv_obj_set_style_text_font(rlbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rlbl, lv_color_hex(0x38BDF8), 0);
    lv_obj_center(rlbl);
}

// --- 3B. SOUND DRIVER (GPIO 26 DAC2 -> CYD P4/SPEAK SC8002B AMP) ---
static const int8_t SND_SINE_LUT[64] = {
       0,   12,   25,   37,   49,   60,   71,   81,   90,   98,  106,  112,  117,  122,  125,  126,
     127,  126,  125,  122,  117,  112,  106,   98,   90,   81,   71,   60,   49,   37,   25,   12,
       0,  -12,  -25,  -37,  -49,  -60,  -71,  -81,  -90,  -98, -106, -112, -117, -122, -125, -126,
    -127, -126, -125, -122, -117, -112, -106,  -98,  -90,  -81,  -71,  -60,  -49,  -37,  -25,  -12
};

static void speaker_amp_on() {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    dacWrite(SPEAKER_DAC_PIN, 128);
    pinMode(SPEAKER_EN_PIN, OUTPUT);
    digitalWrite(SPEAKER_EN_PIN, LOW);
    delay(15);
}

static void speaker_silence() {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    dacWrite(SPEAKER_DAC_PIN, 128);
    pinMode(SPEAKER_EN_PIN, OUTPUT);
    digitalWrite(SPEAKER_EN_PIN, HIGH);
}

static void speaker_play_tone(int freq_hz, int dur_ms, bool force, bool manage_amp) {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    if ((!sound_enabled && !force) || sound_volume <= 0 || freq_hz < 80 || dur_ms <= 0) return;
    if (manage_amp) speaker_amp_on();
    const uint32_t sample_us = 62; // ~16.1 kHz DAC sample rate
    uint32_t total_samples = ((uint32_t)dur_ms * 1000UL) / sample_us;
    if (total_samples < 32) total_samples = 32;
    uint32_t fade_samples = min((uint32_t)(8000UL / sample_us), total_samples / 3);
    int vol = constrain(sound_volume, 5, 100);
    uint32_t phase_acc = 0;
    uint32_t phase_step = (uint32_t)(((uint64_t)freq_hz << 16) * sample_us / 1000000ULL);
    uint32_t next_t = micros();

    for (uint32_t i = 0; i < total_samples; i++) {
        int env = vol;
        if (fade_samples > 0) {
            if (i < fade_samples) env = (vol * (int)i) / (int)fade_samples;
            else if (i > total_samples - fade_samples) env = (vol * (int)(total_samples - i)) / (int)fade_samples;
        }
        int idx = (phase_acc >> 10) & 63;
        int sample = 128 + ((int)SND_SINE_LUT[idx] * env) / 105;
        dacWrite(SPEAKER_DAC_PIN, (uint8_t)constrain(sample, 4, 251));
        phase_acc += phase_step;
        next_t += sample_us;
        while ((int32_t)(next_t - micros()) > 0) {}
    }
    if (manage_amp) speaker_silence();
}

static void speaker_play_chime(bool force = false) {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    if ((!sound_enabled && !force) || sound_volume <= 0) return;
    static const int notes[4] = {523, 659, 784, 1046};
    static const int durs[4]  = {95, 95, 110, 220};
    speaker_amp_on();
    for (int i = 0; i < 4; i++) {
        speaker_play_tone(notes[i], durs[i], force, false);
        if (i < 3) {
            dacWrite(SPEAKER_DAC_PIN, 128);
            delay(25);
        }
    }
    speaker_silence();
}

static void speaker_play_alarm(bool force = false) {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    if ((!sound_enabled && !force) || sound_volume <= 0) return;
    static const int notes[4] = {880, 1320, 880, 1320};
    static const int durs[4]  = {120, 120, 120, 180};
    speaker_amp_on();
    for (int i = 0; i < 4; i++) {
        speaker_play_tone(notes[i], durs[i], force, false);
        if (i < 3) {
            dacWrite(SPEAKER_DAC_PIN, 128);
            delay(35);
        }
    }
    speaker_silence();
}

static void speaker_play_sweep(bool force = false) {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    if ((!sound_enabled && !force) || sound_volume <= 0) return;
    speaker_amp_on();
    const uint32_t sample_us = 62;
    const uint32_t total_samples = 650000UL / sample_us; // ~650 ms
    int vol = constrain(sound_volume, 5, 100);
    uint32_t phase_acc = 0;
    uint32_t next_t = micros();

    for (uint32_t i = 0; i < total_samples; i++) {
        int freq = 300 + (int)((2100ULL * i) / total_samples);
        uint32_t step = (uint32_t)(((uint64_t)freq << 16) * sample_us / 1000000ULL);
        int env = vol;
        if (i < 130) env = (vol * (int)i) / 130;
        else if (i > total_samples - 130) env = (vol * (int)(total_samples - i)) / 130;
        int idx = (phase_acc >> 10) & 63;
        int sample = 128 + ((int)SND_SINE_LUT[idx] * env) / 105;
        dacWrite(SPEAKER_DAC_PIN, (uint8_t)constrain(sample, 4, 251));
        phase_acc += step;
        next_t += sample_us;
        while ((int32_t)(next_t - micros()) > 0) {}
    }
    speaker_silence();
}

static void speaker_play_seq(const int *freqs, const int *durs, int cnt, int gap_ms, int scale_pct, bool force = false, int min_vol = 0) {
#ifdef ORBITAL_CYD_LITE
    return;
#endif
    if ((!sound_enabled || dnd_enabled || sound_volume <= 0) && !force) return;
    int saved_vol = sound_volume;
    int eff = max(min_vol, (saved_vol * scale_pct) / 100);
    if (eff < 10) eff = 10;
    sound_volume = eff;
    speaker_amp_on();
    for (int i = 0; i < cnt; i++) {
        speaker_play_tone(freqs[i], durs[i], force, false);
        if (i + 1 < cnt && gap_ms > 0) {
            dacWrite(SPEAKER_DAC_PIN, 128);
            delay(gap_ms);
        }
    }
    speaker_silence();
    sound_volume = saved_vol;
}

void speaker_play_click() {
    static const int f[1] = {1350}, d[1] = {18};
    speaker_play_seq(f, d, 1, 0, 45);
}

void speaker_play_notif() {
    static const int f[2] = {880, 1318}, d[2] = {65, 110};
    speaker_play_seq(f, d, 2, 20, 100);
}

void speaker_play_unlock() {
    static const int f[2] = {660, 990}, d[2] = {45, 65};
    speaker_play_seq(f, d, 2, 15, 100);
}

static void speaker_play_alarm_force() {
    int saved_vol = sound_volume;
    sound_volume = max(saved_vol, 65);
    speaker_play_alarm(true);
    sound_volume = saved_vol;
}

static void speaker_play_timer_beep_force() {
    static const int f[2] = {1320, 1320}, d[2] = {95, 95};
    speaker_play_seq(f, d, 2, 30, 100, true, 65);
}

void speaker_play_error() {
    static const int f[2] = {240, 185}, d[2] = {50, 70};
    speaker_play_seq(f, d, 2, 18, 55);
}

void speaker_play_send() {
    static const int f[2] = {620, 980}, d[2] = {22, 35};
    speaker_play_seq(f, d, 2, 10, 50);
}

void speaker_play_charge() {
    static const int f[2] = {587, 880}, d[2] = {50, 95};
    speaker_play_seq(f, d, 2, 15, 65);
}

void speaker_play_game_pop() {
    static const int f[2] = {784, 1046}, d[2] = {18, 26};
    speaker_play_seq(f, d, 2, 8, 55);
}

void speaker_play_game_jump() {
    static const int f[1] = {587}, d[1] = {18};
    speaker_play_seq(f, d, 1, 0, 45);
}

void speaker_play_game_over() {
    static const int f[3] = {523, 392, 262}, d[3] = {85, 85, 155};
    speaker_play_seq(f, d, 3, 20, 65);
}

void speaker_play_game_win() {
    static const int f[4] = {523, 659, 784, 1046}, d[4] = {60, 60, 70, 130};
    speaker_play_seq(f, d, 4, 15, 70);
}

static bool timer_ringing = false;
static unsigned long alarm_last_ring_ms = 0;
static lv_obj_t *snd_vol_lbl = NULL;
static lv_obj_t *snd_mode_lbl = NULL;

static const char *get_snd_mode_text() {
    if (current_lang == LANG_RU) return sound_enabled ? "Звук (вкл)" : "Беззвучный";
    if (current_lang == LANG_UK) return sound_enabled ? "Звук (увімк.)" : "Беззвучний";
    if (current_lang == LANG_DE) return sound_enabled ? "Ton (Ein)" : "Lautlos";
    return sound_enabled ? "Sound (On)" : "Silent Mode";
}

void load_sound_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    const char *hdr_txt = (current_lang == LANG_RU || current_lang == LANG_UK) ? "Звук" :
                          (current_lang == LANG_DE) ? "Ton" : "Sound";
    create_back_header(app_container, hdr_txt);

    // Card 1: Sound Switch + Volume Slider
    lv_obj_t *vcard = lv_obj_create(app_container);
    lv_obj_set_size(vcard, 224, 84);
    lv_obj_set_pos(vcard, 8, 34);
    lv_obj_set_style_bg_color(vcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(vcard, 0, 0);
    lv_obj_set_style_radius(vcard, 12, 0);
    lv_obj_set_style_pad_all(vcard, 10, 0);
    lv_obj_clear_flag(vcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *on_lbl = lv_label_create(vcard);
    snd_mode_lbl = on_lbl;
    lv_label_set_text(on_lbl, get_snd_mode_text());
    lv_obj_set_style_text_font(on_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(on_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(on_lbl, LV_ALIGN_TOP_LEFT, 0, 2);

    lv_obj_t *sw = lv_switch_create(vcard);
    lv_obj_set_size(sw, 42, 20);
    if (sound_enabled) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_event_cb(sw, [](lv_event_t *e) {
        sound_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        prefs.putBool("snd_on", sound_enabled);
        if (snd_mode_lbl && lv_obj_is_valid(snd_mode_lbl)) {
            lv_label_set_text(snd_mode_lbl, get_snd_mode_text());
        }
        if (sound_enabled) speaker_play_tone(880, 60, false);
        else speaker_silence();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    snd_vol_lbl = lv_label_create(vcard);
    char vbuf[24];
    snprintf(vbuf, sizeof(vbuf), "%s: %d%%",
             (current_lang == LANG_RU) ? "Громкость" : (current_lang == LANG_UK) ? "Гучність" : "Volume",
             sound_volume);
    lv_label_set_text(snd_vol_lbl, vbuf);
    lv_obj_set_style_text_font(snd_vol_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(snd_vol_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(snd_vol_lbl, LV_ALIGN_LEFT_MID, 0, 4);

    lv_obj_t *sl = lv_slider_create(vcard);
    lv_obj_set_size(sl, 200, 12);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, sound_volume, LV_ANIM_OFF);
    lv_obj_align(sl, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(sl, lv_color_hex(0x38BDF8), LV_PART_INDICATOR);
    lv_obj_add_event_cb(sl, [](lv_event_t *e) {
        lv_obj_t *s = lv_event_get_target(e);
        sound_volume = lv_slider_get_value(s);
        if (snd_vol_lbl && lv_obj_is_valid(snd_vol_lbl)) {
            char b[24];
            snprintf(b, sizeof(b), "%s: %d%%",
                     (current_lang == LANG_RU) ? "Громкость" : (current_lang == LANG_UK) ? "Гучність" : "Volume",
                     sound_volume);
            lv_label_set_text(snd_vol_lbl, b);
        }
    }, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(sl, [](lv_event_t *e) {
        prefs.putInt("snd_vol", sound_volume);
        speaker_play_tone(1000, 60, true);
    }, LV_EVENT_RELEASED, NULL);

    // Card 2: 2x2 Speaker Test Buttons
    lv_obj_t *tcard = lv_obj_create(app_container);
    lv_obj_set_size(tcard, 224, 144);
    lv_obj_set_pos(tcard, 8, 124);
    lv_obj_set_style_bg_color(tcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(tcard, 0, 0);
    lv_obj_set_style_radius(tcard, 12, 0);
    lv_obj_set_style_pad_all(tcard, 8, 0);
    lv_obj_clear_flag(tcard, LV_OBJ_FLAG_SCROLLABLE);

    auto make_snd_btn = [&](int x, int y, const char *txt, uint32_t bg, int test_id) {
        lv_obj_t *b = lv_btn_create(tcard);
        lv_obj_set_size(b, 98, 46);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            int tid = (int)(intptr_t)lv_event_get_user_data(e);
            if (tid == 1) speaker_play_tone(1000, 260, true);
            else if (tid == 2) speaker_play_chime(true);
            else if (tid == 3) speaker_play_alarm(true);
            else if (tid == 4) speaker_play_sweep(true);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)test_id);
    };

    make_snd_btn(0,   0,  "Beep 1kHz",  0x2563EB, 1);
    make_snd_btn(108, 0,  "Lymo Chime", 0x16A34A, 2);
    make_snd_btn(0,   54, "Alarm Test", 0xD97706, 3);
    make_snd_btn(108, 54, "Freq Sweep", 0x7C3AED, 4);

    lv_obj_t *pin_lbl = lv_label_create(tcard);
    lv_label_set_text(pin_lbl, (current_lang == LANG_RU) ? "Будильник звонит и в тишине/DND" :
                               (current_lang == LANG_UK) ? "Будильник дзвонить і в тиші/DND" :
                               "Alarm rings in Silent & DND");
    lv_obj_set_style_text_font(pin_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pin_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(pin_lbl, LV_ALIGN_BOTTOM_MID, 0, 0);
}

// --- 4. WALLPAPERS & THEMES ---
void apply_wallpaper_theme() {
    ThemePalette pal = get_theme_palette();

    if (desktop_screen) {
        lv_obj_set_style_bg_color(desktop_screen, lv_color_hex(pal.bg_top), 0);
        lv_obj_set_style_bg_grad_color(desktop_screen, lv_color_hex(pal.bg_bot), 0);
    }
    if (lock_screen) {
        lv_obj_set_style_bg_color(lock_screen, lv_color_hex(pal.bg_top), 0);
        lv_obj_set_style_bg_grad_color(lock_screen, lv_color_hex(pal.bg_bot), 0);
    }
    lv_color_t lock_sub_col  = (current_theme == 3) ? lv_color_hex(0x27272A) : lv_color_hex(0x9E9EA4);
    lv_color_t lock_main_col = (current_theme == 3) ? lv_color_hex(0x18181B) : lv_color_hex(0xD4D4D8);
    if (lock_day_lbl)  lv_obj_set_style_text_color(lock_day_lbl,  lock_sub_col, 0);
    if (lock_time_lbl) lv_obj_set_style_text_color(lock_time_lbl, lock_main_col, 0);
    if (lock_date_lbl) lv_obj_set_style_text_color(lock_date_lbl, lock_sub_col, 0);

    if (desktop_bottom_bar) {
        lv_obj_set_style_bg_color(desktop_bottom_bar, lv_color_hex(pal.bar_bg), 0);
        lv_obj_set_style_bg_color(desktop_bottom_bar, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    }
    if (desktop_bottom_pill) {
        lv_obj_set_style_bg_color(desktop_bottom_pill, lv_color_hex(pal.pill_fg), 0);
    }
    if (lock_bottom_bar) {
        lv_obj_set_style_bg_color(lock_bottom_bar, lv_color_hex(pal.bar_bg), 0);
        lv_obj_set_style_bg_color(lock_bottom_bar, lv_color_hex(pal.icon_top), LV_STATE_PRESSED);
    }
    if (lock_bottom_pill) {
        lv_obj_set_style_bg_color(lock_bottom_pill, lv_color_hex(pal.pill_fg), 0);
    }
    update_lock_notification_card();
}

void load_wallpapers_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, NULL);

    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text(hdr, tr(TR_WALLPAPERS_THEME));
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(hdr, 12, 36);

    lv_obj_t *grid = lv_obj_create(app_container);
    lv_obj_set_size(grid, 224, 206);
    lv_obj_set_pos(grid, 8, 60);
    lv_obj_set_style_bg_color(grid, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_radius(grid, 4, 0);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);

    auto make_wp_tile = [&](int x, int y, int idx, uint32_t top_c, uint32_t bot_c) {
        lv_obj_t *tile = lv_btn_create(grid);
        lv_obj_set_size(tile, 96, 92);
        lv_obj_set_pos(tile, x, y);
        lv_obj_set_style_bg_color(tile, lv_color_hex(top_c), 0);
        lv_obj_set_style_bg_grad_color(tile, lv_color_hex(bot_c), 0);
        lv_obj_set_style_bg_grad_dir(tile, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_radius(tile, 6, 0);
        lv_obj_set_style_shadow_width(tile, 0, 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(light_ui_mode ? 0x18181B : 0xFFFFFF), 0);
        lv_obj_set_style_border_width(tile, current_theme == idx ? 2 : 0, 0);

        lv_obj_add_event_cb(tile, [](lv_event_t *e) {
            current_theme = (int)(intptr_t)lv_event_get_user_data(e);
            prefs.putInt("theme", current_theme);
            apply_wallpaper_theme();
            load_wallpapers_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
    };

    make_wp_tile(10,  8,   0, 0x3A3A3E, 0x161618);
    make_wp_tile(118, 8,   1, 0x451414, 0x1A0606);
    make_wp_tile(10,  106, 2, 0x261B3A, 0x0E0918);
    make_wp_tile(118, 106, 3, 0xD4D4D8, 0x71717A);
}

// --- 5. BATTERY ---
void load_battery_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    create_back_header(app_container, tr(TR_BATTERY));

    lv_obj_t *card = lv_obj_create(app_container);
    lv_obj_set_size(card, 224, 92);
    lv_obj_set_pos(card, 8, 34);
    lv_obj_set_style_bg_color(card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_pad_all(card, 10, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    bat_app_pct_lbl = lv_label_create(card);
    lv_label_set_text(bat_app_pct_lbl, "100%");
    lv_obj_set_style_text_font(bat_app_pct_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(bat_app_pct_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    bat_app_bar = lv_bar_create(card);
    lv_obj_set_size(bat_app_bar, 200, 14);
    lv_bar_set_range(bat_app_bar, 0, 100);
    lv_obj_set_style_bg_color(bat_app_bar, lv_color_hex(ui.bar_bg), LV_PART_MAIN);
    lv_obj_align(bat_app_bar, LV_ALIGN_CENTER, 0, 2);

    bat_app_info_lbl = lv_label_create(card);
    lv_label_set_text(bat_app_info_lbl, "1000 mAh LiPo");
    lv_obj_set_style_text_font(bat_app_info_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bat_app_info_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(bat_app_info_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *pcard = lv_obj_create(app_container);
    lv_obj_set_size(pcard, 224, 42);
    lv_obj_set_pos(pcard, 8, 132);
    lv_obj_set_style_bg_color(pcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(pcard, 0, 0);
    lv_obj_set_style_radius(pcard, 12, 0);
    lv_obj_clear_flag(pcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *plbl = lv_label_create(pcard);
    lv_label_set_text(plbl, tr(TR_POWER_SAVER));
    lv_obj_set_style_text_font(plbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(plbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(plbl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *sw = lv_switch_create(pcard);
    if (power_save) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sw, [](lv_event_t *e) {
        power_save = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        tft.setBrightness(power_save ? 60 : current_brightness);
        battery_update_tick();
    }, LV_EVENT_VALUE_CHANGED, NULL);

    // Row of 4 quick controls: [⚡ Charge] [-10%] [+10%] [100%]
    bat_app_chg_btn = lv_btn_create(app_container);
    lv_obj_set_size(bat_app_chg_btn, 92, 36);
    lv_obj_set_pos(bat_app_chg_btn, 8, 180);
    lv_obj_set_style_pad_all(bat_app_chg_btn, 0, 0);
    lv_obj_set_style_radius(bat_app_chg_btn, 10, 0);
    lv_obj_set_style_shadow_width(bat_app_chg_btn, 0, 0);
    bat_app_chg_lbl = lv_label_create(bat_app_chg_btn);
    lv_obj_set_style_text_font(bat_app_chg_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bat_app_chg_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(bat_app_chg_lbl);
    lv_obj_add_event_cb(bat_app_chg_btn, [](lv_event_t *e) {
        bat_manual_charging = !bat_manual_charging;
        bat_charging = bat_manual_charging || (battery_using_adc() && bat_voltage >= 4.17f);
        battery_sync_ui();
    }, LV_EVENT_CLICKED, NULL);

    auto make_step_btn = [&](int x, int w, const char *txt, float delta_mah) {
        lv_obj_t *btn = lv_btn_create(app_container);
        lv_obj_set_size(btn, w, 36);
        lv_obj_set_pos(btn, x, 180);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x27272A), 0);
        lv_obj_set_style_radius(btn, 10, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, txt);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xE4E4E7), 0);
        lv_obj_center(lbl);
        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            intptr_t step = (intptr_t)lv_event_get_user_data(e);
            bat_mode = BAT_MODE_EST;
            prefs.putInt("bat_mode_v4", bat_mode);
            bat_adc_detected = false;
            if (step == 1000) bat_mah = BAT_CAPACITY_MAH;
            else bat_mah = constrain(bat_mah + (float)step, 1.0f, BAT_CAPACITY_MAH);
            battery_save_nvs();
            bat_percent = constrain((int)floorf((bat_mah / BAT_CAPACITY_MAH) * 100.0f + 0.06f), 1, 100);
            bat_voltage = 3.30f + 0.90f * (bat_mah / BAT_CAPACITY_MAH);
            battery_sync_ui();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)((int)delta_mah));
    };

    make_step_btn(104, 40, "-10%", -100.0f);
    make_step_btn(148, 40, "+10%", 100.0f);
    make_step_btn(192, 40, "100%", 1000.0f);

    // Sensor mode selector button (1000mAh Smart / GPIO 35 ADC)
    lv_obj_t *mbtn = lv_btn_create(app_container);
    lv_obj_set_size(mbtn, 224, 36);
    lv_obj_set_pos(mbtn, 8, 222);
    lv_obj_set_style_pad_all(mbtn, 0, 0);
    lv_obj_set_style_bg_color(mbtn, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(mbtn, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(mbtn, 1, 0);
    lv_obj_set_style_radius(mbtn, 10, 0);
    lv_obj_set_style_shadow_width(mbtn, 0, 0);
    bat_app_mode_lbl = lv_label_create(mbtn);
    lv_obj_set_style_text_font(bat_app_mode_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(bat_app_mode_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(bat_app_mode_lbl);
    lv_obj_add_event_cb(mbtn, [](lv_event_t *e) {
        bat_mode = (bat_mode + 1) % 3;
        prefs.putInt("bat_mode_v4", bat_mode);
        battery_update_tick();
    }, LV_EVENT_CLICKED, NULL);

    battery_sync_ui();
}

// --- 6. DATE & TIME ---
static lv_obj_t *dt_preview_lbl = NULL;

int days_in_month_safe(int y, int m) {
    if (m == 2) {
        bool leap = ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0));
        return leap ? 29 : 28;
    }
    if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
    return 31;
}

void refresh_dt_preview() {
    if (dt_preview_lbl) {
        lv_label_set_text_fmt(dt_preview_lbl, "Set: %02d.%02d.%04d  %02d:%02d", dt_day, dt_month, dt_year, dt_hour, dt_min);
    }
}

void apply_manual_datetime(int yr, int mo, int dy, int hr, int mn) {
    struct tm t = {0};
    t.tm_year = yr - 1900;
    t.tm_mon  = mo - 1;
    t.tm_mday = dy;
    t.tm_hour = hr;
    t.tm_min  = mn;
    t.tm_sec  = 0;

    time_t epoch = mktime(&t);
    struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    time_synced = true;

    prefs.putBool("dt_manual", true);
    prefs.putInt("dt_y", yr);
    prefs.putInt("dt_m", mo);
    prefs.putInt("dt_d", dy);
    prefs.putInt("dt_h", hr);
    prefs.putInt("dt_min", mn);

    sync_clock_labels();
}

void load_datetime_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    create_back_header(app_container, tr(TR_DATE_TIME), [](lv_event_t *e) { general_reset_confirm = false; load_general_app(); });

    struct tm cur;
    if (getLocalTime(&cur, 10) && (cur.tm_year + 1900) >= 2024) {
        dt_year  = cur.tm_year + 1900;
        dt_month = cur.tm_mon + 1;
        dt_day   = cur.tm_mday;
        dt_hour  = cur.tm_hour;
        dt_min   = cur.tm_min;
    }

    lv_obj_t *top_card = lv_obj_create(app_container);
    lv_obj_set_size(top_card, 224, 30);
    lv_obj_set_pos(top_card, 8, 34);
    lv_obj_set_style_bg_color(top_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(top_card, 0, 0);
    lv_obj_set_style_radius(top_card, 8, 0);
    lv_obj_set_style_pad_all(top_card, 0, 0);
    lv_obj_clear_flag(top_card, LV_OBJ_FLAG_SCROLLABLE);

    dt_preview_lbl = lv_label_create(top_card);
    lv_obj_set_style_text_font(dt_preview_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dt_preview_lbl, lv_color_hex(0x16A34A), 0);
    lv_obj_center(dt_preview_lbl);
    refresh_dt_preview();

    auto make_field_row = [&](int y, const char *name, int val, lv_event_cb_t minus_cb, lv_event_cb_t plus_cb) -> lv_obj_t* {
        lv_obj_t *row = lv_obj_create(app_container);
        lv_obj_set_size(row, 224, 28);
        lv_obj_set_pos(row, 8, y);
        lv_obj_set_style_bg_color(row, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_radius(row, 6, 0);
        lv_obj_set_style_pad_all(row, 2, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *nl = lv_label_create(row);
        lv_label_set_text(nl, name);
        lv_obj_set_style_text_font(nl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(nl, lv_color_hex(ui.text_main), 0);
        lv_obj_align(nl, LV_ALIGN_LEFT_MID, 6, 0);

        lv_obj_t *b_plus = lv_btn_create(row);
        lv_obj_set_size(b_plus, 34, 24);
        lv_obj_align(b_plus, LV_ALIGN_RIGHT_MID, -2, 0);
        lv_obj_set_style_bg_color(b_plus, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_shadow_width(b_plus, 0, 0);
        lv_obj_add_event_cb(b_plus, plus_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *lp = lv_label_create(b_plus);
        lv_label_set_text(lp, "+");
        lv_obj_set_style_text_color(lp, lv_color_hex(ui.text_main), 0);
        lv_obj_center(lp);

        lv_obj_t *b_minus = lv_btn_create(row);
        lv_obj_set_size(b_minus, 34, 24);
        lv_obj_align(b_minus, LV_ALIGN_RIGHT_MID, -40, 0);
        lv_obj_set_style_bg_color(b_minus, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_shadow_width(b_minus, 0, 0);
        lv_obj_add_event_cb(b_minus, minus_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *lm = lv_label_create(b_minus);
        lv_label_set_text(lm, "-");
        lv_obj_set_style_text_color(lm, lv_color_hex(ui.text_main), 0);
        lv_obj_center(lm);

        lv_obj_t *vl = lv_label_create(row);
        lv_label_set_text_fmt(vl, "%02d", val);
        lv_obj_set_style_text_font(vl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(vl, lv_color_hex(ui.text_main), 0);
        lv_obj_align(vl, LV_ALIGN_RIGHT_MID, -82, 0);
        return vl;
    };

    static lv_obj_t *lbl_y, *lbl_m, *lbl_d, *lbl_h, *lbl_min;

    lbl_y = make_field_row(68, tr(TR_YEAR), dt_year,
        [](lv_event_t *e) { dt_year = max(2024, dt_year - 1); int md = days_in_month_safe(dt_year, dt_month); if (dt_day > md) dt_day = md; lv_label_set_text_fmt(lbl_y, "%04d", dt_year); lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); },
        [](lv_event_t *e) { dt_year = min(2035, dt_year + 1); int md = days_in_month_safe(dt_year, dt_month); if (dt_day > md) dt_day = md; lv_label_set_text_fmt(lbl_y, "%04d", dt_year); lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); }
    );
    lv_label_set_text_fmt(lbl_y, "%04d", dt_year);

    lbl_m = make_field_row(99, tr(TR_MONTH), dt_month,
        [](lv_event_t *e) { dt_month = (dt_month <= 1) ? 12 : dt_month - 1; int md = days_in_month_safe(dt_year, dt_month); if (dt_day > md) dt_day = md; lv_label_set_text_fmt(lbl_m, "%02d", dt_month); lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); },
        [](lv_event_t *e) { dt_month = (dt_month >= 12) ? 1 : dt_month + 1; int md = days_in_month_safe(dt_year, dt_month); if (dt_day > md) dt_day = md; lv_label_set_text_fmt(lbl_m, "%02d", dt_month); lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); }
    );

    lbl_d = make_field_row(130, tr(TR_DAY), dt_day,
        [](lv_event_t *e) { int md = days_in_month_safe(dt_year, dt_month); dt_day = (dt_day <= 1) ? md : dt_day - 1; lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); },
        [](lv_event_t *e) { int md = days_in_month_safe(dt_year, dt_month); dt_day = (dt_day >= md) ? 1 : dt_day + 1; lv_label_set_text_fmt(lbl_d, "%02d", dt_day); refresh_dt_preview(); }
    );

    lbl_h = make_field_row(161, tr(TR_HOUR), dt_hour,
        [](lv_event_t *e) { dt_hour = (dt_hour <= 0) ? 23 : dt_hour - 1; lv_label_set_text_fmt(lbl_h, "%02d", dt_hour); refresh_dt_preview(); },
        [](lv_event_t *e) { dt_hour = (dt_hour >= 23) ? 0 : dt_hour + 1; lv_label_set_text_fmt(lbl_h, "%02d", dt_hour); refresh_dt_preview(); }
    );

    lbl_min = make_field_row(192, tr(TR_MINUTE), dt_min,
        [](lv_event_t *e) { dt_min = (dt_min <= 0) ? 59 : dt_min - 1; lv_label_set_text_fmt(lbl_min, "%02d", dt_min); refresh_dt_preview(); },
        [](lv_event_t *e) { dt_min = (dt_min >= 59) ? 0 : dt_min + 1; lv_label_set_text_fmt(lbl_min, "%02d", dt_min); refresh_dt_preview(); }
    );

    lv_obj_t *save_btn = lv_btn_create(app_container);
    lv_obj_set_size(save_btn, 109, 34);
    lv_obj_set_pos(save_btn, 8, 226);
    lv_obj_set_style_bg_color(save_btn, lv_color_hex(0x166534), 0);
    lv_obj_set_style_radius(save_btn, 8, 0);
    lv_obj_set_style_shadow_width(save_btn, 0, 0);
    lv_obj_add_event_cb(save_btn, [](lv_event_t *e) {
        apply_manual_datetime(dt_year, dt_month, dt_day, dt_hour, dt_min);
        load_datetime_app();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *sl = lv_label_create(save_btn);
    lv_label_set_text_fmt(sl, LV_SYMBOL_OK " %s", tr(TR_APPLY));
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(sl);

    lv_obj_t *ntp_btn = lv_btn_create(app_container);
    lv_obj_set_size(ntp_btn, 109, 34);
    lv_obj_set_pos(ntp_btn, 123, 226);
    lv_obj_set_style_bg_color(ntp_btn, lv_color_hex(0x1D4ED8), 0);
    lv_obj_set_style_radius(ntp_btn, 8, 0);
    lv_obj_set_style_shadow_width(ntp_btn, 0, 0);
    lv_obj_add_event_cb(ntp_btn, [](lv_event_t *e) {
        if (WiFi.status() != WL_CONNECTED) {
            if (dt_preview_lbl) {
                lv_obj_set_style_text_color(dt_preview_lbl, lv_color_hex(0xDC2626), 0);
                lv_label_set_text(dt_preview_lbl, "Connect Wi-Fi first!");
            }
            return;
        }

        if (dt_preview_lbl) {
            lv_obj_set_style_text_color(dt_preview_lbl, lv_color_hex(0xD97706), 0);
            lv_label_set_text(dt_preview_lbl, "Syncing via Wi-Fi...");
            lv_timer_handler();
        }

        configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");

        struct tm synced_tm;
        bool ok = false;
        unsigned long start = millis();
        while (millis() - start < 3500) {
            if (getLocalTime(&synced_tm, 100) && (synced_tm.tm_year + 1900) >= 2024) {
                ok = true;
                break;
            }
            lv_timer_handler();
            delay(50);
        }

        if (ok) {
            dt_year  = synced_tm.tm_year + 1900;
            dt_month = synced_tm.tm_mon + 1;
            dt_day   = synced_tm.tm_mday;
            dt_hour  = synced_tm.tm_hour;
            dt_min   = synced_tm.tm_min;
            time_synced = true;
            ntp_synced = true;

            prefs.putBool("dt_manual", true);
            prefs.putInt("dt_y", dt_year);
            prefs.putInt("dt_m", dt_month);
            prefs.putInt("dt_d", dt_day);
            prefs.putInt("dt_h", dt_hour);
            prefs.putInt("dt_min", dt_min);

            sync_clock_labels();
            load_datetime_app();
        } else if (dt_preview_lbl) {
            lv_obj_set_style_text_color(dt_preview_lbl, lv_color_hex(0xDC2626), 0);
            lv_label_set_text(dt_preview_lbl, "NTP sync timeout");
        }
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *nl = lv_label_create(ntp_btn);
    lv_label_set_text_fmt(nl, LV_SYMBOL_WIFI " %s", tr(TR_SYNC));
    lv_obj_set_style_text_font(nl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(nl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(nl);
}

// --- 7. ABOUT LYMO ---
void load_about_lymo_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, NULL);

    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text(hdr, tr(TR_ABOUT_LYMO));
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(hdr, 10, 32);

    lv_obj_t *card = lv_obj_create(app_container);
    lv_obj_set_size(card, 224, 212);
    lv_obj_set_pos(card, 8, 56);
    lv_obj_set_style_bg_color(card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(card, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 4, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    draw_lymo_wing_logo(card, 10, 7, ui.card_bg);

    lv_obj_t *brand = lv_label_create(card);
    lv_label_set_text(brand, "Lymo");
    lv_obj_set_style_text_font(brand, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(brand, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(brand, 54, 14);

    lv_obj_t *body = lv_label_create(card);
    const char *lymo_desc =
        (current_lang == LANG_RU)
            ? "Concept Phones - компания, созданная с нуля в 2026 году. С каждым обновлением мы становимся лучше.\n\nПросто подождите - наша компания уверенно идет к вершине."
        : (current_lang == LANG_UK)
            ? "Concept Phones - компанія, створена з нуля у 2026 році. З кожним оновленням ми стаємо кращими.\n\nПросто зачекайте - наша компанія впевнено рухається вперед."
        : (current_lang == LANG_DE)
            ? "Concept Phones - ein Unternehmen, das 2026 von Grund auf neu entstand. Mit jedem Update werden wir besser.\n\nWarte ab, unsere Firma ist auf dem besten Weg nach oben."
            : "Concept Phones - a company built from scratch in 2026. We get better with every update.\n\nJust wait and see, our company is on track to become better.";
    lv_label_set_text(body, lymo_desc);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(body, 204);
    lv_obj_set_style_text_font(body, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(body, lv_color_hex(ui.text_main), 0);
    lv_obj_set_style_text_line_space(body, 2, 0);
    lv_obj_set_pos(body, 10, 48);

    lv_obj_t *yr = lv_label_create(card);
    lv_label_set_text(yr, "2026(C)");
    lv_obj_set_style_text_font(yr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(yr, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(yr, LV_ALIGN_BOTTOM_RIGHT, -12, -26);

    lv_obj_t *comp = lv_label_create(card);
    lv_label_set_text(comp, "Lymo company");
    lv_obj_set_style_text_font(comp, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(comp, lv_color_hex(ui.text_main), 0);
    lv_obj_align(comp, LV_ALIGN_BOTTOM_MID, 0, -4);
}

// --- 8. SYSTEM MONITOR ---
void update_resource_monitor_cb(lv_timer_t *t) {
    if (!rm_ram_bar || !lv_obj_is_valid(rm_ram_bar)) {
        lv_timer_del(t);
        res_mon_timer = NULL;
        return;
    }

    uint32_t total_heap = ESP.getHeapSize();
    uint32_t free_heap  = ESP.getFreeHeap();
    uint32_t used_heap  = total_heap - free_heap;
    int ram_pct = (total_heap > 0) ? (int)((used_heap * 100UL) / total_heap) : 0;

    lv_bar_set_value(rm_ram_bar, ram_pct, LV_ANIM_OFF);
    lv_color_t bar_col = (ram_pct > 80) ? lv_color_hex(0xDC2626) :
                         (ram_pct > 60) ? lv_color_hex(0xD97706) : lv_color_hex(0x16A34A);
    lv_obj_set_style_bg_color(rm_ram_bar, bar_col, LV_PART_INDICATOR);
    lv_label_set_text_fmt(rm_ram_lbl, "RAM: %lu / %lu KB (%d%%)",
                          used_heap / 1024, total_heap / 1024, ram_pct);

    unsigned long sec = millis() / 1000;
    unsigned long hrs = sec / 3600;
    unsigned long mins = (sec % 3600) / 60;
    unsigned long s = sec % 60;
    lv_label_set_text_fmt(rm_cpu_lbl, "CPU: %u MHz  |  Up: %02lu:%02lu:%02lu",
                          ESP.getCpuFreqMHz(), hrs, mins, s);

    if (WiFi.status() == WL_CONNECTED) {
        lv_obj_set_style_text_color(rm_wifi_lbl, lv_color_hex(0x16A34A), 0);
        lv_label_set_text_fmt(rm_wifi_lbl, "Wi-Fi: Active (%d dBm)", WiFi.RSSI());
    } else if (wifi_enabled) {
        lv_obj_set_style_text_color(rm_wifi_lbl, lv_color_hex(0xD97706), 0);
        lv_label_set_text(rm_wifi_lbl, "Wi-Fi: Standby (No Net)");
    } else {
        lv_obj_set_style_text_color(rm_wifi_lbl, lv_color_hex(0x71717A), 0);
        lv_label_set_text(rm_wifi_lbl, "Wi-Fi: Disabled");
    }

    lv_label_set_text_fmt(rm_time_lbl, "Flash: %u MB  |  NTP: %s",
                          ESP.getFlashChipSize() / (1024 * 1024),
                          ntp_synced ? "Sync" : (time_synced ? "Manual" : "Off"));
}

void load_resource_monitor_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    create_back_header(app_container, tr(TR_SYS_MONITOR));

    lv_obj_t *ram_card = lv_obj_create(app_container);
    lv_obj_set_size(ram_card, 224, 54);
    lv_obj_set_pos(ram_card, 8, 38);
    lv_obj_set_style_bg_color(ram_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(ram_card, 0, 0);
    lv_obj_set_style_radius(ram_card, 8, 0);
    lv_obj_set_style_pad_all(ram_card, 8, 0);
    lv_obj_clear_flag(ram_card, LV_OBJ_FLAG_SCROLLABLE);

    rm_ram_lbl = lv_label_create(ram_card);
    lv_obj_set_style_text_font(rm_ram_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rm_ram_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(rm_ram_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    rm_ram_bar = lv_bar_create(ram_card);
    lv_obj_set_size(rm_ram_bar, 208, 10);
    lv_obj_align(rm_ram_bar, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_bar_set_range(rm_ram_bar, 0, 100);
    lv_obj_set_style_bg_color(rm_ram_bar, lv_color_hex(ui.btn_bg), LV_PART_MAIN);
    lv_obj_set_style_radius(rm_ram_bar, 4, LV_PART_MAIN);
    lv_obj_set_style_radius(rm_ram_bar, 4, LV_PART_INDICATOR);

    lv_obj_t *sys_card = lv_obj_create(app_container);
    lv_obj_set_size(sys_card, 224, 48);
    lv_obj_set_pos(sys_card, 8, 98);
    lv_obj_set_style_bg_color(sys_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(sys_card, 0, 0);
    lv_obj_set_style_radius(sys_card, 8, 0);
    lv_obj_set_style_pad_all(sys_card, 8, 0);
    lv_obj_clear_flag(sys_card, LV_OBJ_FLAG_SCROLLABLE);

    rm_cpu_lbl = lv_label_create(sys_card);
    lv_obj_set_style_text_font(rm_cpu_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rm_cpu_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(rm_cpu_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    rm_time_lbl = lv_label_create(sys_card);
    lv_obj_set_style_text_font(rm_time_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rm_time_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(rm_time_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *mod_card = lv_obj_create(app_container);
    lv_obj_set_size(mod_card, 224, 54);
    lv_obj_set_pos(mod_card, 8, 152);
    lv_obj_set_style_bg_color(mod_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(mod_card, 0, 0);
    lv_obj_set_style_radius(mod_card, 8, 0);
    lv_obj_set_style_pad_all(mod_card, 8, 0);
    lv_obj_clear_flag(mod_card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *mh = lv_label_create(mod_card);
    lv_label_set_text(mh, tr(TR_NET_STATUS));
    lv_obj_set_style_text_font(mh, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(mh, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(mh, LV_ALIGN_TOP_LEFT, 0, 0);

    rm_wifi_lbl = lv_label_create(mod_card);
    lv_obj_set_style_text_font(rm_wifi_lbl, &lv_font_montserrat_12, 0);
    lv_obj_align(rm_wifi_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *clean_btn = lv_btn_create(app_container);
    lv_obj_set_size(clean_btn, 224, 34);
    lv_obj_set_pos(clean_btn, 8, 214);
    lv_obj_set_style_bg_color(clean_btn, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_bg_color(clean_btn, lv_color_hex(0x1D4ED8), LV_STATE_PRESSED);
    lv_obj_set_style_radius(clean_btn, 8, 0);
    lv_obj_set_style_shadow_width(clean_btn, 0, 0);

    lv_obj_t *cl_lbl = lv_label_create(clean_btn);
    lv_label_set_text_fmt(cl_lbl, LV_SYMBOL_TRASH " %s", tr(TR_CLEAN_RAM));
    lv_obj_set_style_text_font(cl_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(cl_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(cl_lbl);

    lv_obj_add_event_cb(clean_btn, [](lv_event_t *e) {
        WiFi.scanDelete();
        lv_img_cache_invalidate_src(NULL);
        if (res_mon_timer) {
            update_resource_monitor_cb(res_mon_timer);
        }
        lv_obj_t *lbl = lv_obj_get_child(lv_event_get_target(e), 0);
        if (lbl) lv_label_set_text_fmt(lbl, LV_SYMBOL_OK " %s", tr(TR_RAM_CLEANED));
    }, LV_EVENT_CLICKED, NULL);

    res_mon_timer = lv_timer_create(update_resource_monitor_cb, 1000, NULL);
    update_resource_monitor_cb(res_mon_timer);
}

// --- 9. LYMOXIDEA MOBILE ---
static const uint32_t idea_palette[] = { 0x3B82F6, 0xEF4444, 0x16A34A, 0xD97706, 0x8B5CF6 };

String make_cal_key(int y, int m, int d) {
    char buf[16];
    snprintf(buf, sizeof(buf), "cd_%02d%02d", m, d);
    return String(buf);
}

void load_cal_day_desc() {
    String k = make_cal_key(cal_year, cal_month, cal_sel_day);
    cal_day_desc = prefs.getString(k.c_str(), "");
}

void save_cal_day_desc(const char *txt) {
    String k = make_cal_key(cal_year, cal_month, cal_sel_day);
    cal_day_desc = String(txt);
    prefs.putString(k.c_str(), cal_day_desc);
}

void save_idea_notes_nvs() {
    prefs.putInt("id_cnt", note_count);
    for (int i = 0; i < note_count; i++) {
        char kt[12], kb[12], kc[12], kd[12], kp[12];
        snprintf(kt, sizeof(kt), "id_t%d", i);
        snprintf(kb, sizeof(kb), "id_b%d", i);
        snprintf(kc, sizeof(kc), "id_c%d", i);
        snprintf(kd, sizeof(kd), "id_d%d", i);
        snprintf(kp, sizeof(kp), "id_p%d", i);
        prefs.putString(kt, note_titles[i]);
        prefs.putString(kb, note_bodies[i]);
        prefs.putUChar(kc, note_colors[i]);
        prefs.putBool(kd, note_done[i]);
        prefs.putBool(kp, note_pinned[i]);
    }
}

void load_idea_notes_nvs() {
    note_count = prefs.getInt("id_cnt", 0);
    if (note_count <= 0) {
        note_count = 2;
        note_titles[0] = "Plans for today";
        note_bodies[0] = "Finish LymoPhone prototype";
        note_colors[0] = 0;
        note_done[0] = false;
        note_pinned[0] = true;

        note_titles[1] = "LymoxIdea";
        note_bodies[1] = "Notes, Calendar & Clock sync";
        note_colors[1] = 2;
        note_done[1] = true;
        note_pinned[1] = false;
        save_idea_notes_nvs();
    } else {
        if (note_count > MAX_IDEA_NOTES) note_count = MAX_IDEA_NOTES;
        for (int i = 0; i < note_count; i++) {
            char kt[12], kb[12], kc[12], kd[12], kp[12];
            snprintf(kt, sizeof(kt), "id_t%d", i);
            snprintf(kb, sizeof(kb), "id_b%d", i);
            snprintf(kc, sizeof(kc), "id_c%d", i);
            snprintf(kd, sizeof(kd), "id_d%d", i);
            snprintf(kp, sizeof(kp), "id_p%d", i);
            note_titles[i] = prefs.getString(kt, "Note");
            note_bodies[i] = prefs.getString(kb, "");
            note_colors[i] = prefs.getUChar(kc, 0) % 5;
            note_done[i]   = prefs.getBool(kd, false);
            note_pinned[i] = prefs.getBool(kp, false);
        }
    }

    cal_has_pin      = prefs.getBool("cp_on", false);
    cal_pinned_year  = prefs.getInt("cp_y", 2026);
    cal_pinned_month = prefs.getInt("cp_m", 11);
    cal_pinned_day   = prefs.getInt("cp_d", 22);
    load_cal_day_desc();
}

void show_alert_popup(const char *title, const char *msg) {
    if (alarm_popup) {
        lv_obj_del(alarm_popup);
        alarm_popup = NULL;
    }
    if (is_aod) exit_aod();
    if (is_torch) exit_torch();

    alarm_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_size(alarm_popup, 210, 120);
    lv_obj_center(alarm_popup);
    lv_obj_set_style_bg_color(alarm_popup, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_color(alarm_popup, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_width(alarm_popup, 2, 0);
    lv_obj_set_style_radius(alarm_popup, 14, 0);
    lv_obj_clear_flag(alarm_popup, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *tl = lv_label_create(alarm_popup);
    lv_label_set_text(tl, title);
    lv_obj_set_style_text_font(tl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(tl, lv_color_hex(0xFCA5A5), 0);
    lv_obj_align(tl, LV_ALIGN_TOP_MID, 0, 4);

    lv_obj_t *ml = lv_label_create(alarm_popup);
    lv_label_set_text(ml, msg);
    lv_obj_set_style_text_font(ml, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ml, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(ml, LV_ALIGN_CENTER, 0, -4);

    lv_obj_t *ok_btn = lv_btn_create(alarm_popup);
    lv_obj_set_size(ok_btn, 120, 32);
    lv_obj_align(ok_btn, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(ok_btn, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_radius(ok_btn, 8, 0);
    lv_obj_add_event_cb(ok_btn, [](lv_event_t *e) {
        alarm_ringing = false;
        timer_ringing = false;
        speaker_silence();
        if (alarm_popup) {
            lv_obj_del(alarm_popup);
            alarm_popup = NULL;
        }
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *ol = lv_label_create(ok_btn);
    lv_label_set_text(ol, "STOP");
    lv_obj_set_style_text_color(ol, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(ol);
}

static void apply_cate_easter_egg(const String &title, String &body) {
    String tl = title;
    tl.trim();
    tl.toLowerCase();
    if (tl == "cate cattie" && body.length() == 0) {
        body = "люблю";
    }
}

void load_idea_note_editor(int idx) {
    active_note_idx = idx;
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, NULL, [](lv_event_t *e) {
        if (idea_title_ta && idea_body_ta) {
            String t = String(lv_textarea_get_text(idea_title_ta));
            if (t.length() == 0) t = "Untitled";
            String b = String(lv_textarea_get_text(idea_body_ta));
            apply_cate_easter_egg(t, b);
            note_titles[active_note_idx] = t;
            note_bodies[active_note_idx] = b;
            save_idea_notes_nvs();
        }
        load_lymox_idea_app();
    });

    for (int c = 0; c < 5; c++) {
        lv_obj_t *dot = lv_btn_create(app_container);
        lv_obj_set_size(dot, 18, 18);
        lv_obj_set_pos(dot, 96 + c * 22, 8);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(idea_palette[c]), 0);
        lv_obj_set_style_border_color(dot, lv_color_hex(ui.text_main), 0);
        lv_obj_set_style_border_width(dot, note_colors[idx] == c ? 2 : 0, 0);
        lv_obj_set_style_shadow_width(dot, 0, 0);
        lv_obj_add_event_cb(dot, [](lv_event_t *e) {
            int col_id = (int)(intptr_t)lv_event_get_user_data(e);
            note_colors[active_note_idx] = col_id;
            save_idea_notes_nvs();
            load_idea_note_editor(active_note_idx);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)c);
    }

    lv_obj_t *del_btn = lv_btn_create(app_container);
    lv_obj_set_size(del_btn, 26, 26);
    lv_obj_set_pos(del_btn, 206, 4);
    lv_obj_set_style_bg_color(del_btn, lv_color_hex(0xB91C1C), 0);
    lv_obj_set_style_radius(del_btn, 4, 0);
    lv_obj_set_style_shadow_width(del_btn, 0, 0);
    lv_obj_add_event_cb(del_btn, [](lv_event_t *e) {
        if (note_count > 1) {
            for (int i = active_note_idx; i < note_count - 1; i++) {
                note_titles[i] = note_titles[i + 1];
                note_bodies[i] = note_bodies[i + 1];
                note_colors[i] = note_colors[i + 1];
                note_done[i]   = note_done[i + 1];
                note_pinned[i] = note_pinned[i + 1];
            }
            note_count--;
            save_idea_notes_nvs();
        }
        load_lymox_idea_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *dl = lv_label_create(del_btn);
    lv_label_set_text(dl, LV_SYMBOL_TRASH);
    lv_obj_set_style_text_color(dl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(dl);

    idea_title_ta = lv_textarea_create(app_container);
    lv_obj_set_size(idea_title_ta, 224, 30);
    lv_obj_set_pos(idea_title_ta, 8, 34);
    lv_textarea_set_one_line(idea_title_ta, true);
    lv_textarea_set_text(idea_title_ta, note_titles[idx].c_str());
    lv_obj_set_style_bg_color(idea_title_ta, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_text_color(idea_title_ta, lv_color_hex(idea_palette[note_colors[idx]]), 0);
    lv_obj_set_style_border_width(idea_title_ta, 0, 0);

    idea_body_ta = lv_textarea_create(app_container);
    lv_obj_set_size(idea_body_ta, 224, 52);
    lv_obj_set_pos(idea_body_ta, 8, 68);
    lv_textarea_set_placeholder_text(idea_body_ta, "Write note...");
    lv_textarea_set_text(idea_body_ta, note_bodies[idx].c_str());
    lv_obj_set_style_bg_color(idea_body_ta, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_text_color(idea_body_ta, lv_color_hex(ui.text_main), 0);
    lv_obj_set_style_border_width(idea_body_ta, 0, 0);

    static lv_obj_t *kb;
    kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 146);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, idea_body_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(idea_title_ta, [](lv_event_t *e) { lv_keyboard_set_textarea(kb, idea_title_ta); }, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(idea_title_ta, [](lv_event_t *e) {
        if (idea_title_ta && idea_body_ta) {
            String t = String(lv_textarea_get_text(idea_title_ta));
            String b = String(lv_textarea_get_text(idea_body_ta));
            String before = b;
            apply_cate_easter_egg(t, b);
            if (b != before) {
                lv_textarea_set_text(idea_body_ta, b.c_str());
            }
        }
    }, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(idea_body_ta,  [](lv_event_t *e) { lv_keyboard_set_textarea(kb, idea_body_ta); },  LV_EVENT_FOCUSED, NULL);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        String t = String(lv_textarea_get_text(idea_title_ta));
        if (t.length() == 0) t = "Untitled";
        String b = String(lv_textarea_get_text(idea_body_ta));
        apply_cate_easter_egg(t, b);
        note_titles[active_note_idx] = t;
        note_bodies[active_note_idx] = b;
        save_idea_notes_nvs();
        load_lymox_idea_app();
    }, LV_EVENT_READY, NULL);
}

void load_calendar_desc_editor() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, tr(TR_DAY_NOTE), [](lv_event_t *e) {
        if (cal_desc_ta) {
            save_cal_day_desc(lv_textarea_get_text(cal_desc_ta));
        }
        idea_main_tab = 1;
        load_lymox_idea_app();
    });

    lv_obj_t *dlbl = lv_label_create(app_container);
    lv_label_set_text_fmt(dlbl, "Date: %02d.%02d.%04d", cal_sel_day, cal_month, cal_year);
    lv_obj_set_style_text_font(dlbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dlbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(dlbl, 10, 34);

    cal_desc_ta = lv_textarea_create(app_container);
    lv_obj_set_size(cal_desc_ta, 224, 58);
    lv_obj_set_pos(cal_desc_ta, 8, 52);
    lv_textarea_set_placeholder_text(cal_desc_ta, "Description for this date...");
    lv_textarea_set_text(cal_desc_ta, cal_day_desc.c_str());
    lv_obj_set_style_bg_color(cal_desc_ta, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_text_color(cal_desc_ta, lv_color_hex(ui.text_main), 0);
    lv_obj_set_style_border_width(cal_desc_ta, 0, 0);

    lv_obj_t *kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 152);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, cal_desc_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        if (cal_desc_ta) save_cal_day_desc(lv_textarea_get_text(cal_desc_ta));
        idea_main_tab = 1;
        load_lymox_idea_app();
    }, LV_EVENT_READY, NULL);
}

void schedule_calendar_month_change(int delta) {
    cal_pending_month_delta += delta;
    if (cal_nav_timer != NULL) return;
    cal_nav_timer = lv_timer_create([](lv_timer_t *tmr) {
        int d_shift = cal_pending_month_delta;
        cal_pending_month_delta = 0;
        if (cal_nav_timer) {
            lv_timer_del(cal_nav_timer);
            cal_nav_timer = NULL;
        }
        if (d_shift != 0 && idea_main_tab == 1) {
            int total_m = (cal_year * 12 + (cal_month - 1)) + d_shift;
            if (total_m < 2024 * 12) total_m = 2024 * 12;
            if (total_m > 2035 * 12 + 11) total_m = 2035 * 12 + 11;
            cal_year = total_m / 12;
            cal_month = (total_m % 12) + 1;
            int md = days_in_month_safe(cal_year, cal_month);
            if (cal_sel_day > md) cal_sel_day = md;
            load_lymox_idea_app();
        }
    }, 30, NULL);
    if (cal_nav_timer) {
        lv_timer_set_repeat_count(cal_nav_timer, 1);
    }
}

void load_lymox_idea_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    auto make_top_tab = [&](int idx, const char *name, int x, int w) {
        bool active = (idea_main_tab == idx);
        lv_obj_t *b = lv_btn_create(app_container);
        lv_obj_set_size(b, w, 26);
        lv_obj_set_pos(b, x, 4);
        lv_obj_set_style_bg_color(b, lv_color_hex(active ? 0x2563EB : ui.card_bg), 0);
        lv_obj_set_style_radius(b, 7, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            idea_main_tab = (int)(intptr_t)lv_event_get_user_data(e);
            load_lymox_idea_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)idx);

        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, name);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(active ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(l);
    };

    make_top_tab(0, tr(TR_NOTES),    8,   68);
    make_top_tab(1, tr(TR_CALENDAR), 80,  80);
    make_top_tab(2, tr(TR_CLOCK),    164, 68);

    if (idea_main_tab == 0) {
        lv_obj_t *hdr_row = lv_obj_create(app_container);
        lv_obj_set_size(hdr_row, 224, 26);
        lv_obj_set_pos(hdr_row, 8, 33);
        lv_obj_set_style_bg_opa(hdr_row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(hdr_row, 0, 0);
        lv_obj_set_style_pad_all(hdr_row, 0, 0);
        lv_obj_clear_flag(hdr_row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *lbl = lv_label_create(hdr_row);
        lv_label_set_text(lbl, tr(TR_NOTES));
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(ui.text_main), 0);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 2, 0);

        lv_obj_t *add_btn = lv_btn_create(hdr_row);
        lv_obj_set_size(add_btn, 74, 24);
        lv_obj_align(add_btn, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_style_bg_color(add_btn, lv_color_hex(0x166534), 0);
        lv_obj_set_style_radius(add_btn, 6, 0);
        lv_obj_set_style_shadow_width(add_btn, 0, 0);
        lv_obj_add_event_cb(add_btn, [](lv_event_t *e) {
            if (note_count < MAX_IDEA_NOTES) {
                int idx = note_count++;
                note_titles[idx] = tr(TR_NEW_NOTE);
                note_bodies[idx] = "";
                note_colors[idx] = idx % 5;
                note_done[idx]   = false;
                note_pinned[idx] = false;
                save_idea_notes_nvs();
                load_idea_note_editor(idx);
            }
        }, LV_EVENT_CLICKED, NULL);

        lv_obj_t *al = lv_label_create(add_btn);
        lv_label_set_text(al, tr(TR_ADD_NOTE));
        lv_obj_set_style_text_font(al, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(al, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(al);

        lv_obj_t *list = lv_obj_create(app_container);
        lv_obj_set_size(list, 224, 202);
        lv_obj_set_pos(list, 8, 63);
        lv_obj_set_style_bg_color(list, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_radius(list, 10, 0);
        lv_obj_set_style_pad_all(list, 5, 0);
        lv_obj_set_style_pad_row(list, 5, 0);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

        if (is_guest_mode) {
            lv_obj_t *gl = lv_label_create(list);
            lv_label_set_text(gl, (current_lang == LANG_RU) ? "Гостевой режим:\nЛичные заметки скрыты." :
                                  (current_lang == LANG_UK) ? "Гостьовий режим:\nОсобисті нотатки приховані." :
                                  (current_lang == LANG_DE) ? "Gastmodus:\nNotizen ausgeblendet." : "Guest Mode:\nPersonal notes hidden.");
            lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(gl, lv_color_hex(ui.text_sub), 0);
            return;
        }

        int order[MAX_IDEA_NOTES];
        int ord_cnt = 0;
        for (int p = 1; p >= 0; p--) {
            bool want_pin = (p == 1);
            for (int i = 0; i < note_count; i++) {
                if (note_pinned[i] == want_pin) order[ord_cnt++] = i;
            }
        }

        for (int k = 0; k < ord_cnt; k++) {
            int i = order[k];
            lv_obj_t *item = lv_obj_create(list);
            lv_obj_set_size(item, 212, 38);
            lv_obj_set_style_bg_color(item, lv_color_hex(ui.btn_bg), 0);
            lv_obj_set_style_border_width(item, 0, 0);
            lv_obj_set_style_radius(item, 8, 0);
            lv_obj_set_style_pad_all(item, 0, 0);
            lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *chk = lv_btn_create(item);
            lv_obj_set_size(chk, 20, 20);
            lv_obj_set_pos(chk, 5, 9);
            lv_obj_set_style_radius(chk, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(chk, lv_color_hex(note_done[i] ? idea_palette[note_colors[i]] : ui.card_bg), 0);
            lv_obj_set_style_border_color(chk, lv_color_hex(idea_palette[note_colors[i]]), 0);
            lv_obj_set_style_border_width(chk, 2, 0);
            lv_obj_set_style_shadow_width(chk, 0, 0);
            lv_obj_add_event_cb(chk, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                note_done[idx] = !note_done[idx];
                save_idea_notes_nvs();
                load_lymox_idea_app();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

            lv_obj_t *open_btn = lv_btn_create(item);
            lv_obj_set_size(open_btn, 134, 34);
            lv_obj_set_pos(open_btn, 28, 2);
            lv_obj_set_style_bg_opa(open_btn, LV_OPA_TRANSP, 0);
            lv_obj_set_style_shadow_width(open_btn, 0, 0);
            lv_obj_set_style_pad_all(open_btn, 0, 0);
            lv_obj_add_event_cb(open_btn, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                load_idea_note_editor(idx);
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

            lv_obj_t *tl = lv_label_create(open_btn);
            if (note_pinned[i]) {
                lv_label_set_text_fmt(tl, "[*] %s", note_titles[i].c_str());
            } else {
                lv_label_set_text(tl, note_titles[i].c_str());
            }
            lv_label_set_long_mode(tl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(tl, 130);
            lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(tl, lv_color_hex(note_done[i] ? ui.text_sub : ui.text_main), 0);
            lv_obj_set_pos(tl, 2, 2);

            lv_obj_t *bl = lv_label_create(open_btn);
            lv_label_set_text(bl, note_bodies[i].length() > 0 ? note_bodies[i].c_str() : "Tap to edit...");
            lv_label_set_long_mode(bl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(bl, 130);
            lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(bl, lv_color_hex(ui.text_sub), 0);
            lv_obj_set_pos(bl, 2, 17);

            lv_obj_t *pin_b = lv_btn_create(item);
            lv_obj_set_size(pin_b, 22, 26);
            lv_obj_set_pos(pin_b, 164, 6);
            lv_obj_set_style_bg_color(pin_b, lv_color_hex(note_pinned[i] ? 0x2563EB : ui.card_bg), 0);
            lv_obj_set_style_radius(pin_b, 5, 0);
            lv_obj_set_style_shadow_width(pin_b, 0, 0);
            lv_obj_set_style_pad_all(pin_b, 0, 0);
            lv_obj_add_event_cb(pin_b, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                note_pinned[idx] = !note_pinned[idx];
                save_idea_notes_nvs();
                load_lymox_idea_app();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            lv_obj_t *pl = lv_label_create(pin_b);
            lv_label_set_text(pl, "P");
            lv_obj_set_style_text_font(pl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(pl, lv_color_hex(note_pinned[i] ? 0xFFFFFF : ui.text_sub), 0);
            lv_obj_center(pl);

            lv_obj_t *rm_b = lv_btn_create(item);
            lv_obj_set_size(rm_b, 22, 26);
            lv_obj_set_pos(rm_b, 188, 6);
            lv_obj_set_style_bg_color(rm_b, lv_color_hex(0xB91C1C), 0);
            lv_obj_set_style_radius(rm_b, 5, 0);
            lv_obj_set_style_shadow_width(rm_b, 0, 0);
            lv_obj_set_style_pad_all(rm_b, 0, 0);
            lv_obj_add_event_cb(rm_b, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                if (note_count > 1) {
                    for (int j = idx; j < note_count - 1; j++) {
                        note_titles[j] = note_titles[j + 1];
                        note_bodies[j] = note_bodies[j + 1];
                        note_colors[j] = note_colors[j + 1];
                        note_done[j]   = note_done[j + 1];
                        note_pinned[j] = note_pinned[j + 1];
                    }
                    note_count--;
                    save_idea_notes_nvs();
                    load_lymox_idea_app();
                }
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            lv_obj_t *rl = lv_label_create(rm_b);
            lv_label_set_text(rl, "X");
            lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(rl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(rl);
        }
    }
    else if (idea_main_tab == 1) {
        load_cal_day_desc();
        int l = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;

        lv_obj_t *nav = lv_obj_create(app_container);
        lv_obj_set_size(nav, 224, 24);
        lv_obj_set_pos(nav, 8, 33);
        lv_obj_set_style_bg_color(nav, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(nav, 0, 0);
        lv_obj_set_style_radius(nav, 7, 0);
        lv_obj_set_style_pad_all(nav, 0, 0);
        lv_obj_clear_flag(nav, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *b_prev = lv_btn_create(nav);
        lv_obj_set_size(b_prev, 32, 20);
        lv_obj_align(b_prev, LV_ALIGN_LEFT_MID, 2, 0);
        lv_obj_set_style_bg_color(b_prev, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_shadow_width(b_prev, 0, 0);
        lv_obj_add_event_cb(b_prev, [](lv_event_t *e) {
            schedule_calendar_month_change(-1);
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *lp = lv_label_create(b_prev);
        lv_label_set_text(lp, "<");
        lv_obj_set_style_text_color(lp, lv_color_hex(ui.text_main), 0);
        lv_obj_center(lp);

        lv_obj_t *mlbl = lv_label_create(nav);
        lv_label_set_text_fmt(mlbl, "%s %04d", MONTHS_SHORT[l][cal_month - 1], cal_year);
        lv_obj_set_style_text_font(mlbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(mlbl, lv_color_hex(ui.text_main), 0);
        lv_obj_center(mlbl);

        lv_obj_t *b_next = lv_btn_create(nav);
        lv_obj_set_size(b_next, 32, 20);
        lv_obj_align(b_next, LV_ALIGN_RIGHT_MID, -2, 0);
        lv_obj_set_style_bg_color(b_next, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_shadow_width(b_next, 0, 0);
        lv_obj_add_event_cb(b_next, [](lv_event_t *e) {
            schedule_calendar_month_change(1);
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *ln = lv_label_create(b_next);
        lv_label_set_text(ln, ">");
        lv_obj_set_style_text_color(ln, lv_color_hex(ui.text_main), 0);
        lv_obj_center(ln);

        // Lightweight single-widget day matrix (avoids 60+ separate button/label allocations)
        int sy = cal_year;
        int sm = cal_month;
        static const int t_off[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
        if (sm < 3) sy -= 1;
        int wday_sun0 = (sy + sy / 4 - sy / 100 + sy / 400 + t_off[sm - 1] + 1) % 7;
        int start_col = (wday_sun0 == 0) ? 6 : (wday_sun0 - 1);
        int total_days = days_in_month_safe(cal_year, cal_month);
        if (cal_sel_day > total_days) cal_sel_day = total_days;

        static char cal_day_str[31][4];
        static const char *cal_map[48];
        int day_num = 1;
        int map_idx = 0;
        for (int r = 0; r < 6; r++) {
            for (int c = 0; c < 7; c++) {
                int cell = r * 7 + c;
                if (cell >= start_col && day_num <= total_days) {
                    snprintf(cal_day_str[day_num - 1], sizeof(cal_day_str[0]), "%d", day_num);
                    cal_map[map_idx++] = cal_day_str[day_num - 1];
                    day_num++;
                } else {
                    cal_map[map_idx++] = " ";
                }
            }
            if (r < 5) {
                cal_map[map_idx++] = "\n";
            }
        }
        cal_map[map_idx] = "";

        lv_obj_t *wday_row = lv_obj_create(app_container);
        lv_obj_set_size(wday_row, 224, 16);
        lv_obj_set_pos(wday_row, 8, 59);
        lv_obj_set_style_bg_color(wday_row, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(wday_row, 0, 0);
        lv_obj_set_style_radius(wday_row, 5, 0);
        lv_obj_set_style_pad_all(wday_row, 0, 0);
        lv_obj_clear_flag(wday_row, LV_OBJ_FLAG_SCROLLABLE);
        for (int c = 0; c < 7; c++) {
            lv_obj_t *wl = lv_label_create(wday_row);
            lv_label_set_text(wl, WDAYS_SHORT[l][c]);
            lv_obj_set_style_text_font(wl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(wl, lv_color_hex(c >= 5 ? 0xEF4444 : ui.text_sub), 0);
            lv_obj_set_width(wl, 30);
            lv_obj_set_style_text_align(wl, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_pos(wl, 7 + c * 30, 1);
        }

        lv_obj_t *bm = lv_btnmatrix_create(app_container);
        lv_obj_set_size(bm, 224, 130);
        lv_obj_set_pos(bm, 8, 76);
        lv_btnmatrix_set_map(bm, cal_map);
        lv_obj_set_style_bg_color(bm, lv_color_hex(ui.card_bg), LV_PART_MAIN);
        lv_obj_set_style_border_width(bm, 0, LV_PART_MAIN);
        lv_obj_set_style_radius(bm, 9, LV_PART_MAIN);
        lv_obj_set_style_pad_all(bm, 3, LV_PART_MAIN);
        lv_obj_set_style_pad_row(bm, 2, LV_PART_MAIN);
        lv_obj_set_style_pad_column(bm, 2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(bm, lv_color_hex(ui.btn_bg), LV_PART_ITEMS);
        lv_obj_set_style_text_color(bm, lv_color_hex(ui.text_main), LV_PART_ITEMS);
        lv_obj_set_style_text_font(bm, &lv_font_montserrat_12, LV_PART_ITEMS);
        lv_obj_set_style_radius(bm, 5, LV_PART_ITEMS);
        lv_obj_set_style_shadow_width(bm, 0, LV_PART_ITEMS);
        lv_obj_clear_flag(bm, LV_OBJ_FLAG_SCROLLABLE);

        for (uint16_t idx = 0; idx < 42; idx++) {
            const char *txt = lv_btnmatrix_get_btn_text(bm, idx);
            if (!txt || txt[0] == ' ' || txt[0] == '\0') {
                lv_btnmatrix_set_btn_ctrl(bm, idx, LV_BTNMATRIX_CTRL_DISABLED | LV_BTNMATRIX_CTRL_HIDDEN);
                continue;
            }
            int d_val = atoi(txt);
            bool is_sel = (d_val == cal_sel_day);
            bool is_pin = (cal_has_pin && d_val == cal_pinned_day && cal_month == cal_pinned_month && cal_year == cal_pinned_year);
            if (is_sel) {
                lv_btnmatrix_set_btn_ctrl(bm, idx, LV_BTNMATRIX_CTRL_CHECKED);
            }
            if (is_pin && !is_sel) {
                lv_btnmatrix_set_btn_ctrl(bm, idx, LV_BTNMATRIX_CTRL_CUSTOM_1);
            }
        }
        lv_obj_set_style_bg_color(bm, lv_color_hex(0x2563EB), LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_text_color(bm, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(bm, lv_color_hex(0xD97706), LV_PART_ITEMS | LV_BTNMATRIX_CTRL_CUSTOM_1);
        lv_obj_set_style_text_color(bm, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_BTNMATRIX_CTRL_CUSTOM_1);

        lv_obj_add_event_cb(bm, [](lv_event_t *e) {
            uint16_t id = lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
            if (id == LV_BTNMATRIX_BTN_NONE) return;
            const char *txt = lv_btnmatrix_get_btn_text(lv_event_get_target(e), id);
            if (txt && txt[0] >= '1' && txt[0] <= '9') {
                cal_sel_day = atoi(txt);
                load_lymox_idea_app();
            }
        }, LV_EVENT_VALUE_CHANGED, NULL);

        lv_obj_t *ev_card = lv_obj_create(app_container);
        lv_obj_set_size(ev_card, 224, 56);
        lv_obj_set_pos(ev_card, 8, 210);
        lv_obj_set_style_bg_color(ev_card, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(ev_card, 0, 0);
        lv_obj_set_style_radius(ev_card, 8, 0);
        lv_obj_set_style_pad_all(ev_card, 5, 0);
        lv_obj_clear_flag(ev_card, LV_OBJ_FLAG_SCROLLABLE);

        bool cur_pinned = (cal_has_pin && cal_sel_day == cal_pinned_day && cal_month == cal_pinned_month && cal_year == cal_pinned_year);
        lv_obj_t *ev_dt = lv_label_create(ev_card);
        if (cur_pinned) {
            lv_label_set_text_fmt(ev_dt, "[PIN] %02d.%02d.%04d", cal_sel_day, cal_month, cal_year);
        } else {
            lv_label_set_text_fmt(ev_dt, "%02d.%02d.%04d", cal_sel_day, cal_month, cal_year);
        }
        lv_obj_set_style_text_font(ev_dt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ev_dt, lv_color_hex(cur_pinned ? 0xD97706 : 0x2563EB), 0);
        lv_obj_align(ev_dt, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *pin_btn = lv_btn_create(ev_card);
        lv_obj_set_size(pin_btn, 44, 18);
        lv_obj_align(pin_btn, LV_ALIGN_TOP_RIGHT, -48, -1);
        lv_obj_set_style_bg_color(pin_btn, lv_color_hex(cur_pinned ? 0xD97706 : ui.btn_bg), 0);
        lv_obj_set_style_radius(pin_btn, 4, 0);
        lv_obj_set_style_shadow_width(pin_btn, 0, 0);
        lv_obj_set_style_pad_all(pin_btn, 0, 0);
        lv_obj_add_event_cb(pin_btn, [](lv_event_t *e) {
            bool same = (cal_has_pin && cal_sel_day == cal_pinned_day && cal_month == cal_pinned_month && cal_year == cal_pinned_year);
            if (same) {
                cal_has_pin = false;
            } else {
                cal_has_pin = true;
                cal_pinned_year = cal_year;
                cal_pinned_month = cal_month;
                cal_pinned_day = cal_sel_day;
            }
            prefs.putBool("cp_on", cal_has_pin);
            prefs.putInt("cp_y", cal_pinned_year);
            prefs.putInt("cp_m", cal_pinned_month);
            prefs.putInt("cp_d", cal_pinned_day);
            load_lymox_idea_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pbl = lv_label_create(pin_btn);
        lv_label_set_text(pbl, cur_pinned ? tr(TR_UNPIN) : tr(TR_PIN));
        lv_obj_set_style_text_font(pbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(pbl, lv_color_hex(cur_pinned ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(pbl);

        lv_obj_t *edit_btn = lv_btn_create(ev_card);
        lv_obj_set_size(edit_btn, 44, 18);
        lv_obj_align(edit_btn, LV_ALIGN_TOP_RIGHT, 0, -1);
        lv_obj_set_style_bg_color(edit_btn, lv_color_hex(0x2563EB), 0);
        lv_obj_set_style_radius(edit_btn, 4, 0);
        lv_obj_set_style_shadow_width(edit_btn, 0, 0);
        lv_obj_set_style_pad_all(edit_btn, 0, 0);
        lv_obj_add_event_cb(edit_btn, [](lv_event_t *e) { load_calendar_desc_editor(); }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *ebl = lv_label_create(edit_btn);
        lv_label_set_text(ebl, "Desc");
        lv_obj_set_style_text_font(ebl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ebl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(ebl);

        lv_obj_t *ev_txt = lv_label_create(ev_card);
        lv_label_set_text(ev_txt, cal_day_desc.length() > 0 ? cal_day_desc.c_str() : "No description. Tap Desc.");
        lv_label_set_long_mode(ev_txt, LV_LABEL_LONG_DOT);
        lv_obj_set_width(ev_txt, 212);
        lv_obj_set_style_text_font(ev_txt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ev_txt, lv_color_hex(ui.text_main), 0);
        lv_obj_align(ev_txt, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }
    else {
        auto make_sub_tab = [&](int idx, const char *name, int x) {
            bool active = (idea_clock_sub == idx);
            lv_obj_t *b = lv_btn_create(app_container);
            lv_obj_set_size(b, 72, 22);
            lv_obj_set_pos(b, x, 34);
            lv_obj_set_style_bg_color(b, lv_color_hex(active ? ui.btn_bg : ui.card_bg), 0);
            lv_obj_set_style_radius(b, 6, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_add_event_cb(b, [](lv_event_t *e) {
                idea_clock_sub = (int)(intptr_t)lv_event_get_user_data(e);
                load_lymox_idea_app();
            }, LV_EVENT_CLICKED, (void *)(intptr_t)idx);

            lv_obj_t *l = lv_label_create(b);
            lv_label_set_text(l, name);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(ui.text_main), 0);
            lv_obj_center(l);
        };

        make_sub_tab(0, tr(TR_ALARM), 8);
        make_sub_tab(1, tr(TR_TIMER), 84);
        make_sub_tab(2, tr(TR_WATCH), 160);

        lv_obj_t *disp_card = lv_obj_create(app_container);
        lv_obj_set_size(disp_card, 224, 66);
        lv_obj_set_pos(disp_card, 8, 60);
        lv_obj_set_style_bg_color(disp_card, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(disp_card, 0, 0);
        lv_obj_set_style_radius(disp_card, 12, 0);
        lv_obj_clear_flag(disp_card, LV_OBJ_FLAG_SCROLLABLE);

        clock_display_lbl = lv_label_create(disp_card);
        lv_obj_set_style_text_font(clock_display_lbl, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(clock_display_lbl, lv_color_hex(ui.text_main), 0);
        lv_obj_center(clock_display_lbl);

        auto make_adj = [&](int x, int y, int w, int h, const char *txt, uint32_t col, uint32_t fg, lv_event_cb_t cb) {
            lv_obj_t *b = lv_btn_create(app_container);
            lv_obj_set_size(b, w, h);
            lv_obj_set_pos(b, x, y);
            lv_obj_set_style_bg_color(b, lv_color_hex(col), 0);
            lv_obj_set_style_radius(b, 7, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
            lv_obj_t *l = lv_label_create(b);
            lv_label_set_text(l, txt);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
            lv_obj_center(l);
        };

        if (idea_clock_sub == 0) {
            lv_label_set_text_fmt(clock_display_lbl, "%02d:%02d", alarm_hour, alarm_min);

            make_adj(8,   132, 109, 26, "-1 Hour", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_hour = (alarm_hour <= 0) ? 23 : alarm_hour - 1;
                prefs.putInt("al_h", alarm_hour);
                load_lymox_idea_app();
            });
            make_adj(123, 132, 109, 26, "+1 Hour", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_hour = (alarm_hour >= 23) ? 0 : alarm_hour + 1;
                prefs.putInt("al_h", alarm_hour);
                load_lymox_idea_app();
            });

            make_adj(8,   162, 52, 26, "-5m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_min = (alarm_min - 5 + 60) % 60;
                prefs.putInt("al_m", alarm_min);
                load_lymox_idea_app();
            });
            make_adj(65,  162, 52, 26, "-1m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_min = (alarm_min - 1 + 60) % 60;
                prefs.putInt("al_m", alarm_min);
                load_lymox_idea_app();
            });
            make_adj(123, 162, 52, 26, "+1m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_min = (alarm_min + 1) % 60;
                prefs.putInt("al_m", alarm_min);
                load_lymox_idea_app();
            });
            make_adj(180, 162, 52, 26, "+5m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                alarm_min = (alarm_min + 5) % 60;
                prefs.putInt("al_m", alarm_min);
                load_lymox_idea_app();
            });

            lv_obj_t *sw_card = lv_obj_create(app_container);
            lv_obj_set_size(sw_card, 224, 38);
            lv_obj_set_pos(sw_card, 8, 194);
            lv_obj_set_style_bg_color(sw_card, lv_color_hex(ui.card_bg), 0);
            lv_obj_set_style_border_width(sw_card, 0, 0);
            lv_obj_set_style_radius(sw_card, 10, 0);
            lv_obj_clear_flag(sw_card, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *al_lbl = lv_label_create(sw_card);
            lv_label_set_text(al_lbl, alarm_enabled ? tr(TR_ALARM_ON) : tr(TR_ALARM_OFF));
            lv_obj_set_style_text_font(al_lbl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(al_lbl, alarm_enabled ? lv_color_hex(0x16A34A) : lv_color_hex(ui.text_sub), 0);
            lv_obj_align(al_lbl, LV_ALIGN_LEFT_MID, 0, 0);

            lv_obj_t *sw = lv_switch_create(sw_card);
            if (alarm_enabled) lv_obj_add_state(sw, LV_STATE_CHECKED);
            lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
            lv_obj_add_event_cb(sw, [](lv_event_t *e) {
                alarm_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
                prefs.putBool("al_on", alarm_enabled);
                load_lymox_idea_app();
            }, LV_EVENT_VALUE_CHANGED, NULL);

        } else if (idea_clock_sub == 1) {
            lv_label_set_text_fmt(clock_display_lbl, "%02d:%02d", timer_rem_sec / 60, timer_rem_sec % 60);

            make_adj(8,   132, 52, 26, "-1m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = max(0, timer_rem_sec - 60); load_lymox_idea_app(); }
            });
            make_adj(65,  132, 52, 26, "+1m", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = min(5999, timer_rem_sec + 60); load_lymox_idea_app(); }
            });
            make_adj(123, 132, 52, 26, "-10s", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = max(0, timer_rem_sec - 10); load_lymox_idea_app(); }
            });
            make_adj(180, 132, 52, 26, "+10s", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = min(5999, timer_rem_sec + 10); load_lymox_idea_app(); }
            });

            make_adj(8,   162, 70, 26, "-1s", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = max(0, timer_rem_sec - 1); load_lymox_idea_app(); }
            });
            make_adj(85,  162, 70, 26, "+1s", ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                if (!timer_running) { timer_rem_sec = min(5999, timer_rem_sec + 1); load_lymox_idea_app(); }
            });
            make_adj(162, 162, 70, 26, tr(TR_CLEAR), ui.btn_bg, ui.text_sub, [](lv_event_t *e) {
                timer_running = false; timer_rem_sec = 0; load_lymox_idea_app();
            });

            make_adj(8, 194, 224, 36, timer_running ? tr(TR_PAUSE) : tr(TR_START), timer_running ? 0xB45309 : 0x166534, 0xFFFFFF, [](lv_event_t *e) {
                if (timer_rem_sec > 0) timer_running = !timer_running;
                load_lymox_idea_app();
            });

        } else {
            unsigned long cur_ms = sw_running ? (sw_elapsed_ms + (millis() - sw_start_ms)) : sw_elapsed_ms;
            unsigned long tot_s = cur_ms / 1000;
            lv_label_set_text_fmt(clock_display_lbl, "%02lu:%02lu.%lu", tot_s / 60, tot_s % 60, (cur_ms % 1000) / 100);

            make_adj(8, 136, 109, 44, sw_running ? tr(TR_PAUSE) : tr(TR_START), sw_running ? 0xB45309 : 0x166534, 0xFFFFFF, [](lv_event_t *e) {
                if (sw_running) {
                    sw_elapsed_ms += (millis() - sw_start_ms);
                    sw_running = false;
                } else {
                    sw_start_ms = millis();
                    sw_running = true;
                }
                load_lymox_idea_app();
            });

            make_adj(123, 136, 109, 44, tr(TR_RESET), ui.btn_bg, ui.text_main, [](lv_event_t *e) {
                sw_running = false;
                sw_elapsed_ms = 0;
                load_lymox_idea_app();
            });
        }
    }
}

// --- 10. ASSISTANT APP ---
void push_chat_msg(bool is_user, const String &text) {
    if (chat_count < MAX_CHAT_MSGS) {
        chat_lines[chat_count] = text;
        chat_is_user[chat_count] = is_user;
        chat_count++;
    } else {
        for (int i = 0; i < MAX_CHAT_MSGS - 1; i++) {
            chat_lines[i] = chat_lines[i + 1];
            chat_is_user[i] = chat_is_user[i + 1];
        }
        chat_lines[MAX_CHAT_MSGS - 1] = text;
        chat_is_user[MAX_CHAT_MSGS - 1] = is_user;
    }
}

String sanitize_ascii(const String &src) {
    String out = "";
    for (size_t i = 0; i < src.length(); i++) {
        uint8_t ch = (uint8_t)src[i];
        if (ch >= 32 && ch <= 126) {
            out += (char)ch;
        } else if ((ch & 0xC0) != 0x80) {
            out += '*';
        }
    }
    return out;
}

void render_chat_feed() {
    if (!chat_feed_box) return;
    lv_obj_clean(chat_feed_box);
    UiSurfacePalette ui = get_ui_palette();

    for (int i = 0; i < chat_count; i++) {
        lv_obj_t *bub = lv_obj_create(chat_feed_box);
        lv_obj_set_width(bub, 198);
        lv_obj_set_height(bub, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(bub, lv_color_hex(chat_is_user[i] ? 0x2563EB : ui.btn_bg), 0);
        lv_obj_set_style_border_width(bub, 0, 0);
        lv_obj_set_style_radius(bub, 8, 0);
        lv_obj_set_style_pad_all(bub, 5, 0);
        lv_obj_clear_flag(bub, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *ml = lv_label_create(bub);
        lv_label_set_text(ml, chat_lines[i].c_str());
        lv_label_set_long_mode(ml, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(ml, 186);
        lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ml, lv_color_hex(chat_is_user[i] ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_align(ml, LV_ALIGN_LEFT_MID, 0, 0);
    }
    lv_obj_scroll_to_y(chat_feed_box, LV_COORD_MAX, LV_ANIM_OFF);
}

void execute_assistant_command(const char *raw_cmd) {
    String orig = String(raw_cmd);
    orig.trim();
    if (orig.length() == 0) return;

    push_chat_msg(true, orig);

    String c = orig;
    c.toLowerCase();

    String reply;
    if (c == "hi" || c == "hello" || c == "hey" || c == "yo" || c == "привет" || c == "привіт") {
        reply = "Hi! Lymo CLI Assistant v2.1 online.";
    } else if (c == "how are you" || c == "sup" || c == "как дела") {
        reply = "All good! 240MHz dual-core running smooth.";
    } else if (c == "who are you" || c == "about") {
        reply = "Lymo Assistant CLI v2.1 for OrbitalOS.";
    } else if (c == "time" || c == "время" || c == "час") {
        struct tm ti;
        char b[32];
        if (getLocalTime(&ti, 10) && (ti.tm_year + 1900) >= 2024) {
            snprintf(b, sizeof(b), "Time: %02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        } else {
            snprintf(b, sizeof(b), "Time: %02d:%02d", dt_hour, dt_min);
        }
        reply = String(b);
    } else if (c == "date" || c == "дата") {
        struct tm ti;
        char b[32];
        if (getLocalTime(&ti, 10) && (ti.tm_year + 1900) >= 2024) {
            snprintf(b, sizeof(b), "Date: %02d.%02d.%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        } else {
            snprintf(b, sizeof(b), "Date: %02d.%02d.%04d", dt_day, dt_month, dt_year);
        }
        reply = String(b);
    } else if (c == "ram" || c == "mem") {
        char b[48];
        snprintf(b, sizeof(b), "Free RAM: %lu / %lu KB", ESP.getFreeHeap() / 1024, ESP.getHeapSize() / 1024);
        reply = String(b);
    } else if (c == "uptime" || c == "sys" || c == "info") {
        unsigned long sec = millis() / 1000;
        char b[64];
        snprintf(b, sizeof(b), "CPU:%uMHz Up:%02lu:%02lu:%02lu RAM:%luKB",
                 ESP.getCpuFreqMHz(), sec / 3600, (sec % 3600) / 60, sec % 60, ESP.getFreeHeap() / 1024);
        reply = String(b);
    } else if (c == "ip") {
        reply = (WiFi.status() == WL_CONNECTED) ? ("IP: " + WiFi.localIP().toString()) : "IP: Not connected";
    } else if (c == "mac") {
        reply = "MAC: " + WiFi.macAddress();
    } else if (c == "wifi") {
        if (WiFi.status() == WL_CONNECTED) {
            char b[56];
            snprintf(b, sizeof(b), "Wi-Fi: %s (%d dBm)", WiFi.SSID().c_str(), WiFi.RSSI());
            reply = String(b);
        } else {
            reply = "Wi-Fi: Disconnected";
        }
    } else if (c == "weather" || c == "погода") {
        reply = w_loc_name + ": " + String(w_temp_now) + "C, " + w_sky_now;
    } else if (c == "alarm") {
        char b[40];
        snprintf(b, sizeof(b), "Alarm: %02d:%02d (%s)", alarm_hour, alarm_min, alarm_enabled ? "ON" : "OFF");
        reply = String(b);
    } else if (c == "notes") {
        char b[40];
        snprintf(b, sizeof(b), "LymoxIdea notes: %d", note_count);
        reply = String(b);
    } else if (c == "pin") {
        reply = (phone_pin_enabled && phone_pin_code.length() == 4) ? "Phone PIN: Enabled" : "Phone PIN: Disabled";
    } else if (c == "theme") {
        reply = light_ui_mode ? "UI Theme: Light" : "UI Theme: Dark";
    } else if (c == "theme light" || c == "light") {
        light_ui_mode = true;
        prefs.putBool("light_ui", true);
        update_wifi_status_icons();
        push_chat_msg(false, "Switched to Light UI.");
        load_assistant_app();
        return;
    } else if (c == "theme dark" || c == "dark") {
        light_ui_mode = false;
        prefs.putBool("light_ui", false);
        update_wifi_status_icons();
        push_chat_msg(false, "Switched to Dark UI.");
        load_assistant_app();
        return;
    } else if (c.startsWith("bright ") || c.startsWith("brightness ")) {
        int sp = c.indexOf(' ');
        int v = c.substring(sp + 1).toInt();
        v = constrain(v, 15, 255);
        current_brightness = v;
        tft.setBrightness(current_brightness);
        prefs.putInt("bright", current_brightness);
        reply = "Brightness set to " + String(v);
    } else if (c == "lang en" || c == "lang ru" || c == "lang uk" || c == "lang de") {
        if (c.endsWith("en")) current_lang = LANG_EN;
        else if (c.endsWith("ru")) current_lang = LANG_RU;
        else if (c.endsWith("uk")) current_lang = LANG_UK;
        else current_lang = LANG_DE;
        prefs.putInt("lang", current_lang);
        sync_clock_labels();
        reply = "Language updated!";
    } else if (c.startsWith("timer ")) {
        int sec = c.substring(6).toInt();
        if (sec > 0 && sec <= 5999) {
            timer_rem_sec = sec;
            timer_running = true;
            reply = "Timer started: " + String(sec) + "s";
        } else {
            reply = "Usage: timer <1-5999>";
        }
    } else if (c.startsWith("calc ") || c.startsWith("math ")) {
        String expr = c.substring(5);
        expr.replace(" ", "");
        int op_pos = -1;
        char op = 0;
        for (int i = 1; i < (int)expr.length(); i++) {
            char ch = expr[i];
            if (ch == '+' || ch == '-' || ch == '*' || ch == '/') {
                op_pos = i; op = ch; break;
            }
        }
        if (op_pos > 0) {
            double a = expr.substring(0, op_pos).toDouble();
            double b = expr.substring(op_pos + 1).toDouble();
            double res = calc_eval_binary(a, b, op);
            char rb[32];
            calc_format_double(res, rb, sizeof(rb));
            reply = expr + " = " + String(rb);
        } else {
            reply = "Usage: calc 12+5";
        }
    } else if (c == "roll" || c == "dice") {
        reply = "Dice rolled: " + String((int)random(1, 7));
    } else if (c == "coin" || c == "flip") {
        reply = (random(0, 2) == 0) ? "Coin: Heads" : "Coin: Tails";
    } else if (c.startsWith("rand")) {
        int mx = 100;
        if (c.length() > 5) {
            int p = c.substring(5).toInt();
            if (p > 1) mx = p;
        }
        reply = "Random (1-" + String(mx) + "): " + String((int)random(1, mx + 1));
    } else if (c == "joke") {
        static const char *jokes[] = {
            "Why do programmers prefer dark mode? Light attracts bugs!",
            "ESP32: 2 cores, 0 excuses.",
            "There are 10 types of people: binary and non-binary.",
            "My code works... I have no idea why."
        };
        reply = String(jokes[random(0, 4)]);
    } else if (c == "torch") {
        push_chat_msg(false, "Turning on torch...");
        render_chat_feed();
        enter_torch();
        return;
    } else if (c == "aod") {
        push_chat_msg(false, "Entering AOD...");
        render_chat_feed();
        enter_aod();
        return;
    } else if (c == "lock") {
        push_chat_msg(false, "Locking phone...");
        render_chat_feed();
        lock_device();
        return;
    } else if (c == "reboot" || c == "restart") {
        push_chat_msg(false, "Rebooting ESP32...");
        render_chat_feed();
        lv_timer_handler();
        delay(250);
        ESP.restart();
        return;
    } else if (c == "home") {
        load_home_screen();
        return;
    } else if (c == "open settings" || c == "settings") {
        load_settings_app();
        return;
    } else if (c == "open wifi") {
        load_wifi_app();
        return;
    } else if (c == "open files" || c == "files") {
        load_files_app();
        return;
    } else if (c == "open weather") {
        load_weather_app();
        return;
    } else if (c == "open calc" || c == "calc") {
        load_calculator_app();
        return;
    } else if (c == "open snake" || c == "snake") {
        snake_playing = false; snake_game_over = false;
        load_snake_app();
        return;
    } else if (c == "open 2048" || c == "2048") {
        load_2048_app();
        return;
    } else if (c == "open flappy" || c == "flappy") {
        flappy_running = false; flappy_dead = false;
        load_flappy_app();
        return;
    } else if (c == "open breaker" || c == "breaker" || c == "arkanoid") {
        brk_in_game = false; brk_over = false; brk_won = false;
        load_breaker_app();
        return;
    } else if (c == "open invaders" || c == "invaders" || c == "shooter") {
        inv_in_game = false; inv_over = false;
        load_invaders_app();
        return;
    } else if (c == "open tetris" || c == "tetris") {
        tet_in_game = false; tet_over = false;
        load_tetris_app();
        return;
    } else if (c == "open mines" || c == "mines" || c == "minesweeper") {
        mn_in_game = false; mn_over = false; mn_won = false;
        load_mines_app();
        return;
    } else if (c == "open reddit" || c == "reddit") {
        red_open_idx = -1;
        load_reddit_app();
        return;
    } else if (c == "wiki" || c == "wikipedia" || c.startsWith("wiki ")) {
        wiki_search_mode = false;
        if (c.startsWith("wiki ") && orig.length() > 5) {
            wiki_query = orig.substring(5);
            wiki_query.trim();
            wiki_title = "";
        }
        load_wiki_app();
        return;
    } else if (c == "open gemini" || c == "gemini" || c.startsWith("gemini ")) {
        if (sec_gemini_lock && phone_pin_enabled && phone_pin_code.length() >= 4) {
            pending_unlock_app_id = 11;
            pin_screen_mode = 0;
            open_pin_screen(false);
            return;
        }
        if (c.startsWith("gemini key ") && orig.length() > 11) {
            String k = orig.substring(11);
            k.trim();
            gemini_save_api_key(k);
            push_chat_msg(false, web_tr("Gemini API key saved!", "API ключ Gemini сохранён!", "API ключ Gemini збережено!", "Gemini API-Key gespeichert!"));
            return;
        }
        gem_screen_mode = 0;
        if (c.startsWith("gemini ") && orig.length() > 7) {
            gem_pending_prompt = orig.substring(7);
            gem_pending_prompt.trim();
        }
        load_gemini_app();
        return;
    } else if (c == "open telegram" || c == "telegram" || c == "tg" || c.startsWith("tg token ")) {
        if (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4) {
            pending_unlock_app_id = 12;
            pin_screen_mode = 0;
            open_pin_screen(false);
            return;
        }
        if (c.startsWith("tg token ") && orig.length() > 9) {
            String t = orig.substring(9);
            t.trim();
            tg_save_bot_token(t);
            push_chat_msg(false, web_tr("Telegram token saved!", "Токен Telegram сохранён!", "Токен Telegram збережено!", "Telegram-Token gespeichert!"));
            return;
        }
        tg_open_chat = -1;
        tg_input_mode = 0;
        load_telegram_app();
        return;
    } else if (c == "open notes") {
        idea_main_tab = 0; load_lymox_idea_app();
        return;
    } else if (c == "open calendar" || c == "calendar") {
        idea_main_tab = 1; load_lymox_idea_app();
        return;
    } else if (c == "open messages" || c == "sms") {
        lymo_in_thread = false; load_messages_app();
        return;
    } else if (c == "open gallery" || c == "gallery") {
        if (gallery_pin_code.length() >= 4) {
            gal_pending_has_path = false;
            gal_pending_path = "";
            pending_unlock_app_id = 5;
            pin_screen_mode = 4;
            open_pin_screen(false);
        } else {
            load_gallery_app();
        }
        return;
    } else if (c == "open security") {
        if (phone_pin_enabled && phone_pin_code.length() >= 4) {
            pending_unlock_app_id = 10;
            pin_screen_mode = 0;
            open_pin_screen(false);
        } else {
            load_security_app();
        }
        return;
    } else if (c == "clear") {
        chat_count = 0;
        push_chat_msg(false, "Chat cleared.");
        render_chat_feed();
        return;
    } else if (c == "help") {
        reply = "time, date, ram, sys, ip, mac, wifi, weather, alarm, notes, pin, bright 150, theme dark/light, lang ru/en/uk/de, timer 30, calc 5*8. Type: help2";
    } else if (c == "help2") {
        reply = "roll, coin, rand 50, joke, torch, aod, lock, reboot, home, files, settings, snake, 2048, flappy, calendar, sms, gallery, clear";
    } else {
        reply = "Unknown cmd. Type: help or help2";
    }

    push_chat_msg(false, reply);
    render_chat_feed();
}

void load_assistant_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (chat_count == 0) {
        push_chat_msg(false, "Hi! Type: hi, time, weather, ram or help");
    }

    lv_obj_t *hdr = lv_label_create(app_container);
    lv_label_set_text(hdr, tr(TR_ASSISTANT));
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(hdr, 10, 4);

    chat_feed_box = lv_obj_create(app_container);
    lv_obj_set_size(chat_feed_box, 224, 68);
    lv_obj_set_pos(chat_feed_box, 8, 22);
    lv_obj_set_style_bg_color(chat_feed_box, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(chat_feed_box, 0, 0);
    lv_obj_set_style_radius(chat_feed_box, 8, 0);
    lv_obj_set_style_pad_all(chat_feed_box, 5, 0);
    lv_obj_set_style_pad_row(chat_feed_box, 4, 0);
    lv_obj_set_flex_flow(chat_feed_box, LV_FLEX_FLOW_COLUMN);

    render_chat_feed();

    cmd_input_ta = lv_textarea_create(app_container);
    lv_obj_set_size(cmd_input_ta, 224, 28);
    lv_obj_set_pos(cmd_input_ta, 8, 94);
    lv_textarea_set_one_line(cmd_input_ta, true);
    lv_textarea_set_placeholder_text(cmd_input_ta, tr(TR_TYPE_CMD));
    lv_obj_set_style_bg_color(cmd_input_ta, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_text_color(cmd_input_ta, lv_color_hex(ui.text_main), 0);
    lv_obj_set_style_border_width(cmd_input_ta, 0, 0);

    lv_obj_t *kb = lv_keyboard_create(app_container);
    lv_obj_set_size(kb, 240, 144);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, cmd_input_ta);
    apply_keyboard_theme(kb);

    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        if (cmd_input_ta) {
            String cmd_str = String(lv_textarea_get_text(cmd_input_ta));
            lv_textarea_set_text(cmd_input_ta, "");
            execute_assistant_command(cmd_str.c_str());
        }
    }, LV_EVENT_READY, NULL);
}

// --- 11. WEATHER APP ---
struct CityWeatherPreset {
    const char *names[4];
    float lat;
    float lon;
    int temp_now;
    int cloud_pct;
    int wind_kmh;
    int h_temp[4];
    int h_cloud[4];
};

static const int WEATHER_CITY_COUNT = 7;
static const CityWeatherPreset city_weather_presets[WEATHER_CITY_COUNT] = {
    {{"Kyiv", "Киев", "Київ", "Kiew"},               50.4501f, 30.5234f, 4, 45, 12, {4, 3, 2, 1},  {45, 60, 75, 80}},
    {{"Uman", "Умань", "Умань", "Uman"},             48.7484f, 30.2218f, 5, 25, 10, {5, 4, 3, 2},  {25, 30, 40, 50}},
    {{"Lviv", "Львов", "Львів", "Lemberg"},          49.8397f, 24.0297f, 3, 85, 16, {3, 2, 2, 1},  {85, 90, 80, 70}},
    {{"Odesa", "Одесса", "Одеса", "Odessa"},         46.4825f, 30.7233f, 8, 15, 14, {8, 7, 6, 6},  {15, 20, 25, 30}},
    {{"Kharkiv", "Харьков", "Харків", "Charkiw"},    49.9935f, 36.2304f, 2, 70, 11, {2, 1, 0, -1}, {70, 75, 85, 90}},
    {{"Warsaw", "Варшава", "Варшава", "Warschau"},   52.2297f, 21.0122f, 5, 50, 13, {5, 4, 4, 3},  {50, 55, 65, 70}},
    {{"Berlin", "Берлин", "Берлін", "Berlin"},       52.5200f, 13.4050f, 6, 40, 15, {6, 5, 5, 4},  {40, 45, 50, 60}}
};

String decode_wmo_sky(int code) {
    if (code == 0)  return String(web_tr("Clear Sky", "Ясно", "Ясно", "Klar"));
    if (code <= 2)  return String(web_tr("Partly Cloudy", "Малооблачно", "Малохмарно", "Wolkig"));
    if (code == 3)  return String(web_tr("Overcast", "Пасмурно", "Хмарно", "Bedeckt"));
    if (code <= 48) return String(web_tr("Foggy", "Туман", "Туман", "Nebel"));
    if (code <= 57) return String(web_tr("Drizzle", "Морось", "Мряка", "Niesel"));
    if (code <= 67) return String(web_tr("Rain", "Дождь", "Дощ", "Regen"));
    if (code <= 77) return String(web_tr("Snow", "Снег", "Сніг", "Schnee"));
    if (code <= 82) return String(web_tr("Showers", "Ливень", "Злива", "Schauer"));
    return String(web_tr("Storm", "Гроза", "Гроза", "Gewitter"));
}

bool extract_json_str(const String &src, const char *key, String &out) {
    String pat = String("\"") + key + "\":\"";
    int p = src.indexOf(pat);
    if (p < 0) return false;
    p += pat.length();
    int e = src.indexOf('"', p);
    if (e < 0) return false;
    out = src.substring(p, e);
    return true;
}

bool extract_json_num(const String &src, const char *key, float &out) {
    String pat = String("\"") + key + "\":";
    int p = src.indexOf(pat);
    if (p < 0) return false;
    p += pat.length();
    out = src.substring(p).toFloat();
    return true;
}

void draw_mini_weather_badge(lv_obj_t *parent, int wmo_code, int cloud_pct, int rain_pct, bool big) {
    int sz = big ? 32 : 24;
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, sz, sz);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    bool is_rain = (wmo_code >= 51 && wmo_code <= 67) || (wmo_code >= 80 && wmo_code <= 99) || (rain_pct >= 55);
    bool is_snow = (wmo_code >= 71 && wmo_code <= 77);
    bool is_clear = (!is_rain && !is_snow && (wmo_code == 0 || cloud_pct < 25));
    bool is_partly = (!is_rain && !is_snow && !is_clear && cloud_pct < 70);

    if (is_clear || is_partly) {
        lv_obj_t *sun = lv_obj_create(box);
        int s = big ? (is_clear ? 18 : 13) : (is_clear ? 14 : 10);
        lv_obj_set_size(sun, s, s);
        lv_obj_set_style_radius(sun, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(sun, lv_color_hex(0xFACC15), 0);
        lv_obj_set_style_border_width(sun, 0, 0);
        if (is_clear) {
            lv_obj_center(sun);
        } else {
            lv_obj_align(sun, LV_ALIGN_TOP_RIGHT, -2, 2);
        }
    }

    if (!is_clear) {
        uint32_t cld_col = (is_rain || cloud_pct >= 75) ? 0x94A3B8 : 0xE2E8F0;
        lv_obj_t *c1 = lv_obj_create(box);
        lv_obj_set_size(c1, big ? 14 : 10, big ? 14 : 10);
        lv_obj_set_pos(c1, big ? 5 : 4, big ? 6 : 4);
        lv_obj_set_style_radius(c1, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(c1, lv_color_hex(cld_col), 0);
        lv_obj_set_style_border_width(c1, 0, 0);

        lv_obj_t *c2 = lv_obj_create(box);
        lv_obj_set_size(c2, big ? 22 : 17, big ? 10 : 8);
        lv_obj_set_pos(c2, big ? 4 : 3, big ? 12 : 9);
        lv_obj_set_style_radius(c2, 5, 0);
        lv_obj_set_style_bg_color(c2, lv_color_hex(cld_col), 0);
        lv_obj_set_style_border_width(c2, 0, 0);
    }

    if (is_rain) {
        for (int k = 0; k < 3; k++) {
            lv_obj_t *drop = lv_obj_create(box);
            lv_obj_set_size(drop, 2, big ? 6 : 4);
            lv_obj_set_pos(drop, (big ? 7 : 5) + k * (big ? 7 : 5), big ? 23 : 18);
            lv_obj_set_style_radius(drop, 1, 0);
            lv_obj_set_style_bg_color(drop, lv_color_hex(0x38BDF8), 0);
            lv_obj_set_style_border_width(drop, 0, 0);
        }
    } else if (is_snow) {
        for (int k = 0; k < 3; k++) {
            lv_obj_t *fl = lv_obj_create(box);
            lv_obj_set_size(fl, 3, 3);
            lv_obj_set_pos(fl, (big ? 7 : 5) + k * (big ? 7 : 5), big ? 24 : 18);
            lv_obj_set_style_radius(fl, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(fl, lv_color_hex(0xE0F2FE), 0);
            lv_obj_set_style_border_width(fl, 0, 0);
        }
    }
}

bool fetch_open_meteo_coords(float lat, float lon, const String &city_label) {
    if (WiFi.status() != WL_CONNECTED) return false;
    WiFi.setSleep(false);

    char url[280];
    snprintf(url, sizeof(url),
             "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,cloud_cover,wind_speed_10m"
             "&hourly=temperature_2m,cloud_cover,precipitation_probability,weather_code"
             "&timezone=auto&forecast_days=2",
             lat, lon);

    WiFiClient wc;
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setTimeout(5500);
    if (!http.begin(wc, url)) return false;
    http.addHeader("Accept-Encoding", "identity");
    int code = http.GET();
    if (code != 200) {
        http.end();
        wc.stop();
        return false;
    }
    String wjson = http.getString();
    http.end();
    wc.stop();

    int cur_pos = wjson.indexOf("\"current\":{");
    if (cur_pos < 0) return false;
    int h_pos = wjson.indexOf("\"hourly\":{");
    String cw_sub = (h_pos > cur_pos) ? wjson.substring(cur_pos, h_pos) : wjson.substring(cur_pos);

    float cur_t = 0.0f, cur_feels = 0.0f, cur_hum = 60.0f, cur_w = 0.0f, cur_cld = 0.0f, wcode_f = 0.0f;
    if (!extract_json_num(cw_sub, "temperature_2m", cur_t)) return false;
    if (!extract_json_num(cw_sub, "apparent_temperature", cur_feels)) cur_feels = cur_t;
    extract_json_num(cw_sub, "relative_humidity_2m", cur_hum);
    extract_json_num(cw_sub, "weather_code", wcode_f);
    extract_json_num(cw_sub, "cloud_cover", cur_cld);
    extract_json_num(cw_sub, "wind_speed_10m", cur_w);

    // Определяем локальный час выбранного города прямо из current.time ("2026-11-26T00:45")!
    int cur_h = dt_hour;
    struct tm ti;
    if (getLocalTime(&ti, 5) && (ti.tm_year + 1900) >= 2024) cur_h = ti.tm_hour;
    String cur_time_str = "";
    if (extract_json_str(cw_sub, "time", cur_time_str)) {
        int tp = cur_time_str.indexOf('T');
        if (tp >= 0 && tp + 2 < (int)cur_time_str.length()) {
            int parsed_h = cur_time_str.substring(tp + 1, tp + 3).toInt();
            if (parsed_h >= 0 && parsed_h <= 23) cur_h = parsed_h;
        }
    }

    String clean_loc = web_sanitize_utf8(city_label);
    w_loc_name  = clean_loc.length() > 0 ? clean_loc : String("Wi-Fi Loc");
    w_temp_now  = (int)roundf(cur_t);
    w_feels_now = (int)roundf(cur_feels);
    w_hum_now   = constrain((int)roundf(cur_hum), 0, 100);
    w_wind_kmh  = max(0, (int)roundf(cur_w));
    w_code_now  = (int)roundf(wcode_f);
    w_cloud_pct = constrain((int)roundf(cur_cld), 0, 100);
    w_sky_now   = decode_wmo_sky(w_code_now);

    if (h_pos > 0) {
        auto parse_hourly_arr = [&](const char *arr_key, int *dst_arr, int *cur_out) {
            int ap = wjson.indexOf(arr_key, h_pos);
            if (ap < 0) return;
            int lb = wjson.indexOf('[', ap);
            int rb = wjson.indexOf(']', lb);
            if (lb < 0 || rb < 0) return;
            String arr = wjson.substring(lb + 1, rb);
            int idx = 0, start = 0;
            int vals[48];
            while (idx < 48 && start < (int)arr.length()) {
                int comma = arr.indexOf(',', start);
                String tok = (comma < 0) ? arr.substring(start) : arr.substring(start, comma);
                vals[idx++] = (int)roundf(tok.toFloat());
                if (comma < 0) break;
                start = comma + 1;
            }
            if (idx > 0) {
                if (cur_out && cur_h < idx) *cur_out = vals[cur_h];
                for (int k = 0; k < 4; k++) {
                    int target = min(idx - 1, cur_h + (k + 1) * 2);
                    dst_arr[k] = vals[target];
                }
            }
        };

        parse_hourly_arr("\"temperature_2m\":",            w_h_temp,  NULL);
        parse_hourly_arr("\"cloud_cover\":",               w_h_cloud, NULL);
        parse_hourly_arr("\"precipitation_probability\":", w_h_rain,  &w_rain_now);
        parse_hourly_arr("\"weather_code\":",              w_h_code,  NULL);
    }

    w_last_fetch_ms = millis();
    weather_fetched_once = true;
    return true;
}

bool fetch_wifi_location_weather() {
    if (WiFi.status() != WL_CONNECTED) return false;
    WiFi.setSleep(false);

    String city_str = "";
    float lat = 0.0f, lon = 0.0f;
    bool got_geo = false;

    // 1. Основная геолокация по IP (ip-api.com с локализацией)
    {
        WiFiClient wc;
        HTTPClient http;
        http.useHTTP10(true);
        http.setReuse(false);
        http.setTimeout(4000);
        String g_url = "http://ip-api.com/json/?fields=status,city,lat,lon";
        if (current_lang == LANG_RU) g_url += "&lang=ru";
        else if (current_lang == LANG_DE) g_url += "&lang=de";
        if (http.begin(wc, g_url)) {
            if (http.GET() == 200) {
                String geo = http.getString();
                if (extract_json_str(geo, "city", city_str) &&
                    extract_json_num(geo, "lat", lat) &&
                    extract_json_num(geo, "lon", lon)) {
                    got_geo = true;
                }
            }
            http.end();
        }
        wc.stop();
    }

    // 2. Резервная геолокация (ipwho.is)
    if (!got_geo) {
        WiFiClient wc;
        HTTPClient http;
        http.useHTTP10(true);
        http.setReuse(false);
        http.setTimeout(4500);
        if (http.begin(wc, "http://ipwho.is/?fields=success,city,latitude,longitude")) {
            if (http.GET() == 200) {
                String geo = http.getString();
                if (extract_json_str(geo, "city", city_str) &&
                    extract_json_num(geo, "latitude", lat) &&
                    extract_json_num(geo, "longitude", lon)) {
                    got_geo = true;
                }
            }
            http.end();
        }
        wc.stop();
    }

    if (!got_geo) return false;
    w_auto_lat = lat;
    w_auto_lon = lon;
    w_auto_city = web_sanitize_utf8(city_str);
    if (w_auto_city.length() == 0) w_auto_city = "Wi-Fi";

    if (fetch_open_meteo_coords(w_auto_lat, w_auto_lon, w_auto_city)) {
        w_cached_key = -1;
        return true;
    }
    return false;
}

void apply_preset_weather(int idx) {
    int k = (idx % WEATHER_CITY_COUNT + WEATHER_CITY_COUNT) % WEATHER_CITY_COUNT;
    int ml = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
    const CityWeatherPreset &p = city_weather_presets[k];
    w_loc_name  = String(p.names[ml]);
    w_temp_now  = p.temp_now;
    w_feels_now = p.temp_now - 2;
    w_hum_now   = 65;
    w_cloud_pct = p.cloud_pct;
    w_rain_now  = (p.cloud_pct > 70) ? 55 : ((p.cloud_pct > 40) ? 20 : 5);
    w_wind_kmh  = p.wind_kmh;
    w_code_now  = (p.cloud_pct > 75) ? 3 : ((p.cloud_pct > 30) ? 2 : 0);
    w_sky_now   = decode_wmo_sky(w_code_now);
    for (int i = 0; i < 4; i++) {
        w_h_temp[i]  = p.h_temp[i];
        w_h_cloud[i] = p.h_cloud[i];
        w_h_rain[i]  = (p.h_cloud[i] > 75) ? 60 : ((p.h_cloud[i] > 45) ? 25 : 10);
        w_h_code[i]  = (w_h_rain[i] >= 50) ? 61 : ((p.h_cloud[i] > 70) ? 3 : 2);
    }
}

void load_weather_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    int ml = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
    bool stale = (w_last_fetch_ms == 0 || millis() - w_last_fetch_ms > 600000UL);
    if (weather_auto_mode) {
        if (WiFi.status() == WL_CONNECTED && (!weather_fetched_once || w_cached_key != -1 || stale)) {
            if (w_auto_city.length() > 0 && (w_auto_lat != 0.0f || w_auto_lon != 0.0f)) {
                if (fetch_open_meteo_coords(w_auto_lat, w_auto_lon, w_auto_city)) w_cached_key = -1;
            } else {
                fetch_wifi_location_weather();
            }
        }
    } else {
        int ck = (weather_city_idx % WEATHER_CITY_COUNT + WEATHER_CITY_COUNT) % WEATHER_CITY_COUNT;
        const CityWeatherPreset &p = city_weather_presets[ck];
        if (WiFi.status() == WL_CONNECTED && (w_cached_key != ck || stale)) {
            if (fetch_open_meteo_coords(p.lat, p.lon, String(p.names[ml]))) {
                w_cached_key = ck;
            } else if (w_cached_key != ck) {
                apply_preset_weather(ck);
            }
        } else if (WiFi.status() != WL_CONNECTED || w_cached_key != ck) {
            apply_preset_weather(ck);
        } else {
            w_loc_name = String(p.names[ml]);
        }
    }
    w_sky_now = decode_wmo_sky(w_code_now);

    lv_obj_t *top_c = lv_obj_create(app_container);
    lv_obj_set_size(top_c, 224, 28);
    lv_obj_set_pos(top_c, 8, 4);
    lv_obj_set_style_bg_color(top_c, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(top_c, 0, 0);
    lv_obj_set_style_radius(top_c, 8, 0);
    lv_obj_set_style_pad_all(top_c, 0, 0);
    lv_obj_clear_flag(top_c, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *b_prev = lv_btn_create(top_c);
    lv_obj_set_size(b_prev, 26, 24);
    lv_obj_align(b_prev, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_set_style_bg_color(b_prev, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_shadow_width(b_prev, 0, 0);
    lv_obj_add_event_cb(b_prev, [](lv_event_t *e) {
        weather_auto_mode = false;
        weather_city_idx = (weather_city_idx - 1 + WEATHER_CITY_COUNT) % WEATHER_CITY_COUNT;
        prefs.putBool("w_auto", false);
        prefs.putInt("w_city", weather_city_idx);
        load_weather_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp = lv_label_create(b_prev);
    lv_label_set_text(lp, "<");
    lv_obj_set_style_text_color(lp, lv_color_hex(ui.text_main), 0);
    lv_obj_center(lp);

    lv_obj_t *clbl = lv_label_create(top_c);
    if (weather_auto_mode) {
        lv_label_set_text_fmt(clbl, LV_SYMBOL_WIFI " %s", w_loc_name.c_str());
    } else {
        lv_label_set_text(clbl, w_loc_name.c_str());
    }
    lv_label_set_long_mode(clbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(clbl, 108);
    lv_obj_set_style_text_align(clbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(clbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(clbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(clbl, LV_ALIGN_CENTER, -24, 0);

    lv_obj_t *b_gps = lv_btn_create(top_c);
    lv_obj_set_size(b_gps, 24, 24);
    lv_obj_align(b_gps, LV_ALIGN_RIGHT_MID, -56, 0);
    lv_obj_set_style_bg_color(b_gps, lv_color_hex(weather_auto_mode ? 0x2563EB : ui.btn_bg), 0);
    lv_obj_set_style_shadow_width(b_gps, 0, 0);
    lv_obj_add_event_cb(b_gps, [](lv_event_t *e) {
        weather_auto_mode = true;
        w_last_fetch_ms = 0;
        w_auto_city = "";
        prefs.putBool("w_auto", true);
        fetch_wifi_location_weather();
        load_weather_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *gl = lv_label_create(b_gps);
    lv_label_set_text(gl, LV_SYMBOL_GPS);
    lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(gl, lv_color_hex(weather_auto_mode ? 0xFFFFFF : ui.text_main), 0);
    lv_obj_center(gl);

    lv_obj_t *b_ref = lv_btn_create(top_c);
    lv_obj_set_size(b_ref, 24, 24);
    lv_obj_align(b_ref, LV_ALIGN_RIGHT_MID, -30, 0);
    lv_obj_set_style_bg_color(b_ref, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_shadow_width(b_ref, 0, 0);
    lv_obj_add_event_cb(b_ref, [](lv_event_t *e) {
        w_last_fetch_ms = 0;
        if (weather_auto_mode) {
            fetch_wifi_location_weather();
        } else {
            int ck = (weather_city_idx % WEATHER_CITY_COUNT + WEATHER_CITY_COUNT) % WEATHER_CITY_COUNT;
            int ml2 = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
            if (fetch_open_meteo_coords(city_weather_presets[ck].lat, city_weather_presets[ck].lon, String(city_weather_presets[ck].names[ml2]))) {
                w_cached_key = ck;
            }
        }
        load_weather_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rfl = lv_label_create(b_ref);
    lv_label_set_text(rfl, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(rfl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rfl, lv_color_hex(0x38BDF8), 0);
    lv_obj_center(rfl);

    lv_obj_t *b_next = lv_btn_create(top_c);
    lv_obj_set_size(b_next, 26, 24);
    lv_obj_align(b_next, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_obj_set_style_bg_color(b_next, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_shadow_width(b_next, 0, 0);
    lv_obj_add_event_cb(b_next, [](lv_event_t *e) {
        weather_auto_mode = false;
        weather_city_idx = (weather_city_idx + 1) % WEATHER_CITY_COUNT;
        prefs.putBool("w_auto", false);
        prefs.putInt("w_city", weather_city_idx);
        load_weather_app();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *ln = lv_label_create(b_next);
    lv_label_set_text(ln, ">");
    lv_obj_set_style_text_color(ln, lv_color_hex(ui.text_main), 0);
    lv_obj_center(ln);

    lv_obj_t *now_card = lv_obj_create(app_container);
    lv_obj_set_size(now_card, 224, 96);
    lv_obj_set_pos(now_card, 8, 36);
    lv_obj_set_style_bg_color(now_card, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(now_card, 0, 0);
    lv_obj_set_style_radius(now_card, 12, 0);
    lv_obj_set_style_pad_all(now_card, 8, 0);
    lv_obj_clear_flag(now_card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *tl = lv_label_create(now_card);
    lv_label_set_text_fmt(tl, "%dC", w_temp_now);
    lv_obj_set_style_text_font(tl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(tl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(tl, LV_ALIGN_LEFT_MID, 0, -10);

    lv_obj_t *sky = lv_label_create(now_card);
    lv_label_set_text_fmt(sky, "%s\n%s %d°C",
                          w_sky_now.c_str(),
                          web_tr("Feels", "Ощущ.", "Відч.", "Gef."),
                          w_feels_now);
    lv_label_set_long_mode(sky, LV_LABEL_LONG_DOT);
    lv_obj_set_width(sky, 114);
    lv_obj_set_style_text_font(sky, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sky, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(sky, LV_ALIGN_BOTTOM_LEFT, 2, 1);

    lv_obj_t *icon_holder = lv_obj_create(now_card);
    lv_obj_set_size(icon_holder, 34, 34);
    lv_obj_align(icon_holder, LV_ALIGN_TOP_RIGHT, -2, -2);
    lv_obj_set_style_bg_opa(icon_holder, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(icon_holder, 0, 0);
    lv_obj_set_style_pad_all(icon_holder, 0, 0);
    lv_obj_clear_flag(icon_holder, LV_OBJ_FLAG_SCROLLABLE);
    draw_mini_weather_badge(icon_holder, w_code_now, w_cloud_pct, w_rain_now, true);

    lv_obj_t *cld = lv_label_create(now_card);
    lv_label_set_text_fmt(cld, "%s: %d %s\n%s: %d%% | %d%%",
                          web_tr("Wind", "Ветер", "Вітер", "Wind"), w_wind_kmh,
                          web_tr("km/h", "км/ч", "км/г", "km/h"),
                          tr(TR_RAIN), w_rain_now, w_hum_now);
    lv_obj_set_style_text_font(cld, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(cld, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_style_text_align(cld, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(cld, LV_ALIGN_BOTTOM_RIGHT, -2, 1);

    lv_obj_t *fhdr = lv_label_create(app_container);
    lv_label_set_text(fhdr, tr(TR_NEXT_HOURS));
    lv_obj_set_style_text_font(fhdr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(fhdr, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(fhdr, 10, 136);

    struct tm ti;
    int base_h = dt_hour;
    if (getLocalTime(&ti, 5) && (ti.tm_year + 1900) >= 2024) base_h = ti.tm_hour;

    for (int i = 0; i < 4; i++) {
        int fh = (base_h + (i + 1) * 2) % 24;
        lv_obj_t *hc = lv_obj_create(app_container);
        lv_obj_set_size(hc, 52, 104);
        lv_obj_set_pos(hc, 8 + i * 57, 154);
        lv_obj_set_style_bg_color(hc, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(hc, 0, 0);
        lv_obj_set_style_radius(hc, 8, 0);
        lv_obj_set_style_pad_all(hc, 3, 0);
        lv_obj_clear_flag(hc, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *hl = lv_label_create(hc);
        lv_label_set_text_fmt(hl, "%02d:00", fh);
        lv_obj_set_style_text_font(hl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(hl, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(hl, LV_ALIGN_TOP_MID, 0, 1);

        lv_obj_t *ih = lv_obj_create(hc);
        lv_obj_set_size(ih, 24, 24);
        lv_obj_align(ih, LV_ALIGN_TOP_MID, 0, 18);
        lv_obj_set_style_bg_opa(ih, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(ih, 0, 0);
        lv_obj_set_style_pad_all(ih, 0, 0);
        lv_obj_clear_flag(ih, LV_OBJ_FLAG_SCROLLABLE);
        draw_mini_weather_badge(ih, w_h_code[i], w_h_cloud[i], w_h_rain[i], false);

        lv_obj_t *ht = lv_label_create(hc);
        lv_label_set_text_fmt(ht, "%d°C", w_h_temp[i]);
        lv_obj_set_style_text_font(ht, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(ht, lv_color_hex(ui.text_main), 0);
        lv_obj_align(ht, LV_ALIGN_BOTTOM_MID, 0, -18);

        lv_obj_t *hr = lv_label_create(hc);
        lv_label_set_text_fmt(hr, "%d%%", w_h_rain[i]);
        lv_obj_set_style_text_font(hr, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(hr, lv_color_hex(0x38BDF8), 0);
        lv_obj_align(hr, LV_ALIGN_BOTTOM_MID, 0, -2);
    }
}

// --- 7-Й СЛОТ: CALCULATOR (Вкладка 1) + MINI-GAME (Вкладка 2) ---
static void calc_format_double(double v, char *out, size_t len) {
    if (isnan(v) || isinf(v)) {
        snprintf(out, len, "Error");
        return;
    }
    if (fabs(v) < 1e-11) v = 0.0;
    double rounded = round(v);
    if (fabs(v - rounded) < 1e-9 && fabs(rounded) < 1e12) {
        snprintf(out, len, "%.0f", rounded);
    } else {
        snprintf(out, len, "%.11g", v);
    }
}

static double calc_eval_binary(double a, double b, char op) {
    switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/': return (fabs(b) < 1e-12) ? NAN : (a / b);
        default:  return b;
    }
}

static void calc_refresh_ui() {
    if (calc_val_lbl && lv_obj_is_valid(calc_val_lbl)) {
        size_t nlen = calc_input_str.length();
        if (nlen >= 16) {
            lv_obj_set_style_text_font(calc_val_lbl, &lv_font_montserrat_12, 0);
        } else if (nlen >= 11) {
            lv_obj_set_style_text_font(calc_val_lbl, &lv_font_montserrat_16, 0);
        } else {
            lv_obj_set_style_text_font(calc_val_lbl, &lv_font_montserrat_20, 0);
        }
        lv_label_set_text(calc_val_lbl, calc_input_str.c_str());
    }
    if (calc_expr_lbl && lv_obj_is_valid(calc_expr_lbl)) {
        char buf[36];
        if (calc_op != 0) {
            char a_buf[18];
            calc_format_double(calc_acc, a_buf, sizeof(a_buf));
            snprintf(buf, sizeof(buf), "%s %c", a_buf, calc_op);
        } else {
            snprintf(buf, sizeof(buf), "Ready");
        }
        lv_label_set_text(calc_expr_lbl, buf);
    }
}

static void calc_handle_key(const char *key) {
    if (strcmp(key, "C") == 0) {
        calc_acc = 0.0;
        calc_op = 0;
        calc_input_str = "0";
        calc_reset_next = true;
        calc_refresh_ui();
        return;
    }

    if (strcmp(key, "<-") == 0) {
        if (calc_reset_next || calc_input_str == "Error") {
            calc_input_str = "0";
            calc_reset_next = true;
        } else if (calc_input_str.length() > 1) {
            calc_input_str.remove(calc_input_str.length() - 1);
            if (calc_input_str == "-") calc_input_str = "0";
        } else {
            calc_input_str = "0";
        }
        calc_refresh_ui();
        return;
    }

    if (strcmp(key, "+/-") == 0) {
        if (calc_input_str == "Error" || calc_input_str == "0") return;
        if (calc_input_str.startsWith("-")) {
            calc_input_str.remove(0, 1);
        } else {
            calc_input_str = "-" + calc_input_str;
        }
        calc_refresh_ui();
        return;
    }

    if (strcmp(key, ".") == 0) {
        if (calc_reset_next || calc_input_str == "Error") {
            calc_input_str = "0.";
            calc_reset_next = false;
        } else if (calc_input_str.indexOf('.') < 0) {
            calc_input_str += ".";
        }
        calc_refresh_ui();
        return;
    }

    if (key[0] >= '0' && key[0] <= '9' && key[1] == '\0') {
        if (calc_reset_next || calc_input_str == "Error" || calc_input_str == "0") {
            calc_input_str = String(key[0]);
            calc_reset_next = false;
        } else if (calc_input_str.length() < 24) {
            calc_input_str += key[0];
        }
        calc_refresh_ui();
        return;
    }

    if (strcmp(key, "+") == 0 || strcmp(key, "-") == 0 ||
        strcmp(key, "*") == 0 || strcmp(key, "/") == 0 || strcmp(key, "=") == 0) {
        if (calc_input_str == "Error") {
            calc_acc = 0.0;
            calc_op = 0;
            calc_input_str = "0";
            calc_reset_next = true;
            calc_refresh_ui();
            return;
        }

        double cur_val = calc_input_str.toDouble();
        if (calc_op == 0) {
            calc_acc = cur_val;
        } else if (!calc_reset_next) {
            calc_acc = calc_eval_binary(calc_acc, cur_val, calc_op);
        }

        char res_buf[36];
        calc_format_double(calc_acc, res_buf, sizeof(res_buf));
        calc_input_str = String(res_buf);

        if (strcmp(key, "=") == 0) {
            calc_op = 0;
        } else {
            calc_op = key[0];
        }
        calc_reset_next = true;
        calc_refresh_ui();
    }
}

void load_calculator_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    {
        lv_obj_t *disp = lv_obj_create(app_container);
        lv_obj_set_size(disp, 224, 52);
        lv_obj_set_pos(disp, 8, 32);
        lv_obj_set_style_bg_color(disp, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(disp, 0, 0);
        lv_obj_set_style_radius(disp, 10, 0);
        lv_obj_set_style_pad_all(disp, 6, 0);
        lv_obj_clear_flag(disp, LV_OBJ_FLAG_SCROLLABLE);

        calc_expr_lbl = lv_label_create(disp);
        lv_obj_set_style_text_font(calc_expr_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(calc_expr_lbl, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(calc_expr_lbl, LV_ALIGN_TOP_RIGHT, 0, -2);

        calc_val_lbl = lv_label_create(disp);
        lv_obj_set_style_text_font(calc_val_lbl, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(calc_val_lbl, lv_color_hex(ui.text_main), 0);
        lv_obj_align(calc_val_lbl, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
        calc_refresh_ui();

        static const char *keys[20] = {
            "C",   "<-",  "+/-", "/",
            "7",   "8",   "9",   "*",
            "4",   "5",   "6",   "-",
            "1",   "2",   "3",   "+",
            "0",   ".",   "=",   "C"
        };

        const int bw = 53;
        const int bh = 32;
        const int gx = 4;
        const int gy = 3;

        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 4; c++) {
                int idx = r * 4 + c;
                if (r == 4 && c == 3) continue; // '=' spans cols 2..3 on row 4

                const char *ktxt = keys[idx];
                int kw = (r == 4 && c == 2) ? (bw * 2 + gx) : bw;
                int kx = 8 + c * (bw + gx);
                int ky = 88 + r * (bh + gy);

                uint32_t bg_c = ui.card_bg;
                uint32_t fg_c = ui.text_main;
                if (strcmp(ktxt, "=") == 0) {
                    bg_c = 0x2563EB;
                    fg_c = 0xFFFFFF;
                } else if (strcmp(ktxt, "/") == 0 || strcmp(ktxt, "*") == 0 ||
                           strcmp(ktxt, "-") == 0 || strcmp(ktxt, "+") == 0) {
                    bg_c = 0x1D4ED8;
                    fg_c = 0xFFFFFF;
                } else if (strcmp(ktxt, "C") == 0 || strcmp(ktxt, "<-") == 0 || strcmp(ktxt, "+/-") == 0) {
                    bg_c = ui.btn_bg;
                    fg_c = (strcmp(ktxt, "C") == 0) ? 0xEF4444 : ui.text_main;
                }

                lv_obj_t *btn = lv_btn_create(app_container);
                lv_obj_set_size(btn, kw, bh);
                lv_obj_set_pos(btn, kx, ky);
                lv_obj_set_style_bg_color(btn, lv_color_hex(bg_c), 0);
                lv_obj_set_style_bg_color(btn, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
                lv_obj_set_style_radius(btn, 7, 0);
                lv_obj_set_style_shadow_width(btn, 0, 0);
                lv_obj_set_style_pad_all(btn, 0, 0);

                lv_obj_add_event_cb(btn, [](lv_event_t *e) {
                    speaker_play_click();
                    const char *kt = (const char *)lv_event_get_user_data(e);
                    calc_handle_key(kt);
                }, LV_EVENT_CLICKED, (void *)ktxt);

                lv_obj_t *lbl = lv_label_create(btn);
                lv_label_set_text(lbl, ktxt);
                lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
                lv_obj_set_style_text_color(lbl, lv_color_hex(fg_c), 0);
                lv_obj_center(lbl);
            }
        }
    }
}

static void snake_spawn_food() {
    for (int attempt = 0; attempt < 64; attempt++) {
        int fx = random(0, SNAKE_COLS);
        int fy = random(0, SNAKE_ROWS);
        bool occupied = false;
        for (int i = 0; i < snake_len; i++) {
            if (snake_x[i] == fx && snake_y[i] == fy) {
                occupied = true;
                break;
            }
        }
        if (!occupied) {
            snake_food_x = fx;
            snake_food_y = fy;
            return;
        }
    }
    snake_food_x = 0;
    snake_food_y = 0;
}

static void snake_init_match() {
    snake_score = 0;
    snake_len = 3;
    snake_dir_x = 1;
    snake_dir_y = 0;
    snake_next_dx = 1;
    snake_next_dy = 0;
    snake_x[0] = 4; snake_y[0] = 5;
    snake_x[1] = 3; snake_y[1] = 5;
    snake_x[2] = 2; snake_y[2] = 5;
    snake_game_over = false;
    snake_playing = true;
    snake_spawn_food();
}

// Прямая векторная отрисовка поля Змейки (0 байт malloc — никогда не пропадает!)
static void snake_board_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
    if (!obj || !draw_ctx) return;

    const int cell = 11;
    lv_area_t base = obj->coords;

    lv_draw_rect_dsc_t food_dsc;
    lv_draw_rect_dsc_init(&food_dsc);
    food_dsc.bg_color = lv_color_hex(0xEF4444);
    food_dsc.bg_opa = LV_OPA_COVER;
    food_dsc.radius = 4;
    lv_area_t fa;
    fa.x1 = base.x1 + snake_food_x * cell + 2;
    fa.y1 = base.y1 + snake_food_y * cell + 2;
    fa.x2 = fa.x1 + (cell - 4) - 1;
    fa.y2 = fa.y1 + (cell - 4) - 1;
    lv_draw_rect(draw_ctx, &food_dsc, &fa);

    for (int i = 0; i < snake_len; i++) {
        lv_draw_rect_dsc_t seg_dsc;
        lv_draw_rect_dsc_init(&seg_dsc);
        seg_dsc.bg_color = (i == 0) ? lv_color_hex(0x4ADE80) : lv_color_hex(0x22C55E);
        seg_dsc.bg_opa = LV_OPA_COVER;
        seg_dsc.radius = (i == 0) ? 3 : 2;
        lv_area_t sa;
        sa.x1 = base.x1 + snake_x[i] * cell + 1;
        sa.y1 = base.y1 + snake_y[i] * cell + 1;
        sa.x2 = sa.x1 + (cell - 2) - 1;
        sa.y2 = sa.y1 + (cell - 2) - 1;
        lv_draw_rect(draw_ctx, &seg_dsc, &sa);
    }
}

static void snake_draw_board() {
    if (!snake_canvas || !lv_obj_is_valid(snake_canvas)) return;
    lv_obj_invalidate(snake_canvas);
}

static void snake_update_labels() {
    if (snake_score_lbl && lv_obj_is_valid(snake_score_lbl)) {
        lv_label_set_text_fmt(snake_score_lbl, "%s: %d", tr(TR_SCORE), snake_score);
    }
    if (snake_best_lbl && lv_obj_is_valid(snake_best_lbl)) {
        lv_label_set_text_fmt(snake_best_lbl, "%s: %d", tr(TR_BEST), snake_best_score);
    }
    if (snake_status_lbl && lv_obj_is_valid(snake_status_lbl)) {
        if (snake_game_over) {
            lv_label_set_text(snake_status_lbl, tr(TR_GAME_OVER));
        } else if (snake_playing) {
            lv_label_set_text(snake_status_lbl, tr(TR_PLAYING));
        } else {
            lv_label_set_text(snake_status_lbl, tr(TR_MAIN_MENU));
        }
    }
}

static void snake_step_tick() {
    if (!snake_playing || snake_game_over) return;

    snake_dir_x = snake_next_dx;
    snake_dir_y = snake_next_dy;

    int nx = snake_x[0] + snake_dir_x;
    int ny = snake_y[0] + snake_dir_y;

    if (nx < 0 || nx >= SNAKE_COLS || ny < 0 || ny >= SNAKE_ROWS) {
        snake_game_over = true;
        snake_playing = false;
        speaker_play_game_over();
        load_snake_app();
        return;
    }

    bool will_eat = (nx == snake_food_x && ny == snake_food_y);
    int check_len = will_eat ? snake_len : (snake_len - 1);
    for (int i = 0; i < check_len; i++) {
        if (snake_x[i] == nx && snake_y[i] == ny) {
            snake_game_over = true;
            snake_playing = false;
            speaker_play_game_over();
            load_snake_app();
            return;
        }
    }

    int prev_len = snake_len;
    if (will_eat && snake_len < SNAKE_MAX_LEN) {
        snake_len++;
    }
    for (int i = snake_len - 1; i > 0; i--) {
        if (i - 1 < prev_len) {
            snake_x[i] = snake_x[i - 1];
            snake_y[i] = snake_y[i - 1];
        }
    }
    snake_x[0] = nx;
    snake_y[0] = ny;

    if (will_eat) {
        snake_score++;
        if (snake_score > snake_best_score) {
            snake_best_score = snake_score;
            prefs.putInt("snk_best", snake_best_score);
        }
        speaker_play_game_pop();
        snake_spawn_food();
        snake_update_labels();
    }

    snake_draw_board();
}

static void snake_set_dir(int dx, int dy) {
    if (dx != 0 && snake_dir_x == -dx) return;
    if (dy != 0 && snake_dir_y == -dy) return;
    snake_next_dx = dx;
    snake_next_dy = dy;
}

void load_snake_app() {
    bool keep_play = snake_playing;
    clear_app_container();
    snake_playing = keep_play;
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *top_bar = lv_obj_create(app_container);
    lv_obj_set_size(top_bar, 224, 28);
    lv_obj_set_pos(top_bar, 8, 4);
    lv_obj_set_style_bg_color(top_bar, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(top_bar, 0, 0);
    lv_obj_set_style_radius(top_bar, 8, 0);
    lv_obj_set_style_pad_left(top_bar, 6, 0);
    lv_obj_set_style_pad_right(top_bar, 6, 0);
    lv_obj_clear_flag(top_bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *ico_hold = lv_obj_create(top_bar);
    lv_obj_set_size(ico_hold, 24, 24);
    lv_obj_align(ico_hold, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_opa(ico_hold, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ico_hold, 0, 0);
    lv_obj_set_style_pad_all(ico_hold, 0, 0);
    lv_obj_clear_flag(ico_hold, LV_OBJ_FLAG_SCROLLABLE);
    draw_snake_home_icon(ico_hold, 0x22C55E);

    lv_obj_t *title_l = lv_label_create(top_bar);
    lv_label_set_text(title_l, tr(TR_SNAKE));
    lv_obj_set_style_text_font(title_l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title_l, lv_color_hex(ui.text_main), 0);
    lv_obj_align(title_l, LV_ALIGN_LEFT_MID, 28, 0);

    snake_best_lbl = lv_label_create(top_bar);
    lv_label_set_text_fmt(snake_best_lbl, "%s: %d", tr(TR_BEST), snake_best_score);
    lv_obj_set_style_text_font(snake_best_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(snake_best_lbl, lv_color_hex(0x4ADE80), 0);
    lv_obj_align(snake_best_lbl, LV_ALIGN_RIGHT_MID, snake_playing ? -48 : -4, 0);

    if (snake_playing) {
        lv_obj_t *snk_back_btn = lv_btn_create(top_bar);
        lv_obj_set_size(snk_back_btn, 44, 20);
        lv_obj_align(snk_back_btn, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_style_bg_color(snk_back_btn, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_radius(snk_back_btn, 5, 0);
        lv_obj_set_style_shadow_width(snk_back_btn, 0, 0);
        lv_obj_set_style_pad_all(snk_back_btn, 0, 0);
        lv_obj_add_event_cb(snk_back_btn, [](lv_event_t *e) {
            snake_playing = false;
            load_snake_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *sbl = lv_label_create(snk_back_btn);
        lv_label_set_text(sbl, tr(TR_BACK));
        lv_obj_set_style_text_font(sbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sbl, lv_color_hex(ui.text_main), 0);
        lv_obj_center(sbl);
    }

    if (!snake_playing) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(ui.card_bg), 0);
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
        draw_snake_home_icon(big_ico, 0x22C55E);

        snake_status_lbl = lv_label_create(menu_card);
        lv_label_set_text(snake_status_lbl, snake_game_over ? tr(TR_GAME_OVER) : tr(TR_MAIN_MENU));
        lv_obj_set_style_text_font(snake_status_lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(snake_status_lbl, lv_color_hex(snake_game_over ? 0xEF4444 : ui.text_main), 0);
        lv_obj_align(snake_status_lbl, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec_lbl = lv_label_create(menu_card);
        if (snake_game_over) {
            lv_label_set_text_fmt(rec_lbl, "%s: %d  |  %s: %d", tr(TR_SCORE), snake_score, tr(TR_RECORD), snake_best_score);
        } else {
            lv_label_set_text_fmt(rec_lbl, "%s: %d", tr(TR_RECORD), snake_best_score);
        }
        lv_obj_set_style_text_font(rec_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec_lbl, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(rec_lbl, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            snake_init_match();
            load_snake_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, tr(TR_PLAY));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            snake_best_score = 0;
            snake_score = 0;
            prefs.putInt("snk_best", 0);
            load_snake_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, tr(TR_RESET_REC));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
    } else {
        lv_obj_t *hud = lv_obj_create(app_container);
        lv_obj_set_size(hud, 224, 22);
        lv_obj_set_pos(hud, 8, 35);
        lv_obj_set_style_bg_color(hud, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(hud, 0, 0);
        lv_obj_set_style_radius(hud, 6, 0);
        lv_obj_set_style_pad_left(hud, 8, 0);
        lv_obj_set_style_pad_right(hud, 8, 0);
        lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

        snake_score_lbl = lv_label_create(hud);
        lv_label_set_text_fmt(snake_score_lbl, "Score: %d", snake_score);
        lv_obj_set_style_text_font(snake_score_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(snake_score_lbl, lv_color_hex(ui.text_main), 0);
        lv_obj_align(snake_score_lbl, LV_ALIGN_LEFT_MID, 0, 0);

        snake_status_lbl = lv_label_create(hud);
        lv_label_set_text(snake_status_lbl, "Playing");
        lv_obj_set_style_text_font(snake_status_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(snake_status_lbl, lv_color_hex(0x4ADE80), 0);
        lv_obj_align(snake_status_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

        snake_canvas = lv_obj_create(app_container);
        lv_obj_set_size(snake_canvas, SNAKE_COLS * 11, SNAKE_ROWS * 11);
        lv_obj_set_pos(snake_canvas, 43, 62);
        lv_obj_set_style_bg_color(snake_canvas, lv_color_hex(0x18181D), 0);
        lv_obj_set_style_border_color(snake_canvas, lv_color_hex(0x3F3F46), 0);
        lv_obj_set_style_border_width(snake_canvas, 1, 0);
        lv_obj_set_style_radius(snake_canvas, 4, 0);
        lv_obj_set_style_pad_all(snake_canvas, 0, 0);
        lv_obj_clear_flag(snake_canvas, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(snake_canvas, snake_board_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
        snake_draw_board();

        auto make_dir_btn = [&](int x, int y, int w, int h, const char *txt, int dx, int dy) {
            lv_obj_t *b = lv_btn_create(app_container);
            lv_obj_set_size(b, w, h);
            lv_obj_set_pos(b, x, y);
            lv_obj_set_style_bg_color(b, lv_color_hex(ui.btn_bg), 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
            lv_obj_set_style_radius(b, 7, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_set_style_pad_all(b, 0, 0);
            lv_obj_add_event_cb(b, [](lv_event_t *e) {
                int packed = (int)(intptr_t)lv_event_get_user_data(e);
                int sdx = (packed >> 8) - 1;
                int sdy = (packed & 0xFF) - 1;
                snake_set_dir(sdx, sdy);
            }, LV_EVENT_PRESSED, (void *)(intptr_t)(((dx + 1) << 8) | (dy + 1)));

            lv_obj_t *l = lv_label_create(b);
            lv_label_set_text(l, txt);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(ui.text_main), 0);
            lv_obj_center(l);
        };

        make_dir_btn(94,  196, 52, 22, "^", 0, -1);
        make_dir_btn(24,  221, 64, 24, "<", -1, 0);
        make_dir_btn(94,  221, 52, 24, "v", 0, 1);
        make_dir_btn(152, 221, 64, 24, ">", 1, 0);

        snake_loop_timer = lv_timer_create([](lv_timer_t *tmr) {
            if (!snake_playing || !snake_canvas || !lv_obj_is_valid(snake_canvas)) {
                return;
            }
            snake_step_tick();
        }, 175, NULL);
    }
}

static void dice_draw_one_die(lv_obj_t *parent, int face_val) {
    if (!parent || !lv_obj_is_valid(parent)) return;
    lv_obj_clean(parent);

    lv_obj_t *die = lv_obj_create(parent);
    lv_obj_set_size(die, 84, 84);
    lv_obj_center(die);
    lv_obj_set_style_bg_color(die, lv_color_hex(0xF4F4F5), 0);
    lv_obj_set_style_border_color(die, lv_color_hex(0x27272A), 0);
    lv_obj_set_style_border_width(die, 2, 0);
    lv_obj_set_style_radius(die, 14, 0);
    lv_obj_set_style_shadow_width(die, 0, 0);
    lv_obj_set_style_pad_all(die, 0, 0);
    lv_obj_clear_flag(die, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    uint32_t pip_col = (face_val == 1 || face_val == 6) ? 0xDC2626 : 0x18181B;
    auto add_pip = [&](int px, int py) {
        lv_obj_t *p = lv_obj_create(die);
        lv_obj_set_size(p, 12, 12);
        lv_obj_set_pos(p, px, py);
        lv_obj_set_style_bg_color(p, lv_color_hex(pip_col), 0);
        lv_obj_set_style_border_width(p, 0, 0);
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_pad_all(p, 0, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    };

    const int lx = 15, mx = 35, rx = 55;
    const int ty = 15, my = 35, by = 55;
    if (face_val == 1 || face_val == 3 || face_val == 5) add_pip(mx, my);
    if (face_val >= 2) { add_pip(lx, ty); add_pip(rx, by); }
    if (face_val >= 4) { add_pip(rx, ty); add_pip(lx, by); }
    if (face_val == 6) { add_pip(lx, my); add_pip(rx, my); }
}

static void dice_refresh_visuals() {
    dice_draw_one_die(dice_canvas_1, dice_val_1);
    if (dice_sum_lbl && lv_obj_is_valid(dice_sum_lbl)) {
        lv_label_set_text_fmt(dice_sum_lbl, "%s: %d", tr(TR_VALUE), dice_val_1);
    }
    if (dice_rolls_lbl && lv_obj_is_valid(dice_rolls_lbl)) {
        lv_label_set_text_fmt(dice_rolls_lbl, "%s: %d", tr(TR_ROLLS), dice_rolls_count);
    }
}

void load_dice_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_app_header(app_container, tr(TR_DICE));

    lv_obj_t *stage = lv_obj_create(app_container);
    lv_obj_set_size(stage, 224, 152);
    lv_obj_set_pos(stage, 8, 36);
    lv_obj_set_style_bg_color(stage, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(stage, 0, 0);
    lv_obj_set_style_radius(stage, 12, 0);
    lv_obj_clear_flag(stage, LV_OBJ_FLAG_SCROLLABLE);

    dice_canvas_1 = lv_obj_create(stage);
    lv_obj_set_size(dice_canvas_1, 96, 96);
    lv_obj_align(dice_canvas_1, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_bg_opa(dice_canvas_1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dice_canvas_1, 0, 0);
    lv_obj_set_style_pad_all(dice_canvas_1, 0, 0);
    lv_obj_clear_flag(dice_canvas_1, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    dice_sum_lbl = lv_label_create(stage);
    lv_obj_set_style_text_font(dice_sum_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(dice_sum_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(dice_sum_lbl, LV_ALIGN_BOTTOM_MID, 0, -18);

    dice_rolls_lbl = lv_label_create(stage);
    lv_obj_set_style_text_font(dice_rolls_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dice_rolls_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(dice_rolls_lbl, LV_ALIGN_BOTTOM_MID, 0, 0);

    dice_refresh_visuals();

    lv_obj_t *roll_btn = lv_btn_create(app_container);
    lv_obj_set_size(roll_btn, 224, 42);
    lv_obj_set_pos(roll_btn, 8, 196);
    lv_obj_set_style_bg_color(roll_btn, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(roll_btn, 10, 0);
    lv_obj_set_style_shadow_width(roll_btn, 0, 0);
    lv_obj_add_event_cb(roll_btn, [](lv_event_t *e) {
        dice_val_1 = (int)random(1, 7);
        dice_last_sum = dice_val_1;
        dice_rolls_count++;
        speaker_play_game_pop();
        dice_refresh_visuals();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *rl = lv_label_create(roll_btn);
    lv_label_set_text_fmt(rl, LV_SYMBOL_SHUFFLE " %s", tr(TR_ROLL_DICE));
    lv_obj_set_style_text_font(rl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(rl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(rl);
}

// --- 2048 GAME (2-я вкладка рабочего стола, 3-й слот) ---
static void g2048_spawn_tile() {
    int empty_r[16], empty_c[16], cnt = 0;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (g2048_grid[r][c] == 0) {
                empty_r[cnt] = r;
                empty_c[cnt] = c;
                cnt++;
            }
        }
    }
    if (cnt == 0) return;
    int pick = (int)random(0, cnt);
    g2048_grid[empty_r[pick]][empty_c[pick]] = (random(0, 10) < 8) ? 2 : 4;
}

static bool g2048_can_move() {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int v = g2048_grid[r][c];
            if (v == 0) return true;
            if (c + 1 < 4 && g2048_grid[r][c + 1] == v) return true;
            if (r + 1 < 4 && g2048_grid[r + 1][c] == v) return true;
        }
    }
    return false;
}

static void g2048_init_game() {
    g2048_score = 0;
    g2048_over = false;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            g2048_grid[r][c] = 0;
        }
    }
    g2048_spawn_tile();
    g2048_spawn_tile();
}

static uint32_t g2048_tile_bg(int v) {
    switch (v) {
        case 2:    return 0x3F3F46;
        case 4:    return 0x52525B;
        case 8:    return 0xC2410C;
        case 16:   return 0xEA580C;
        case 32:   return 0xDC2626;
        case 64:   return 0xB91C1C;
        case 128:  return 0xCA8A04;
        case 256:  return 0xD97706;
        case 512:  return 0x16A34A;
        case 1024: return 0x2563EB;
        case 2048: return 0x7C3AED;
        default:   return 0x1F1F23;
    }
}

static void g2048_refresh_ui() {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int v = g2048_grid[r][c];
            if (g2048_cells[r][c] && lv_obj_is_valid(g2048_cells[r][c])) {
                lv_obj_set_style_bg_color(g2048_cells[r][c], lv_color_hex(g2048_tile_bg(v)), 0);
            }
            if (g2048_cell_lbls[r][c] && lv_obj_is_valid(g2048_cell_lbls[r][c])) {
                if (v == 0) {
                    lv_label_set_text(g2048_cell_lbls[r][c], "");
                } else {
                    lv_label_set_text_fmt(g2048_cell_lbls[r][c], "%d", v);
                }
            }
        }
    }
    if (g2048_score_lbl && lv_obj_is_valid(g2048_score_lbl)) {
        lv_label_set_text_fmt(g2048_score_lbl, "%s: %d", tr(TR_SCORE), g2048_score);
    }
    if (g2048_best_lbl && lv_obj_is_valid(g2048_best_lbl)) {
        lv_label_set_text_fmt(g2048_best_lbl, "%s: %d", tr(TR_BEST), g2048_best);
    }
    if (g2048_status_lbl && lv_obj_is_valid(g2048_status_lbl)) {
        lv_label_set_text(g2048_status_lbl, g2048_over ? tr(TR_NO_MOVES) : "2048");
    }
}

// Slide left logic applied across 4 directions (0=Left, 1=Right, 2=Up, 3=Down)
static void g2048_move(int dir) {
    if (g2048_over) return;
    bool moved = false;

    auto extract_line = [&](int idx, int out[4]) {
        for (int i = 0; i < 4; i++) {
            if (dir == 0)      out[i] = g2048_grid[idx][i];
            else if (dir == 1) out[i] = g2048_grid[idx][3 - i];
            else if (dir == 2) out[i] = g2048_grid[i][idx];
            else               out[i] = g2048_grid[3 - i][idx];
        }
    };

    auto write_line = [&](int idx, const int in[4]) {
        for (int i = 0; i < 4; i++) {
            if (dir == 0)      g2048_grid[idx][i] = in[i];
            else if (dir == 1) g2048_grid[idx][3 - i] = in[i];
            else if (dir == 2) g2048_grid[i][idx] = in[i];
            else               g2048_grid[3 - i][idx] = in[i];
        }
    };

    for (int idx = 0; idx < 4; idx++) {
        int line[4], res[4] = {0, 0, 0, 0};
        extract_line(idx, line);

        int compact[4] = {0, 0, 0, 0}, p = 0;
        for (int i = 0; i < 4; i++) {
            if (line[i] != 0) compact[p++] = line[i];
        }

        int out_p = 0;
        for (int i = 0; i < p; i++) {
            if (i + 1 < p && compact[i] == compact[i + 1]) {
                int merged = compact[i] * 2;
                res[out_p++] = merged;
                g2048_score += merged;
                if (g2048_score > g2048_best) {
                    g2048_best = g2048_score;
                    prefs.putInt("g2048_b", g2048_best);
                }
                i++;
            } else {
                res[out_p++] = compact[i];
            }
        }

        for (int i = 0; i < 4; i++) {
            if (line[i] != res[i]) moved = true;
        }
        write_line(idx, res);
    }

    if (moved) {
        g2048_spawn_tile();
        if (!g2048_can_move()) {
            g2048_over = true;
            speaker_play_game_over();
        } else {
            speaker_play_game_jump();
        }
        g2048_refresh_ui();
    } else if (!g2048_can_move()) {
        g2048_over = true;
        speaker_play_game_over();
        g2048_refresh_ui();
    }
}

void load_2048_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    bool empty_board = true;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (g2048_grid[r][c] != 0) { empty_board = false; break; }
        }
    }
    if (empty_board) g2048_init_game();

    create_app_header(app_container, "2048");

    lv_obj_t *hud = lv_obj_create(app_container);
    lv_obj_set_size(hud, 224, 24);
    lv_obj_set_pos(hud, 8, 33);
    lv_obj_set_style_bg_color(hud, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(hud, 0, 0);
    lv_obj_set_style_radius(hud, 7, 0);
    lv_obj_set_style_pad_left(hud, 6, 0);
    lv_obj_set_style_pad_right(hud, 6, 0);
    lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

    g2048_score_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(g2048_score_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(g2048_score_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(g2048_score_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    g2048_best_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(g2048_best_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(g2048_best_lbl, lv_color_hex(0xFBBF24), 0);
    lv_obj_align(g2048_best_lbl, LV_ALIGN_RIGHT_MID, -46, 0);

    lv_obj_t *rst_b = lv_btn_create(hud);
    lv_obj_set_size(rst_b, 40, 18);
    lv_obj_align(rst_b, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(rst_b, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_radius(rst_b, 5, 0);
    lv_obj_set_style_shadow_width(rst_b, 0, 0);
    lv_obj_set_style_pad_all(rst_b, 0, 0);
    lv_obj_add_event_cb(rst_b, [](lv_event_t *e) {
        g2048_init_game();
        g2048_refresh_ui();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rsl = lv_label_create(rst_b);
    lv_label_set_text(rsl, tr(TR_NEW));
    lv_obj_set_style_text_font(rsl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rsl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(rsl);

    lv_obj_t *board = lv_obj_create(app_container);
    lv_obj_set_size(board, 148, 148);
    lv_obj_set_pos(board, 46, 60);
    lv_obj_set_style_bg_color(board, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(board, 0, 0);
    lv_obj_set_style_radius(board, 8, 0);
    lv_obj_set_style_pad_all(board, 4, 0);
    lv_obj_clear_flag(board, LV_OBJ_FLAG_SCROLLABLE);

    const int cs = 32;
    const int cg = 4;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            lv_obj_t *cell = lv_obj_create(board);
            lv_obj_set_size(cell, cs, cs);
            lv_obj_set_pos(cell, c * (cs + cg), r * (cs + cg));
            lv_obj_set_style_border_width(cell, 0, 0);
            lv_obj_set_style_radius(cell, 5, 0);
            lv_obj_set_style_pad_all(cell, 0, 0);
            lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            g2048_cells[r][c] = cell;

            lv_obj_t *tl = lv_label_create(cell);
            lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(tl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(tl);
            g2048_cell_lbls[r][c] = tl;
        }
    }

    g2048_status_lbl = lv_label_create(app_container);
    lv_obj_set_style_text_font(g2048_status_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(g2048_status_lbl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(g2048_status_lbl, LV_ALIGN_TOP_MID, 0, 209);

    auto make_mv_btn = [&](int x, int y, int w, int h, const char *txt, int d_code) {
        lv_obj_t *b = lv_btn_create(app_container);
        lv_obj_set_size(b, w, h);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_style_bg_color(b, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            int d = (int)(intptr_t)lv_event_get_user_data(e);
            g2048_move(d);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)d_code);

        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(ui.text_main), 0);
        lv_obj_center(l);
    };

    make_mv_btn(94,  222, 52, 20, "^", 2); // Up
    make_mv_btn(24,  244, 64, 22, "<", 0); // Left
    make_mv_btn(94,  244, 52, 22, "v", 3); // Down
    make_mv_btn(152, 244, 64, 22, ">", 1); // Right

    g2048_refresh_ui();
}

// --- FLAPPY BIRD GAME (2-я вкладка рабочего стола, 4-й слот) ---
static const int FLAPPY_W = 224;
static const int FLAPPY_H = 158;
static const int FLAPPY_GAP = 48;
static const int FLAPPY_PIPE_W = 26;
static const int FLAPPY_BIRD_X = 44;
static const int FLAPPY_BIRD_S = 14;

static void flappy_reset_round() {
    flappy_score = 0;
    flappy_y = 68.0f;
    flappy_vy = -4.2f;
    pipe_x = FLAPPY_W - 10;
    pipe_gap_y = (int)random(34, FLAPPY_H - FLAPPY_GAP - 24);
    pipe_scored = false;
    flappy_dead = false;
    flappy_running = true;
}

static void flappy_sync_visuals() {
    if (!flappy_stage || !lv_obj_is_valid(flappy_stage)) return;
    int by = (int)flappy_y;
    if (by < 0) by = 0;
    if (by > FLAPPY_H - FLAPPY_BIRD_S) by = FLAPPY_H - FLAPPY_BIRD_S;

    if (flappy_bird_obj && lv_obj_is_valid(flappy_bird_obj)) {
        lv_obj_set_pos(flappy_bird_obj, FLAPPY_BIRD_X, by);
    }

    int top_h = pipe_gap_y;
    if (top_h < 8) top_h = 8;
    int bot_y = pipe_gap_y + FLAPPY_GAP;
    int bot_h = FLAPPY_H - bot_y;
    if (bot_h < 8) bot_h = 8;

    if (flappy_pipe_top && lv_obj_is_valid(flappy_pipe_top)) {
        lv_obj_set_size(flappy_pipe_top, FLAPPY_PIPE_W, top_h);
        lv_obj_set_pos(flappy_pipe_top, pipe_x, 0);
    }
    if (flappy_pipe_bot && lv_obj_is_valid(flappy_pipe_bot)) {
        lv_obj_set_size(flappy_pipe_bot, FLAPPY_PIPE_W, bot_h);
        lv_obj_set_pos(flappy_pipe_bot, pipe_x, bot_y);
    }

    if (flappy_score_lbl && lv_obj_is_valid(flappy_score_lbl)) {
        lv_label_set_text_fmt(flappy_score_lbl, "%s: %d", tr(TR_SCORE), flappy_score);
    }
    if (flappy_best_lbl && lv_obj_is_valid(flappy_best_lbl)) {
        lv_label_set_text_fmt(flappy_best_lbl, "%s: %d", tr(TR_BEST), flappy_best);
    }
}

static void flappy_tick() {
    if (!flappy_running || flappy_dead) return;

    flappy_vy += 0.65f;
    flappy_y += flappy_vy;
    pipe_x -= 4;

    if (pipe_x + FLAPPY_PIPE_W < FLAPPY_BIRD_X && !pipe_scored) {
        pipe_scored = true;
        flappy_score++;
        if (flappy_score > flappy_best) {
            flappy_best = flappy_score;
            prefs.putInt("flp_best", flappy_best);
        }
        speaker_play_game_pop();
    }

    if (pipe_x < -FLAPPY_PIPE_W) {
        pipe_x = FLAPPY_W + 4;
        pipe_gap_y = (int)random(28, FLAPPY_H - FLAPPY_GAP - 22);
        pipe_scored = false;
    }

    bool hit_floor_or_ceil = (flappy_y <= 0.0f || (flappy_y + FLAPPY_BIRD_S) >= (float)FLAPPY_H);
    bool overlap_x = ((FLAPPY_BIRD_X + FLAPPY_BIRD_S) > pipe_x) && (FLAPPY_BIRD_X < (pipe_x + FLAPPY_PIPE_W));
    bool outside_gap = (flappy_y < (float)pipe_gap_y) || ((flappy_y + FLAPPY_BIRD_S) > (float)(pipe_gap_y + FLAPPY_GAP));

    if (hit_floor_or_ceil || (overlap_x && outside_gap)) {
        flappy_dead = true;
        flappy_running = false;
        flappy_in_game = false;
        speaker_play_game_over();
        load_flappy_app();
        return;
    }

    flappy_sync_visuals();
}

void load_flappy_app() {
    bool keep_run = flappy_running;
    bool keep_in = flappy_in_game;
    clear_app_container();
    flappy_running = keep_run;
    flappy_in_game = keep_in;
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!flappy_in_game) {
        create_app_header(app_container, "Flappy Bird");
    } else {
        create_back_header(app_container, "Flappy", [](lv_event_t *e) {
            flappy_in_game = false;
            flappy_running = false;
            load_flappy_app();
        });
    }

    if (!flappy_in_game) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(ui.card_bg), 0);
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
        draw_flappy_home_icon(big_ico, 0xFACC15);

        lv_obj_t *st = lv_label_create(menu_card);
        lv_label_set_text(st, flappy_dead ? tr(TR_GAME_OVER) : tr(TR_MAIN_MENU));
        lv_obj_set_style_text_font(st, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(st, lv_color_hex(flappy_dead ? 0xEF4444 : ui.text_main), 0);
        lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec = lv_label_create(menu_card);
        if (flappy_dead) {
            lv_label_set_text_fmt(rec, "%s: %d  |  %s: %d", tr(TR_SCORE), flappy_score, tr(TR_RECORD), flappy_best);
        } else {
            lv_label_set_text_fmt(rec, "%s: %d", tr(TR_RECORD), flappy_best);
        }
        lv_obj_set_style_text_font(rec, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(rec, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            flappy_reset_round();
            flappy_in_game = true;
            load_flappy_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, tr(TR_PLAY));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            flappy_best = 0;
            flappy_score = 0;
            prefs.putInt("flp_best", 0);
            load_flappy_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, tr(TR_RESET_REC));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
        return;
    }

    lv_obj_t *hud = lv_obj_create(app_container);
    lv_obj_set_size(hud, 224, 24);
    lv_obj_set_pos(hud, 8, 33);
    lv_obj_set_style_bg_color(hud, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(hud, 0, 0);
    lv_obj_set_style_radius(hud, 7, 0);
    lv_obj_set_style_pad_left(hud, 8, 0);
    lv_obj_set_style_pad_right(hud, 8, 0);
    lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

    flappy_score_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(flappy_score_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(flappy_score_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(flappy_score_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    flappy_best_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(flappy_best_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(flappy_best_lbl, lv_color_hex(0xFACC15), 0);
    lv_obj_align(flappy_best_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    flappy_stage = lv_obj_create(app_container);
    lv_obj_set_size(flappy_stage, FLAPPY_W, FLAPPY_H);
    lv_obj_set_pos(flappy_stage, 8, 61);
    lv_obj_set_style_bg_color(flappy_stage, lv_color_hex(0x111827), 0);
    lv_obj_set_style_border_color(flappy_stage, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(flappy_stage, 1, 0);
    lv_obj_set_style_radius(flappy_stage, 10, 0);
    lv_obj_set_style_pad_all(flappy_stage, 0, 0);
    lv_obj_clear_flag(flappy_stage, LV_OBJ_FLAG_SCROLLABLE);

    flappy_pipe_top = lv_obj_create(flappy_stage);
    lv_obj_set_style_bg_color(flappy_pipe_top, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_border_width(flappy_pipe_top, 0, 0);
    lv_obj_set_style_radius(flappy_pipe_top, 3, 0);
    lv_obj_clear_flag(flappy_pipe_top, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    flappy_pipe_bot = lv_obj_create(flappy_stage);
    lv_obj_set_style_bg_color(flappy_pipe_bot, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_border_width(flappy_pipe_bot, 0, 0);
    lv_obj_set_style_radius(flappy_pipe_bot, 3, 0);
    lv_obj_clear_flag(flappy_pipe_bot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    flappy_bird_obj = lv_obj_create(flappy_stage);
    lv_obj_set_size(flappy_bird_obj, FLAPPY_BIRD_S, FLAPPY_BIRD_S);
    lv_obj_set_style_bg_color(flappy_bird_obj, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_border_color(flappy_bird_obj, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(flappy_bird_obj, 1, 0);
    lv_obj_set_style_radius(flappy_bird_obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(flappy_bird_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_add_event_cb(flappy_stage, [](lv_event_t *e) {
        if (!flappy_running) {
            flappy_reset_round();
            load_flappy_app();
        } else {
            flappy_vy = -4.2f;
            flappy_sync_visuals();
        }
    }, LV_EVENT_CLICKED, NULL);

    if (!flappy_dead) {
        lv_obj_t *flap_btn = lv_btn_create(app_container);
        lv_obj_set_size(flap_btn, 224, 38);
        lv_obj_set_pos(flap_btn, 8, 224);
        lv_obj_set_style_bg_color(flap_btn, lv_color_hex(flappy_running ? 0x2563EB : 0x16A34A), 0);
        lv_obj_set_style_radius(flap_btn, 9, 0);
        lv_obj_set_style_shadow_width(flap_btn, 0, 0);
        lv_obj_add_event_cb(flap_btn, [](lv_event_t *e) {
            if (!flappy_running) {
                flappy_reset_round();
                load_flappy_app();
            } else {
                flappy_vy = -4.2f;
            }
        }, LV_EVENT_CLICKED, NULL);

        lv_obj_t *fbl = lv_label_create(flap_btn);
        lv_label_set_text(fbl, flappy_running ? tr(TR_FLAP_TAP) : tr(TR_START_FLAPPY));
        lv_obj_set_style_text_font(fbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(fbl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(fbl);
    } else {
        lv_obj_t *go_lbl = lv_label_create(app_container);
        lv_label_set_text(go_lbl, tr(TR_GAME_OVER_FLAPPY));
        lv_obj_set_style_text_font(go_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(go_lbl, lv_color_hex(0xEF4444), 0);
        lv_obj_align(go_lbl, LV_ALIGN_TOP_MID, 0, 228);
    }

    flappy_sync_visuals();

    flappy_timer = lv_timer_create([](lv_timer_t *tmr) {
        if (!flappy_running || !flappy_stage || !lv_obj_is_valid(flappy_stage)) return;
        flappy_tick();
    }, 35, NULL);
}

// --- ORBITAL BREAKER / АРКАНОИД (2-я вкладка, 5-й слот) ---
static const int BRK_W = 224;
static const int BRK_H = 160;
static const int BRK_PAD_W = 54;
static const int BRK_PAD_H = 8;
static const int BRK_PAD_Y = 144;
static const int BRK_BALL_S = 8;
static const int BRK_BW = 33;
static const int BRK_BH = 12;
static const int BRK_GAP = 3;
static const int BRK_OFF_X = 5;
static const int BRK_OFF_Y = 10;

static uint32_t brk_brick_color(int r, uint8_t hp) {
    if (hp >= 2) return 0x94A3B8; // Бронированный кирпич (2 удара)
    static const uint32_t row_cols[4] = {0xEF4444, 0xF97316, 0xFACC15, 0x38BDF8};
    return row_cols[r % 4];
}

static void brk_load_level(int lvl) {
    brk_level = lvl;
    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            if (lvl == 1) {
                brk_hp[r][c] = 1;
            } else if (lvl == 2) {
                bool edge_empty = (r == 3 && (c == 0 || c == 5)) || (r == 0 && (c == 0 || c == 5));
                if (edge_empty) brk_hp[r][c] = 0;
                else if (r == 1 && (c == 2 || c == 3)) brk_hp[r][c] = 2;
                else brk_hp[r][c] = 1;
            } else {
                brk_hp[r][c] = (r == 0 || (r == 1 && (c % 2 == 0))) ? 2 : 1;
            }
        }
    }
    brk_pad_x = (BRK_W - BRK_PAD_W) / 2.0f;
    brk_ball_x = brk_pad_x + BRK_PAD_W / 2.0f - BRK_BALL_S / 2.0f;
    brk_ball_y = BRK_PAD_Y - BRK_BALL_S - 2.0f;
    float spd = 2.4f + (lvl - 1) * 0.45f;
    brk_ball_vx = (random(0, 2) == 0 ? 1.0f : -1.0f) * spd;
    brk_ball_vy = -spd;
}

static void brk_reset_game() {
    brk_score = 0;
    brk_lives = 3;
    brk_over = false;
    brk_won = false;
    brk_running = false;
    brk_load_level(1);
}

static void brk_sync_visuals() {
    if (!brk_stage || !lv_obj_is_valid(brk_stage)) return;
    if (brk_pad_x < 2.0f) brk_pad_x = 2.0f;
    if (brk_pad_x > (float)(BRK_W - BRK_PAD_W - 2)) brk_pad_x = (float)(BRK_W - BRK_PAD_W - 2);

    if (brk_pad_obj && lv_obj_is_valid(brk_pad_obj)) {
        lv_obj_set_pos(brk_pad_obj, (int)brk_pad_x, BRK_PAD_Y);
    }
    if (!brk_running && !brk_over && !brk_won) {
        brk_ball_x = brk_pad_x + BRK_PAD_W / 2.0f - BRK_BALL_S / 2.0f;
        brk_ball_y = BRK_PAD_Y - BRK_BALL_S - 2.0f;
    }
    if (brk_ball_obj && lv_obj_is_valid(brk_ball_obj)) {
        lv_obj_set_pos(brk_ball_obj, (int)brk_ball_x, (int)brk_ball_y);
    }
    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            if (!brk_bricks[r][c] || !lv_obj_is_valid(brk_bricks[r][c])) continue;
            if (brk_hp[r][c] == 0) {
                lv_obj_add_flag(brk_bricks[r][c], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(brk_bricks[r][c], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_bg_color(brk_bricks[r][c], lv_color_hex(brk_brick_color(r, brk_hp[r][c])), 0);
            }
        }
    }
    if (brk_hud_lbl && lv_obj_is_valid(brk_hud_lbl)) {
        lv_label_set_text_fmt(brk_hud_lbl, "%s:%d  %s:%d/3  %s:%d",
                              tr(TR_SCORE), brk_score, tr(TR_LEVEL), brk_level, tr(TR_LIVES), brk_lives);
    }
    if (brk_best_lbl && lv_obj_is_valid(brk_best_lbl)) {
        lv_label_set_text_fmt(brk_best_lbl, "%s:%d", tr(TR_BEST), brk_best);
    }
    if (brk_msg_lbl && lv_obj_is_valid(brk_msg_lbl)) {
        if (brk_won) {
            lv_obj_set_style_text_color(brk_msg_lbl, lv_color_hex(0x4ADE80), 0);
            lv_label_set_text(brk_msg_lbl, tr(TR_YOU_WIN));
        } else if (brk_over) {
            lv_obj_set_style_text_color(brk_msg_lbl, lv_color_hex(0xEF4444), 0);
            lv_label_set_text(brk_msg_lbl, tr(TR_GAME_OVER));
        } else if (!brk_running) {
            lv_obj_set_style_text_color(brk_msg_lbl, lv_color_hex(0x94A3B8), 0);
            lv_label_set_text(brk_msg_lbl, tr(TR_TAP_LAUNCH));
        } else {
            lv_label_set_text(brk_msg_lbl, "");
        }
    }
}

static void brk_tick() {
    if (!brk_running || brk_over || brk_won) return;

    brk_ball_x += brk_ball_vx;
    brk_ball_y += brk_ball_vy;

    // Отскок от стен
    if (brk_ball_x <= 2.0f) {
        brk_ball_x = 2.0f;
        brk_ball_vx = fabsf(brk_ball_vx);
    } else if (brk_ball_x + BRK_BALL_S >= BRK_W - 2) {
        brk_ball_x = BRK_W - 2 - BRK_BALL_S;
        brk_ball_vx = -fabsf(brk_ball_vx);
    }
    if (brk_ball_y <= 2.0f) {
        brk_ball_y = 2.0f;
        brk_ball_vy = fabsf(brk_ball_vy);
    }

    // Отскок от платформы (угол зависит от места удара)
    if (brk_ball_vy > 0.0f &&
        (brk_ball_y + BRK_BALL_S) >= BRK_PAD_Y &&
        brk_ball_y <= (BRK_PAD_Y + BRK_PAD_H) &&
        (brk_ball_x + BRK_BALL_S) >= brk_pad_x &&
        brk_ball_x <= (brk_pad_x + BRK_PAD_W)) {
        float pad_center = brk_pad_x + BRK_PAD_W / 2.0f;
        float ball_center = brk_ball_x + BRK_BALL_S / 2.0f;
        float rel = (ball_center - pad_center) / (BRK_PAD_W / 2.0f);
        if (rel < -1.0f) rel = -1.0f;
        if (rel > 1.0f) rel = 1.0f;
        float spd = sqrtf(brk_ball_vx * brk_ball_vx + brk_ball_vy * brk_ball_vy);
        if (spd < 4.5f) spd += 0.04f;
        brk_ball_vx = rel * spd * 0.85f;
        if (fabsf(brk_ball_vx) < 0.7f) brk_ball_vx = (brk_ball_vx >= 0.0f) ? 0.8f : -0.8f;
        brk_ball_vy = -sqrtf(max(2.0f, spd * spd - brk_ball_vx * brk_ball_vx));
        brk_ball_y = BRK_PAD_Y - BRK_BALL_S - 1.0f;
        speaker_play_game_jump();
    }

    // Столкновение с кирпичами
    int remaining = 0;
    bool hit_brick = false;
    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            if (brk_hp[r][c] == 0) continue;
            int bx = BRK_OFF_X + c * (BRK_BW + BRK_GAP);
            int by = BRK_OFF_Y + r * (BRK_BH + BRK_GAP);

            if (!hit_brick &&
                (brk_ball_x + BRK_BALL_S) >= bx && brk_ball_x <= (bx + BRK_BW) &&
                (brk_ball_y + BRK_BALL_S) >= by && brk_ball_y <= (by + BRK_BH)) {
                hit_brick = true;
                brk_hp[r][c]--;
                brk_score += (brk_hp[r][c] == 0) ? (10 * brk_level) : 5;
                if (brk_score > brk_best) {
                    brk_best = brk_score;
                    prefs.putInt("brk_best", brk_best);
                }
                speaker_play_game_pop();
                float cx = brk_ball_x + BRK_BALL_S / 2.0f;
                float cy = brk_ball_y + BRK_BALL_S / 2.0f;
                float dx = fabsf(cx - (bx + BRK_BW / 2.0f)) / (BRK_BW / 2.0f);
                float dy = fabsf(cy - (by + BRK_BH / 2.0f)) / (BRK_BH / 2.0f);
                if (dx > dy) brk_ball_vx = -brk_ball_vx;
                else         brk_ball_vy = -brk_ball_vy;
            }
            if (brk_hp[r][c] > 0) remaining++;
        }
    }

    // Уровень пройден!
    if (remaining == 0) {
        if (brk_level < 3) {
            brk_running = false;
            speaker_play_game_win();
            brk_load_level(brk_level + 1);
            brk_sync_visuals();
        } else {
            brk_running = false;
            brk_won = true;
            brk_in_game = false;
            speaker_play_game_win();
            load_breaker_app();
        }
        return;
    }

    // Потеря мяча
    if (brk_ball_y > BRK_H) {
        brk_lives--;
        brk_running = false;
        if (brk_lives <= 0) {
            brk_over = true;
            brk_in_game = false;
            speaker_play_game_over();
            load_breaker_app();
            return;
        } else {
            speaker_play_error();
            brk_ball_x = brk_pad_x + BRK_PAD_W / 2.0f - BRK_BALL_S / 2.0f;
            brk_ball_y = BRK_PAD_Y - BRK_BALL_S - 2.0f;
            float spd = 2.4f + (brk_level - 1) * 0.45f;
            brk_ball_vx = (random(0, 2) == 0 ? 1.0f : -1.0f) * spd;
            brk_ball_vy = -spd;
        }
    }

    brk_sync_visuals();
}

void load_breaker_app() {
    bool keep_in = brk_in_game;
    bool keep_run = brk_running;
    clear_app_container();
    brk_in_game = keep_in;
    brk_running = keep_run;
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (!brk_in_game) {
        create_app_header(app_container, tr(TR_BREAKER));
    } else {
        create_back_header(app_container, tr(TR_BREAKER), [](lv_event_t *e) {
            brk_in_game = false;
            brk_running = false;
            load_breaker_app();
        });
    }

    if (!brk_in_game) {
        lv_obj_t *menu_card = lv_obj_create(app_container);
        lv_obj_set_size(menu_card, 224, 226);
        lv_obj_set_pos(menu_card, 8, 38);
        lv_obj_set_style_bg_color(menu_card, lv_color_hex(ui.card_bg), 0);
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
        draw_breaker_home_icon(big_ico, 0x38BDF8);

        lv_obj_t *st = lv_label_create(menu_card);
        const char *st_txt = brk_won ? tr(TR_YOU_WIN) : (brk_over ? tr(TR_GAME_OVER) : tr(TR_MAIN_MENU));
        uint32_t st_col = brk_won ? 0x4ADE80 : (brk_over ? 0xEF4444 : ui.text_main);
        lv_label_set_text(st, st_txt);
        lv_obj_set_style_text_font(st, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(st, lv_color_hex(st_col), 0);
        lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 62);

        lv_obj_t *rec = lv_label_create(menu_card);
        if (brk_over || brk_won) {
            lv_label_set_text_fmt(rec, "%s: %d  |  %s: %d", tr(TR_SCORE), brk_score, tr(TR_RECORD), brk_best);
        } else {
            lv_label_set_text_fmt(rec, "%s: %d", tr(TR_RECORD), brk_best);
        }
        lv_obj_set_style_text_font(rec, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rec, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(rec, LV_ALIGN_TOP_MID, 0, 84);

        lv_obj_t *play_btn = lv_btn_create(menu_card);
        lv_obj_set_size(play_btn, 176, 38);
        lv_obj_align(play_btn, LV_ALIGN_TOP_MID, 0, 114);
        lv_obj_set_style_bg_color(play_btn, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(play_btn, 9, 0);
        lv_obj_set_style_shadow_width(play_btn, 0, 0);
        lv_obj_add_event_cb(play_btn, [](lv_event_t *e) {
            brk_reset_game();
            brk_in_game = true;
            brk_running = true;
            load_breaker_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *pl = lv_label_create(play_btn);
        lv_label_set_text(pl, tr(TR_PLAY));
        lv_obj_set_style_text_font(pl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(pl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(pl);

        lv_obj_t *rst_btn = lv_btn_create(menu_card);
        lv_obj_set_size(rst_btn, 176, 32);
        lv_obj_align(rst_btn, LV_ALIGN_TOP_MID, 0, 160);
        lv_obj_set_style_bg_color(rst_btn, lv_color_hex(ui.btn_bg), 0);
        lv_obj_set_style_radius(rst_btn, 9, 0);
        lv_obj_set_style_shadow_width(rst_btn, 0, 0);
        lv_obj_add_event_cb(rst_btn, [](lv_event_t *e) {
            brk_best = 0;
            brk_score = 0;
            prefs.putInt("brk_best", 0);
            load_breaker_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rst_btn);
        lv_label_set_text(rl, tr(TR_RESET_REC));
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xF87171), 0);
        lv_obj_center(rl);
        return;
    }

    lv_obj_t *hud = lv_obj_create(app_container);
    lv_obj_set_size(hud, 224, 22);
    lv_obj_set_pos(hud, 8, 33);
    lv_obj_set_style_bg_color(hud, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_width(hud, 0, 0);
    lv_obj_set_style_radius(hud, 6, 0);
    lv_obj_set_style_pad_left(hud, 6, 0);
    lv_obj_set_style_pad_right(hud, 6, 0);
    lv_obj_clear_flag(hud, LV_OBJ_FLAG_SCROLLABLE);

    brk_hud_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(brk_hud_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(brk_hud_lbl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(brk_hud_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    brk_best_lbl = lv_label_create(hud);
    lv_obj_set_style_text_font(brk_best_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(brk_best_lbl, lv_color_hex(0xFACC15), 0);
    lv_obj_align(brk_best_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    brk_stage = lv_obj_create(app_container);
    lv_obj_set_size(brk_stage, BRK_W, BRK_H);
    lv_obj_set_pos(brk_stage, 8, 58);
    lv_obj_set_style_bg_color(brk_stage, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_border_color(brk_stage, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(brk_stage, 1, 0);
    lv_obj_set_style_radius(brk_stage, 10, 0);
    lv_obj_set_style_pad_all(brk_stage, 0, 0);
    lv_obj_clear_flag(brk_stage, LV_OBJ_FLAG_SCROLLABLE);

    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            lv_obj_t *br = lv_obj_create(brk_stage);
            lv_obj_set_size(br, BRK_BW, BRK_BH);
            lv_obj_set_pos(br, BRK_OFF_X + c * (BRK_BW + BRK_GAP), BRK_OFF_Y + r * (BRK_BH + BRK_GAP));
            lv_obj_set_style_border_width(br, 0, 0);
            lv_obj_set_style_radius(br, 3, 0);
            lv_obj_set_style_pad_all(br, 0, 0);
            lv_obj_clear_flag(br, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            brk_bricks[r][c] = br;
        }
    }

    brk_pad_obj = lv_obj_create(brk_stage);
    lv_obj_set_size(brk_pad_obj, BRK_PAD_W, BRK_PAD_H);
    lv_obj_set_style_bg_color(brk_pad_obj, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_color(brk_pad_obj, lv_color_hex(0xE0F2FE), 0);
    lv_obj_set_style_border_width(brk_pad_obj, 1, 0);
    lv_obj_set_style_radius(brk_pad_obj, 4, 0);
    lv_obj_clear_flag(brk_pad_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    brk_ball_obj = lv_obj_create(brk_stage);
    lv_obj_set_size(brk_ball_obj, BRK_BALL_S, BRK_BALL_S);
    lv_obj_set_style_bg_color(brk_ball_obj, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(brk_ball_obj, 0, 0);
    lv_obj_set_style_radius(brk_ball_obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(brk_ball_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    brk_msg_lbl = lv_label_create(brk_stage);
    lv_obj_set_style_text_font(brk_msg_lbl, &lv_font_montserrat_12, 0);
    lv_obj_align(brk_msg_lbl, LV_ALIGN_CENTER, 0, 18);
    lv_obj_clear_flag(brk_msg_lbl, LV_OBJ_FLAG_CLICKABLE);

    // Плавное управление платформой прямо пальцем по экрану!
    lv_obj_add_event_cb(brk_stage, [](lv_event_t *e) {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) {
            lv_point_t pt;
            lv_indev_get_point(indev, &pt);
            brk_pad_x = (float)(pt.x - 8 - BRK_PAD_W / 2);
            brk_sync_visuals();
        }
    }, LV_EVENT_PRESSING, NULL);

    lv_obj_add_event_cb(brk_stage, [](lv_event_t *e) {
        if (brk_over || brk_won) {
            brk_reset_game();
            brk_running = true;
            brk_sync_visuals();
        } else if (!brk_running) {
            brk_running = true;
            brk_sync_visuals();
        }
    }, LV_EVENT_CLICKED, NULL);

    // Кнопки управления снизу (< | START/NEW | >)
    lv_obj_t *btn_l = lv_btn_create(app_container);
    lv_obj_set_size(btn_l, 72, 34);
    lv_obj_set_pos(btn_l, 8, 224);
    lv_obj_set_style_bg_color(btn_l, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_bg_color(btn_l, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_l, 8, 0);
    lv_obj_set_style_shadow_width(btn_l, 0, 0);
    lv_obj_add_event_cb(btn_l, [](lv_event_t *e) {
        brk_pad_x -= 14.0f;
        brk_sync_visuals();
    }, LV_EVENT_PRESSING, NULL);
    lv_obj_t *ll = lv_label_create(btn_l);
    lv_label_set_text(ll, "<");
    lv_obj_set_style_text_font(ll, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(ll, lv_color_hex(ui.text_main), 0);
    lv_obj_center(ll);

    lv_obj_t *btn_go = lv_btn_create(app_container);
    lv_obj_set_size(btn_go, 72, 34);
    lv_obj_set_pos(btn_go, 84, 224);
    lv_obj_set_style_bg_color(btn_go, lv_color_hex(0x16A34A), 0);
    lv_obj_set_style_radius(btn_go, 8, 0);
    lv_obj_set_style_shadow_width(btn_go, 0, 0);
    lv_obj_add_event_cb(btn_go, [](lv_event_t *e) {
        if (brk_over || brk_won) {
            brk_reset_game();
            brk_running = true;
        } else {
            brk_running = !brk_running;
        }
        brk_sync_visuals();
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *gl = lv_label_create(btn_go);
    lv_label_set_text(gl, tr(TR_PLAY));
    lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(gl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(gl);

    lv_obj_t *btn_r = lv_btn_create(app_container);
    lv_obj_set_size(btn_r, 72, 34);
    lv_obj_set_pos(btn_r, 160, 224);
    lv_obj_set_style_bg_color(btn_r, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_bg_color(btn_r, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_r, 8, 0);
    lv_obj_set_style_shadow_width(btn_r, 0, 0);
    lv_obj_add_event_cb(btn_r, [](lv_event_t *e) {
        brk_pad_x += 14.0f;
        brk_sync_visuals();
    }, LV_EVENT_PRESSING, NULL);
    lv_obj_t *rl = lv_label_create(btn_r);
    lv_label_set_text(rl, ">");
    lv_obj_set_style_text_font(rl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(rl, lv_color_hex(ui.text_main), 0);
    lv_obj_center(rl);

    brk_sync_visuals();

    brk_timer = lv_timer_create([](lv_timer_t *tmr) {
        if (!brk_running || !brk_stage || !lv_obj_is_valid(brk_stage)) return;
        brk_tick();
    }, 25, NULL);
}

// --- 12. MESSAGES APP ---
static const char *LYMO_WELCOME_MSG[4] = {
    "Welcome to OrbitalOS 2.0! Official updates appear here.",
    "Добро пожаловать в OrbitalOS 2.0! Новости приходят сюда.",
    "Ласкаво просимо в OrbitalOS 2.0! Оновлення приходять сюди.",
    "Willkommen bei OrbitalOS 2.0! Neuigkeiten erscheinen hier."
};

static const char *lymo_random_pool[4][6] = {
    {
        "OrbitalOS 2.0 is live! Check new Gallery & Weather.",
        "Lymo Tip: Tap top status bar for quick Torch & AOD.",
        "150 KB free RAM on ESP32. Smooth performance!",
        "Lymo Prototypes: Building the future from scratch.",
        "Reminder: Pin important dates in LymoxIdea Calendar.",
        "Lymo Community: Thanks for testing PROTO-1!"
    },
    {
        "OrbitalOS 2.0 уже здесь! Зацени Галерею и Погоду.",
        "Совет Lymo: Нажми на верхнюю панель для фонарика и AOD.",
        "Свободная ОЗУ на ESP32 радует - всё работает плавно!",
        "Lymo Prototypes: Создаём будущее с нуля.",
        "Напоминание: Закрепляй важные даты в Календаре.",
        "Сообщество Lymo: Спасибо за тест PROTO-1!"
    },
    {
        "OrbitalOS 2.0 вже тут! Перевір Галерею та Погоду.",
        "Порада Lymo: Натисни зверху для ліхтарика та AOD.",
        "Вільна пам'ять ESP32 в нормі - плавна робота!",
        "Lymo Prototypes: Будуємо майбутнє з нуля.",
        "Нагадування: Закріплюй важливі дати в Календарі.",
        "Спільнота Lymo: Дякуємо за тестування PROTO-1!"
    },
    {
        "OrbitalOS 2.0 ist da! Schau in Galerie & Wetter.",
        "Lymo Tipp: Tippe oben für Taschenlampe & AOD.",
        "ESP32 läuft flüssig mit viel freiem RAM!",
        "Lymo Prototypes: Wir bauen die Zukunft neu.",
        "Erinnerung: Wichtige Termine im Kalender anpinnen.",
        "Lymo Community: Danke fürs Testen von PROTO-1!"
    }
};

static bool lock_tg_unread = false;
static String lock_tg_sender = "";
static String lock_tg_preview = "";
static int lock_tg_chat = -1;
static bool open_tg_after_unlock = false;

void update_lock_notification_card() {
    if (!lock_notif_card) return;
    bool show_tg = lock_tg_unread && !dnd_enabled;
    bool show_ly = lymo_unread && lymo_msg_count > 0 && !dnd_enabled && !lymo_muted;
    if (!show_tg && !show_ly) {
        lv_obj_add_flag(lock_notif_card, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    ThemePalette pal = get_theme_palette();
    lv_obj_clear_flag(lock_notif_card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(lock_notif_card, lv_color_hex(show_tg ? 0x17212B : pal.panel_bg), 0);
    lv_obj_set_style_border_color(lock_notif_card, lv_color_hex(show_tg ? 0x2AABEE : pal.pill_fg), 0);

    bool hide_txt = sec_hide_sms_lock || (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4);
    if (lock_notif_title) {
        if (show_tg) {
            lv_obj_set_style_text_color(lock_notif_title, lv_color_hex(0x2AABEE), 0);
            lv_label_set_text_fmt(lock_notif_title, "Telegram  •  %s", hide_txt ? "..." : lock_tg_sender.c_str());
        } else {
            lv_obj_set_style_text_color(lock_notif_title, lv_color_hex(pal.pill_fg), 0);
            lv_label_set_text_fmt(lock_notif_title, "Lymo  •  %s", lymo_msg_times[lymo_msg_count - 1].c_str());
        }
    }
    if (lock_notif_body) {
        lv_obj_set_style_text_color(lock_notif_body, lv_color_hex(0xFFFFFF), 0);
        if (hide_txt) {
            const char *hid = (current_lang == LANG_RU) ? "Скрытое сообщение" :
                              (current_lang == LANG_UK) ? "Приховане повідомлення" :
                              (current_lang == LANG_DE) ? "Versteckte Nachricht" : "Hidden message";
            lv_label_set_text(lock_notif_body, hid);
        } else if (show_tg) {
            lv_label_set_text(lock_notif_body, lock_tg_preview.c_str());
        } else {
            lv_label_set_text(lock_notif_body, lymo_msgs[lymo_msg_count - 1].c_str());
        }
    }
}

void push_telegram_lock_notification(const String &sender, const String &preview, int chat_idx) {
    if (!is_locked && !is_aod) return;
    lock_tg_unread = true;
    lock_tg_sender = sender;
    lock_tg_preview = preview;
    lock_tg_chat = chat_idx;
    update_lock_notification_card();
    speaker_play_notif();
}

void push_lymo_incoming(const String &text) {
    String clean_txt = web_sanitize_utf8(text);
    struct tm ti;
    char tbuf[12];
    if (getLocalTime(&ti, 5) && (ti.tm_year + 1900) >= 2024) {
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
    } else {
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", dt_hour, dt_min);
    }

    if (lymo_msg_count < MAX_LYMO_MSGS) {
        lymo_msgs[lymo_msg_count] = clean_txt;
        lymo_msg_times[lymo_msg_count] = String(tbuf);
        lymo_msg_count++;
    } else {
        for (int i = 0; i < MAX_LYMO_MSGS - 1; i++) {
            lymo_msgs[i] = lymo_msgs[i + 1];
            lymo_msg_times[i] = lymo_msg_times[i + 1];
        }
        lymo_msgs[MAX_LYMO_MSGS - 1] = clean_txt;
        lymo_msg_times[MAX_LYMO_MSGS - 1] = String(tbuf);
    }
    lymo_unread = true;
    update_lock_notification_card();
}

static int tg_pending_toast_chat = -1;

void show_lymo_toast_banner(const String &text) {
    if (is_aod || is_torch || is_locked) return;
    speaker_play_notif();
    if (msg_banner_toast) {
        lv_obj_del(msg_banner_toast);
        msg_banner_toast = NULL;
    }

    ThemePalette pal = get_theme_palette();
    bool locked_msg = is_guest_mode || sec_hide_sms_lock ||
                      (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4);

    msg_banner_toast = lv_obj_create(lv_scr_act());
    lv_obj_set_width(msg_banner_toast, 224);
    lv_obj_set_height(msg_banner_toast, LV_SIZE_CONTENT);
    lv_obj_align(msg_banner_toast, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_bg_color(msg_banner_toast, lv_color_hex(pal.panel_bg), 0);
    lv_obj_set_style_border_color(msg_banner_toast, lv_color_hex(pal.pill_fg), 0);
    lv_obj_set_style_border_width(msg_banner_toast, 1, 0);
    lv_obj_set_style_radius(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_top(msg_banner_toast, 7, 0);
    lv_obj_set_style_pad_bottom(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_left(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_right(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_row(msg_banner_toast, 4, 0);
    lv_obj_set_flex_flow(msg_banner_toast, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(msg_banner_toast, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = lv_label_create(msg_banner_toast);
    lv_label_set_text(t, tr(TR_NEW_MESSAGE));
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(pal.pill_fg), 0);

    lv_obj_t *b = lv_label_create(msg_banner_toast);
    lv_label_set_text(b, locked_msg
        ? web_tr("Content hidden (PIN)", "Текст скрыт (под паролем)", "Текст приховано (PIN)", "Inhalt gesperrt (PIN)")
        : text.c_str());
    lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(b, 202);
    lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(b, lv_color_hex(0xFFFFFF), 0);

    lv_obj_add_event_cb(msg_banner_toast, [](lv_event_t *e) {
        if (msg_banner_toast) {
            lv_obj_del(msg_banner_toast);
            msg_banner_toast = NULL;
        }
        if (!is_locked) {
            // Строго проверяем пароль на приложения — никакого обхода!
            if (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4) {
                pending_unlock_app_id = 80;
                pin_screen_mode = 0;
                open_pin_screen(false);
                return;
            }
            lymo_in_thread = true;
            lymo_unread = false;
            update_lock_notification_card();
            load_messages_app();
        }
    }, LV_EVENT_CLICKED, NULL);

    if (msg_toast_timer) lv_timer_del(msg_toast_timer);
    msg_toast_timer = lv_timer_create([](lv_timer_t *tmr) {
        if (msg_banner_toast) {
            lv_obj_del(msg_banner_toast);
            msg_banner_toast = NULL;
        }
        lv_timer_del(tmr);
        msg_toast_timer = NULL;
    }, 3500, NULL);
}

void show_telegram_toast_banner(const String &sender, const String &preview, int chat_idx) {
    if (is_aod || is_torch || is_locked) return;
    speaker_play_notif();
    if (msg_banner_toast) {
        lv_obj_del(msg_banner_toast);
        msg_banner_toast = NULL;
    }

    tg_pending_toast_chat = chat_idx;
    bool locked_tg = is_guest_mode ||
                     (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4);

    msg_banner_toast = lv_obj_create(lv_scr_act());
    lv_obj_set_width(msg_banner_toast, 224);
    lv_obj_set_height(msg_banner_toast, LV_SIZE_CONTENT);
    lv_obj_align(msg_banner_toast, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_bg_color(msg_banner_toast, lv_color_hex(0x17212B), 0);
    lv_obj_set_style_border_color(msg_banner_toast, lv_color_hex(0x2AABEE), 0);
    lv_obj_set_style_border_width(msg_banner_toast, 1, 0);
    lv_obj_set_style_radius(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_top(msg_banner_toast, 7, 0);
    lv_obj_set_style_pad_bottom(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_left(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_right(msg_banner_toast, 10, 0);
    lv_obj_set_style_pad_row(msg_banner_toast, 4, 0);
    lv_obj_set_flex_flow(msg_banner_toast, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(msg_banner_toast, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = lv_label_create(msg_banner_toast);
    if (locked_tg) {
        lv_label_set_text(t, "Telegram");
    } else {
        lv_label_set_text_fmt(t, "Telegram | %s", sender.c_str());
    }
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0x2AABEE), 0);

    lv_obj_t *b = lv_label_create(msg_banner_toast);
    lv_label_set_text(b, locked_tg
        ? web_tr("New message (PIN locked)", "Новое сообщение (под паролем)", "Нове повідомлення (PIN)", "Neue Nachricht (PIN)")
        : preview.c_str());
    lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(b, 202);
    lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(b, lv_color_hex(0xFFFFFF), 0);

    lv_obj_add_event_cb(msg_banner_toast, [](lv_event_t *e) {
        if (msg_banner_toast) {
            lv_obj_del(msg_banner_toast);
            msg_banner_toast = NULL;
        }
        if (!is_locked) {
            // Если включён пароль на приложения — требуем PIN, а после открываем именно Telegram!
            if (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4) {
                pending_unlock_app_id = 120;
                pin_screen_mode = 0;
                open_pin_screen(false);
                return;
            }
            tg_open_chat = tg_pending_toast_chat;
            tg_input_mode = 0;
            load_telegram_app();
        }
    }, LV_EVENT_CLICKED, NULL);

    if (msg_toast_timer) lv_timer_del(msg_toast_timer);
    msg_toast_timer = lv_timer_create([](lv_timer_t *tmr) {
        if (msg_banner_toast) {
            lv_obj_del(msg_banner_toast);
            msg_banner_toast = NULL;
        }
        lv_timer_del(tmr);
        msg_toast_timer = NULL;
    }, 3800, NULL);
}

void load_messages_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    ThemePalette pal = get_theme_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    if (is_guest_mode) {
        lv_obj_t *gl = lv_label_create(app_container);
        lv_label_set_text(gl, (current_lang == LANG_RU) ? "Гостевой режим:\nСообщения скрыты." :
                              (current_lang == LANG_UK) ? "Гостьовий режим:\nПовідомлення приховані." :
                              (current_lang == LANG_DE) ? "Gastmodus:\nNachrichten ausgeblendet." : "Guest Mode:\nMessages hidden.");
        lv_obj_set_style_text_font(gl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(gl, lv_color_hex(ui.text_sub), 0);
        lv_obj_center(gl);
        return;
    }

    if (!lymo_in_thread) {
        lv_obj_t *hdr = lv_label_create(app_container);
        lv_label_set_text(hdr, tr(TR_MESSAGES));
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(hdr, lv_color_hex(ui.text_main), 0);
        lv_obj_set_pos(hdr, 10, 6);

        lv_obj_t *m_btn = lv_btn_create(app_container);
        lv_obj_set_size(m_btn, 92, 22);
        lv_obj_set_pos(m_btn, 140, 4);
        lv_obj_set_style_bg_color(m_btn, lv_color_hex(lymo_muted ? 0x8B5CF6 : ui.card_bg), 0);
        lv_obj_set_style_radius(m_btn, 8, 0);
        lv_obj_set_style_shadow_width(m_btn, 0, 0);
        lv_obj_add_event_cb(m_btn, [](lv_event_t *e) {
            lymo_muted = !lymo_muted;
            prefs.putBool("lymo_mute", lymo_muted);
            speaker_play_click();
            update_lock_notification_card();
            load_messages_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *ml = lv_label_create(m_btn);
        lv_label_set_text_fmt(ml, "%s %s", lymo_muted ? LV_SYMBOL_MUTE : LV_SYMBOL_BELL,
            lymo_muted ? ((current_lang == LANG_RU) ? "Тихо" : (current_lang == LANG_UK) ? "Тихо" : "Muted")
                       : ((current_lang == LANG_RU || current_lang == LANG_UK) ? "Звук" : "Sound"));
        lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ml, lv_color_hex(lymo_muted ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(ml);

        bool light_msg_theme = (light_ui_mode || current_theme == 3);
        uint32_t msg_accent = light_msg_theme ? 0x2563EB : pal.pill_fg;

        lv_obj_t *row = lv_btn_create(app_container);
        lv_obj_set_size(row, 228, 76);
        lv_obj_set_pos(row, 6, 32);
        lv_obj_set_style_bg_color(row, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(row, lv_color_hex(msg_accent), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_shadow_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 6, 0);
        lv_obj_add_event_cb(row, [](lv_event_t *e) {
            lymo_in_thread = true;
            lymo_unread = false;
            update_lock_notification_card();
            load_messages_app();
        }, LV_EVENT_CLICKED, NULL);

        lv_obj_t *av = lv_obj_create(row);
        lv_obj_set_size(av, 36, 36);
        lv_obj_align(av, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_radius(av, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(av, lv_color_hex(light_msg_theme ? 0x2563EB : pal.icon_top), 0);
        lv_obj_set_style_border_color(av, lv_color_hex(msg_accent), 0);
        lv_obj_set_style_border_width(av, 1, 0);
        lv_obj_clear_flag(av, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *avl = lv_label_create(av);
        lv_label_set_text(avl, "L");
        lv_obj_set_style_text_font(avl, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(avl, lv_color_hex(light_msg_theme ? 0xFFFFFF : pal.icon_fg), 0);
        lv_obj_center(avl);

        lv_obj_t *cname = lv_label_create(row);
        lv_label_set_text(cname, "Lymo");
        lv_obj_set_style_text_font(cname, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(cname, lv_color_hex(ui.text_main), 0);
        lv_obj_set_pos(cname, 44, 0);

        lv_obj_t *tm_lbl = lv_label_create(row);
        lv_label_set_text(tm_lbl, lymo_msg_count > 0 ? lymo_msg_times[lymo_msg_count - 1].c_str() : "");
        lv_obj_set_style_text_font(tm_lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(tm_lbl, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(tm_lbl, LV_ALIGN_TOP_RIGHT, -2, 1);

        lv_obj_t *prev = lv_label_create(row);
        lv_label_set_text(prev, lymo_msg_count > 0 ? lymo_msgs[lymo_msg_count - 1].c_str() : tr(TR_NO_MESSAGES));
        lv_label_set_long_mode(prev, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(prev, 168);
        lv_obj_set_style_text_font(prev, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(prev, lv_color_hex(lymo_unread ? msg_accent : ui.text_sub), 0);
        lv_obj_set_pos(prev, 44, 18);
    } else {
        lymo_unread = false;
        update_lock_notification_card();
        create_back_header(app_container, "Lymo", [](lv_event_t *e) {
            lymo_in_thread = false;
            load_messages_app();
        });

        lv_obj_t *tm_btn = lv_btn_create(app_container);
        lv_obj_set_size(tm_btn, 28, 26);
        lv_obj_set_pos(tm_btn, 92, 4);
        lv_obj_set_style_bg_color(tm_btn, lv_color_hex(lymo_muted ? 0x8B5CF6 : ui.card_bg), 0);
        lv_obj_set_style_radius(tm_btn, 6, 0);
        lv_obj_set_style_shadow_width(tm_btn, 0, 0);
        lv_obj_add_event_cb(tm_btn, [](lv_event_t *e) {
            lymo_muted = !lymo_muted;
            prefs.putBool("lymo_mute", lymo_muted);
            speaker_play_click();
            update_lock_notification_card();
            load_messages_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *tml = lv_label_create(tm_btn);
        lv_label_set_text(tml, lymo_muted ? LV_SYMBOL_MUTE : LV_SYMBOL_BELL);
        lv_obj_set_style_text_font(tml, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(tml, lv_color_hex(lymo_muted ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(tml);

        lv_obj_t *feed = lv_obj_create(app_container);
        lv_obj_set_size(feed, 228, 234);
        lv_obj_set_pos(feed, 6, 33);
        lv_obj_set_style_bg_color(feed, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_width(feed, 0, 0);
        lv_obj_set_style_radius(feed, 10, 0);
        lv_obj_set_style_pad_all(feed, 6, 0);
        lv_obj_set_style_pad_row(feed, 6, 0);
        lv_obj_set_flex_flow(feed, LV_FLEX_FLOW_COLUMN);

        uint32_t bub_bg = light_ui_mode ? 0xE4E4E7 : (current_theme == 3 ? 0x3F3F46 : pal.icon_top);
        uint32_t bub_bd = light_ui_mode ? 0x94A3B8 : (current_theme == 3 ? 0x71717A : pal.pill_fg);
        uint32_t bub_fg = light_ui_mode ? 0x18181B : (current_theme == 3 ? 0xF4F4F5 : pal.icon_fg);

        for (int i = 0; i < lymo_msg_count; i++) {
            lv_obj_t *bub = lv_obj_create(feed);
            lv_obj_set_width(bub, 212);
            lv_obj_set_height(bub, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(bub, lv_color_hex(bub_bg), 0);
            lv_obj_set_style_border_color(bub, lv_color_hex(bub_bd), 0);
            lv_obj_set_style_border_width(bub, 1, 0);
            lv_obj_set_style_radius(bub, 10, 0);
            lv_obj_set_style_pad_all(bub, 8, 0);
            lv_obj_clear_flag(bub, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t *txt = lv_label_create(bub);
            lv_label_set_text_fmt(txt, "%s\n[%s]", lymo_msgs[i].c_str(), lymo_msg_times[i].c_str());
            lv_label_set_long_mode(txt, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(txt, 194);
            lv_obj_set_style_text_font(txt, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_line_space(txt, 2, 0);
            lv_obj_set_style_text_color(txt, lv_color_hex(bub_fg), 0);
            lv_obj_align(txt, LV_ALIGN_LEFT_MID, 0, 0);
        }
        lv_obj_scroll_to_y(feed, LV_COORD_MAX, LV_ANIM_OFF);
    }
}

// --- 9. LANGUAGES ---
void load_languages_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_back_header(app_container, tr(TR_LANGUAGES), [](lv_event_t *e) { general_reset_confirm = false; load_general_app(); });

    const char *lang_names[4] = {
        "English",
        "Русский (RU)",
        "Українська (UK)",
        "Deutsch (DE)"
    };

    for (int i = 0; i < 4; i++) {
        bool selected = (current_lang == i);
        lv_obj_t *btn = lv_btn_create(app_container);
        lv_obj_set_size(btn, 224, 44);
        lv_obj_set_pos(btn, 8, 38 + i * 52);
        lv_obj_set_style_bg_color(btn, lv_color_hex(selected ? 0x2563EB : ui.card_bg), 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(selected ? 0x1D4ED8 : ui.card_press), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(btn, lv_color_hex(selected ? 0x3B82F6 : ui.border_col), 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_radius(btn, 10, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_set_style_pad_left(btn, 12, 0);
        lv_obj_set_style_pad_right(btn, 12, 0);
        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            current_lang = (int)(intptr_t)lv_event_get_user_data(e);
            prefs.putInt("lang", current_lang);
            sync_clock_labels();
            load_languages_app();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, lang_names[i]);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(selected ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);

        if (selected) {
            lv_obj_t *badge = lv_label_create(btn);
            lv_label_set_text(badge, tr(TR_ACTIVE));
            lv_obj_set_style_text_font(badge, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(badge, lv_color_hex(0xDBEAFE), 0);
            lv_obj_align(badge, LV_ALIGN_RIGHT_MID, 0, 0);
        }
    }
}

// --- 10. SECURITY & PIN / PATTERN LOCK ---
static void launch_app_by_id(int id);

static void perform_factory_reset() {
    lv_obj_t *rst_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(rst_scr, lv_color_hex(0x09090B), 0);
    lv_obj_set_style_border_width(rst_scr, 0, 0);
    lv_obj_clear_flag(rst_scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *ico = lv_label_create(rst_scr);
    lv_label_set_text(ico, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(ico, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ico, lv_color_hex(0xEF4444), 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, -26);

    lv_obj_t *lbl = lv_label_create(rst_scr);
    lv_label_set_text(lbl, (current_lang == LANG_RU) ? "Сброс всех данных...\nНе выключайте питание"
                         : (current_lang == LANG_UK) ? "Скидання всіх даних...\nНе вимикайте"
                         : (current_lang == LANG_DE) ? "Werksreset...\nNicht ausschalten"
                         : "Factory Reset...\nPlease wait");
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, 210);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xF4F4F5), 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 14);

    lv_scr_load(rst_scr);
    for (int k = 0; k < 5; k++) {
        lv_timer_handler();
        delay(30);
    }

    tg_has_queued_msg = false;
    tg_has_queued_photo_prep = false;
    tg_photo_sending = false;
    tg_has_pending_photo = false;
    tg_has_pending_out = false;
    gallery_pin_code = "";
    WiFi.disconnect(true);

    // Очистка всех NVS-хранилищ ("orbital_cfg" и "orbital_os")
    prefs.clear();
    {
        Preferences wprefs;
        wprefs.begin("orbital_os", false);
        wprefs.clear();
        wprefs.end();
    }

    // Форматирование внутренней памяти (LittleFS); microSD НЕ затрагивается!
    init_internal_storage();
    LittleFS.end();
    LittleFS.format();

    delay(400);
    ESP.restart();
}

static void pin_update_dots() {
    if (!pin_dots_lbl || !lv_obj_is_valid(pin_dots_lbl)) return;
    bool is_4d = (pin_screen_mode == 2 || pin_screen_mode == 3 || pin_screen_mode == 4);
    int req = (sec_lock_type == 1 && !is_4d) ? 6 : 4;
    if (sec_lock_type == 2 && !is_4d) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d / 4+", (int)pin_entry.length());
        lv_label_set_text(pin_dots_lbl, buf);
        return;
    }
    String s = "";
    for (int i = 0; i < req; i++) {
        s += (i < (int)pin_entry.length()) ? "•" : "-";
        if (i < req - 1) s += (req == 6 ? "  " : "   ");
    }
    lv_label_set_text(pin_dots_lbl, s.c_str());
}

static void pin_close_and_return(bool to_desktop) {
    lv_scr_load(to_desktop ? desktop_screen : lock_screen);
    if (pin_screen) { lv_obj_del(pin_screen); pin_screen = NULL; }
    pin_dots_lbl = NULL;
    pin_msg_lbl = NULL;
    for (int i = 0; i < 9; i++) pat_btns[i] = NULL;
}

static void pin_handle_submit() {
    if (pin_screen_mode == 1) {
        phone_pin_code = pin_entry;
        phone_pin_enabled = true;
        pin_fail_count = 0;
        pin_total_fails = 0;
        pin_lockout_until_ms = 0;
        prefs.putBool("pin_on", true);
        prefs.putString("pin_code", phone_pin_code);
        prefs.putInt("sec_type", sec_lock_type);
        prefs.putInt("pin_fails", 0);
        pin_close_and_return(true);
        load_security_app();
        return;
    }
    if (pin_screen_mode == 2) {
        guest_pin_code = pin_entry;
        prefs.putString("g_pin", guest_pin_code);
        pin_close_and_return(true);
        load_security_app();
        return;
    }
    if (pin_screen_mode == 3) {
        gallery_pin_code = pin_entry;
        prefs.putString("gal_pin", gallery_pin_code);
        bool from_gal = gallery_pin_from_gallery;
        gallery_pin_from_gallery = false;
        pin_close_and_return(true);
        if (from_gal) load_gallery_app();
        else load_security_app();
        return;
    }

    // Проверка Cooldown
    if (sec_cooldown_enabled && millis() < pin_lockout_until_ms) {
        unsigned long rem = (pin_lockout_until_ms - millis() + 999) / 1000;
        if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
            const char *wf = (current_lang == LANG_RU) ? "Подождите %luс..." :
                             (current_lang == LANG_UK) ? "Зачекайте %luс..." :
                             (current_lang == LANG_DE) ? "Warte %lus..." : "Wait %lus...";
            lv_label_set_text_fmt(pin_msg_lbl, wf, rem);
        }
        pin_entry = "";
        pin_update_dots();
        for (int i = 0; i < 9; i++) if (pat_btns[i]) lv_obj_set_style_bg_color(pat_btns[i], lv_color_hex(0x3F3F46), 0);
        return;
    }

    // Проверка отдельного пароля Галереи (без сброса устройства!)
    if (pin_screen_mode == 4) {
        if (pin_entry == gallery_pin_code) {
            pin_fail_count = 0;
            pin_lockout_until_ms = 0;
            pending_unlock_app_id = 0;
            bool has_p = gal_pending_has_path;
            bool p_sd  = gal_pending_is_sd;
            String p_str = gal_pending_path;
            gal_pending_has_path = false;
            gal_pending_path = "";
            pin_close_and_return(true);
            if (has_p) open_gallery_at_path_unlocked(p_sd, p_str);
            else load_gallery_app();
        } else {
            pin_fail_count++;
            pin_entry = "";
            pin_update_dots();
            if (sec_cooldown_enabled && pin_fail_count >= 3) {
                pin_lockout_until_ms = millis() + 30000UL;
                pin_fail_count = 0;
                if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
                    const char *lk = (current_lang == LANG_RU) ? "Блок на 30с (3 ошибки)" :
                                     (current_lang == LANG_UK) ? "Блок на 30с (3 помилки)" :
                                     (current_lang == LANG_DE) ? "Gesperrt 30s (3 Fehler)" : "Locked 30s (3 tries)";
                    lv_label_set_text(pin_msg_lbl, lk);
                }
            } else if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
                const char *err = (current_lang == LANG_RU) ? "Неверный пароль! (%d/3)" :
                                  (current_lang == LANG_UK) ? "Невірний пароль! (%d/3)" :
                                  (current_lang == LANG_DE) ? "Falsch! (%d/3)" : "Wrong! (%d/3)";
                lv_label_set_text_fmt(pin_msg_lbl, err, pin_fail_count);
            }
        }
        return;
    }

    // Проверка Гостевого PIN (только при разблокировке телефона)
    if (pending_unlock_app_id == 0 && guest_pin_code.length() >= 4 && pin_entry == guest_pin_code) {
        is_locked = false;
        is_guest_mode = true;
        pin_fail_count = 0;
        pin_close_and_return(true);
        load_home_screen();
        return;
    }

    if (pin_entry == phone_pin_code) {
        pin_fail_count = 0;
        pin_total_fails = 0;
        pin_lockout_until_ms = 0;
        prefs.putInt("pin_fails", 0);
        if (pending_unlock_app_id > 0) {
            int app_id = pending_unlock_app_id;
            pending_unlock_app_id = 0;
            pin_close_and_return(true);
            launch_app_by_id(app_id);
        } else {
            is_locked = false;
            is_guest_mode = false;
            pin_close_and_return(true);
            if (open_tg_after_unlock) {
                open_tg_after_unlock = false;
                launch_app_by_id(120);
            }
        }
    } else {
        pin_fail_count++;
        if (sec_wipe_10_enabled) {
            pin_total_fails++;
            prefs.putInt("pin_fails", pin_total_fails);
            if (pin_total_fails >= 10) {
                perform_factory_reset();
                return;
            }
        }
        pin_entry = "";
        pin_update_dots();
        for (int i = 0; i < 9; i++) if (pat_btns[i]) lv_obj_set_style_bg_color(pat_btns[i], lv_color_hex(0x3F3F46), 0);
        if (sec_cooldown_enabled && pin_fail_count >= 3) {
            pin_lockout_until_ms = millis() + 30000UL;
            pin_fail_count = 0;
            if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
                if (sec_wipe_10_enabled) {
                    int rem_w = 10 - pin_total_fails;
                    const char *lk = (current_lang == LANG_RU) ? "Блок 30с! До сброса: %d" :
                                     (current_lang == LANG_UK) ? "Блок 30с! До скиду: %d" :
                                     (current_lang == LANG_DE) ? "Sperre 30s! Reset: %d" : "Locked 30s! Wipe in: %d";
                    lv_label_set_text_fmt(pin_msg_lbl, lk, rem_w);
                } else {
                    const char *lk = (current_lang == LANG_RU) ? "Блок на 30с (3 ошибки)" :
                                     (current_lang == LANG_UK) ? "Блок на 30с (3 помилки)" :
                                     (current_lang == LANG_DE) ? "Gesperrt 30s (3 Fehler)" : "Locked 30s (3 tries)";
                    lv_label_set_text(pin_msg_lbl, lk);
                }
            }
        } else if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
            if (sec_wipe_10_enabled) {
                const char *err = (current_lang == LANG_RU) ? "Неверно! (%d/10 до сброса)" :
                                  (current_lang == LANG_UK) ? "Невірно! (%d/10 до скиду)" :
                                  (current_lang == LANG_DE) ? "Falsch! (%d/10 Reset)" : "Wrong! (%d/10 to wipe)";
                lv_label_set_text_fmt(pin_msg_lbl, err, pin_total_fails);
            } else {
                const char *err = (current_lang == LANG_RU) ? "Неверный пароль! (%d/3)" :
                                  (current_lang == LANG_UK) ? "Невірний пароль! (%d/3)" :
                                  (current_lang == LANG_DE) ? "Falsch! (%d/3)" : "Wrong! (%d/3)";
                lv_label_set_text_fmt(pin_msg_lbl, err, pin_fail_count);
            }
        }
    }
}

void open_pin_screen(bool setup_mode) {
    pin_is_setup_mode = setup_mode;
    if (setup_mode && pin_screen_mode == 0) pin_screen_mode = 1;
    pin_entry = "";

    if (pin_screen != NULL) {
        lv_obj_del(pin_screen);
        pin_screen = NULL;
    }
    for (int i = 0; i < 9; i++) pat_btns[i] = NULL;

    ThemePalette pal = get_theme_palette();
    UiSurfacePalette ui = get_ui_palette();
    bool is_4d = (pin_screen_mode == 2 || pin_screen_mode == 3 || pin_screen_mode == 4);
    bool is_setup = (pin_screen_mode == 1 || pin_screen_mode == 2 || pin_screen_mode == 3);
    bool use_pattern = (sec_lock_type == 2 && !is_4d);

    pin_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(pin_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(pin_screen, lv_color_hex(is_setup ? ui.app_bg : pal.bg_top), 0);
    lv_obj_set_style_bg_grad_color(pin_screen, lv_color_hex(is_setup ? ui.app_bg : pal.bg_bot), 0);
    lv_obj_set_style_bg_grad_dir(pin_screen, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(pin_screen, 0, 0);

    uint32_t fg_main = is_setup ? ui.text_main : ((current_theme == 3) ? 0x18181B : 0xFFFFFF);
    uint32_t fg_sub  = is_setup ? ui.text_sub  : ((current_theme == 3) ? 0x3F3F46 : 0xD4D4D8);
    uint32_t btn_bg  = is_setup ? ui.card_bg   : pal.icon_bot;

    lv_obj_t *title = lv_label_create(pin_screen);
    const char *t_str = "";
    if (pin_screen_mode == 2) {
        t_str = (current_lang == LANG_RU) ? "Гостевой PIN (4 ц.)" : (current_lang == LANG_UK) ? "Гостьовий PIN (4 ц.)" : (current_lang == LANG_DE) ? "Gast-PIN (4 Ziff.)" : "Set Guest PIN (4)";
    } else if (pin_screen_mode == 3) {
        t_str = (current_lang == LANG_RU) ? "PIN Галереи (4 ц.)" : (current_lang == LANG_UK) ? "PIN Галереї (4 ц.)" : (current_lang == LANG_DE) ? "Galerie-PIN (4 Z.)" : "Gallery PIN (4)";
    } else if (pin_screen_mode == 4) {
        t_str = (current_lang == LANG_RU) ? "Пароль Галереи" : (current_lang == LANG_UK) ? "Пароль Галереї" : (current_lang == LANG_DE) ? "Galerie-PIN" : "Gallery PIN";
    } else if (pin_screen_mode == 1) {
        if (use_pattern) t_str = (current_lang == LANG_RU) ? "Задайте ключ 3x3" : (current_lang == LANG_UK) ? "Задайте ключ 3x3" : (current_lang == LANG_DE) ? "Muster 3x3 wählen" : "Set 3x3 Pattern";
        else if (sec_lock_type == 1) t_str = (current_lang == LANG_RU) ? "Новый PIN (6 цифр)" : (current_lang == LANG_UK) ? "Новий PIN (6 цифр)" : (current_lang == LANG_DE) ? "Neue 6-PIN" : "Set 6-Digit PIN";
        else t_str = (current_lang == LANG_RU) ? "Новый PIN (4 цифры)" : (current_lang == LANG_UK) ? "Новий PIN (4 цифри)" : (current_lang == LANG_DE) ? "Neue 4-PIN" : "Set 4-Digit PIN";
    } else {
        if (use_pattern) t_str = (current_lang == LANG_RU) ? "Графический ключ" : (current_lang == LANG_UK) ? "Графічний ключ" : (current_lang == LANG_DE) ? "Muster eingeben" : "Enter Pattern";
        else t_str = (current_lang == LANG_RU) ? "Введите PIN" : (current_lang == LANG_UK) ? "Введіть PIN" : (current_lang == LANG_DE) ? "PIN eingeben" : "Enter PIN";
    }
    lv_label_set_text(title, t_str);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(fg_main), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);

    pin_dots_lbl = lv_label_create(pin_screen);
    lv_obj_set_style_text_font(pin_dots_lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(pin_dots_lbl, lv_color_hex(fg_main), 0);
    lv_obj_align(pin_dots_lbl, LV_ALIGN_TOP_MID, 0, 42);
    pin_update_dots();

    pin_msg_lbl = lv_label_create(pin_screen);
    lv_label_set_text(pin_msg_lbl, "");
    lv_obj_set_style_text_font(pin_msg_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pin_msg_lbl, lv_color_hex(0xEF4444), 0);
    lv_obj_align(pin_msg_lbl, LV_ALIGN_TOP_MID, 0, 70);

    if (use_pattern) {
        // 3x3 графический ключ
        for (int i = 0; i < 9; i++) {
            int r = i / 3, c = i % 3;
            lv_obj_t *node = lv_btn_create(pin_screen);
            lv_obj_set_size(node, 46, 46);
            lv_obj_set_pos(node, 32 + c * 65, 92 + r * 54);
            lv_obj_set_style_radius(node, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(node, lv_color_hex(0x3F3F46), 0);
            lv_obj_set_style_border_color(node, lv_color_hex(0x94A3B8), 0);
            lv_obj_set_style_border_width(node, 2, 0);
            lv_obj_set_style_shadow_width(node, 0, 0);
            pat_btns[i] = node;
            lv_obj_add_event_cb(node, [](lv_event_t *e) {
                int idx = (int)(intptr_t)lv_event_get_user_data(e);
                char ch = (char)('1' + idx);
                if (pin_entry.indexOf(ch) < 0 && pin_entry.length() < 9) {
                    pin_entry += ch;
                    if (pat_btns[idx]) lv_obj_set_style_bg_color(pat_btns[idx], lv_color_hex(0x2563EB), 0);
                    pin_update_dots();
                }
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);

            lv_obj_t *nl = lv_label_create(node);
            lv_label_set_text_fmt(nl, "%d", i + 1);
            lv_obj_set_style_text_font(nl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(nl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(nl);
        }

        lv_obj_t *clr_b = lv_btn_create(pin_screen);
        lv_obj_set_size(clr_b, 96, 30);
        lv_obj_set_pos(clr_b, 18, 256);
        lv_obj_set_style_bg_color(clr_b, lv_color_hex(btn_bg), 0);
        lv_obj_set_style_radius(clr_b, 8, 0);
        lv_obj_set_style_shadow_width(clr_b, 0, 0);
        lv_obj_add_event_cb(clr_b, [](lv_event_t *e) {
            pin_entry = "";
            for (int i = 0; i < 9; i++) if (pat_btns[i]) lv_obj_set_style_bg_color(pat_btns[i], lv_color_hex(0x3F3F46), 0);
            pin_update_dots();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *crl = lv_label_create(clr_b);
        lv_label_set_text(crl, tr(TR_CLEAR));
        lv_obj_set_style_text_font(crl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(crl, lv_color_hex(is_setup ? ui.text_main : 0xFFFFFF), 0);
        lv_obj_center(crl);

        lv_obj_t *ok_b = lv_btn_create(pin_screen);
        lv_obj_set_size(ok_b, 96, 30);
        lv_obj_set_pos(ok_b, 126, 256);
        lv_obj_set_style_bg_color(ok_b, lv_color_hex(0x16A34A), 0);
        lv_obj_set_style_radius(ok_b, 8, 0);
        lv_obj_set_style_shadow_width(ok_b, 0, 0);
        lv_obj_add_event_cb(ok_b, [](lv_event_t *e) {
            if (pin_entry.length() < 4) {
                if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) {
                    lv_label_set_text(pin_msg_lbl, (current_lang == LANG_RU) ? "Минимум 4 точки!" : "Min 4 dots!");
                }
                return;
            }
            pin_handle_submit();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *okl = lv_label_create(ok_b);
        lv_label_set_text(okl, LV_SYMBOL_OK " OK");
        lv_obj_set_style_text_font(okl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(okl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(okl);
    } else {
        static const char *pad[12] = {"1","2","3","4","5","6","7","8","9","C","0","<-"};
        for (int i = 0; i < 12; i++) {
            int r = i / 3;
            int c = i % 3;
            lv_obj_t *b = lv_btn_create(pin_screen);
            lv_obj_set_size(b, 64, 42);
            lv_obj_set_pos(b, 18 + c * 70, 92 + r * 48);
            lv_obj_set_style_bg_color(b, lv_color_hex(btn_bg), 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
            lv_obj_set_style_radius(b, 10, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_add_event_cb(b, [](lv_event_t *e) {
                const char *k = (const char *)lv_event_get_user_data(e);
                bool is_4d = (pin_screen_mode == 2 || pin_screen_mode == 3 || pin_screen_mode == 4);
                int req = (sec_lock_type == 1 && !is_4d) ? 6 : 4;
                if (strcmp(k, "C") == 0) {
                    pin_entry = "";
                    if (pin_msg_lbl && lv_obj_is_valid(pin_msg_lbl)) lv_label_set_text(pin_msg_lbl, "");
                    pin_update_dots();
                    return;
                }
                if (strcmp(k, "<-") == 0) {
                    if (pin_entry.length() > 0) pin_entry.remove(pin_entry.length() - 1);
                    pin_update_dots();
                    return;
                }
                if ((int)pin_entry.length() < req) {
                    pin_entry += k;
                    pin_update_dots();
                }
                if ((int)pin_entry.length() == req) {
                    pin_handle_submit();
                }
            }, LV_EVENT_CLICKED, (void *)pad[i]);

            lv_obj_t *l = lv_label_create(b);
            lv_label_set_text(l, pad[i]);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(is_setup ? ui.text_main : 0xFFFFFF), 0);
            lv_obj_center(l);
        }
    }

    lv_obj_t *cancel_btn = lv_btn_create(pin_screen);
    lv_obj_set_size(cancel_btn, 120, 26);
    lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_set_style_bg_opa(cancel_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(cancel_btn, 0, 0);
    lv_obj_add_event_cb(cancel_btn, [](lv_event_t *e) {
        if (pin_screen_mode == 1 || pin_screen_mode == 2 || pin_screen_mode == 3) {
            bool from_gal = (pin_screen_mode == 3 && gallery_pin_from_gallery);
            gallery_pin_from_gallery = false;
            pin_close_and_return(true);
            if (from_gal) load_gallery_app();
            else load_security_app();
        } else if (pin_screen_mode == 4 || pending_unlock_app_id > 0) {
            pending_unlock_app_id = 0;
            gal_pending_has_path = false;
            gal_pending_path = "";
            pin_close_and_return(true);
        } else {
            pin_close_and_return(false);
        }
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cl = lv_label_create(cancel_btn);
    lv_label_set_text(cl, (current_lang == LANG_RU) ? "Отмена" : (current_lang == LANG_UK) ? "Скасувати" : (current_lang == LANG_DE) ? "Abbrechen" : "Cancel");
    lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(cl, lv_color_hex(fg_sub), 0);
    lv_obj_center(cl);

    lv_scr_load(pin_screen);
}

bool is_gallery_pin_set() {
    return gallery_pin_code.length() >= 4;
}

void open_gallery_pin_action() {
    if (gallery_pin_code.length() < 4) {
        gallery_pin_from_gallery = true;
        pin_screen_mode = 3;
        open_pin_screen(true);
    } else {
        load_security_app();
    }
}

bool request_gallery_unlock_for_path(bool is_sd, const String &full_path) {
    if (gallery_pin_code.length() < 4) return false;
    gal_pending_has_path = true;
    gal_pending_is_sd = is_sd;
    gal_pending_path = full_path;
    pending_unlock_app_id = 5;
    pin_screen_mode = 4;
    open_pin_screen(false);
    return true;
}

void load_security_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    uint32_t acc = get_sys_accent_col();
    lv_obj_add_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(app_container, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(app_container, 14, 0);

    create_back_header(app_container, tr(TR_SECURITY));

    auto make_sw_card = [&](int y, const char *label_txt, bool checked, lv_event_cb_t cb) {
        lv_obj_t *c = lv_obj_create(app_container);
        lv_obj_set_size(c, 224, 38);
        lv_obj_set_pos(c, 8, y);
        lv_obj_set_style_bg_color(c, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(c, lv_color_hex(ui.border_col), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_radius(c, 12, 0);
        lv_obj_set_style_pad_left(c, 10, 0);
        lv_obj_set_style_pad_right(c, 10, 0);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *l = lv_label_create(c);
        lv_label_set_text(l, label_txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(ui.text_main), 0);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);

        lv_obj_t *sw = lv_switch_create(c);
        lv_obj_set_size(sw, 40, 20);
        if (checked) lv_obj_add_state(sw, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(sw, lv_color_hex(acc), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, NULL);
    };

    // 1. Включение блокировки
    make_sw_card(34,
        (current_lang == LANG_RU) ? "Блокировка экрана" : (current_lang == LANG_UK) ? "Блокування екрану" : (current_lang == LANG_DE) ? "Bildschirmsperre" : "Screen Lock",
        phone_pin_enabled && phone_pin_code.length() >= 4,
        [](lv_event_t *e) {
            bool want_on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            if (want_on && phone_pin_code.length() < 4) {
                pin_screen_mode = 1;
                open_pin_screen(true);
                return;
            }
            phone_pin_enabled = want_on;
            prefs.putBool("pin_on", phone_pin_enabled);
            load_security_app();
        });

    // 2. Тип пароля: 4-PIN / 6-PIN / 3x3 Pattern
    lv_obj_t *tcard = lv_obj_create(app_container);
    lv_obj_set_size(tcard, 224, 56);
    lv_obj_set_pos(tcard, 8, 76);
    lv_obj_set_style_bg_color(tcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(tcard, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(tcard, 1, 0);
    lv_obj_set_style_radius(tcard, 12, 0);
    lv_obj_set_style_pad_all(tcard, 6, 0);
    lv_obj_clear_flag(tcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *tl = lv_label_create(tcard);
    lv_label_set_text(tl, (current_lang == LANG_RU) ? "Тип защиты:" : (current_lang == LANG_UK) ? "Тип захисту:" : (current_lang == LANG_DE) ? "Sperrtyp:" : "Lock Type:");
    lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(tl, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(tl, LV_ALIGN_TOP_LEFT, 4, 0);

    const char *tnames[3] = {"4-PIN", "6-PIN", "3x3"};
    for (int m = 0; m < 3; m++) {
        lv_obj_t *mb = lv_btn_create(tcard);
        lv_obj_set_size(mb, 65, 24);
        lv_obj_set_pos(mb, 3 + m * 70, 19);
        lv_obj_set_style_bg_color(mb, lv_color_hex(sec_lock_type == m ? acc : ui.btn_bg), 0);
        lv_obj_set_style_radius(mb, 8, 0);
        lv_obj_set_style_shadow_width(mb, 0, 0);
        lv_obj_add_event_cb(mb, [](lv_event_t *e) {
            sec_lock_type = (int)(intptr_t)lv_event_get_user_data(e);
            prefs.putInt("sec_type", sec_lock_type);
            pin_screen_mode = 1;
            open_pin_screen(true);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)m);
        lv_obj_t *ml = lv_label_create(mb);
        lv_label_set_text(ml, tnames[m]);
        lv_obj_set_style_text_font(ml, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ml, lv_color_hex(sec_lock_type == m ? 0xFFFFFF : ui.text_main), 0);
        lv_obj_center(ml);
    }

    // 3. Кнопки Задать/Изменить и Удалить
    lv_obj_t *set_btn = lv_btn_create(app_container);
    lv_obj_set_size(set_btn, phone_pin_code.length() >= 4 ? 142 : 224, 30);
    lv_obj_set_pos(set_btn, 8, 136);
    lv_obj_set_style_bg_color(set_btn, lv_color_hex(acc), 0);
    lv_obj_set_style_radius(set_btn, 10, 0);
    lv_obj_set_style_shadow_width(set_btn, 0, 0);
    lv_obj_add_event_cb(set_btn, [](lv_event_t *e) {
        pin_screen_mode = 1;
        open_pin_screen(true);
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *stl = lv_label_create(set_btn);
    lv_label_set_text(stl, (current_lang == LANG_RU) ? "Задать / Сменить" : (current_lang == LANG_UK) ? "Задати / Змінити" : (current_lang == LANG_DE) ? "Setzen / Ändern" : "Set / Change");
    lv_obj_set_style_text_font(stl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(stl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(stl);

    if (phone_pin_code.length() >= 4) {
        lv_obj_t *rm_btn = lv_btn_create(app_container);
        lv_obj_set_size(rm_btn, 78, 30);
        lv_obj_set_pos(rm_btn, 154, 136);
        lv_obj_set_style_bg_color(rm_btn, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_bg_color(rm_btn, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(rm_btn, lv_color_hex(0xDC2626), 0);
        lv_obj_set_style_border_width(rm_btn, 1, 0);
        lv_obj_set_style_radius(rm_btn, 10, 0);
        lv_obj_set_style_shadow_width(rm_btn, 0, 0);
        lv_obj_add_event_cb(rm_btn, [](lv_event_t *e) {
            phone_pin_enabled = false;
            phone_pin_code = "";
            pin_total_fails = 0;
            prefs.putBool("pin_on", false);
            prefs.putString("pin_code", "");
            prefs.putInt("pin_fails", 0);
            load_security_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *rl = lv_label_create(rm_btn);
        lv_label_set_text(rl, (current_lang == LANG_RU) ? "Удалить" : (current_lang == LANG_UK) ? "Видал." : (current_lang == LANG_DE) ? "Löschen" : "Remove");
        lv_obj_set_style_text_font(rl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(rl, lv_color_hex(0xEF4444), 0);
        lv_obj_center(rl);
    }

    // 4. Защита от подбора (Cooldown 30s)
    make_sw_card(171,
        (current_lang == LANG_RU) ? "Защита (30с блок)" : (current_lang == LANG_UK) ? "Захист (30с блок)" : (current_lang == LANG_DE) ? "Schutz (30s Sperre)" : "Brute-force 30s",
        sec_cooldown_enabled,
        [](lv_event_t *e) {
            sec_cooldown_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            prefs.putBool("sec_cd", sec_cooldown_enabled);
        });

    // 5. Автосброс данных после 10 неверных попыток PIN (нативная карточка с описанием)
    {
        lv_obj_t *wcard = lv_obj_create(app_container);
        lv_obj_set_size(wcard, 224, 76);
        lv_obj_set_pos(wcard, 8, 213);
        lv_obj_set_style_bg_color(wcard, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(wcard, lv_color_hex(sec_wipe_10_enabled ? 0xDC2626 : ui.border_col), 0);
        lv_obj_set_style_border_width(wcard, 1, 0);
        lv_obj_set_style_radius(wcard, 12, 0);
        lv_obj_set_style_pad_all(wcard, 9, 0);
        lv_obj_clear_flag(wcard, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *wl = lv_label_create(wcard);
        lv_label_set_text(wl, (current_lang == LANG_RU) ? "Стирание (10 ошибок)"
                             : (current_lang == LANG_UK) ? "Стирання (10 помилок)"
                             : (current_lang == LANG_DE) ? "Löschen (10 Fehl.)"
                             : "Erase Data (10 fails)");
        lv_obj_set_style_text_font(wl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wl, lv_color_hex(sec_wipe_10_enabled ? 0xEF4444 : ui.text_main), 0);
        lv_obj_align(wl, LV_ALIGN_TOP_LEFT, 0, 1);

        lv_obj_t *wsw = lv_switch_create(wcard);
        lv_obj_set_size(wsw, 40, 20);
        if (sec_wipe_10_enabled) lv_obj_add_state(wsw, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(wsw, lv_color_hex(0xEF4444), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_align(wsw, LV_ALIGN_TOP_RIGHT, 0, 0);
        lv_obj_add_event_cb(wsw, [](lv_event_t *e) {
            lv_obj_t *sw_obj = lv_event_get_target(e);
            sec_wipe_10_enabled = lv_obj_has_state(sw_obj, LV_STATE_CHECKED);
            pin_total_fails = 0;
            prefs.putBool("sec_wipe10", sec_wipe_10_enabled);
            prefs.putInt("pin_fails", 0);
            UiSurfacePalette u = get_ui_palette();
            lv_obj_set_style_border_color(lv_obj_get_parent(sw_obj), lv_color_hex(sec_wipe_10_enabled ? 0xDC2626 : u.border_col), 0);
        }, LV_EVENT_VALUE_CHANGED, NULL);

        lv_obj_t *wdesc = lv_label_create(wcard);
        lv_label_set_text(wdesc, (current_lang == LANG_RU)
            ? "После 10 неверных PIN телефон сам сотрет настройки, чаты, ключи и память (SD не трогает)."
            : (current_lang == LANG_UK)
            ? "Після 10 невірних PIN зітруться всі налаштування, чати, ключі та внутрішня пам'ять."
            : (current_lang == LANG_DE)
            ? "Nach 10 falschen PIN-Eingaben werden alle Einstellungen, Chats und interner Speicher geloescht."
            : "After 10 wrong PIN tries, all settings, chats, keys & internal storage are wiped (SD untouched).");
        lv_label_set_long_mode(wdesc, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(wdesc, 204);
        lv_obj_set_pos(wdesc, 0, 23);
        lv_obj_set_style_text_font(wdesc, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wdesc, lv_color_hex(ui.text_sub), 0);
    }

    // 6. Скрывать текст SMS на экране блокировки
    make_sw_card(293,
        (current_lang == LANG_RU) ? "Скрыть SMS на локе" : (current_lang == LANG_UK) ? "Сховати SMS на лоці" : (current_lang == LANG_DE) ? "SMS auf Sperre aus" : "Hide SMS on Lock",
        sec_hide_sms_lock,
        [](lv_event_t *e) {
            sec_hide_sms_lock = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            prefs.putBool("sec_hsms", sec_hide_sms_lock);
            update_lock_notification_card();
        });

    // 7. Блокировка приложений (Файлы / Заметки / SMS)
    make_sw_card(335,
        (current_lang == LANG_RU) ? "Пароль на прилож." : (current_lang == LANG_UK) ? "Пароль на додатки" : (current_lang == LANG_DE) ? "App-Sperre" : "App Lock (SMS/Files)",
        sec_applock_enabled,
        [](lv_event_t *e) {
            sec_applock_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            prefs.putBool("sec_app", sec_applock_enabled);
        });

    // 8. Отдельный пароль на Gemini AI
    make_sw_card(377,
        (current_lang == LANG_RU) ? "Пароль на Gemini" : (current_lang == LANG_UK) ? "Пароль на Gemini" : (current_lang == LANG_DE) ? "Gemini-Sperre" : "Lock Gemini AI",
        sec_gemini_lock,
        [](lv_event_t *e) {
            sec_gemini_lock = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
            prefs.putBool("sec_gem", sec_gemini_lock);
        });

    // 9. Пароль для Галереи (отдельный 4-PIN)
    {
        lv_obj_t *gal_card = lv_obj_create(app_container);
        lv_obj_set_size(gal_card, 224, 54);
        lv_obj_set_pos(gal_card, 8, 419);
        lv_obj_set_style_bg_color(gal_card, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(gal_card, lv_color_hex(gallery_pin_code.length() >= 4 ? acc : ui.border_col), 0);
        lv_obj_set_style_border_width(gal_card, 1, 0);
        lv_obj_set_style_radius(gal_card, 12, 0);
        lv_obj_set_style_pad_all(gal_card, 7, 0);
        lv_obj_clear_flag(gal_card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *gal_l = lv_label_create(gal_card);
        lv_label_set_text(gal_l, gallery_pin_code.length() >= 4
            ? ((current_lang == LANG_RU) ? "Пароль Галереи: ЗАДАН" : (current_lang == LANG_UK) ? "Пароль Галереї: Є" : (current_lang == LANG_DE) ? "Galerie-PIN: AKTIV" : "Gallery PIN: SET")
            : ((current_lang == LANG_RU) ? "Пароль Галереи: нет" : (current_lang == LANG_UK) ? "Пароль Галереї: ні" : (current_lang == LANG_DE) ? "Galerie-PIN: aus" : "Gallery PIN: none"));
        lv_obj_set_style_text_font(gal_l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(gal_l, lv_color_hex(ui.text_main), 0);
        lv_obj_align(gal_l, LV_ALIGN_TOP_LEFT, 2, 0);

        lv_obj_t *gal_set = lv_btn_create(gal_card);
        lv_obj_set_size(gal_set, gallery_pin_code.length() >= 4 ? 98 : 206, 22);
        lv_obj_set_pos(gal_set, 2, 18);
        lv_obj_set_style_bg_color(gal_set, lv_color_hex(acc), 0);
        lv_obj_set_style_radius(gal_set, 8, 0);
        lv_obj_set_style_shadow_width(gal_set, 0, 0);
        lv_obj_add_event_cb(gal_set, [](lv_event_t *e) {
            gallery_pin_from_gallery = false;
            pin_screen_mode = 3;
            open_pin_screen(true);
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *gal_sl = lv_label_create(gal_set);
        lv_label_set_text(gal_sl, (current_lang == LANG_RU) ? "Задать" : (current_lang == LANG_UK) ? "Задати" : (current_lang == LANG_DE) ? "Setzen" : "Set PIN");
        lv_obj_set_style_text_font(gal_sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(gal_sl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(gal_sl);

        if (gallery_pin_code.length() >= 4) {
            lv_obj_t *gal_rm = lv_btn_create(gal_card);
            lv_obj_set_size(gal_rm, 98, 22);
            lv_obj_set_pos(gal_rm, 108, 18);
            lv_obj_set_style_bg_color(gal_rm, lv_color_hex(ui.card_bg), 0);
            lv_obj_set_style_border_color(gal_rm, lv_color_hex(0xDC2626), 0);
            lv_obj_set_style_border_width(gal_rm, 1, 0);
            lv_obj_set_style_radius(gal_rm, 8, 0);
            lv_obj_set_style_shadow_width(gal_rm, 0, 0);
            lv_obj_add_event_cb(gal_rm, [](lv_event_t *e) {
                gallery_pin_code = "";
                prefs.putString("gal_pin", "");
                load_security_app();
            }, LV_EVENT_CLICKED, NULL);
            lv_obj_t *gal_rl = lv_label_create(gal_rm);
            lv_label_set_text(gal_rl, (current_lang == LANG_RU) ? "Удалить" : (current_lang == LANG_UK) ? "Видал." : (current_lang == LANG_DE) ? "Löschen" : "Remove");
            lv_obj_set_style_text_font(gal_rl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(gal_rl, lv_color_hex(0xEF4444), 0);
            lv_obj_center(gal_rl);
        }
    }

    // 10. Гостевой PIN
    lv_obj_t *gcard = lv_obj_create(app_container);
    lv_obj_set_size(gcard, 224, 54);
    lv_obj_set_pos(gcard, 8, 481);
    lv_obj_set_style_bg_color(gcard, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(gcard, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(gcard, 1, 0);
    lv_obj_set_style_radius(gcard, 12, 0);
    lv_obj_set_style_pad_all(gcard, 7, 0);
    lv_obj_clear_flag(gcard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *gl = lv_label_create(gcard);
    lv_label_set_text(gl, guest_pin_code.length() >= 4
        ? ((current_lang == LANG_RU) ? "Гостевой PIN: ЗАДАН" : (current_lang == LANG_UK) ? "Гостьовий PIN: Є" : (current_lang == LANG_DE) ? "Gast-PIN: AKTIV" : "Guest PIN: SET")
        : ((current_lang == LANG_RU) ? "Гостевой PIN: нет" : (current_lang == LANG_UK) ? "Гостьовий PIN: ні" : (current_lang == LANG_DE) ? "Gast-PIN: aus" : "Guest PIN: none"));
    lv_obj_set_style_text_font(gl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(gl, lv_color_hex(ui.text_main), 0);
    lv_obj_align(gl, LV_ALIGN_TOP_LEFT, 2, 0);

    lv_obj_t *gset = lv_btn_create(gcard);
    lv_obj_set_size(gset, guest_pin_code.length() >= 4 ? 98 : 206, 22);
    lv_obj_set_pos(gset, 2, 18);
    lv_obj_set_style_bg_color(gset, lv_color_hex(acc), 0);
    lv_obj_set_style_radius(gset, 8, 0);
    lv_obj_set_style_shadow_width(gset, 0, 0);
    lv_obj_add_event_cb(gset, [](lv_event_t *e) {
        pin_screen_mode = 2;
        open_pin_screen(true);
    }, LV_EVENT_CLICKED, NULL);
    lv_obj_t *gsl = lv_label_create(gset);
    lv_label_set_text(gsl, (current_lang == LANG_RU) ? "Задать" : (current_lang == LANG_UK) ? "Задати" : (current_lang == LANG_DE) ? "Setzen" : "Set PIN");
    lv_obj_set_style_text_font(gsl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(gsl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(gsl);

    if (guest_pin_code.length() >= 4) {
        lv_obj_t *grm = lv_btn_create(gcard);
        lv_obj_set_size(grm, 98, 22);
        lv_obj_set_pos(grm, 108, 18);
        lv_obj_set_style_bg_color(grm, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(grm, lv_color_hex(0xDC2626), 0);
        lv_obj_set_style_border_width(grm, 1, 0);
        lv_obj_set_style_radius(grm, 8, 0);
        lv_obj_set_style_shadow_width(grm, 0, 0);
        lv_obj_add_event_cb(grm, [](lv_event_t *e) {
            guest_pin_code = "";
            is_guest_mode = false;
            prefs.putString("g_pin", "");
            load_security_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *grl = lv_label_create(grm);
        lv_label_set_text(grl, (current_lang == LANG_RU) ? "Удалить" : (current_lang == LANG_UK) ? "Видал." : (current_lang == LANG_DE) ? "Löschen" : "Remove");
        lv_obj_set_style_text_font(grl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(grl, lv_color_hex(0xEF4444), 0);
        lv_obj_center(grl);
    }
}

// --- 10B. OTA ОБНОВЛЕНИЕ ПРОШИВКИ (WI-FI ВЕБ + SD /update.bin) ---
void ota_stop_web_server() {
    if (ota_server) {
        ota_server->stop();
        delete ota_server;
        ota_server = NULL;
    }
    ota_web_active = false;
    ota_bar = NULL;
    ota_status_lbl = NULL;
}

static void ota_start_web_server() {
    if (ota_server || WiFi.status() != WL_CONNECTED) return;
    ota_server = new WebServer(80);
    if (!ota_server) return;

    ota_server->on("/", HTTP_GET, []() {
        String html = F(
            "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<title>OrbitalOS OTA</title><style>"
            "body{background:#0f172a;color:#f8fafc;font-family:sans-serif;display:flex;justify-content:center;padding:30px 14px;}"
            ".card{background:#1e293b;padding:24px;border-radius:16px;max-width:380px;width:100%;box-shadow:0 10px 25px rgba(0,0,0,.4);}"
            "h2{margin:0 0 8px;color:#38bdf8;}p{color:#94a3b8;font-size:14px;line-height:1.4;}"
            "input[type=file]{width:100%;margin:16px 0;color:#cbd5e1;}"
            "button{width:100%;padding:12px;border:0;border-radius:10px;background:#2563eb;color:#fff;font-size:16px;font-weight:600;cursor:pointer;}"
            "</style></head><body><div class='card'>"
            "<h2>OrbitalOS OTA Updater</h2>"
            "<p>LymoPhone Proto-1 (ESP32-2432S028). Select <b>firmware.bin</b> built in PlatformIO.</p>"
            "<form method='POST' action='/update' enctype='multipart/form-data'>"
            "<input type='file' name='update' accept='.bin' required>"
            "<button type='submit'>Upload &amp; Flash</button>"
            "</form></div></body></html>"
        );
        ota_server->send(200, "text/html; charset=utf-8", html);
    });

    ota_server->on("/update", HTTP_POST,
        []() {
            bool ok = !Update.hasError();
            ota_server->sendHeader("Connection", "close");
            ota_server->send(ok ? 200 : 500, "text/html; charset=utf-8",
                ok ? "<html><body style='background:#0f172a;color:#4ade80;font-family:sans-serif;text-align:center;padding:40px'><h2>OK! LymoPhone rebooting...</h2></body></html>"
                   : (String("<html><body style='background:#0f172a;color:#f87171;font-family:sans-serif;text-align:center;padding:40px'><h2>OTA Error: ") + Update.errorString() + "</h2></body></html>"));
            if (ok) {
                ota_reboot_pending = true;
                ota_reboot_at_ms = millis() + 1200;
            }
        },
        []() {
            HTTPUpload &upload = ota_server->upload();
            if (upload.status == UPLOAD_FILE_START) {
                ota_written_bytes = 0;
                ota_total_bytes = upload.totalSize;
                if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
                    Update.printError(Serial);
                }
                if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
                    lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "Загрузка по Wi-Fi..." : "Uploading OTA...");
                    lv_refr_now(NULL);
                }
            } else if (upload.status == UPLOAD_FILE_WRITE) {
                if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
                    Update.printError(Serial);
                }
                size_t prev_blk = ota_written_bytes / 24576;
                ota_written_bytes += upload.currentSize;
                if ((ota_written_bytes / 24576) != prev_blk || ota_written_bytes == upload.currentSize) {
                    if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
                        lv_label_set_text_fmt(ota_status_lbl, "%u KB...", (unsigned)(ota_written_bytes / 1024));
                    }
                    if (ota_bar && lv_obj_is_valid(ota_bar)) {
                        int pct = (ota_total_bytes > 0 && ota_total_bytes < 4000000)
                                      ? min(99, (int)((ota_written_bytes * 100ULL) / ota_total_bytes))
                                      : min(95, (int)((ota_written_bytes * 100ULL) / 1850000ULL));
                        lv_bar_set_value(ota_bar, pct, LV_ANIM_OFF);
                    }
                    lv_refr_now(NULL);
                }
            } else if (upload.status == UPLOAD_FILE_END) {
                if (Update.end(true)) {
                    if (ota_bar && lv_obj_is_valid(ota_bar)) lv_bar_set_value(ota_bar, 100, LV_ANIM_OFF);
                    if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
                        lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "Готово! Перезагрузка..." : "Done! Rebooting...");
                    }
                } else {
                    if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
                        lv_label_set_text(ota_status_lbl, Update.errorString());
                    }
                }
                lv_refr_now(NULL);
            } else if (upload.status == UPLOAD_FILE_ABORTED) {
                Update.abort();
            }
        }
    );

    ota_server->begin();
    ota_web_active = true;
}

static void ota_flash_from_sd() {
    if (!sd_mounted && !mount_sd_card()) {
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "SD-карта не найдена!" : "No SD card!");
        }
        return;
    }

    begin_sd_bus();
    const char *path = SD.exists("/update.bin") ? "/update.bin" : (SD.exists("/firmware.bin") ? "/firmware.bin" : NULL);
    if (!path) {
        restore_touch_bus();
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "/update.bin не найден" : "/update.bin not found");
        }
        return;
    }

    File uf = SD.open(path, "r");
    size_t fsz = uf ? uf.size() : 0;
    if (!uf || fsz < 100000) {
        if (uf) uf.close();
        restore_touch_bus();
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, "Bad .bin size");
        }
        return;
    }

    if (!Update.begin(fsz)) {
        uf.close();
        restore_touch_bus();
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, Update.errorString());
        }
        return;
    }

    uint8_t *buf = (uint8_t *)malloc(2048);
    if (!buf) {
        Update.abort();
        uf.close();
        restore_touch_bus();
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, "Low RAM");
        }
        return;
    }

    size_t done = 0;
    bool ok = true;
    while (uf.available()) {
        size_t rd = uf.read(buf, 2048);
        if (rd == 0) break;
        if (Update.write(buf, rd) != rd) {
            ok = false;
            break;
        }
        size_t prev_blk = done / 32768;
        done += rd;
        if ((done / 32768) != prev_blk || done == fsz) {
            int pct = (int)((done * 100ULL) / fsz);
            if (ota_bar && lv_obj_is_valid(ota_bar)) lv_bar_set_value(ota_bar, pct, LV_ANIM_OFF);
            if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
                lv_label_set_text_fmt(ota_status_lbl, "SD: %d%% (%u/%u KB)", pct, (unsigned)(done / 1024), (unsigned)(fsz / 1024));
            }
            lv_refr_now(NULL);
        }
    }
    free(buf);
    uf.close();
    restore_touch_bus();

    if (ok && Update.end(true)) {
        if (ota_bar && lv_obj_is_valid(ota_bar)) lv_bar_set_value(ota_bar, 100, LV_ANIM_OFF);
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "Успех! Перезагрузка..." : "Success! Rebooting...");
        }
        lv_refr_now(NULL);
        delay(800);
        ESP.restart();
    } else {
        Update.abort();
        if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, Update.errorString());
        }
    }
}

void load_ota_update_app() {
    bool keep_srv = ota_web_active;
    WebServer *saved_srv = ota_server;
    if (keep_srv) ota_server = NULL; // Сохраняем активный веб-сервер при перерисовке кнопки
    clear_app_container();
    if (keep_srv) {
        ota_server = saved_srv;
        ota_web_active = true;
    }

    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    uint32_t acc = get_sys_accent_col();
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    const char *ota_hdr = (current_lang == LANG_RU) ? "Обновление ПО"
                        : (current_lang == LANG_UK) ? "Оновлення ПЗ"
                        : (current_lang == LANG_DE) ? "System-Update"
                        : "Software Update";
    create_back_header(app_container, ota_hdr, [](lv_event_t *e) {
        ota_stop_web_server();
        load_general_app();
    });

    // Фирменная карточка версии с векторным логотипом OrbitalOS + встроенным прогресс-баром
    lv_obj_t *hero = lv_obj_create(app_container);
    lv_obj_set_size(hero, 224, 88);
    lv_obj_set_pos(hero, 8, 34);
    lv_obj_set_style_bg_color(hero, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_border_color(hero, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(hero, 1, 0);
    lv_obj_set_style_radius(hero, 12, 0);
    lv_obj_set_style_pad_all(hero, 0, 0);
    lv_obj_clear_flag(hero, LV_OBJ_FLAG_SCROLLABLE);

    draw_orbital_os_logo(hero, 6, 4, false);

    lv_obj_t *ver_t = lv_label_create(hero);
    lv_label_set_text(ver_t, "OrbitalOS 2.0");
    lv_obj_set_style_text_font(ver_t, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ver_t, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(ver_t, 76, 8);

    lv_obj_t *net_l = lv_label_create(hero);
    if (WiFi.status() == WL_CONNECTED) {
        String ip = WiFi.localIP().toString();
        lv_label_set_text_fmt(net_l, "IP: %s", ip.c_str());
    } else {
        lv_label_set_text(net_l, (current_lang == LANG_RU) ? "Wi-Fi не подключён" : (current_lang == LANG_UK) ? "Немає Wi-Fi" : "Wi-Fi offline");
    }
    lv_obj_set_style_text_font(net_l, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(net_l, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(net_l, 76, 27);

    ota_status_lbl = lv_label_create(hero);
    if (ota_web_active && WiFi.status() == WL_CONNECTED) {
        String ip = WiFi.localIP().toString();
        lv_label_set_text_fmt(ota_status_lbl, "http://%s", ip.c_str());
        lv_obj_set_style_text_color(ota_status_lbl, lv_color_hex(acc), 0);
    } else {
        lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "Система актуальна" : (current_lang == LANG_UK) ? "Система актуальна" : "Ready to update");
        lv_obj_set_style_text_color(ota_status_lbl, lv_color_hex(ui.text_sub), 0);
    }
    lv_label_set_long_mode(ota_status_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(ota_status_lbl, 140);
    lv_obj_set_style_text_font(ota_status_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(ota_status_lbl, 76, 45);

    ota_bar = lv_bar_create(hero);
    lv_obj_set_size(ota_bar, 204, 6);
    lv_obj_set_pos(ota_bar, 10, 72);
    lv_bar_set_range(ota_bar, 0, 100);
    lv_bar_set_value(ota_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_radius(ota_bar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(ota_bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ota_bar, lv_color_hex(ui.bar_bg), LV_PART_MAIN);
    lv_obj_set_style_bg_color(ota_bar, lv_color_hex(acc), LV_PART_INDICATOR);

    // Карточка 1: Wi-Fi Web OTA
    lv_obj_t *b_web = lv_btn_create(app_container);
    lv_obj_set_size(b_web, 224, 46);
    lv_obj_set_pos(b_web, 8, 130);
    lv_obj_set_style_bg_color(b_web, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_bg_color(b_web, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b_web, lv_color_hex(ota_web_active ? acc : ui.border_col), 0);
    lv_obj_set_style_border_width(b_web, 1, 0);
    lv_obj_set_style_radius(b_web, 12, 0);
    lv_obj_set_style_shadow_width(b_web, 0, 0);
    lv_obj_set_style_pad_all(b_web, 0, 0);
    lv_obj_add_event_cb(b_web, [](lv_event_t *e) {
        if (ota_web_active) {
            ota_stop_web_server();
            load_ota_update_app();
        } else if (WiFi.status() == WL_CONNECTED) {
            ota_start_web_server();
            load_ota_update_app();
        } else if (ota_status_lbl && lv_obj_is_valid(ota_status_lbl)) {
            lv_label_set_text(ota_status_lbl, (current_lang == LANG_RU) ? "Сначала подключи Wi-Fi!" : "Connect Wi-Fi first!");
        }
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *w_ico = lv_obj_create(b_web);
    lv_obj_set_size(w_ico, 30, 30);
    lv_obj_set_pos(w_ico, 8, 8);
    lv_obj_set_style_bg_color(w_ico, lv_color_hex(ota_web_active ? acc : ui.btn_bg), 0);
    lv_obj_set_style_border_width(w_ico, 0, 0);
    lv_obj_set_style_radius(w_ico, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(w_ico, 0, 0);
    lv_obj_clear_flag(w_ico, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *wil = lv_label_create(w_ico);
    lv_label_set_text(wil, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(wil, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(wil, lv_color_hex(ota_web_active ? 0xFFFFFF : ui.text_main), 0);
    lv_obj_center(wil);

    lv_obj_t *wl = lv_label_create(b_web);
    lv_label_set_text(wl, ota_web_active
        ? ((current_lang == LANG_RU) ? "Остановить Wi-Fi OTA" : (current_lang == LANG_UK) ? "Зупинити Wi-Fi OTA" : "Stop Wi-Fi OTA")
        : ((current_lang == LANG_RU) ? "Обновление по Wi-Fi" : (current_lang == LANG_UK) ? "Оновлення по Wi-Fi" : "Wi-Fi Web Update"));
    lv_obj_set_style_text_font(wl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(wl, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(wl, 46, 7);

    lv_obj_t *ws = lv_label_create(b_web);
    if (ota_web_active && WiFi.status() == WL_CONNECTED) {
        String ip = WiFi.localIP().toString();
        lv_label_set_text_fmt(ws, "http://%s", ip.c_str());
        lv_obj_set_style_text_color(ws, lv_color_hex(acc), 0);
    } else {
        lv_label_set_text(ws, (current_lang == LANG_RU) ? "Загрузить firmware.bin с ПК" : "Upload firmware.bin");
        lv_obj_set_style_text_color(ws, lv_color_hex(ui.text_sub), 0);
    }
    lv_obj_set_style_text_font(ws, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(ws, 46, 23);

    if (ota_web_active) {
        lv_obj_t *wdot = lv_obj_create(b_web);
        lv_obj_set_size(wdot, 8, 8);
        lv_obj_align(wdot, LV_ALIGN_RIGHT_MID, -12, 0);
        lv_obj_set_style_bg_color(wdot, lv_color_hex(0x22C55E), 0);
        lv_obj_set_style_border_width(wdot, 0, 0);
        lv_obj_set_style_radius(wdot, LV_RADIUS_CIRCLE, 0);
        lv_obj_clear_flag(wdot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_t *wr = lv_label_create(b_web);
        lv_label_set_text(wr, LV_SYMBOL_RIGHT);
        lv_obj_set_style_text_font(wr, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wr, lv_color_hex(ui.text_sub), 0);
        lv_obj_align(wr, LV_ALIGN_RIGHT_MID, -10, 0);
    }

    // Карточка 2: Обновление с microSD
    lv_obj_t *b_sd = lv_btn_create(app_container);
    lv_obj_set_size(b_sd, 224, 46);
    lv_obj_set_pos(b_sd, 8, 182);
    lv_obj_set_style_bg_color(b_sd, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_bg_color(b_sd, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b_sd, lv_color_hex(ui.border_col), 0);
    lv_obj_set_style_border_width(b_sd, 1, 0);
    lv_obj_set_style_radius(b_sd, 12, 0);
    lv_obj_set_style_shadow_width(b_sd, 0, 0);
    lv_obj_set_style_pad_all(b_sd, 0, 0);
    lv_obj_add_event_cb(b_sd, [](lv_event_t *e) {
        ota_flash_from_sd();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *s_ico = lv_obj_create(b_sd);
    lv_obj_set_size(s_ico, 30, 30);
    lv_obj_set_pos(s_ico, 8, 8);
    lv_obj_set_style_bg_color(s_ico, lv_color_hex(ui.btn_bg), 0);
    lv_obj_set_style_border_width(s_ico, 0, 0);
    lv_obj_set_style_radius(s_ico, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(s_ico, 0, 0);
    lv_obj_clear_flag(s_ico, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *sil = lv_label_create(s_ico);
    lv_label_set_text(sil, LV_SYMBOL_SD_CARD);
    lv_obj_set_style_text_font(sil, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(sil, lv_color_hex(ui.text_main), 0);
    lv_obj_center(sil);

    lv_obj_t *sl = lv_label_create(b_sd);
    lv_label_set_text(sl, (current_lang == LANG_RU) ? "Прошить с microSD" : (current_lang == LANG_UK) ? "Прошити з microSD" : "Flash from microSD");
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(ui.text_main), 0);
    lv_obj_set_pos(sl, 46, 7);

    lv_obj_t *ss = lv_label_create(b_sd);
    lv_label_set_text(ss, "/update.bin");
    lv_obj_set_style_text_font(ss, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ss, lv_color_hex(ui.text_sub), 0);
    lv_obj_set_pos(ss, 46, 23);

    lv_obj_t *sr = lv_label_create(b_sd);
    lv_label_set_text(sr, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(sr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sr, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(sr, LV_ALIGN_RIGHT_MID, -10, 0);

    // Аккуратная системная подсказка снизу
    lv_obj_t *hl = lv_label_create(app_container);
    lv_label_set_text(hl, (current_lang == LANG_RU)
        ? "Включи Wi-Fi OTA и открой IP в браузере или закинь /update.bin на карту памяти."
        : "Start Wi-Fi OTA & open IP in browser, or put /update.bin on microSD.");
    lv_label_set_long_mode(hl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(hl, 216);
    lv_obj_set_pos(hl, 12, 236);
    lv_obj_set_style_text_font(hl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(hl, lv_color_hex(ui.text_sub), 0);
}

// --- 11. ОСНОВНЫЕ (GENERAL + OTA + FACTORY RESET) ---
void load_general_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    uint32_t acc = get_sys_accent_col();
    lv_obj_add_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(app_container, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(app_container, 12, 0);

    const char *gen_title = (current_lang == LANG_RU) ? "Основные"
                          : (current_lang == LANG_UK) ? "Основні"
                          : (current_lang == LANG_DE) ? "Allgemein"
                          : "General";
    create_back_header(app_container, gen_title, [](lv_event_t *e) {
        general_reset_confirm = false;
        load_settings_app();
    });

    if (general_reset_confirm) {
        lv_obj_t *wcard = lv_obj_create(app_container);
        lv_obj_set_size(wcard, 224, 146);
        lv_obj_set_pos(wcard, 8, 40);
        lv_obj_set_style_bg_color(wcard, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(wcard, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_border_width(wcard, 1, 0);
        lv_obj_set_style_radius(wcard, 12, 0);
        lv_obj_set_style_pad_all(wcard, 10, 0);
        lv_obj_clear_flag(wcard, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *wt = lv_label_create(wcard);
        lv_label_set_text(wt, (current_lang == LANG_RU) ? "Сброс всех данных"
                            : (current_lang == LANG_UK) ? "Скидання всіх даних"
                            : (current_lang == LANG_DE) ? "Alle Daten löschen"
                            : "Factory Reset");
        lv_obj_set_style_text_font(wt, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(wt, lv_color_hex(0xEF4444), 0);
        lv_obj_set_pos(wt, 0, 0);

        lv_obj_t *wb = lv_label_create(wcard);
        lv_label_set_text(wb, (current_lang == LANG_RU)
            ? "Все настройки, Wi-Fi, PIN, Telegram, ключи, задачи, пароли и внутренняя память будут удалены! SD-карта не затрагивается."
            : (current_lang == LANG_UK)
            ? "Усі налаштування, Wi-Fi, PIN, Telegram, ключі, завдання та внутрішня пам'ять будуть видалені! SD-карта не зачіпається."
            : (current_lang == LANG_DE)
            ? "Alle Einstellungen, WLAN, PIN, Telegram, Schluessel und interner Speicher werden geloescht! SD bleibt unberuehrt."
            : "All settings, Wi-Fi, PIN, Telegram, keys, tasks, vault & internal flash will be erased! microSD is untouched.");
        lv_label_set_long_mode(wb, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(wb, 202);
        lv_obj_set_pos(wb, 0, 26);
        lv_obj_set_style_text_font(wb, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wb, lv_color_hex(ui.text_main), 0);

        lv_obj_t *b_can = lv_btn_create(app_container);
        lv_obj_set_size(b_can, 106, 34);
        lv_obj_set_pos(b_can, 8, 196);
        lv_obj_set_style_bg_color(b_can, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_border_color(b_can, lv_color_hex(ui.border_col), 0);
        lv_obj_set_style_border_width(b_can, 1, 0);
        lv_obj_set_style_radius(b_can, 10, 0);
        lv_obj_set_style_shadow_width(b_can, 0, 0);
        lv_obj_add_event_cb(b_can, [](lv_event_t *e) {
            general_reset_confirm = false;
            load_general_app();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *cl = lv_label_create(b_can);
        lv_label_set_text(cl, (current_lang == LANG_RU) ? "Отмена" : (current_lang == LANG_UK) ? "Скасув." : (current_lang == LANG_DE) ? "Abbrechen" : "Cancel");
        lv_obj_set_style_text_font(cl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(cl, lv_color_hex(ui.text_main), 0);
        lv_obj_center(cl);

        lv_obj_t *b_wipe = lv_btn_create(app_container);
        lv_obj_set_size(b_wipe, 106, 34);
        lv_obj_set_pos(b_wipe, 126, 196);
        lv_obj_set_style_bg_color(b_wipe, lv_color_hex(0xDC2626), 0);
        lv_obj_set_style_radius(b_wipe, 10, 0);
        lv_obj_set_style_shadow_width(b_wipe, 0, 0);
        lv_obj_add_event_cb(b_wipe, [](lv_event_t *e) {
            perform_factory_reset();
        }, LV_EVENT_CLICKED, NULL);
        lv_obj_t *wl = lv_label_create(b_wipe);
        lv_label_set_text(wl, (current_lang == LANG_RU) ? "Стереть всё" : (current_lang == LANG_UK) ? "Стерти все" : (current_lang == LANG_DE) ? "Alles löschen" : "Erase All");
        lv_obj_set_style_text_font(wl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(wl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(wl);
        return;
    }

    auto make_sec_lbl = [&](int y, const char *txt) {
        lv_obj_t *sl = lv_label_create(app_container);
        lv_label_set_text(sl, txt);
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(sl, lv_color_hex(ui.text_sub), 0);
        lv_obj_set_pos(sl, 14, y);
    };

    auto make_pill_row = [&](int y, const char *label_txt, const char *sym, uint32_t sym_col, uint32_t txt_col, uint32_t bdr_col, lv_event_cb_t cb) {
        lv_obj_t *b = lv_btn_create(app_container);
        lv_obj_set_size(b, 222, 30);
        lv_obj_set_pos(b, 9, y);
        lv_obj_set_style_bg_color(b, lv_color_hex(ui.card_bg), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(b, lv_color_hex(bdr_col), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_radius(b, 13, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_left(b, 12, 0);
        lv_obj_set_style_pad_right(b, 12, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);

        lv_obj_t *li = lv_label_create(b);
        lv_label_set_text(li, sym);
        lv_obj_set_style_text_font(li, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(li, lv_color_hex(sym_col), 0);
        lv_obj_align(li, LV_ALIGN_LEFT_MID, 0, 0);

        lv_obj_t *tl = lv_label_create(b);
        lv_label_set_text(tl, label_txt);
        lv_obj_set_style_text_font(tl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(tl, lv_color_hex(txt_col), 0);
        lv_obj_align(tl, LV_ALIGN_LEFT_MID, 20, 0);

        lv_obj_t *ar = lv_label_create(b);
        lv_label_set_text(ar, LV_SYMBOL_RIGHT);
        lv_obj_set_style_text_font(ar, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ar, lv_color_hex(bdr_col == 0xDC2626 ? 0xEF4444 : ui.text_sub), 0);
        lv_obj_align(ar, LV_ALIGN_RIGHT_MID, 0, 0);
    };

    load_photo_save_pref();
    const char *ph_lbl = (current_lang == LANG_RU) ? (photo_save_to_sd ? "Фото: SD-карта" : "Фото: Память")
                       : (current_lang == LANG_UK) ? (photo_save_to_sd ? "Фото: SD-карта" : "Фото: Пам'ять")
                       : (current_lang == LANG_DE) ? (photo_save_to_sd ? "Fotos: SD-Karte" : "Fotos: Intern")
                       : (photo_save_to_sd ? "Save Photos: SD Card" : "Save Photos: Internal");

    make_sec_lbl(31, (current_lang == LANG_RU) ? "СИСТЕМА" : (current_lang == LANG_UK) ? "СИСТЕМА" : "SYSTEM");
    make_pill_row(47,  tr(TR_ABOUT_PHONE), LV_SYMBOL_LIST,     ui.text_sub, ui.text_main, ui.border_col, [](lv_event_t *e) { load_about_phone_app(); });
    make_pill_row(82,  tr(TR_LANGUAGES),   LV_SYMBOL_EDIT,     ui.text_sub, ui.text_main, ui.border_col, [](lv_event_t *e) { load_languages_app(); });
    make_pill_row(117, tr(TR_DATE_TIME),   LV_SYMBOL_BELL,     ui.text_sub, ui.text_main, ui.border_col, [](lv_event_t *e) { load_datetime_app(); });
    make_pill_row(152,
        (current_lang == LANG_RU) ? "Обновление ПО (OTA)" : (current_lang == LANG_UK) ? "Оновлення ПЗ (OTA)" : (current_lang == LANG_DE) ? "Software-Update (OTA)" : "Software Update (OTA)",
        LV_SYMBOL_DOWNLOAD, acc, ui.text_main, ui.border_col,
        [](lv_event_t *e) { load_ota_update_app(); });
    make_pill_row(187, ph_lbl,
        photo_save_to_sd ? LV_SYMBOL_SD_CARD : LV_SYMBOL_DRIVE,
        photo_save_to_sd ? acc : ui.text_sub, ui.text_main, ui.border_col,
        [](lv_event_t *e) {
            set_photo_save_pref(!photo_save_to_sd);
            load_general_app();
        });

    make_sec_lbl(223, (current_lang == LANG_RU) ? "УПРАВЛЕНИЕ" : (current_lang == LANG_UK) ? "КЕРУВАННЯ" : "DEVICE");
    make_pill_row(239,
        (current_lang == LANG_RU) ? "Перезагрузить" : (current_lang == LANG_UK) ? "Перезавантажити" : (current_lang == LANG_DE) ? "Neustart" : "Restart Phone",
        LV_SYMBOL_REFRESH, ui.text_sub, ui.text_main, ui.border_col,
        [](lv_event_t *e) { ESP.restart(); });
    make_pill_row(274,
        (current_lang == LANG_RU) ? "Сбросить все данные" : (current_lang == LANG_UK) ? "Скинути всі дані" : (current_lang == LANG_DE) ? "Werkseinstellungen" : "Reset All Data",
        LV_SYMBOL_TRASH, 0xEF4444, 0xEF4444, 0xDC2626,
        [](lv_event_t *e) {
            if (phone_pin_enabled && phone_pin_code.length() >= 4) {
                pending_unlock_app_id = 17;
                pin_screen_mode = 0;
                open_pin_screen(false);
            } else {
                general_reset_confirm = true;
                load_general_app();
            }
        });
}

// --- ГЛАВНОЕ МЕНЮ SETTINGS ---
static void settings_item_cb(lv_event_t *e) {
    speaker_play_click();
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id == 1) load_about_phone_app();
    if (id == 2) load_wifi_app();
    if (id == 3) load_display_app();
    if (id == 12) load_sound_app();
    if (id == 4) load_wallpapers_app();
    if (id == 5) load_battery_app();
    if (id == 6) load_datetime_app();
    if (id == 7) load_about_lymo_app();
    if (id == 8) load_resource_monitor_app();
    if (id == 9) load_languages_app();
    if (id == 11) {
        general_reset_confirm = false;
        load_general_app();
    }
    if (id == 10) {
        if (phone_pin_enabled && phone_pin_code.length() >= 4) {
            pending_unlock_app_id = 10;
            pin_screen_mode = 0;
            open_pin_screen(false);
            return;
        }
        load_security_app();
    }
}

void create_settings_pill(lv_obj_t *parent, const char *label, const char *icon_sym, int id, int y) {
    UiSurfacePalette ui = get_ui_palette();

    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 222, 27);
    lv_obj_set_pos(btn, 9, y);
    lv_obj_set_style_bg_color(btn, lv_color_hex(ui.card_bg), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(ui.card_press), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 13, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_left(btn, 14, 0);
    lv_obj_set_style_pad_right(btn, 14, 0);
    lv_obj_add_event_cb(btn, settings_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);

    lv_obj_t *txt = lv_label_create(btn);
    lv_label_set_text(txt, label);
    lv_obj_set_style_text_font(txt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(txt, lv_color_hex(ui.text_main), 0);
    lv_obj_align(txt, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *ico = lv_label_create(btn);
    lv_label_set_text(ico, icon_sym);
    lv_obj_set_style_text_font(ico, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ico, lv_color_hex(ui.text_sub), 0);
    lv_obj_align(ico, LV_ALIGN_RIGHT_MID, 0, 0);
}

void load_settings_app() {
    clear_app_container();
    set_settings_bg(true);
    UiSurfacePalette ui = get_ui_palette();
    lv_obj_add_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(app_container, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(app_container, 12, 0);

    lv_obj_t *title = lv_label_create(app_container);
    lv_label_set_text(title, tr(TR_SETTINGS));
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(ui.text_main), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 0);

    const char *gen_lbl = (current_lang == LANG_RU) ? "Основные" : (current_lang == LANG_UK) ? "Основні" : (current_lang == LANG_DE) ? "Allgemein" : "General";
    int sy = 25;
    create_settings_pill(app_container, gen_lbl,            LV_SYMBOL_LIST,        11, sy); sy += 30;
    create_settings_pill(app_container, tr(TR_WIFI),        LV_SYMBOL_WIFI,         2, sy); sy += 30;
    create_settings_pill(app_container, tr(TR_DISPLAY),     LV_SYMBOL_EYE_OPEN,     3, sy); sy += 30;
    create_settings_pill(app_container, tr(TR_WALLPAPERS),  LV_SYMBOL_IMAGE,        4, sy); sy += 30;
#ifndef ORBITAL_CYD_LITE
    create_settings_pill(app_container, tr(TR_BATTERY),     LV_SYMBOL_BATTERY_FULL, 5, sy); sy += 30;
#endif
    create_settings_pill(app_container, tr(TR_SECURITY),    LV_SYMBOL_EYE_CLOSE,   10, sy); sy += 30;
    create_settings_pill(app_container, tr(TR_ABOUT_LYMO),  LV_SYMBOL_HOME,         7, sy); sy += 30;
    create_settings_pill(app_container, tr(TR_SYS_MONITOR), LV_SYMBOL_CHARGE,       8, sy); sy += 30;
#ifndef ORBITAL_CYD_LITE
    const char *snd_lbl = (current_lang == LANG_RU || current_lang == LANG_UK) ? "Звук" : (current_lang == LANG_DE) ? "Ton" : "Sound";
    create_settings_pill(app_container, snd_lbl,            LV_SYMBOL_VOLUME_MAX,  12, sy);
#endif
}

// --- РАБОЧИЙ СТОЛ ---
static void launch_app_by_id(int id) {
    if (id == 1) load_settings_app();
    if (id == 2) load_files_app();
    if (id == 3) load_lymox_idea_app();
    if (id == 4) load_assistant_app();
    if (id == 5) load_gallery_app();
    if (id == 6) load_weather_app();
    if (id == 7) load_calculator_app();
    if (id == 8) { lymo_in_thread = false; load_messages_app(); }
    if (id == 80) { lymo_in_thread = true; lymo_unread = false; update_lock_notification_card(); load_messages_app(); }
    if (id == 10) load_security_app();
    if (id == 11) { gem_screen_mode = 0; load_gemini_app(); }
    if (id == 12) { tg_open_chat = -1; tg_input_mode = 0; load_telegram_app(); }
    if (id == 13) load_lymox_translate_app();
    if (id == 14) load_tasks_app();
    if (id == 15) { guard_step = 0; guard_reveal_mask = 0; load_lymox_guard_app(); }
    if (id == 16) { paint_save_menu = false; load_lymox_paint_app(); }
    if (id == 17) { general_reset_confirm = true; load_general_app(); }
    if (id == 120) { tg_open_chat = tg_pending_toast_chat; tg_input_mode = 0; load_telegram_app(); }
}

static void round_icon_cb(lv_event_t *e) {
    speaker_play_click();
    close_quick_panel();
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id == 5 && gallery_pin_code.length() >= 4) {
        gal_pending_has_path = false;
        gal_pending_path = "";
        pending_unlock_app_id = 5;
        pin_screen_mode = 4;
        open_pin_screen(false);
        return;
    }
    bool is_protected = (id == 2 || id == 3 || id == 8);
    if (is_protected && sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4) {
        pending_unlock_app_id = id;
        pin_screen_mode = 0;
        open_pin_screen(false);
        return;
    }
    launch_app_by_id(id);
}

void create_round_app_icon(lv_obj_t *parent, const char *sym, int id, int x, int y, uint8_t custom_ico_type = 0) {
    ThemePalette pal = get_theme_palette();

    uint32_t top_c = pal.icon_top;
    uint32_t bot_c = pal.icon_bot;
    uint32_t fg_c  = pal.icon_fg;

    if (icon_style_mode == 0) {
        top_c = 0x2F2F34;
        bot_c = 0x1A1A1E;
        fg_c  = 0xE4E4E7;
    } else if (icon_style_mode == 1) {
        get_soft_icon_colors(id, top_c, bot_c, fg_c);
    } else {
        top_c = pal.icon_top;
        bot_c = pal.icon_bot;
        fg_c  = pal.icon_fg;
    }

    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 46, 46);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(top_c), 0);
    lv_obj_set_style_bg_grad_color(btn, lv_color_hex(bot_c), 0);
    lv_obj_set_style_bg_grad_dir(btn, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(pal.pill_fg), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, round_icon_cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);

    if (custom_ico_type == 1) {
        draw_notepad_icon(btn, fg_c);
    } else if (custom_ico_type == 2) {
        draw_assistant_icon(btn, fg_c, true);
    } else if (custom_ico_type == 3) {
        draw_weather_home_icon(btn, fg_c);
    } else if (custom_ico_type == 4) {
        draw_calculator_home_icon(btn, fg_c);
    } else if (custom_ico_type == 5) {
        draw_snake_home_icon(btn, fg_c);
    } else if (custom_ico_type == 6) {
        draw_dice_home_icon(btn, fg_c);
    } else {
        lv_obj_t *ico = lv_label_create(btn);
        lv_label_set_text(ico, sym);
        lv_obj_set_style_text_font(ico, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(ico, lv_color_hex(fg_c), 0);
        lv_obj_center(ico);
    }
}

void load_home_screen() {
    clear_app_container();
    set_settings_bg(false);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    ThemePalette pal = get_theme_palette();

    home_time_lbl = lv_label_create(app_container);
    lv_label_set_text(home_time_lbl, "21:36");
    lv_obj_set_style_text_font(home_time_lbl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(home_time_lbl, lv_color_hex(current_theme == 3 ? 0x18181B : 0xD4D4D8), 0);
    lv_obj_align(home_time_lbl, LV_ALIGN_TOP_LEFT, 12, 2);

    lv_obj_t *search_bar = lv_obj_create(app_container);
    lv_obj_set_size(search_bar, 182, 28);
    lv_obj_set_pos(search_bar, 11, 122);
    lv_obj_set_style_bg_color(search_bar, lv_color_hex(pal.bar_bg), 0);
    lv_obj_set_style_bg_opa(search_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(search_bar, lv_color_hex(pal.pill_fg), 0);
    lv_obj_set_style_border_width(search_bar, 1, 0);
    lv_obj_set_style_radius(search_bar, 10, 0);
    lv_obj_set_style_pad_all(search_bar, 0, 0);
    lv_obj_clear_flag(search_bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *side_ai_btn = lv_btn_create(app_container);
    lv_obj_set_size(side_ai_btn, 30, 28);
    lv_obj_set_pos(side_ai_btn, 199, 122);
    lv_obj_set_style_bg_color(side_ai_btn, lv_color_hex(pal.bar_bg), 0);
    lv_obj_set_style_bg_color(side_ai_btn, lv_color_hex(pal.pill_fg), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(side_ai_btn, lv_color_hex(pal.pill_fg), 0);
    lv_obj_set_style_border_width(side_ai_btn, 1, 0);
    lv_obj_set_style_radius(side_ai_btn, 10, 0);
    lv_obj_set_style_shadow_width(side_ai_btn, 0, 0);
    lv_obj_set_style_pad_all(side_ai_btn, 0, 0);
    lv_obj_add_event_cb(side_ai_btn, [](lv_event_t *e) {
        speaker_play_click();
        close_quick_panel();
        load_assistant_app();
    }, LV_EVENT_CLICKED, NULL);
    draw_assistant_icon(side_ai_btn, pal.pill_fg, true);

    if (home_page == 0) {
        create_round_app_icon(app_container, LV_SYMBOL_SETTINGS,  1, 11,  156, 0);
        create_round_app_icon(app_container, LV_SYMBOL_DIRECTORY, 2, 68,  156, 0);
        create_round_app_icon(app_container, NULL,              3, 125, 156, 1);
        create_round_app_icon(app_container, NULL,              4, 182, 156, 2);

        create_round_app_icon(app_container, LV_SYMBOL_IMAGE,     5, 11,  206, 0);
        create_round_app_icon(app_container, NULL,              6, 68,  206, 3);
        create_round_app_icon(app_container, NULL,              7, 125, 206, 4);
        create_round_app_icon(app_container, LV_SYMBOL_ENVELOPE,  8, 182, 206, 0);
    } else if (home_page == 1) {
        auto make_p2_btn = [&](int slot_id, int gx, int gy, lv_event_cb_t cb, uint32_t &out_fg) -> lv_obj_t* {
            uint32_t top_c = pal.icon_top, bot_c = pal.icon_bot, fg_c = pal.icon_fg;
            if (icon_style_mode == 0) { top_c = 0x2F2F34; bot_c = 0x1A1A1E; fg_c = 0xE4E4E7; }
            else if (icon_style_mode == 1) { get_soft_icon_colors(slot_id, top_c, bot_c, fg_c); }
            out_fg = fg_c;
            lv_obj_t *b = lv_btn_create(app_container);
            lv_obj_set_size(b, 46, 46);
            lv_obj_set_pos(b, gx, gy);
            lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(top_c), 0);
            lv_obj_set_style_bg_grad_color(b, lv_color_hex(bot_c), 0);
            lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(pal.pill_fg), LV_STATE_PRESSED);
            lv_obj_set_style_border_width(b, 0, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
            return b;
        };

        uint32_t fg = pal.icon_fg;
        lv_obj_t *snk_btn = make_p2_btn(9, 11, 156, [](lv_event_t *e) {
            close_quick_panel();
            snake_playing = false;
            snake_game_over = false;
            load_snake_app();
        }, fg);
        draw_snake_home_icon(snk_btn, fg);

        lv_obj_t *dice_btn = make_p2_btn(10, 68, 156, [](lv_event_t *e) {
            close_quick_panel();
            load_dice_app();
        }, fg);
        draw_dice_home_icon(dice_btn, fg);

        lv_obj_t *g2048_btn = make_p2_btn(11, 125, 156, [](lv_event_t *e) {
            close_quick_panel();
            load_2048_app();
        }, fg);
        draw_2048_home_icon(g2048_btn, fg);

        lv_obj_t *flp_btn = make_p2_btn(12, 182, 156, [](lv_event_t *e) {
            close_quick_panel();
            flappy_in_game = false;
            flappy_running = false;
            flappy_dead = false;
            load_flappy_app();
        }, fg);
        draw_flappy_home_icon(flp_btn, fg);

        lv_obj_t *brk_btn = make_p2_btn(13, 11, 206, [](lv_event_t *e) {
            close_quick_panel();
            brk_in_game = false;
            brk_running = false;
            brk_over = false;
            brk_won = false;
            load_breaker_app();
        }, fg);
        draw_breaker_home_icon(brk_btn, fg);

        lv_obj_t *inv_btn = make_p2_btn(14, 68, 206, [](lv_event_t *e) {
            close_quick_panel();
            inv_in_game = false;
            inv_over = false;
            load_invaders_app();
        }, fg);
        draw_invaders_home_icon(inv_btn, fg);

        lv_obj_t *tet_btn = make_p2_btn(15, 125, 206, [](lv_event_t *e) {
            close_quick_panel();
            tet_in_game = false;
            tet_over = false;
            load_tetris_app();
        }, fg);
        draw_tetris_home_icon(tet_btn, fg);

        lv_obj_t *mn_btn = make_p2_btn(16, 182, 206, [](lv_event_t *e) {
            close_quick_panel();
            mn_in_game = false;
            mn_over = false;
            mn_won = false;
            load_mines_app();
        }, fg);
        draw_mines_home_icon(mn_btn, fg);
    } else {
        auto make_p3_btn = [&](int slot_id, int gx, int gy, lv_event_cb_t cb, uint32_t &out_fg) -> lv_obj_t* {
            uint32_t top_c = pal.icon_top, bot_c = pal.icon_bot, fg_c = pal.icon_fg;
            if (icon_style_mode == 0) { top_c = 0x2F2F34; bot_c = 0x1A1A1E; fg_c = 0xE4E4E7; }
            else if (icon_style_mode == 1) { get_soft_icon_colors(slot_id, top_c, bot_c, fg_c); }
            out_fg = fg_c;
            lv_obj_t *b = lv_btn_create(app_container);
            lv_obj_set_size(b, 46, 46);
            lv_obj_set_pos(b, gx, gy);
            lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(top_c), 0);
            lv_obj_set_style_bg_grad_color(b, lv_color_hex(bot_c), 0);
            lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(pal.pill_fg), LV_STATE_PRESSED);
            lv_obj_set_style_border_width(b, 0, 0);
            lv_obj_set_style_shadow_width(b, 0, 0);
            lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
            return b;
        };

        uint32_t fg = pal.icon_fg;
        lv_obj_t *red_btn = make_p3_btn(17, 11, 156, [](lv_event_t *e) {
            close_quick_panel();
            red_open_idx = -1;
            load_reddit_app();
        }, fg);
        draw_reddit_home_icon(red_btn, fg);

        lv_obj_t *wiki_btn = make_p3_btn(18, 68, 156, [](lv_event_t *e) {
            close_quick_panel();
            wiki_search_mode = false;
            load_wiki_app();
        }, fg);
        draw_wiki_home_icon(wiki_btn, fg);

        lv_obj_t *gem_btn = make_p3_btn(19, 125, 156, [](lv_event_t *e) {
            close_quick_panel();
            if (sec_gemini_lock && phone_pin_enabled && phone_pin_code.length() >= 4) {
                pending_unlock_app_id = 11;
                pin_screen_mode = 0;
                open_pin_screen(false);
                return;
            }
            gem_screen_mode = 0;
            load_gemini_app();
        }, fg);
        draw_gemini_home_icon(gem_btn, fg);

        lv_obj_t *tg_btn = make_p3_btn(20, 182, 156, [](lv_event_t *e) {
            close_quick_panel();
            if (sec_applock_enabled && phone_pin_enabled && phone_pin_code.length() >= 4) {
                pending_unlock_app_id = 12;
                pin_screen_mode = 0;
                open_pin_screen(false);
                return;
            }
            tg_open_chat = -1;
            tg_input_mode = 0;
            tg_settings_open = false;
            load_telegram_app();
        }, fg);
        draw_telegram_home_icon(tg_btn, fg);

        lv_obj_t *tr_btn = make_p3_btn(21, 11, 206, [](lv_event_t *e) {
            close_quick_panel();
            tr_input_mode = false;
            load_lymox_translate_app();
        }, fg);
        draw_translate_home_icon(tr_btn, fg);

        lv_obj_t *task_btn = make_p3_btn(22, 68, 206, [](lv_event_t *e) {
            close_quick_panel();
            task_add_mode = false;
            load_tasks_app();
        }, fg);
        draw_tasks_home_icon(task_btn, fg);

        lv_obj_t *guard_btn = make_p3_btn(23, 125, 206, [](lv_event_t *e) {
            close_quick_panel();
            if (phone_pin_enabled && phone_pin_code.length() >= 4 && !is_guest_mode) {
                pending_unlock_app_id = 15;
                pin_screen_mode = 0;
                open_pin_screen(false);
                return;
            }
            guard_step = 0;
            guard_reveal_mask = 0;
            load_lymox_guard_app();
        }, fg);
        draw_guard_home_icon(guard_btn, fg);

        lv_obj_t *paint_btn = make_p3_btn(24, 182, 206, [](lv_event_t *e) {
            close_quick_panel();
            paint_save_menu = false;
            load_lymox_paint_app();
        }, fg);
        draw_paint_home_icon(paint_btn, fg);
    }

    for (int p = 0; p < 3; p++) {
        lv_obj_t *dot = lv_btn_create(app_container);
        lv_obj_set_size(dot, 18, 8);
        lv_obj_set_pos(dot, 87 + p * 24, 258);
        lv_obj_set_style_radius(dot, 4, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(home_page == p ? pal.pill_fg : 0x52525B), 0);
        lv_obj_set_style_shadow_width(dot, 0, 0);
        lv_obj_set_style_pad_all(dot, 0, 0);
        lv_obj_add_event_cb(dot, [](lv_event_t *e) {
            home_page = (int)(intptr_t)lv_event_get_user_data(e);
            load_home_screen();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)p);
    }

    sync_clock_labels();
}

// --- ЭКРАН БЛОКИРОВКИ ---
void build_lock_screen() {
    ThemePalette pal = get_theme_palette();
    lv_color_t lock_sub_col  = (current_theme == 3) ? lv_color_hex(0x27272A) : lv_color_hex(0x9E9EA4);
    lv_color_t lock_main_col = (current_theme == 3) ? lv_color_hex(0x18181B) : lv_color_hex(0xD4D4D8);

    lock_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(lock_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(lock_screen, lv_color_hex(pal.bg_top), 0);
    lv_obj_set_style_bg_grad_color(lock_screen, lv_color_hex(pal.bg_bot), 0);
    lv_obj_set_style_bg_grad_dir(lock_screen, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(lock_screen, 0, 0);

    create_status_bar(lock_screen, false, &lock_wifi_icon, &lock_status_time_lbl, &lock_bat_pct_lbl, &lock_bat_fill, &lock_bat_bolt);

    lock_day_lbl = lv_label_create(lock_screen);
    lv_label_set_text(lock_day_lbl, "Sunday");
    lv_obj_set_style_text_font(lock_day_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lock_day_lbl, lock_sub_col, 0);
    lv_obj_align(lock_day_lbl, LV_ALIGN_TOP_MID, 0, 42);

    lock_time_lbl = lv_label_create(lock_screen);
    lv_label_set_text(lock_time_lbl, "21:36");
    lv_obj_set_style_text_font(lock_time_lbl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lock_time_lbl, lock_main_col, 0);
    lv_obj_align(lock_time_lbl, LV_ALIGN_TOP_MID, 0, 60);

    lock_date_lbl = lv_label_create(lock_screen);
    lv_label_set_text(lock_date_lbl, "22.11");
    lv_obj_set_style_text_font(lock_date_lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lock_date_lbl, lock_sub_col, 0);
    lv_obj_align(lock_date_lbl, LV_ALIGN_TOP_MID, 0, 114);

    lock_notif_card = lv_btn_create(lock_screen);
    lv_obj_set_width(lock_notif_card, 216);
    lv_obj_set_height(lock_notif_card, LV_SIZE_CONTENT);
    lv_obj_align(lock_notif_card, LV_ALIGN_TOP_MID, 0, 150);
    lv_obj_set_style_bg_color(lock_notif_card, lv_color_hex(pal.panel_bg), 0);
    lv_obj_set_style_border_color(lock_notif_card, lv_color_hex(pal.pill_fg), 0);
    lv_obj_set_style_border_width(lock_notif_card, 1, 0);
    lv_obj_set_style_radius(lock_notif_card, 12, 0);
    lv_obj_set_style_shadow_width(lock_notif_card, 0, 0);
    lv_obj_set_style_pad_top(lock_notif_card, 8, 0);
    lv_obj_set_style_pad_bottom(lock_notif_card, 11, 0);
    lv_obj_set_style_pad_left(lock_notif_card, 10, 0);
    lv_obj_set_style_pad_right(lock_notif_card, 10, 0);
    lv_obj_set_style_pad_row(lock_notif_card, 4, 0);
    lv_obj_set_flex_flow(lock_notif_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_event_cb(lock_notif_card, [](lv_event_t *e) {
        if (lock_tg_unread && !dnd_enabled) {
            tg_pending_toast_chat = lock_tg_chat;
            lock_tg_unread = false;
            open_tg_after_unlock = true;
            update_lock_notification_card();
            unlock_device();
            if (!is_locked) {
                open_tg_after_unlock = false;
                launch_app_by_id(120);
            }
            return;
        }
        unlock_device();
        lymo_in_thread = true;
        lymo_unread = false;
        update_lock_notification_card();
        load_messages_app();
    }, LV_EVENT_CLICKED, NULL);

    lock_notif_title = lv_label_create(lock_notif_card);
    lv_label_set_text(lock_notif_title, "Lymo");
    lv_obj_set_style_text_font(lock_notif_title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lock_notif_title, lv_color_hex(pal.pill_fg), 0);

    lock_notif_body = lv_label_create(lock_notif_card);
    lv_label_set_text(lock_notif_body, "");
    lv_label_set_long_mode(lock_notif_body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lock_notif_body, 194);
    lv_obj_set_style_text_font(lock_notif_body, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lock_notif_body, lv_color_hex(0xFFFFFF), 0);

    update_lock_notification_card();

    create_bottom_pill_bar(lock_screen, [](lv_event_t *e) { unlock_device(); }, &lock_bottom_bar, &lock_bottom_pill);

    lv_obj_add_event_cb(lock_screen, [](lv_event_t *e) {
        if (lv_indev_get_gesture_dir(lv_indev_get_act()) == LV_DIR_TOP) {
            unlock_device();
        }
    }, LV_EVENT_GESTURE, NULL);
}

// --- ОБОЛОЧКА РАБОЧЕГО СТОЛА ---
void build_desktop_shell() {
    ThemePalette pal = get_theme_palette();

    desktop_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(desktop_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(desktop_screen, lv_color_hex(pal.bg_top), 0);
    lv_obj_set_style_bg_grad_color(desktop_screen, lv_color_hex(pal.bg_bot), 0);
    lv_obj_set_style_bg_grad_dir(desktop_screen, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(desktop_screen, 0, 0);

    desktop_topbar = create_status_bar(desktop_screen, true, &desktop_wifi_icon, &desktop_status_time_lbl, &desktop_bat_pct_lbl, &desktop_bat_fill, &desktop_bat_bolt);

    app_container = lv_obj_create(desktop_screen);
    lv_obj_set_size(app_container, 240, 270);
    lv_obj_align(app_container, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_bg_opa(app_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(app_container, 0, 0);
    lv_obj_set_style_radius(app_container, 0, 0);
    lv_obj_set_style_pad_all(app_container, 0, 0);
    lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

    create_bottom_pill_bar(desktop_screen, [](lv_event_t *e) { speaker_play_click(); load_home_screen(); }, &desktop_bottom_bar, &desktop_bottom_pill);

    load_home_screen();
}

void unlock_device() {
    if (!is_locked) return;
    if (phone_pin_enabled && phone_pin_code.length() >= 4) {
        pending_unlock_app_id = 0;
        pin_screen_mode = 0;
        open_pin_screen(false);
        return;
    }
    is_locked = false;
    is_guest_mode = false;
    lv_scr_load(desktop_screen);
    speaker_play_unlock();
}

void lock_device() {
    if (is_locked) return;
    is_locked = true;
    update_lock_notification_card();
    lv_scr_load(lock_screen);
    speaker_play_click();
}

const char* days_en[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

void sync_clock_labels() {
    struct tm timeinfo;
    uint8_t hh = dt_hour;
    uint8_t mm = dt_min;
    int dd = dt_day;
    int mo = dt_month;
    int yy = dt_year;

    if (getLocalTime(&timeinfo, 10) && (timeinfo.tm_year + 1900) >= 2024) {
        hh = timeinfo.tm_hour;
        mm = timeinfo.tm_min;
        dd = timeinfo.tm_mday;
        mo = timeinfo.tm_mon + 1;
        yy = timeinfo.tm_year + 1900;
        if (lock_date_lbl) lv_label_set_text_fmt(lock_date_lbl, "%02d.%02d", dd, mo);
        if (lock_day_lbl && timeinfo.tm_wday >= 0 && timeinfo.tm_wday < 7) {
            int l = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
            lv_label_set_text(lock_day_lbl, DAYS_LONG[l][timeinfo.tm_wday]);
        }
        if (aod_date_lbl) lv_label_set_text_fmt(aod_date_lbl, "%02d.%02d", dd, mo);
    }

    if (lock_time_lbl)           lv_label_set_text_fmt(lock_time_lbl, "%02d:%02d", hh, mm);
    if (home_time_lbl)           lv_label_set_text_fmt(home_time_lbl, "%02d:%02d", hh, mm);
    if (aod_time_lbl)            lv_label_set_text_fmt(aod_time_lbl,  "%02d:%02d", hh, mm);
    if (desktop_status_time_lbl) lv_label_set_text_fmt(desktop_status_time_lbl, "%02d:%02d", hh, mm);
    if (lock_status_time_lbl)    lv_label_set_text_fmt(lock_status_time_lbl,    "%02d:%02d", hh, mm);
    if (quick_panel_time_lbl && lv_obj_is_valid(quick_panel_time_lbl)) {
        lv_label_set_text_fmt(quick_panel_time_lbl, "%02d:%02d", hh, mm);
    }
    if (quick_panel_date_lbl && lv_obj_is_valid(quick_panel_date_lbl)) {
        lv_label_set_text_fmt(quick_panel_date_lbl, "%02d.%02d.%04d", dd, mo, yy);
    }
}

void setup() {
    Serial.begin(115200);
    randomSeed(esp_random());

    prefs.begin("orbital_cfg", false);
    sound_enabled      = prefs.getBool("snd_on", true);
    sound_volume       = constrain(prefs.getInt("snd_vol", 80), 0, 100);
    speaker_silence();
    current_brightness = prefs.getInt("bright", 200);
    current_theme      = prefs.getInt("theme", 0);
    light_ui_mode      = prefs.getBool("light_ui", false);
    icon_style_mode    = prefs.getInt("icon_mode", 0);
    current_lang       = prefs.getInt("lang", LANG_EN);
    if (current_lang < 0 || current_lang > 3) current_lang = LANG_EN;
    weather_auto_mode  = prefs.getBool("w_auto", true);
    weather_city_idx   = constrain(prefs.getInt("w_city", 0), 0, WEATHER_CITY_COUNT - 1);
    load_photo_save_pref();
    wifi_enabled       = prefs.getBool("wifi_on", true);
    saved_ssid         = prefs.getString("ssid", "");
    saved_pass         = prefs.getString("pass", "");
    load_saved_wifi_nvs();
    phone_pin_enabled    = prefs.getBool("pin_on", false);
    phone_pin_code       = prefs.getString("pin_code", "");
    sec_lock_type        = prefs.getInt("sec_type", 0);
    if (sec_lock_type < 0 || sec_lock_type > 2) sec_lock_type = 0;
    sec_cooldown_enabled = prefs.getBool("sec_cd", true);
    sec_wipe_10_enabled  = prefs.getBool("sec_wipe10", false);
    pin_total_fails      = prefs.getInt("pin_fails", 0);
    if (pin_total_fails < 0 || pin_total_fails >= 10) pin_total_fails = 0;
    sec_hide_sms_lock    = prefs.getBool("sec_hsms", false);
    sec_applock_enabled  = prefs.getBool("sec_app", false);
    sec_gemini_lock      = prefs.getBool("sec_gem", false);
    dnd_enabled          = prefs.getBool("dnd", false);
    lymo_muted           = prefs.getBool("lymo_mute", false);
    guest_pin_code       = prefs.getString("g_pin", "");
    gallery_pin_code     = prefs.getString("gal_pin", "");
    alarm_enabled      = prefs.getBool("al_on", false);
    alarm_hour         = prefs.getInt("al_h", 7);
    alarm_min          = prefs.getInt("al_m", 30);
    aod_auto_enabled   = prefs.getBool("aod_auto", false);
    aod_idle_sec       = prefs.getInt("aod_sec", 30);
    snake_best_score   = prefs.getInt("snk_best", 0);
    g2048_best         = prefs.getInt("g2048_b", 0);
    flappy_best        = prefs.getInt("flp_best", 0);
    brk_best           = prefs.getInt("brk_best", 0);
    games_pack_load_nvs();
    battery_init();
    last_activity_ms   = millis();

    apply_preset_weather(weather_city_idx);
    load_idea_notes_nvs();

    bool has_manual_dt = prefs.getBool("dt_manual", false);
    if (has_manual_dt) {
        dt_year  = prefs.getInt("dt_y", 2026);
        dt_month = prefs.getInt("dt_m", 11);
        dt_day   = prefs.getInt("dt_d", 22);
        dt_hour  = prefs.getInt("dt_h", 21);
        dt_min   = prefs.getInt("dt_min", 36);
        apply_manual_datetime(dt_year, dt_month, dt_day, dt_hour, dt_min);
    }

    cal_year    = dt_year;
    cal_month   = dt_month;
    cal_sel_day = dt_day;
    load_cal_day_desc();

    int wl = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
    push_lymo_incoming(LYMO_WELCOME_MSG[wl]);
    next_lymo_msg_ms = millis() + (unsigned long)random(240000, 480000);

    pinMode(0, INPUT_PULLUP);
    int saved_prof = prefs.getInt("cyd_prof_v2", -1);
    if (saved_prof < 0 || saved_prof >= 5) {
        // Первый запуск: читаем аппаратный ID контроллера экрана (0x04 RDDID)
        configure_cyd_panel_hw(0);
        tft.init();
        uint32_t pid = tft.panel()->readCommand(0x04, 0, 3);
        bool is_st7789 = (((pid >> 16) & 0xFF) == 0x85) || (((pid >> 8) & 0xFF) == 0x85) || ((pid & 0xFF) == 0x85);
        saved_prof = is_st7789 ? 1 : 0;
        prefs.putInt("cyd_prof_v2", saved_prof);
        Serial.printf("[CYD] Auto-detected Panel ID=0x%06lX -> profile %d (%s)\n",
                      (unsigned long)pid, saved_prof, cyd_profile_name(saved_prof));
        if (is_st7789) {
            configure_cyd_panel_hw(saved_prof);
            tft.init();
        }
    } else {
        configure_cyd_panel_hw(saved_prof);
        tft.init();
    }
    tft.initDMA();
    tft.setRotation((cyd_disp_profile >= 1) ? 0 : 2);
    tft.setBrightness(current_brightness);

    lv_init();
    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, screenWidth * 18);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    build_boot_screen();
    lv_scr_load(boot_screen);
    update_boot_progress(15, "Initializing display...", 120);

    update_boot_progress(40, "Loading desktop & themes...", 140);
    build_desktop_shell();

    update_boot_progress(65, "Building lock, AOD & torch...", 140);
    build_lock_screen();
    build_aod_screen();
    build_torch_screen();

    update_boot_progress(80, "Mounting storage & gallery...", 140);
    init_internal_storage();
    mount_sd_card();
    ensure_test_gallery_image();

    WiFi.persistent(false);
    if (wifi_enabled) {
        WiFi.mode(WIFI_STA);
        WiFi.setTxPower(WIFI_POWER_15dBm);
        WiFi.setSleep(false);
        WiFi.setAutoReconnect(true);
        if (saved_ssid.length() > 0) {
            update_boot_progress(92, "Connecting Wi-Fi...", 150);
            WiFi.begin(saved_ssid.c_str(), saved_pass.c_str());
        }
    } else {
        WiFi.mode(WIFI_OFF);
    }

    update_boot_progress(100, "OrbitalOS 2.0 Ready", 160);
    sync_clock_labels();
    update_wifi_status_icons();
    battery_sync_ui();

    lv_scr_load(lock_screen);
    lv_obj_del(boot_screen);
    boot_screen = NULL;
    if (sound_enabled && !dnd_enabled) speaker_play_chime(false);
}

unsigned long last_tick = 0;
unsigned long last_sw_tick = 0;
unsigned long last_wifi_retry = 0;

void check_auto_aod() {
    if (is_aod || is_torch) return;
    unsigned long idle_limit_ms = power_save ? 30000UL : (aod_auto_enabled ? ((unsigned long)aod_idle_sec * 1000UL) : 0UL);
    if (idle_limit_ms > 0 && (millis() - last_activity_ms >= idle_limit_ms)) {
        enter_aod();
    }
}

void loop() {
    lv_timer_handler();
    check_auto_aod();

    if (wifi_enabled && !ntp_synced && WiFi.status() == WL_CONNECTED) {
        configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");
        ntp_synced = true;
        time_synced = true;
        if (weather_auto_mode && !weather_fetched_once) {
            fetch_wifi_location_weather();
        }
    }

    if (wifi_enabled && saved_ssid.length() > 0 && WiFi.status() != WL_CONNECTED) {
        if (millis() - last_wifi_retry >= 15000) {
            last_wifi_retry = millis();
            WiFi.begin(saved_ssid.c_str(), saved_pass.c_str());
        }
    }

    if (millis() >= next_lymo_msg_ms) {
        next_lymo_msg_ms = millis() + (unsigned long)random(240000, 480000);
        int idx = random(0, 6);
        int ml = (current_lang >= 0 && current_lang < 4) ? current_lang : 0;
        String msg = String(lymo_random_pool[ml][idx]);
        push_lymo_incoming(msg);
        if (!dnd_enabled && !lymo_muted) {
            if (is_locked || is_aod) speaker_play_notif();
            else show_lymo_toast_banner(msg);
        }
    }

    if (sw_running && idea_main_tab == 2 && idea_clock_sub == 2 && clock_display_lbl && millis() - last_sw_tick >= 100) {
        last_sw_tick = millis();
        unsigned long cur_ms = sw_elapsed_ms + (millis() - sw_start_ms);
        unsigned long tot_s = cur_ms / 1000;
        lv_label_set_text_fmt(clock_display_lbl, "%02lu:%02lu.%lu", tot_s / 60, tot_s % 60, (cur_ms % 1000) / 100);
    }

    if (millis() - last_tick >= 1000) {
        last_tick = millis();
        static wl_status_t prev_wl = WL_IDLE_STATUS;
        static bool prev_light_ui = false;
        wl_status_t cur_wl = WiFi.status();
        sync_clock_labels();
        battery_update_tick();
        if (cur_wl != prev_wl || light_ui_mode != prev_light_ui) {
            prev_wl = cur_wl;
            prev_light_ui = light_ui_mode;
            update_wifi_status_icons();
        }

        if (timer_running) {
            if (timer_rem_sec > 0) {
                timer_rem_sec--;
                if (idea_main_tab == 2 && idea_clock_sub == 1 && clock_display_lbl) {
                    lv_label_set_text_fmt(clock_display_lbl, "%02d:%02d", timer_rem_sec / 60, timer_rem_sec % 60);
                }
            }
            if (timer_rem_sec == 0) {
                timer_running = false;
                timer_ringing = true;
                alarm_last_ring_ms = millis();
                show_alert_popup("Timer Done!", "00:00");
                speaker_play_timer_beep_force();
            }
        }

        if (alarm_enabled && !alarm_ringing) {
            struct tm ti;
            if (getLocalTime(&ti, 5) && ti.tm_hour == alarm_hour && ti.tm_min == alarm_min) {
                if (alarm_last_triggered_min != ti.tm_min) {
                    alarm_last_triggered_min = ti.tm_min;
                    alarm_ringing = true;
                    alarm_last_ring_ms = millis();
                    char buf[16];
                    snprintf(buf, sizeof(buf), "%02d:%02d", alarm_hour, alarm_min);
                    show_alert_popup("ALARM!", buf);
                    speaker_play_alarm_force();
                }
            } else {
                alarm_last_triggered_min = -1;
            }
        }
    }

    if (timer_ringing && (millis() - alarm_last_ring_ms >= 380UL)) {
        alarm_last_ring_ms = millis();
        speaker_play_timer_beep_force();
    } else if (alarm_ringing && (millis() - alarm_last_ring_ms >= 3000UL)) {
        alarm_last_ring_ms = millis();
        speaker_play_alarm_force();
    }

    telegram_loop_tick();

    // Аварийное переключение драйвера экрана CYD (ILI9341 <-> ST7789): удержание кнопки BOOT (GPIO 0) 1.5 сек
    static unsigned long boot_btn_down_ms = 0;
    static bool boot_btn_handled = false;
    if (digitalRead(0) == LOW) {
        if (boot_btn_down_ms == 0) boot_btn_down_ms = millis();
        else if (!boot_btn_handled && millis() - boot_btn_down_ms >= 1500UL) {
            boot_btn_handled = true;
            switch_cyd_profile_and_reboot((cyd_disp_profile + 1) % 5);
        }
    } else {
        boot_btn_down_ms = 0;
        boot_btn_handled = false;
    }

    if (ota_server) {
        ota_server->handleClient();
    }
    if (ota_reboot_pending && millis() >= ota_reboot_at_ms) {
        ota_reboot_pending = false;
        ota_stop_web_server();
        delay(100);
        ESP.restart();
    }

    if (Serial.available()) {
        String sline = Serial.readStringUntil('\n');
        sline.trim();
        if (sline.startsWith("GEMINI_KEY=")) {
            String k = sline.substring(11);
            k.trim();
            if (k.length() >= 10) {
                gemini_save_api_key(k);
                Serial.println("OK: Gemini API key saved to NVS!");
                show_alert_popup("Gemini AI", "API Key Saved!");
            }
        } else if (sline.startsWith("TG_TOKEN=")) {
            String t = sline.substring(9);
            t.trim();
            if (t.length() >= 30) {
                tg_save_bot_token(t);
                Serial.println("OK: Telegram Bot token saved to NVS!");
                show_alert_popup("Telegram", "Bot Token Saved!");
            }
        }
    }

    delay(1);
}
