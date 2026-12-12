# DMT-99 açık kaynaklı yazılım: tasarım ve yol haritası (taslak)

Durum: onaylandı (12 Aralık 2026). Ana ekran A (Sade), grafik ekranı C (Laboratuvar).

## Amaç
FNIRSI DMT-99'un donanımını koruyup arayüzünü sıfırdan, sade ve profesyonel bir yazılımla değiştirmek.
Lisans GPLv3. FNIRSI'nin kodu, görselleri ve bin dosyaları depoya girmez.

## İlk sürümde olacaklar
- Analog barlar yok; titremeyen, eşit genişlikte rakamlar
- Temalar: Lacivert (varsayılan), Kağıt, Turuncu, Yeşil
- Türkçe ve İngilizce
- Açılışta son kullanılan ölçüm modu
- Diyot modunda kısa devre için iki hızlı bip
- Şarjda ölçüm yerine uyarı ekranı
- Ayarlarda bip sesini aç/kapat
- Açılış ekranı: varsayılanı yarı kurt yarı geyik logo, arkasında dalga, altında Göktürk harfleriyle "Türk" (𐱅𐰇𐰼𐰜); `tools/logo.py` ile çizilir, en çok 1 sn sürer, tuşla geçilir. Ayarlardan Göktürk / Dalga / Özel seçilir. Özel: güncelleme modundaki USB diske sürüklenen `LOGO.jpg` (320x240); dosya yoksa veya bozuksa Göktürk gösterilir (Aşama 5)
- Canlı uç (Live) ekranı: yalnızca V girişinin kullanıldığını gösteren şekil, ortada kablo; algılamazsa "gerilim yok" demez
- Ayarlardan seçilen iki yazı tipi: walcf (yumuşak) ve daecer (Orhun yazısı esinli); ikisi de `tools/fonts.py` ile sıfırdan çizildi

## İlk sürümde olmayacaklar
- Bilgisayara canlı veri aktarımı
- Kalibrasyonu değiştirmek
- Oyun / NES (son aşama)

## Yaklaşımlar
1. JPG'leri değiştirmek: kolay, ama davranış sorunlarını çözmez.
2. Orijinal bin'i yamamak: hızlı, ama kırılgan ve açık kaynak olarak paylaşılamaz.
3. **Seçilen:** güncelleme modunu koruyup uygulamayı sıfırdan yazmak.

## Bilinenler
"Koddan" = V2.4 dosyasından okundu, donanımda denenmedi.

| Konu | Bilgi | Güven |
|---|---|---|
| İşlemci | WCH CH32V303RCT6, 8 MHz kristal, 144 MHz | POTAT-99 fotoğrafı |
| RAM | Yazılımımız 32 KB ile sınırlı tutulur; fazlasının varlığı doğrulanmadı | Karar |
| Uygulama adresi | 0x6400; ilk 25 KB güncelleme modu | Koddan |
| Ekran | 320x240 yatay, ST7789 benzeri, 16 bit paralel (veri: GPIOB) | Koddan |
| Ölçüm hattı | USART1 PA9/PA10, 9600 baud; 12 bayt gelen (arabellek 13), 10 bayt giden (`AA 55 05 ...`) | Koddan |
| Gelen paket | `5A A5` ile başlar, rakamlar LCD segment kodu; tablo POTAT-99 belgelerinde | Koddan + POTAT-99 kayıtları |
| Debug | PA2, 115200 baud, yalnızca gönderim | Koddan |
| Ayarlar | Dahili flash, 0x08040000 civarı | Koddan |
| Güç tutma | PC1 çıkış: açılışta 1 yapılır; kapanırken 0 yapılıp beklenir | Koddan, güçlü |
| Bip sesi | PA1, TIM2 kanal 2, PWM: frekans ayarlanabilir | Koddan, güçlü |
| Pil gerilimi | PC0, ADC kanal 10, yarıya bölünmüş, 3,3 V referans | Koddan, güçlü |
| Ekran parlaklığı | PC6, TIM8 kanal 1, PWM | Koddan; görevi tahmin |
| Tuşlar | PC8 AUTO/MENU, PC9 V/Ω/kapasite, PC10 NCV/LIVE, PC11 HOLD/REL, PC12 mA/A, PC2 POWER; iç pull-up, basınca 0 | Cihazda doğrulandı |
| PC2 | Pull-up'lı giriş, EXTI2 kesmesi | Görevi bilinmiyor |
| Şarj/USB algılama | PA8 giriş; 1 = kablo takılı | Cihazda doğrulandı |
| Ekran sıfırlama | PC3 | Koddan; görevi tahmin |
| Harici flash (USB disk) | Winbond W25Q64 (8 MB), SPI1, seçme bacağı PA4 | POTAT-99 fotoğrafı |

Bacak tablosu `tools/pinmap.py` ile çıkarıldı; V2.2 ve V2.4 aynı bacakları kullanıyor. Bağımsız bir çalışma olan [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) da aynı bacakları buldu.

### POTAT-99 çalışmasından
- Aynı cihazda özel yazılım çalıştırılmış; cihaz fotoğrafları var. Yani USB'den yükleme yolu özel yazılımı kabul ediyor.
- Üretici ve POTAT-99 yükleme için Windows 10/11 istiyor. Linux'tan kopyalanan dosya diskten birebir geri okundu; bu yolla yüklenen yazılım cihazda açıldı.
- Güncelleme modu: alet kapalıyken POWER + MENU (POTAT-99 belgesi).
- Linux'ta sıra: diski salt okunur bağla ve tamamının yedeğini al; sonra tek BIN'i kopyala, `sync` bitsin, diski ayır, en son kabloyu çek. Disk hiçbir zaman biçimlendirilmez, bölümlerine dokunulmaz. İlk deneme orijinal V2.4 ile yapılır.
- Açılış bölümünün yedeği orada da yok: 0x6400 altına yazmama kuralı aynen geçerli.
- 25 gerçek ölçüm hattı kaydı var; `meter/packet.c` bunlarla sınanıyor (`tests/test_packet.c`).
- Lisansı MIT; alınan veri veya kod kaynak ve lisans notuyla kullanılır. `reconstructed/` FNIRSI yazılımından türetildiği için oradan kod alınmaz.
- WCH SDK'sının lisansı GPL ile çakışabilir: yazmaç tanımlarını kendimiz yazarız.

## Aşamalar
### 0. Arayüz seçimi
Bitti sayılır: yerleşim ve temalar seçildi.

### 1. Donanım haritası ve yedek
- Cihazın USB diskindeki dosyaları yedekle, orijinal V2.4'ü yeniden yükleyerek geri dönüşü dene.
- Cihaz açılmayacak: bacaklar orijinal yazılımdan çıkarılır, kalan belirsizlikler cihazda çalışan küçük bir sınama ekranıyla çözülür.
- Cihaz açılmadığı için programlayıcıyla kurtarma yok. Geri dönüş (orijinal V2.4'ü USB'den yükleme) denenmeden kendi yazılımımız yüklenmez.
- Güncelleme modunun dosyayı nasıl kabul ettiğini (ad, boyut, kontrol) anla.

Bitti sayılır: pin tablosu tamam ve geri dönüş orijinal dosyayla denendi.

### 2. Bilgisayarda çalışan arayüz
Arayüz C ile, donanımdan ayrı yazılır. Aynı kod bilgisayarda PNG üretir; GitHub ekran görüntüleri buradan gelir.
Paket çözücü, elde edilen gerçek paketlerle test edilir.

### 3. Cihazda ilk deneme
Yalnızca ekran, tuşlar ve güç. Prob takılı değil.
Bitti sayılır: açılıyor, kapanıyor, güncelleme moduna ve orijinal V2.4'e dönülebiliyor.

### 4. Ölçüm
Paket çözme, tüm modlar, HOLD/REL, aşım (OL) ve bağlantı kopması.
Geçersiz veya geciken pakette eski değer gösterilmez, `----` gösterilir.

### 5. Davranışlar
Bilinen orijinal auto sorunları (kullanıcı, cihazda): 0.1 V'u 1.1 kΩ sanıyor; kondansatörü hiç algılamıyor; kapasite ölçerken ekran boş kalıyor.
Denenecek "akıllı auto": önce gerilim (DC, AC), yoksa direnç; direnç çıkınca kısa gerilim kontrolü; direnç sürekli artıp OL olursa kapasite. Mod geçiş süresi ölçülmeden karar verilmez. Çipin kendi auto modu yedek olarak kalır.
Auto mod korunur; açılışta son mod auto ise yine auto açılır.
Süreklilik/kısa devre: buzzer kararı paket gelince kesmede, ekrandan önce verilir; en az 60 ms bip, iki ayrı eşik; süreklilikte kesintisiz ses. Temas-ses gecikmesi osiloskopla orijinal V2.4'e karşı ölçülür, hedef < 100 ms.
Mod hafızası, çift bip, şarj ekranı, menü, Türkçe/İngilizce. Flash'a yalnızca ayar değişince yazılır.

### 6. Doğrulama ve 1.0
AC modlarında Türkçede "Etkin değer", İngilizcede "True RMS" yazar; sinüs dışı dalgayla (kare, üçgen) ikinci bir True RMS cihaza karşı doğrulanır.
Akım sınırlı kaynakla düşük gerilimden başlayarak her mod ikinci bir multimetreyle karşılaştırılır.
Sonra GitHub: iki dilli README, ekran görüntüleri, kurulum ve geri dönüş anlatımı.

### 7. Eğlence
NES öykünücüsü denemesi; müzik buzzer'dan. Buzzer tek sesliyse yalnızca ana melodi çalınır. ROM depoya girmez.
Gizli tuş kombinasyonuyla açılır (tuşlar Aşama 1'den sonra seçilir); oyun açıkken ölçüm durur. Öykünücü seçilirken lisansın GPLv3 ile uyumu ve RAM ihtiyacı kontrol edilir.

## Değişmez kurallar
- 0x6400 altına asla yazılmaz; flash'ı topluca silen veya okuma korumasını kaldıran işlem yapılmaz.
- Şarj ekranı probları elektriksel olarak ayırmaz; ekranda ve README'de yazılır.
- Yüksek gerilim uyarısı ve OL her temada görünür kalır.

Oyunlar ayrı bir yazılım dosyası olarak derlenir; ana yazılımla aynı anda sığmaz.

## Rust'a geçiş planı
Arayüz, paket çözücü ve testler C'de kalır ve Rust'tan çağrılır; önce yalnızca `hw/` katmanı taşınır. C sürümü, Rust sürümü alette onu geçene kadar silinmez.
1. Hat kayıtları alınır. Dil değişse de sorunların nedeni bu kayıtlarla bulunur.
2. Sınama ekranı Rust ile yazılır: açılış, güç tutma, ekran, tuşlar. Önyükleyicinin kesme içinden atlaması `riscv-rt` açılışında ayrıca ele alınır.
3. USART1 DMA ve boş hat kesmesiyle, ses kendi göreviyle çalışır. Ekran SPI değil 16 bit paraleldir; DMA'nın kazancı ölçülür.
4. Ses gecikmesi, kare süresi, RAM ve dosya boyutu C sürümüyle karşılaştırılır. Daha iyiyse geçilir.

Kararlı geçiş ölçütleri: RAM en çok 32 KB, dosya en çok 167 KB, 0x6400 altına yazılmaz.

### Ölçüm çipi
Çipin modeli kesin bilinmiyor. Kendi yazılımı, koruması ve fabrika kalibrasyonu olabilir; silinirse ölçüm doğruluğu geri gelmeyebilir. Bu yüzden önce yalnızca dinlenir. Üzerine yazma ancak yedek bir kartta denenir.

## Güç tasarrufu (cihaz aşamasında, ölçerek)
- Ekran yalnızca içerik değişince çizilir; sabit kare hızı yok.
- İş yokken işlemci uyur (WFI), kesmeyle uyanır.
- Bir süre tuşa basılmaz ve değer değişmezse parlaklık kısılır. Canlı uç, gerilim ve kısa devre uyarısında kısılmaz.
- Saat 144 MHz'ten düşürülür (ör. 72 MHz). Seri hat, PWM ve zamanlayıcı bölücüleri yeniden hesaplanır. Hız aşırtma yalnızca gelişmiş modda.
- Kazanç, USB'ye bağlı değilken pil ömrüyle veya akım ölçülerek karşılaştırılır.

## Gelişmiş mod (NES aşamasında)
- Ayarlarda ayrı bölüm, varsayılan kapalı. İlk açılışta sorumluluk reddi gösterilir, kullanıcı onaylamadan açılmaz.
- İşlemci hızı: tasarruf, normal (144 MHz) ve hız aşırtma. Hız aşırtma değerleri cihazda denenerek belirlenir.
- Hız aşırtma yalnızca oyunda çalışır; ölçüme dönünce normal hıza geçilir.
- Hız aşırtma kaydedilmez: cihaz her açılışta normal hızla başlar. Donarsa bekçi zamanlayıcı yeniden başlatır.
- Sorumluluk reddi güvenlik kurallarını kaldırmaz: şarjda ölçüm yok, uyarılar kapatılamaz.
