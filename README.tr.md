[English](README.md) | [Türkçe](README.tr.md)

<h1 align="center">Open-DMT99</h1>

<p align="center">
  FNIRSI DMT-99 multimetre için sıfırdan yazılan açık kaynaklı cihaz yazılımı.<br>
  Sade arayüz · Türkçe ve İngilizce · dört tema · iki özgün yazı tipi
</p>

<p align="center">
  <img alt="Sürüm" src="https://img.shields.io/badge/s%C3%BCr%C3%BCm-0.2.4%20alfan%C4%B1n%20alfas%C4%B1-orange?style=flat-square">
  <img alt="Lisans" src="https://img.shields.io/badge/lisans-GPL--3.0--or--later-blue?style=flat-square">
  <img alt="Cihaz" src="https://img.shields.io/badge/cihaz-FNIRSI%20DMT--99-1f6feb?style=flat-square">
  <img alt="İşlemci" src="https://img.shields.io/badge/i%C5%9Flemci-RISC--V-283272?style=flat-square&logo=riscv&logoColor=white">
  <img alt="Arayüz" src="https://img.shields.io/badge/aray%C3%BCz-T%C3%BCrk%C3%A7e%20%2B%20%C4%B0ngilizce-58c8f8?style=flat-square">
  <img alt="Dil" src="https://img.shields.io/badge/dil-C11-00599C?style=flat-square&logo=c&logoColor=white">
</p>

<p align="center">
  <img src="docs/img/acilis.gif" width="640" alt="Açılış animasyonu: dalganın önünde yarı kurt yarı geyik logo ve Göktürk harfleriyle Türk yazısı">
  <br><sub>Cihazdaki yazılımın öykünücüde kaydedilmiş açılışı. Logo, okunabilmesi için burada daha uzun bekler.</sub>
</p>

> **Sürüm 0.2.4 "Alfanın Alfası":** Deneme sürümü gerçek bir DMT-99'da açılıyor, ölçüm alıyor ve tuşlarla çalışıyor. Ölçümlerin doğruluğu henüz ikinci bir multimetreyle karşılaştırılmadı. **Şebeke geriliminde güvenmeyin, "gerilim yok" göstermesine dayanarak bir iletkene dokunmayın.**

Belgeler: [Yol haritası](docs/yol-haritasi.md)

---

## Open-DMT99 nedir?

DMT-99'un donanımı sağlam, arayüzü ise karmaşık. Open-DMT99 donanımı koruyup cihazın yazılımını sakin, okunaklı ve profesyonel bir yazılımla değiştirmeyi amaçlıyor.

| Bileşen | Şu anki durum |
|---|---|
| Arayüz tasarımı | Tamam: ana ekran, grafik, ayarlar, canlı uç ve şarj ekranları. |
| Çizim motoru | Bilgisayarda çalışıyor. Tam ekran RAM'e sığmadığı için 24 satırlık bantlarla çiziyor. |
| Yazı tipleri | `walcf` ve `daecer`, kodla sıfırdan çizildi. |
| Ekranlar, menü, ayarlar | Çalışıyor. Ayarlar ve son mod henüz kaydedilmiyor, cihaz kapanınca sıfırlanıyor. |
| Donanım desteği | Ekran, tuşlar, ses, pil ve şarj algılama yazıldı. Yazılım cihazda çalışıyor. |
| Ölçüm | Otomatik, gerilim, akım, direnç, diyot/süreklilik, kapasite, frekans, sıcaklık, NCV ve canlı uç modları eklendi. Doğruluk karşılaştırması sürüyor. |

## Özellikler

| Özellik | Açıklama |
|---|---|
| Ana ekran | Büyük değer; min, ortalama ve maks. Analog çubuk yok. |
| Grafik | Son 60 saniye. |
| Temalar | Lacivert, Kağıt, Turuncu ve Yeşil. |
| Son mod (planlanıyor) | Otomatik mod dahil, en son kullandığınız modda açılır. |
| Diyot / süreklilik | Tek mod; kısa devrede sürekli ses. |
| Uzun süren ölçümler | Boş ekran yerine geçen süreyle birlikte "Ölçülüyor" yazar. |
| Şarj | Ölçüm yerine uyarı ekranı gösterir. |
| Açılış ekranı | İki hazır tasarım. Kendi `LOGO.jpg` dosyanız planlanıyor. |

<p align="center">
  <img src="docs/img/ekranlar-tr.png" width="800" alt="Farklı temalarda ana ekran, grafik, ayarlar, canlı uç ve şarj ekranları">
</p>

Bu ekranları, bilgisayarda çalışan gerçek arayüz kodu çiziyor. [Bütün ekran görüntüleri](screenshots/).

## Neredeyiz?

**Çalışıyor**
- [x] Yazılım gerçek DMT-99'da açılıyor
- [x] Ekran, tuşlar, menü, grafik ve şarj ekranı
- [x] Ölçüm çipiyle haberleşme ve ölçüm modları
- [x] Linux'tan USB ile yükleme

**Bilinen sorunlar**
- [ ] Süreklilikte ses, problar ayrıldıktan sonra da sürüyor
- [ ] Kapasitede "Ölçülüyor" yazısı geç çıkıyor, prob çekilince değer okunamadan kayboluyor
- [ ] Otomatik mod orijinalden yavaş
- [ ] Ayarlar ve son mod kaydedilmiyor

**Sırada ne var?**
- [ ] Osiloskop ve mantık analizörüyle hat kayıtları: orijinal yazılım ve bizimki
- [ ] Ses, gecikme ve kapasite sorunlarını bu kayıtlara göre çözmek
- [ ] Son okunan değeri, eski olduğu belli olacak şekilde ekranda tutmak
- [ ] Rust denemesi (`no_std`, Embassy, `ch32-hal`): önce sınama ekranı, sonra haberleşme
- [ ] Ayarların kalıcı kaydı
- [ ] Her modu ikinci bir multimetreyle karşılaştırmak
- [ ] İndirilebilir ilk sürüm

**Uzak hedefler**
- [ ] Akıllı otomatik mod
- [ ] Ölçüm çipini tanımak ve doğrudan denetlenip denetlenemeyeceğini araştırmak
- [ ] Kendi açılış resmin, NES ve küçük oyunlar

## Yazı tipleri

`walcf` yumuşak hatlıdır. `daecer` ise Orhun yazıtlarındaki Göktürk harflerinden esinlenir. Rakamlar eşit genişliktedir, böylece değer değişirken yazı oynamaz.

<p align="center">
  <img src="docs/img/yazi-tipleri.png" width="640" alt="walcf ve daecer örnekleri">
</p>

## Donanım

<p align="center">
  <img src="docs/img/kart-tr.jpg" width="800" alt="DMT-99 kartının gerçek fotoğrafı üzerinde etiketlenmiş parçalar: ana işlemci, ölçüm çipi, bellek, buzzer, sigortalar ve bağlantı uçları">
</p>

(?) işaretli etiketler tahmindir. Bağlantı uçlarının bacak sırası ölçülmedi, bu görsele bakarak programlayıcı bağlamayın.

## Mimari

| Yol | Görevi |
|---|---|
| `ui/` | Donanımdan bağımsız C arayüzü |
| `meter/` | Ölçüm çipinin paketlerini ölçüme çevirir |
| `hw/` | Açılış kodu, sürücüler ve cihazın ana programı |
| `host/` | Arayüzü bilgisayarda çalıştırır |
| `tests/` | Bellek ve tanımsız davranış denetimiyle derlenen testler |
| `tools/` | Yazı tipi, logo ve ekran görüntüsü üreticileri |
| `assets/` | Üretilen yazı tipleri ve logo |
| `docs/` | Yol haritası ve görseller |

## Derleme

`gcc`, `make` ve Python 3 (Pillow ve fontTools ile) gerekir.

```sh
make test    # testleri çalıştırır
make fonts   # yazı tipi ve logo verisini yeniden üretir
make app     # cihaz dosyasını derler: build/app.bin (CROSS=riscv gcc öneki)
```

## Güvenlik

- Bu yazılım sertifikalı değildir ve garantisi yoktur. Yanlış gösterilen bir gerilim öldürebilir.
- Doğrulanmış bir sürüm çıkana kadar şebeke geriliminde kullanmayın.
- Şarj ekranı probları elektriksel olarak ayırmaz. Şarj olurken ölçüm yapmayın.

## Lisans

Open-DMT99, [GPL-3.0-or-later](LICENSE) ile lisanslanmıştır. Ölçüm paketi çözücüsü ve kaydedilmiş paketler [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) projesinden, [MIT lisansıyla](third_party/potat99/LICENSE) alınmıştır.

Bu proje FNIRSI ile bağlantılı değildir ve FNIRSI tarafından onaylanmamıştır. FNIRSI ve DMT-99 adları yalnızca uyumlu cihazı belirtir. Depoda FNIRSI'ye ait kod, görsel veya yazılım dosyası yoktur.
