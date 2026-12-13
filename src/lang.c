#include "lang.h"
#include "config.h"

static int g_active_lang = KG_LANG_EN;

static const WCHAR * const g_table[STR_COUNT][2] = {
    [STR_APP_TITLE]         = { L"KeyGlow",                                                                         L"KeyGlow" },
    [STR_LED_ON]            = { L"Işık: Açık",                                                                      L"Light: On" },
    [STR_LED_OFF]           = { L"Işık: Kapalı",                                                                    L"Light: Off" },
    [STR_BTN_TOGGLE]        = { L"Aç / Kapat",                                                                      L"Toggle" },
    [STR_BTN_SYNC]          = { L"Senkron",                                                                         L"Sync" },
    [STR_BTN_LANG]          = { L"TR / EN",                                                                         L"TR / EN" },
    [STR_BTN_ABOUT]         = { L"i",                                                                               L"i" },
    [STR_BTN_ADV_SHOW]      = { L"Gelişmiş >>",                                                                     L"Advanced >>" },
    [STR_BTN_ADV_HIDE]      = { L"Basit <<",                                                                        L"Simple <<" },

    [STR_GRP_MODE]          = { L"Çalışma Modu",                                                                    L"Operating Mode" },
    [STR_MODE_MANUAL]       = { L"Manuel",                                                                          L"Manual" },
    [STR_MODE_SMART]        = { L"Akıllı Uyku",                                                                     L"Smart Idle" },
    [STR_MODE_AUDIO]        = { L"Ses Ritmi (WASAPI)",                                                              L"Audio Beat (WASAPI)" },
    [STR_MODE_TYPING]       = { L"Tuş Tepkisi",                                                                     L"Reactive Typing" },
    [STR_MODE_PATTERN]      = { L"Özel Patern",                                                                     L"Custom Pattern" },

    [STR_GRP_SIMPLE]        = { L"Akıllı Uyku ve Zamanlayıcı",                                                      L"Smart Idle & Schedule" },
    [STR_LBL_IDLE_TIMEOUT]  = { L"Boşta kalma süresi:",                                                             L"Idle timeout:" },
    [STR_UNIT_SEC]          = { L"sn",                                                                              L"sec" },
    [STR_UNIT_MIN]          = { L"dk",                                                                              L"min" },
    [STR_CHK_SCHEDULE]      = { L"Saat aralığı:",                                                                   L"Active hours:" },
    [STR_GRP_SYSTEM]        = { L"Sistem",                                                                          L"System" },
    [STR_CHK_STARTUP]       = { L"Windows ile başlat (gizli)",                                                      L"Start with Windows (minimized)" },
    [STR_CHK_TRAY]          = { L"Kapatınca sistem tepsisine küçült",                                               L"Minimize to tray on close" },

    [STR_TAB_PROTECT]       = { L"Koruma",                                                                          L"Protection" },
    [STR_TAB_EFFECTS]       = { L"Efektler",                                                                        L"Effects" },
    [STR_TAB_SYSTEM]        = { L"Sistem ve Test",                                                                  L"System & Test" },

    [STR_LBL_EXCLUDE]       = { L"İstisna uygulamalar (; ile ayır):",                                               L"Excluded apps (semicolon-separated):" },
    [STR_CHK_FULLSCREEN]    = { L"Tam ekranda ışığı kapat (Manuel hariç)",                                          L"Turn off in fullscreen (except Manual)" },
    [STR_CHK_WAKE_MOUSE]    = { L"Fare hareketiyle ışığı uyandır",                                                  L"Wake light on mouse movement" },
    [STR_STATUS_ACTIVE]     = { L"Durum: Aktif",                                                                    L"Status: Active" },
    [STR_STATUS_PAUSED_APP] = { L"Duraklatıldı: İstisna uygulama",                                                  L"Paused: Excluded app" },
    [STR_STATUS_PAUSED_FS]  = { L"Duraklatıldı: Tam ekran",                                                         L"Paused: Fullscreen" },
    [STR_STATUS_PAUSED_SCH] = { L"Duraklatıldı: Saat aralığı dışı",                                                 L"Paused: Outside schedule" },

    [STR_LBL_AUDIO_SENS]    = { L"Ses hassasiyeti:",                                                                L"Audio sensitivity:" },
    [STR_LBL_AUDIO_GATE]    = { L"Gürültü kapısı:",                                                                 L"Noise gate:" },
    [STR_LBL_AUDIO_HOLD]    = { L"Tutma süresi (ms):",                                                              L"Hold time (ms):" },
    [STR_LBL_AUDIO_XP]      = { L"Ses Ritmi Windows Vista ve üstünü gerektirir.",                                   L"Audio Beat requires Windows Vista or newer." },
    [STR_CHK_TYPING_INV]    = { L"Ters tuş tepkisi (basınca söndür)",                                               L"Inverted typing (blink off on keypress)" },
    [STR_LBL_TYPING_PULSE]  = { L"Tuş darbe süresi (ms):",                                                          L"Key pulse (ms):" },
    [STR_LBL_PATTERN_FREQ]  = { L"Patern frekansı (Hz):",                                                           L"Pattern frequency (Hz):" },
    [STR_LBL_PATTERN_DUTY]  = { L"Görev döngüsü (%):",                                                              L"Duty cycle (%):" },

    [STR_CHK_CPU_ALERT]     = { L"CPU yük ikazı",                                                                   L"CPU load alert" },
    [STR_LBL_CPU_THRESH]    = { L"Eşik (%):",                                                                       L"Threshold (%):" },
    [STR_LBL_CPU_HOLD]      = { L"Süre (sn):",                                                                      L"Duration (sec):" },
    [STR_LBL_TIMER]         = { L"Odak sayacı (dk):",                                                               L"Focus timer (min):" },
    [STR_BTN_TIMER_START]   = { L"Başlat",                                                                          L"Start" },
    [STR_BTN_TIMER_STOP]    = { L"Durdur",                                                                          L"Stop" },
    [STR_BTN_HW_TEST]       = { L"Donanım Testi",                                                                   L"Hardware Test" },
    [STR_BTN_RESET]         = { L"Varsayılana Sıfırla",                                                             L"Reset Defaults" },
    [STR_MSG_RESET_CONFIRM] = { L"Tüm ayarlar varsayılan değerlere sıfırlansın mı?",                                L"Reset all settings to defaults?" },
    [STR_MSG_HW_TEST_INFO]  = { L"Klavye ışığı 3 kez yanıp sönecektir. Işık tepki veriyorsa donanımınız uyumludur.", L"The backlight will blink 3 times. If it responds, your hardware is compatible." },

    [STR_TRAY_SHOW]         = { L"Göster",                                                                          L"Show" },
    [STR_TRAY_TOGGLE]       = { L"Işığı Aç / Kapat",                                                                L"Toggle Light" },
    [STR_TRAY_MODES]        = { L"Çalışma Modu",                                                                    L"Mode" },
    [STR_TRAY_EXIT]         = { L"Çıkış",                                                                           L"Exit" },
    [STR_TRAY_TIP_ON]       = { L"KeyGlow - Işık Açık",                                                             L"KeyGlow - Light On" },
    [STR_TRAY_TIP_OFF]      = { L"KeyGlow - Işık Kapalı",                                                           L"KeyGlow - Light Off" },

    [STR_ABOUT_TITLE]       = { L"KeyGlow Hakkında",                                                                L"About KeyGlow" },
    [STR_ABOUT_BODY]        = {
        L"KeyGlow v1.0.0\nEvrensel Klavye Arka Aydınlatma Kontrolcüsü\n\nGeliştirici: Ahmet Gökay ÖKTEM\nLisans: Ücretsiz Yazılım (Freeware)\nUyumluluk: Windows XP - Windows 11 (x86)",
        L"KeyGlow v1.0.0\nUniversal Keyboard Backlight Controller\n\nDeveloper: Ahmet Gökay ÖKTEM\nLicense: Freeware\nCompatibility: Windows XP - Windows 11 (x86)"
    }
};

static int detect_system_lang(void) {
    LANGID lid = GetUserDefaultUILanguage();
    return (PRIMARYLANGID(lid) == LANG_TURKISH) ? KG_LANG_TR : KG_LANG_EN;
}

void lang_init(int configured_lang) {
    lang_set(configured_lang);
}

void lang_set(int lang) {
    if (lang == KG_LANG_TR) {
        g_active_lang = KG_LANG_TR;
    } else if (lang == KG_LANG_EN) {
        g_active_lang = KG_LANG_EN;
    } else {
        g_active_lang = detect_system_lang();
    }
}

int lang_get(void) {
    return g_active_lang;
}

int lang_toggle(void) {
    g_active_lang = (g_active_lang == KG_LANG_TR) ? KG_LANG_EN : KG_LANG_TR;
    return g_active_lang;
}

const WCHAR *lang_str(LangStrId id) {
    unsigned int idx = (unsigned int)id;
    int col = (g_active_lang == KG_LANG_TR) ? 0 : 1;

    if (idx >= (unsigned int)STR_COUNT) {
        return L"";
    }
    return g_table[idx][col];
}