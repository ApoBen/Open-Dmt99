// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef LANG_H
#define LANG_H
enum { LANG_TR, LANG_EN, LANG_N };
// kimlik, Türkçe, İngilizce
#define STRINGS(X) \
    X(MODE_AUTO, "Otomatik ölçüm", "Auto measure") \
    X(MODE_VDC, "DC Gerilim", "DC Voltage") \
    X(MODE_VAC, "AC Gerilim", "AC Voltage") \
    X(MODE_ADC, "DC Akım", "DC Current") \
    X(MODE_AAC, "AC Akım", "AC Current") \
    X(MODE_RES, "Direnç", "Resistance") \
    X(MODE_CONT, "Süreklilik", "Continuity") \
    X(MODE_DIODE, "Diyot", "Diode") \
    X(MODE_CAP, "Kapasite", "Capacitance") \
    X(MODE_FREQ, "Frekans", "Frequency") \
    X(MODE_DUTY, "Doluluk oranı", "Duty cycle") \
    X(MODE_TEMP, "Sıcaklık", "Temperature") \
    X(MODE_NCV, "Temassız gerilim", "Non-contact voltage") \
    X(MODE_LIVE, "Canlı uç", "Live wire") \
    X(AUTORANGE, "Otomatik", "Auto") \
    X(MANUAL, "Elle", "Manual") \
    X(TRMS, "Etkin değer", "True RMS") \
    X(MEASURING, "Ölçülüyor", "Measuring") \
    X(LIVE_ON, "CANLI", "LIVE") \
    X(LIVE_OFF, "Algılanmadı", "Not detected") \
    X(OPEN_FW, "Açık kaynaklı yazılım", "Open source firmware") \
    X(HOLD, "Tutuluyor", "Hold") \
    X(AHOLD, "Oto-Tut", "Auto-Hold") \
    X(REL, "REL", "REL") \
    X(HV, "HV!", "HV!") \
    X(MAH, "mAh", "mAh") \
    X(MIN, "Min", "Min") \
    X(AVG, "Ort", "Avg") \
    X(MAX, "Maks", "Max") \
    X(LAST60, "Son 60 s", "Last 60 s") \
    X(SHORT, "KISA DEVRE", "SHORT CIRCUIT") \
    X(CHARGING, "Şarj oluyor", "Charging") \
    X(NO_MEASURE, "Ölçüm kapalı", "Measurement off") \
    X(UNPLUG, "Probları devreden ayırın", "Disconnect the probes") \
    X(SETTINGS, "Ayarlar", "Settings") \
    X(LANGUAGE, "Dil", "Language") \
    X(LANG_NAME, "Türkçe", "English") \
    X(THEME, "Tema", "Theme") \
    X(THEME_NAVY, "Lacivert", "Navy") \
    X(THEME_PAPER, "Kağıt", "Paper") \
    X(THEME_ORANGE, "Turuncu", "Orange") \
    X(THEME_GREEN, "Yeşil", "Green") \
    X(STYLE, "Stil", "Style") \
    X(STYLE_CLASSIC, "Klasik", "Classic") \
    X(STYLE_MATERIAL, "Material", "Material") \
    X(FONT, "Yazı tipi", "Font") \
    X(FONT_WALCF, "walcf", "walcf") \
    X(FONT_DAECER, "daecer", "daecer") \
    X(BRIGHTNESS, "Parlaklık", "Brightness") \
    X(AUTO_OFF, "Otomatik kapanma", "Auto power off") \
    X(MINUTES, "dk", "min") \
    X(START_MODE, "Açılış modu", "Start mode") \
    X(START_LAST, "Son kullanılan", "Last used") \
    X(START_AUTO, "Otomatik", "Auto") \
    X(SPLASH, "Açılış ekranı", "Boot screen") \
    X(SPLASH_GOKTURK, "Göktürk", "Göktürk") \
    X(SPLASH_WAVE, "Dalga", "Wave") \
    X(SPLASH_CUSTOM, "Özel (LOGO.jpg)", "Custom (LOGO.jpg)") \
    X(BUZZER, "Bip sesi", "Buzzer") \
    X(VIEW, "Modlar", "Views") \
    X(VIEW_MAIN, "Sade", "Simple") \
    X(VIEW_LIST, "Mod listeli", "Mode list") \
    X(VIEW_GRAPH, "Grafik", "Graph") \
    X(VIEW_BIG, "Büyük", "Large") \
    X(RES_CODE, "Direnç rengi", "Resistor code") \
    X(AHOLD_TIME, "Oto-Tut süresi", "Auto-hold time") \
    X(SEC, "sn", "s") \
    X(SL_VDC, "V DC", "V DC") \
    X(SL_VAC, "V AC", "V AC") \
    X(SL_RES, "Ω", "Ω") \
    X(SL_DIODE, "Diyot", "Diode") \
    X(SL_CONT, "Sür.", "Cont.") \
    X(SL_CAP, "Kap.", "Cap.") \
    X(SL_FREQ, "Hz", "Hz") \
    X(SL_ADC, "A DC", "A DC") \
    X(SL_AAC, "A AC", "A AC") \
    X(SL_NCV, "NCV", "NCV") \
    X(SL_LIVE, "Canlı", "Live") \
    X(SL_TEMP, "°C", "°C") \
    X(ON, "Açık", "On") \
    X(OFF, "Kapalı", "Off") \
    X(WIFI, "Wi-Fi", "Wi-Fi") \
    X(BLE, "BLE", "BLE") \
    X(GALLERY, "Dosyalar", "Files") \
    X(SS_TAG, "SS", "SS") \
    X(GAMES, "Oyunlar", "Games") \
    X(INFO, "Sistem bilgisi", "System info") \
    X(INFO_OPEN, "Aç >", "Open >") \
    X(INFO_BACK, "Geri dönmek için bir tuşa basın", "Press any key to return")
#define X(id, t, e) STR_##id,
enum { STRINGS(X) STR_N };
#undef X
const char *tr(int lang, int id);
#endif
