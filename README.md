# pardus-keygen (Qt 6 Multi-Distro Edition)

**pardus-keygen**, 2011 yapımı klasik Pardus şaka/parodi anahtar üretecinin **Qt 6 / C++20** ile yeniden yazılmış, tüm bilinen hataları giderilmiş, **19 popüler Linux dağıtımını** ve **4 farklı pencere şeklini** destekleyen modern sürümüdür.

![pardus-keygen ekran görüntüsü — 4 pencere şekli ve canlı audio visualizer](docs/screenshot.png)

> **Yasal Not:** Tüm bunlar hâlâ tamamen bir **şakadır**. Linux dağıtımları özgür ve ücretsizdir.

## Yenilikler ve Düzeltilen Hatalar

- **Qt 6 + CMake Portu:** Eski Qt 4 / `qmake` / Phonon bağımlılıkları kaldırıldı; `Qt6::Widgets`, `Qt6::Svg` ve `Qt6::Multimedia` ile modern C++20'ye taşındı.
- **4 Farklı Çerçevesiz Pencere Şekli:** Üst çubuktaki şekil düğmesi veya `Ctrl+T` ile anlık olarak geçiş yapılabilir:
  1. **Klasik Kapsül** (orijinal oval `pardus-keygen` formu)
  2. **Modern Kart** (yuvarlatılmış cam/metalik kart)
  3. **Pahlı (Demoscene)** (45° kesimli klasik keygen çerçevesi)
  4. **Lisans Bileti** (çentikli ve koparma çizgili yazılım kartı)
- **19 Linux Dağıtımı ve Özgün Biçimler:** Açılır listeden dağıtım seçilebilir; her dağıtımın kendi logosu, tema rengi, farklı anahtar biçimi ve dağıtıma özel **Reset** şakası vardır.
- **Tek Çalıştırılabilir Dosya (Gömülü Varlıklar):** `hede.xm` müziği, tüm dağıtım logoları (SVG/PNG) ve modern vektörel arayüz ikonları `resources.qrc` ile doğrudan binary içine gömülür.
- **Gerçek Sonsuz Döngülü XM Müzik Çalar ve Audio Visualizer:** Qt 6'nın dahili FFmpeg (LGPL) arka ucu `.xm` tracker modüllerini yerleşik olarak çözemediği için public domain `jar_xm.h` çözücüsü `Qt6::Multimedia` (`QAudioSink`) ile birlikte kullanılır. Parça bittiğinde (`hede.xm` sonundaki ses kısılması dâhil) XM bağlamı otomatik sıfırlanarak kesintisiz ve sonsuz biçimde yeniden çalar. Canlı PCM akışı 512 örneklik Radix-2 FFT ile analiz edilerek logo çerçevesinin iç kenarında dağıtım renginde dıştan içe doğru hareket eden 56 bantlı bir audio visualizer çizilir.
- **Eski Hataların Tümü Giderildi:**
  - `QRandomGenerator` ile `'Z'` ve `'0'` off-by-one hataları düzeltildi.
  - `besdakikabeklegit()` busy-wait ve re-entrancy hatası `QTimer` ile giderildi.
  - Çerçevesiz pencere sürükleme desteği eklendi.

## Derleme

```bash
cmake -B build -DCMAKE_PREFIX_PATH="/path/to/Qt/6.x/..."
cmake --build build
./build/pardus-keygen
```

## Kısayollar

- `Enter` / `Ctrl+G`: Yeni anahtar üret
- `Ctrl+C`: Anahtarı panoya kopyala
- `Ctrl+R`: Dağıtım şakasını (`Reset`) göster
- `Ctrl+T`: Pencere şeklini değiştir
- `Ctrl+M`: Müziği aç / kapat
- `Esc`: Kapat
