# Open-DMT99 — Ana Geliştirme Planı (`plan.md`)

Bu doküman, **FNIRSI DMT-99** (CH32V303RCT6) için OpenOSC kalitesinde, tamamen açık kaynak, yüksek doğruluklu dijital multimetre yazılımı, **ESP32-C3 SuperMini** kablosuz modülü ve açık kaynak **Android** uygulaması geliştirme yol haritasını içerir.

> **Mimari Dil Kararı:**
> - **CH32V303RCT6 (DMT-99 Firmware & Bootloader):** Mevcut yüksek performanslı, 32 KB RAM'e uyumlu, ASan/UBSan testli **C** tabanı (`boot/`, `hw/`, `meter/`, `ui/`).
> - **ESP32-C3 SuperMini (Kablosuz Köprü & OTA):** **Rust** (`esp-hal` / `esp-idf-svc`).
> - **Android Uygulaması:** Açık kaynak mobil istemci (Wi-Fi / BLE).

---

## Faz 1 — Ölçüm Doğruluğu, Tersine Mühendislik & Süper Hızlı Süreklilik Modu (Tamamlandı ✓)

**Hedef:** ESP32-C3 donanımını bağlamadan önce, eldeki STM32 + lojik analizör düzeniyle ölçüm motorunun doğruluk, kararlılık ve tepki hızında stok firmware'i yakalayıp geçmesini sağlamak.

### 1.1 Stok Firmware Tersine Mühendislik (`yedek/`: V2.1, V2.2, V2.4)
- [x] `V2.1`, `V2.2` ve `V2.4` ikili dosyaları karşılaştırmalı incelendi:
  - Tüm ASIC TX komutları (`0x01..0x16`) doğrulandı; ayrı süreklilik-only ASIC komutu olmadığı, en hızlı donanım yolunun tek-kademeli `0x0E` olduğu kanıtlandı.
  - RX paketlerinde stok V2.4'ün checksum kullanmadığı ve **TEMP / mA AC-DC** modlarında boş haneyi (`17`) `'0'` saydığı tespit edilip `meter/packet.c`'ye işlendi.
  - `meter/smart.c`'nin `Makefile` / `hw/main.c`'ye bağlanmadığı yakalanıp bağlandı; tek prob 50 Hz `<= 5 V AC` kuplaj gürültüsü elendi ve prob bırakılınca boşta (`----`) durumuna dönüş eklendi.

### 1.2 Harici & Ultra-Hızlı Süreklilik (Continuity) Modu
- [x] **Ayrı Süreklilik Modu (`Süreklilik` / `Sür.`):** Diyot'un hemen altına bağımsız mod olarak eklendi (`0x0E` tek-kademeli ASIC donanım karşılaştırıcısı + ekranda `KISA DEVRE` uyarısı).
- [x] **UART RX Gecikme Optimizasyonu:** `0x5A 0xA5` paketleri 12. baytta IDLE beklemeden anında yayınlanıyor; cihazda donanımsal analog sınıra ulaşıldı.

### 1.3 Ölçüm Motoru İyileştirmeleri & Simülasyon Doğrulaması
- [x] `meter/packet.c`, `meter/smart.c`, `hw/uart.c`, `ui/ui_state.c` güncellendi ve 27/27 ASan/UBSan regresyon testi geçti.
- [x] Gerçek cihazda DC/AC (235 V), Direnç, Diyot, Kapasite, Süreklilik ve Otomatik mod doğrulandı.

---

## Faz 2 — OpenOSC Seviyesi Dijital Multimetre & Akıllı Ekran Optimizasyonu (Çekirdek Tamamlandı ✓)

**Hedef:** Analog kadran olmadan tamamen dijital, yüksek okunabilirlikli, özelleştirilebilir arayüz ve sıfır ölçüm ödünlü piksel/FPS optimizasyonu.

### 2.1 Piksel Bazlı & Adaptif Ekran Motoru
- [x] **Sadece Değişen Pikseller / Haneler (`20×24` px, 16 sütun):** `hw/main.c` içinde 4 kat daha ince dilim hashing'i ile yalnızca değişen hane/alan LCD'ye basılıyor.
- [x] **Adaptif FPS & Güç Yönetimi:** Sabit/boşta ölçümlerde 0 FPS (sıfır LCD trafiği), küçük LSB oynamalarında ~6.5 Hz yumuşatma, kritik olaylarda (`KISA DEVRE`, `HV!`, tuş, mod değişimi) 0 ms anlık yenileme.

### 2.2 OpenOSC Kalitesinde Dijital Multimetre Özellikleri
- [x] **REL (Bağıl Ölçüm):** `HOLD` uzun basma (`>= 500 ms`) ile sıfırlama / fark ölçümü.
- [x] **Yüksek Voltaj Uyarısı (`HV!`):** `>= 60 V DC` / `>= 30 V AC` iken uyarı rengi + `HV!` etiketi (gerçek donanımda doğrulandı).
- [x] **mAh / Yük Sayacı:** Akım modlarında zamana bağlı işaretli yük entegrasyonu (`Min / mAh / Maks`).
- [ ] **İleri Faz 2 (ESP32-C3 ile paralel):** Çoklu HOLD (Auto-HOLD / Peak-HOLD), `W25Q64` dahili CSV datalogger ve USB CDC / SCPI.

---

## Faz 3 — ESP32-C3 SuperMini Kablosuz Modül (Rust) & Kablosuz OTA (Aktif — Çift Yönlü OTA Çalışıyor ✓)

**Hedef:** Mevcut 4-pin RVSWD başlığı (`+3.3V`, `GND`, `PA14/SWCLK`, `PA13/SWDIO` ↔ ESP32-C3 `GPIO0`/`GPIO1`) üzerinden kablosuz canlı veri, ekran görüntüsü, uzaktan özelleştirme ve hem ESP32 hem DMT-99 için %100 kablosuz OTA güncellemesi.

### 3.1 Donanım & Protokol Katmanı (`CH32V303 ↔ ESP32-C3`)
- [x] **4-Pinli Başlık Bağlantısı:** `+3.3V`, `GND`, `PA14/PA13` ↔ `GPIO0`/`GPIO1` (57600 baud, CRC-16, sıfır paket kaybı — gerçek donanımda doğrulandı).
- [x] **Canlı Ölçüm Akışı (`GET /meter`):** 200 ms periyotlu CRC-16 telemetri çerçevesi (`st`, `mode`, `unit`, `decimals`, `value`, `flags`, `battery`).
- [x] **Ekran Görüntüsü (SS) Aktarımı (`GET /screenshot.bmp`):** DMT-99'un mevcut ekranını 0 B ek RAM ile bant-bant RLE sıkıştırıp ESP32-C3 RAM tamponundan kayıpsız `320×240` RGB565 BMP olarak indirme (gerçek donanımda piksel-piksel doğrulandı!).
- [ ] **Uzaktan Arayüz/Tema Özelleştirme:** Tema renkleri, düzen yerleşimi, eşikler ve ayarların telefon/web üzerinden anlık uygulanıp `store.c` ile kalıcı kaydedilmesi.
- [ ] **Datalogger Senkronizasyonu:** `W25Q64` üzerindeki kayıtlı CSV oturumlarını çekme.

### 3.2 Kablosuz Çift Yönlü OTA Güncelleme (`ESP32-C3` + `DMT-99`)
- [x] **ESP32-C3 Kablosuz Self-OTA (`POST /ota/esp32`):** Çift `app0`/`app1` slotlu, geri dönüş korumalı (`OtaImageState::Valid`), 8.5 dBm düşük güçte doğrulandı.
- [x] **DMT-99 Kablosuz RAM-OTA (`POST /ota/dmt99`):** ESP32 `spiffs` (0x290000) ön-bellekleme + CH32V303 `%100 RAM içi` `ota_run_ram()` 256 B sayfa CRC-16 yazıcı + `PC1` düşmeden doğrudan yeni uygulamaya geçiş (~39 sn, USB FAT16 `boot/` kalıcı kurtarma olarak dokunulmadı — gerçek donanımda doğrulandı!).
- [ ] **Final Sürüm (Unutma!):** **BLE GATT birincil bağlantı** + AP/BLE üzerinden Wi-Fi kurulumu (`.gitignore`'lu geçici `esp32/wifi.local` kaldırılacak), gömülü web arayüzü ve NTP zaman senkronizasyonu.

---

## Faz 4 — Profesyonel Açık Kaynak Android Uygulaması

**Hedef:** Masada veya sahada DMT-99'u profesyonel bir kablosuz enstrüman ekosistemine dönüştüren açık kaynak mobil uygulama.

- [ ] **Bağlantı:** BLE + Wi-Fi (otomatik mDNS keşfi) ile hızlı eşleşme.
- [ ] **Canlı Ekran & Grafik:** Yüksek kontrastlı dijital okuma, canlı zoom/pan trend grafiği, eşik alarmları.
- [ ] **Datalogger & Raporlama:** Canlı veya cihaz içi (`W25Q64`) kayıtları CSV/JSON olarak kaydetme ve paylaşma.
- [ ] **Ekran Görüntüsü (SS):** Tek dokunuşla DMT-99 ekranını PNG olarak yakalama ve galeriye/rapora aktarma.
- [ ] **Arayüz & Tema Özelleştirici:** Renk paleti, ekran bileşenleri, süreklilik/HV eşikleri ve tuş/mod tercihlerini telefondan düzenleyip cihaza gönderme.
- [ ] **OTA Güncelleme Merkezi:** GitHub Releases veya yerel `.bin` dosyasından tek tuşla DMT-99 ve ESP32-C3 güncelleme.
