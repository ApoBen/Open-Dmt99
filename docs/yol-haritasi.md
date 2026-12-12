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
| İşlemci | RISC-V, muhtemelen WCH CH32V30x; yığın tepesi 0x20010000 (64 KB RAM) | Tahmin; çip yazısı okunacak |
| Uygulama adresi | 0x6400; ilk 25 KB güncelleme modu | Koddan |
| Ekran | 320x240 yatay, ST7789 benzeri, 16 bit paralel (veri: GPIOB) | Koddan |
| Ölçüm hattı | USART1 PA9/PA10, 9600 baud; 13 bayt gelen, 10 bayt giden (`AA 55 05 ...`) | Koddan |
| Gelen paket | LCD segment kodlarına benziyor | Tahmin |
| Debug | PA2, 115200 baud, yalnızca gönderim | Koddan |
| Ayarlar | Dahili flash, 0x08040000 civarı | Koddan |
| Buzzer, şarj algılama, güç tutma | Bilinmiyor | Aşama 1 |

## Aşamalar
### 0. Arayüz seçimi
Bitti sayılır: yerleşim ve temalar seçildi.

### 1. Donanım haritası ve yedek
- Cihazın USB diskindeki dosyaları yedekle, orijinal V2.4'ü yeniden yükleyerek geri dönüşü dene.
- Çip yazılarını fotoğraftan oku. Ekran, tuş, buzzer, güç tutma, pil ve şarj pinlerini çıkar.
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
