[English](README.en.md) | [Türkçe](README.md)

<h1 align="center">Open-DMT99</h1>

<p align="center">
  FNIRSI DMT-99 multimetre için sıfırdan yazılan açık kaynaklı cihaz yazılımı, ESP32-C3 kablosuz modülü ve Android uygulaması.<br>
  Sade dijital arayüz · Türkçe ve İngilizce · BLE + Wi-Fi · USB-C disk ve önyükleyici · Retro Konsol
</p>

<p align="center">
  <img alt="Sürüm" src="https://img.shields.io/badge/s%C3%BCr%C3%BCm-0.10.0-1f6feb?style=flat-square">
  <img alt="Lisans" src="https://img.shields.io/badge/lisans-GPL--3.0--or--later-blue?style=flat-square">
  <img alt="Cihaz" src="https://img.shields.io/badge/cihaz-FNIRSI%20DMT--99-1f6feb?style=flat-square">
  <img alt="İşlemci" src="https://img.shields.io/badge/i%C5%9Flemci-CH32V303%20RISC--V-283272?style=flat-square&logo=riscv&logoColor=white">
  <img alt="Kablosuz" src="https://img.shields.io/badge/kablosuz-ESP32--C3%20Rust-dea584?style=flat-square">
  <img alt="Android" src="https://img.shields.io/badge/uygulama-Kotlin%20Compose-3ddc84?style=flat-square">
</p>

<p align="center">
  <img src="docs/img/acilis.gif" width="640" alt="Açılış animasyonu: dalganın önünde yarı kurt yarı geyik logo ve Göktürk harfleriyle Türk yazısı">
  <br><sub>Cihazdaki yazılımın öykünücüde kaydedilmiş açılışı. Logo, okunabilmesi için burada daha uzun bekler.</sub>
</p>

> **Sürüm 0.10.0:** Gerçek DMT-99 üzerinde kalıcı ayarlar, USB-C önyükleyici ve FAT16 disk, isteğe bağlı dahili ESP32-C3 (BLE + Wi-Fi) ve yerel Android uygulamasıyla çalışır. **Bu yazılım sertifikalı değildir — şebeke geriliminde güvenmeyin, "gerilim yok" göstermesine dayanarak bir iletkene dokunmayın.**

Belgeler: [Yol haritası](docs/yol-haritasi.md)

---

## Open-DMT99 nedir?

DMT-99'un donanımı sağlam (CH32V303RCT6 RISC-V 144 MHz, 320×240 paralel LCD, 8 MiB SPI NOR Flash), arayüzü ise karmaşık. Open-DMT99 donanımı koruyup cihazı sakin, okunaklı, tamamen dijital bir ölçü aleti arayüzüne kavuşturur; USB-C bellek, BLE/Wi-Fi telemetri, uzaktan kontrol ve multimetreden tamamen ayrı bir retro oyun konsolu ekler.

| Bileşen | Durum |
|---|---|
| DMT-99 Yazılımı (`v0.10.0`) | Tamam: ana ekran, grafik, mod listesi, canlı uç, şarj, ayarlar, sistem bilgisi, büyük ölçüm görünümü, Klasik / Material stil ve cihaz içi ekran görüntüsü galerisi (`27/27` ASan/UBSan testi). |
| Çizim Motoru | 32 KB RAM'e sığması için 24 satırlık bantlarla ve 20×24 tile fark takibiyle çizer. |
| Yazı Tipleri | `walcf` ve `daecer`, eşit genişlikli rakamlarla sıfırdan kodla çizildi. |
| Kalıcı Bellek | Ayarlar ve son mod dahili Flash'ta (`0x0803F000`); 48 adet `.BMP` ekran görüntüsü ve 8 adet `.NES` ROM yuvası karttaki 8 MiB `W25Q64` SPI Flash'ta saklanır. |
| USB-C Önyükleyici & Disk | `AUTO + POWER` ile `BOOT` FAT16 diski açılır (`.bin` sürükle-bırak ile 2 sn'de güncelleme); normal USB-C şarjda PC'de `OPEN-DMT99` FAT16 diski açılır. |
| ESP32-C3 Modülü (`v0.7.4`) | 4 pinli SWD başlığına takılan isteğe bağlı Rust (`no_std` / Embassy / `trouble-host`) modül: BLE GATT (`Open-DMT99`) + Wi-Fi birlikte çalışma, BLE üzerinden Wi-Fi kurulumu (Flash NVS), hızlı RLE ekran görüntüsü, kablosuz OTA / RVSWD yükleyici ve düşük gecikmeli oyun kumandası köprüsü. |
| Android Uygulaması (`android/`) | Yerel Kotlin + Jetpack Compose dijital ölçü aleti arayüzü (sıfır emoji, analog çubuk yok): BLE öncelikli canlı ölçüm, 0 ms sanal ekran + donanım RLE SS, CSV veri kaydedici, 11 ayarlı canlı uzaktan kontrol, BLE Wi-Fi kurulumu, OTA merkezi ve sanal + fiziksel Xbox/PS oyun kumandası köprüsü. Material You stili, rengini cihaz temasından alır (isteğe bağlı olarak duvar kağıdından, Android 12+). Konsol sekmesi alt çubuktan çıkıp **CİHAZ** sekmesine taşındı; fiziksel Bluetooth oyun kumandası Konsol açılmadan da çalışır. |

## Özellikler ve Tuş Kısayolları

| Kısayol / Mod | Açıklama |
|---|---|
| `POWER` | Normal multimetre açılışı: Otomatik, V DC/AC, mA/A DC/AC, Ω, Süreklilik, Diyot, Kapasite, Hz/Doluluk, °C, NCV, Canlı uç. |
| `HOLD` (kısa / uzun) | Kısa basış `Kapalı → HOLD → Oto-Tut (Auto-HOLD) → Kapalı` döngüsü; uzun basış `REL` (bağıl ölçüm) açar/kapatır. |
| `NCV` (uzun bas) | Ekrandaki 320×240 görüntüyü dahili 8 MiB Flash'a `.BMP` olarak kaydeder (beyaz çerçeve flaşı + onay bipi). |
| `AUTO` (uzun bas) | Ayarlar menüsünü açar (dil, renk kutulu 9 tema, stil (Klasik / Material), 2 yazı tipi, parlaklık, oto-kapanma, açılış modu, açılış ekranı, bip sesi, görünüm, direnç rengi (varsayılan kapalı), Wi-Fi, BLE, **Dosyalar** (içinde **SS** ekran görüntüleri ve **Oyunlar**), Sistem bilgisi). Ekran görüntüsü veya ROM silerken her zaman `EVET / HAYIR` sorulur (varsayılan `HAYIR`). |
| `AUTO` → Ayarlar → **Stil** | **Klasik** ya da **Material** stil. Stil, tema ile birlikte Android uygulamasıyla iki yönlü eşitlenir. |
| `AUTO` → Ayarlar → **Görünüm: Büyük** | Ölçüm rakamları ekranın tüm genişliğini kaplar; `HV!`, `HOLD` ve `REL` satırı her zaman görünür kalır. |
| `AUTO + POWER` | USB-C **`BOOT`** güncelleme diskini açar (`app.bin` kopyalayıp anında güncelleme). |
| `Ayarlar → Dosyalar → Oyunlar` | **Oyunlar** listesini açar (oyun sırasında ölçüm durur): yerleşik **VOLT-DOOM: HIGH VOLTAGE** (prosedürel 3D raycaster + 1-bit PWM sentezleyici), yerleşik ev yapımı **NES demosu** ve kendi **NES** ROM'ların (NROM / Mapper 0, ≤ 44 KB, 1-bit APU ses, Sprite-0 HUD bölmesi, kablosuz Android/Xbox/PS oyun kumandası desteği). |
| USB-C (açıkken tak) | Şarj ekranına geçer, ASIC NCV sesini susturur ve PC'de **`OPEN-DMT99`** FAT16 diskini açar (`SHOT_XXX.BMP` görüntüleme/silme veya kendi yasal/ev yapımı `.nes` ROM'larını sürükle-bırak). |

<p align="center">
  <img src="docs/img/ekranlar-tr.png" width="800" alt="Farklı temalarda ana ekran, grafik, ayarlar, canlı uç ve şarj ekranları">
</p>

Bu ekranları, bilgisayarda çalışan gerçek arayüz kodu çiziyor. [Bütün ekran görüntüleri](screenshots/).

## Yazı tipleri

`walcf` yumuşak hatlıdır. `daecer` ise Orhun yazıtlarındaki Göktürk harflerinden esinlenir. Rakamlar eşit genişliktedir, böylece değer değişirken yazı oynamaz.

<p align="center">
  <img src="docs/img/yazi-tipleri.png" width="640" alt="walcf ve daecer örnekleri">
</p>

## Donanım ve İsteğe Bağlı ESP32-C3 Bağlantısı

<p align="center">
  <img src="docs/img/kart-tr.jpg" width="800" alt="DMT-99 kartının gerçek fotoğrafı üzerinde etiketlenmiş parçalar: ana işlemci, ölçüm çipi, bellek, buzzer, sigortalar ve bağlantı uçları">
</p>

BLE/Wi-Fi için dahili bir **ESP32-C3 SuperMini** eklemek isterseniz DMT-99 üzerindeki 4 pinli SWD başlığına yalnızca 4 kablo bağlanır:

| DMT-99 SWD Pedi | CH32V303 Pini | ESP32-C3 SuperMini | Görevi |
|---|---|---|---|
| Kare ped (en alt) | `GND` | `GND` | Toprak |
| Ortadaki ped'ler (2 ve 3) | `PA13` / `PA14` | `GPIO0` / `GPIO1` | Veri: SWDIO / SWCLK. Bu ikisinin sırası doğrulanmadı; RVSWD yükleyici yönü otomatik algılar, telemetri gelmezse iki teli değiştirin. |
| En üst ped (4) | `3V3` | `3V3` | Besleme |

**Pad sırası (buzzer'ın yanındaki 4 pad, yukarıdan aşağıya):**

```
 [ SWD başlığı, 4 pad ]            ESP32-C3 SuperMini
  üst      pad 4  (3V3)   ───────── 3V3
           pad 3  (veri)  ───────── GPIO0 veya GPIO1
           pad 2  (veri)  ───────── GPIO1 veya GPIO0
  alt      pad 1  kare (GND) ────── GND
```

<p align="center"><img src="docs/img/esp32-c3-baglanti.webp" width="420" alt="Kasası açılmış DMT-99: siyah bantla yalıtılmış ESP32-C3 SuperMini, 4 kabloyla SWD pedlerine bağlı"><br><sub>ESP32-C3 SuperMini bağlanmış hali: modül siyah bantla yalıtılmış, 4 kablo buzzer yanındaki SWD pedlerine lehimli.</sub></p>

> Kare pad **GND**'dir. Güç vermeden önce `GND` ve `3V3`'ü multimetreyle doğrulayın; `3V3`/`GND` ters bağlanırsa ESP32-C3 yanar.

> Wi-Fi bilgilerini derleme sırasında koda yazmak **gerekmez**. ESP32-C3'ü yükleyip Android uygulamasından BLE ile (`Open-DMT99`, GATT servisi `d9900001-0000-1000-8000-00805f9b34fb`) bağlanın ve **CİHAZ** sekmesinden Wi-Fi SSID/şifresini ESP32 Flash'ına kaydedin.

## Mimari

| Yol | Görevi |
|---|---|
| `ui/` | Donanımdan bağımsız C11 arayüzü, temalar, yazı tipleri ve durum makinesi |
| `meter/` | Ölçüm çipi paket çözücüsü, akıllı otomatik mod ve hızlı süreklilik |
| `power/` | Pil gerilim eğrisi, otomatik karartma ve kapanma |
| `hw/` | CH32V303 açılış kodu, LCD/tuş/PWM/UART/ADC sürücüleri, `W25Q64` SPI Flash, USB FAT16 disk (`OPEN-DMT99`), cihaz içi SS galerisi ve Konsol, ESP32 bağlantısı |
| `boot/` | Bağımsız USB-C FAT16 MSC önyükleyici (`BOOT` diski) |
| `game/` | Prosedürel 3D raycaster (`voltdoom.c`) ve minimal NES emülatörü (`nes.c`, telifli ROM içermez) |
| `esp32/` | Rust (`no_std`) ESP32-C3 BLE GATT + Wi-Fi + RLE SS + OTA + RVSWD yükleyici + oyun kumandası köprüsü |
| `android/` | Yerel Kotlin / Jetpack Compose Android uygulaması |
| `host/` & `tests/` | PC öykünücüsü ve 27 ASan/UBSan birim testi |
| `tools/` & `assets/` | Yazı tipi, logo ve ekran görüntüsü üreticileri |

## Derleme

```sh
# 1. Birim testleri (27 test, ASan + UBSan)
make test

# 2. DMT-99 yazılımı ve önyükleyici (CROSS = rv32imac gcc öneki)
make app  CROSS=riscv32-esp-elf-    # -> build/app.bin
make boot CROSS=riscv32-esp-elf-    # -> build/boot.bin

# 3. İsteğe bağlı ESP32-C3 kablosuz modül (Rust riscv32imc)
cd esp32 && cargo build --release

# 4. Android uygulaması (Gradle 8.11.1 + JDK 17 + Android SDK; android/ içinde gradlew yok)
cd android && gradle assembleDebug
```

## Güvenlik

- **Sertifika / garanti yoktur:** Bu yazılım sertifikasızdır ve olduğu gibi sunulur. Yanlış veya gecikmeli bir ölçüm yaralanmaya ya da ölüme yol açabilir. Kalibre edilmiş bir referans multimetreyle doğrulanana kadar şebeke veya yüksek enerjili hatlarda "enerji yok" teyidi için kullanmayın.
- **USB-C takılıyken kesinlikle ölçüm yapmayın:** Cihaz PC'ye veya adaptöre bağlıyken (`OPEN-DMT99` diski, `BOOT` modu veya şarj ekranı) cihazın `COM`/GND hattı USB toprağına bağlıdır. Şarj ekranı probları **elektriksel olarak ayırmaz** — şebekeye veya izole olmayan devreye değdirmek bilgisayarınızı yakabilir veya elektrik çarpmasına yol açabilir.
- **Dahili ESP32-C3 modifikasyonu CAT derecesini düşürür:** Kasa içine eklenen ESP32-C3 SuperMini ve kabloları, yüksek gerilim giriş jakları ve sigortalarla aynı gövdededir. Kabloları yüksek gerilim bölgesinden uzak tutup iyice izole edin; modifiye edilmiş cihazı CAT II/III yüksek enerjili şebeke işleri için sertifikalı saymayın.
- **`REL` ve `HOLD` modları:** `REL` modunda yüksek gerilim varken ekranda `0.00 V` görünebilir (`HV!` uyarısı ham gerilime göre yine de yanar; `0.00 V` yazmasına güvenerek iletkene dokunmayın). `v0.8.4+` sürümünden itibaren `HOLD` veya `Oto-Tut` açıkken canlı girişte tehlikeli gerilim (`>= 30 V AC` veya `>= 60 V DC`) algılanırsa yazılım kilidi otomatik bırakır, ikaz sesi verir ve canlı `HV!` değerini gösterir.
- **Oyunlar ve `BOOT` (`AUTO + POWER`) modları:** Bu modlarda ölçüm ve `HV!` uyarıları tamamen kapalıdır — girmeden önce probları cihazdan mutlaka çıkarın.

## Kurulum, Riskler ve Sorumluluk Reddi

> [!WARNING]
> Bu yazılım **orijinal FNIRSI yazılımı değildir** ve önyükleyicisi de **orijinal değildir**. Kurulum fabrika yazılımını **ve** fabrika önyükleyicisini değiştirir, garantiyi bozar ve **hiçbir koruma garantisi vermez** (giriş koruması, güvenlik veya doğruluk garantisi yoktur). Tüm risk size aittir; yarım kalan veya başarısız bir yükleme cihazı açılmaz hale getirebilir.

- **Önce yedek alın.** Yüklemeden önce cihazın orijinal Flash'ını bir SWD programlayıcıyla (ör. WCH-LinkE) okuyup saklayın. Orijinal yazılım burada **dağıtılmaz**; bu yedek stok sürüme dönmenin tek yoludur.
- **Önyükleyici:** Open-DMT99 kendi USB-C `BOOT` önyükleyicisiyle gelir ve onu öneririz (`boot/`, `AUTO + POWER`); test edilen tek kurulum budur. Orijinal FNIRSI önyükleyicisiyle uyumluluk **test edilmedi** (yazarda orijinal önyükleyici yedeği yok), buna güvenmeyin.
- **Güvenlik cihazı değildir.** Giriş koruması donanımın kendisine aittir; bu yazılım koruma ekleyemez. Bkz. [Güvenlik](#güvenlik).
- **Oyunlar / NES:** ROM dağıtılmaz. Yalnızca ev yapımı veya yasal olarak sahip olduğunuz ROM'ları kullanın. NES, Nintendo'nun tescilli markasıdır; proje ile bağlantısı yoktur.

## Lisans

Open-DMT99, [GPL-3.0-or-later](LICENSE) ile lisanslanmıştır. Ölçüm paketi çözücüsü ve kaydedilmiş paketler [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) projesinden, [MIT lisansıyla](third_party/potat99/LICENSE) alınmıştır.

Bu proje FNIRSI ile bağlantılı değildir ve FNIRSI tarafından onaylanmamıştır. FNIRSI ve DMT-99 adları yalnızca uyumlu cihazı belirtir. Depoda **FNIRSI'ye ait kod, görsel, yazılım dosyası veya telifli NES ROM'u bulunmaz**. `game/nes.c` içindeki NES emülatörü, bu proje için herkese açık NESdev belgelerinden yararlanılarak bağımsız yazılmış minimal bir Mapper-0 uygulamasıdır; üçüncü taraf emülatör kaynak kodu kopyalanmamıştır.
