<div align="center">

<p>
  <strong>🇹🇷 Türkçe</strong> &nbsp;|&nbsp; <a href="README_EN.md">🇬🇧 English</a>
</p>

# ReMove — Giyilebilir Vibrotaktil Postür Geri Bildirim Sistemi

**ESP32-S3 ve 3× BNO085 (9-DOF / 6-DOF) tabanlı, inme sonrası rehabilitasyonda kompansatuar omurga hareketlerini gerçek zamanlı izleyen, bölge izolasyonuyla ayrıştıran ve anlık vibrotaktil geri bildirimle düzelten giyilebilir biyomekanik sistem.**

![Version](https://img.shields.io/badge/Firmware-v4.3-0284C7?style=for-the-badge)
![Platform](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-00979D?style=for-the-badge&logo=espressif&logoColor=white)
![Sensors](https://img.shields.io/badge/IMU-3x%20BNO085%20(6%2F9--DOF)-1E88E5?style=for-the-badge)
![Bus](https://img.shields.io/badge/Bus-Isolated%20SPI2%20%2B%20SPI3-43A047?style=for-the-badge)
![Haptics](https://img.shields.io/badge/Haptics-20%20kHz%20Silent%20PWM-FB8C00?style=for-the-badge)
![Logging](https://img.shields.io/badge/MicroSD-20%20Hz%20CSV%20%2F%20XLS%20%2F%20PDF-8E24AA?style=for-the-badge)
![UI](https://img.shields.io/badge/Web%20Panel-Wi--Fi%20AP%20(192.168.4.1)-3949AB?style=for-the-badge)

<br>

<img src="docs/images/01_sistem_genel.jpg" alt="ReMove Tam Montajlı Giyilebilir Sistem Prototipi" width="52%">
<br>
<em>Tam montajlı ReMove sistemi: 3× PETG IMU kutusu (T1–T2, T12, S1), kapak Tare butonlu ve RGB LED'li Ana Kontrol Ünitesi (Ünite 4) ve 3× Ø 20 mm haptik titreşim diski.</em>

</div>

---

## Hızlı Erişim Dokümanları

| Doküman | İçerik |
| :--- | :--- |
| 📘 **[Kullanım ve Tanıtım Kılavuzu (PDF)](docs/ReMove_Kullanim_ve_Tanitim_Kilavuzu.pdf)** | Teknik bilgi gerektirmeyen resimli kullanıcı kılavuzu, adım adım kurulum, LED anlamları ve sorun giderme |
| 🔌 **[Detaylı Pin Haritası & FR4 Bağlantıları](docs/pin_haritasi.md)** | ESP32-S3 GPIO tablosu, Ünite 4 dış port fotoğrafları, 8-pin JST-XH kablo standardı ve FR4 delik koordinatları |
| 🧾 **[Tam Malzeme Listesi (BOM)](docs/malzeme_listesi.md)** | Tüm aktif elektronikler, pasif koruma bileşenleri, konnektörler ve mekanik parçalar |
| 🖨️ **[3B Baskı & CAD Rehberi (`cad/`)](cad/README.md)** | Sıfır-metal PETG muhafazalar, `.stl` / `.3mf` tablaları ve Bambu Studio (Bambu Lab P2S) baskı profilleri |
| 📊 **[Örnek Klinik Veriler & Raporlar (`docs/sample_data/`)](docs/sample_data/)** | Geliştirici doğrulama testine ait 5 sayfalık Görsel Seans Karnesi (`.pdf`), renkli Excel (`.xls`) ve 20 Hz ham veri (`.csv`) |

---

## 1. Proje Özeti ve Klinik Amaç

İnme (felç) sonrası nörolojik rehabilitasyon sürecinde bireyler, terapist gözetimi dışında yaptıkları egzersizlerde ve günlük uzanma aktivitelerinde gövdeyi öne eğme, kamburlaşma (kifoz), yana yatma, eksenel dönme veya sandalyede pelvik kaykılma gibi **kompansatuar hareket paternleri** geliştirme eğilimindedir. Bu hatalı tekrarların pekişmesi uzun vadede motor öğrenmeyi ve hareket kalitesini olumsuz etkiler.

**ReMove**, omurganın üç kritik anatomik referans noktasına — **1 · Üst Sırt (T1–T2)**, **2 · Orta Sırt (T12)** ve **3 · Alt Bel / Pelvis (S1)** — yerleştirilen 9 eksenli IMU sensörleri aracılığıyla gövde kinematiğini gerçek zamanlı olarak izler. Tek sensörle ayırt edilemeyen **kamburlaşma**, **kalçadan blok öne eğilme**, **pelvik kaykılma** ve **saf gövde dönmesi** hareketlerini segmentler arası açı farklarıyla ayrıştırır. Klinik eşikler aşılıp süre ve güvenlik filtrelerini geçtiğinde ilgili anatomik bölgedeki titreşim diskini sessizce tetikleyerek anlık **vibrotaktil geri bildirim** verir; eşzamanlı olarak tüm seansı 20 Hz hızında MicroSD karta kaydedip görsel klinik karne ve renkli Excel raporları üretir.

---

## 2. Donanım ve Prototip Galerisi

| Ana Kontrol Ünitesi (Ünite 4) — Üst Kat İç Devresi | Ana Kontrol Ünitesi (Ünite 4) — Alt Kat (MicroSD & Li-Po) |
| :---: | :---: |
| <img src="docs/images/04_unite4_ic_devre.jpg" alt="Ünite 4 Üst Kat ESP32-S3, FR4, MOSFET'ler ve Kapak Bağlantıları" width="100%"> | <img src="docs/images/05_unite4_alt_kat_sd_lipo.jpg" alt="Ünite 4 Alt Kat 32 GB MicroSD, TP4056 ve 2500 mAh Li-Po" width="100%"> |
| **Kapak Arayüzü — Beyaz LED (0° Sıfırlama Onayı)** | **Kapak Arayüzü — Sarı LED (Açılış / Sensör Kontrolü)** |
| <img src="docs/images/02_unite4_on_yuz_beyaz_led.jpg" alt="Ünite 4 Ön Yüz Mavi Tare Butonu ve Beyaz LED" width="100%"> | <img src="docs/images/03_unite4_on_yuz_sari_led.jpg" alt="Ünite 4 Ön Yüz Mavi Tare Butonu ve Sarı LED" width="100%"> |
| **Sensör Kutusu İçi (Kutu 1 · BNO085 & 8-Pin Soket)** | **Ø 20 mm Bombeli PETG Haptik Disk (1027 Motor)** |
| <img src="docs/images/09_imu_kutu1_ic.jpg" alt="Açık IMU Kutu 1 İçinde BNO085 9-DoF Kartı ve Kapak İşareti" width="100%"> | <img src="docs/images/12_haptik_motor_disk.jpg" alt="Ø 20 mm Turuncu PETG Haptik Disk ve 1027 Titreşim Motoru" width="100%"> |

> Ünite 4'ün dış bağlantı portları (3× 8-pin IMU, 3× 2-pin motor, gömülü ON/OFF anahtarı, USB Type-C) ve FR4 arka lehim yüzü için [`docs/pin_haritasi.md`](docs/pin_haritasi.md) sayfasına; yatay kayış halkaları ve baskı detayları için [`cad/README.md`](cad/README.md) sayfasına bakabilirsiniz.

---

## 3. `ReMove v4.3` Kablosuz 3B Web Paneli ve Klinik Raporlar

Cihaz harici bir mobil uygulama veya internet bağlantısı gerektirmez; kendi **`ReMove_Panel`** Wi-Fi erişim noktasını (`http://192.168.4.1`) yayınlayarak telefon, tablet ve bilgisayardan doğrudan tarayıcı üzerinden yönetilir.

<p align="center">
  <img src="docs/images/13_arayuz_v43_genel.png" alt="ReMove v4.3 Canlı 3B Omurga Web Paneli" width="96%">
  <br>
  <em><strong>ReMove v4.3 Ana Paneli:</strong> Etkileşimli 3B omurga modeli (4 kamera açısı + yakınlaştırma), bölgesel anlık açılar, canlı güvenlik koruma sayaçları ve Kademeli/Pelvis bölge izolasyonu ayarları.</em>
</p>

| Teknik Tanı Konsolu, Canlı Tare & Olay Günlüğü | Yerleşik Terimler & Klinik Kullanım Rehberi |
| :---: | :---: |
| <img src="docs/images/14_arayuz_teknik_tani.png" alt="ReMove v4.3 Teknik Tanı Konsolu ve Canlı Tare Süreci" width="100%"> | <img src="docs/images/15_arayuz_kullanim_rehberi.png" alt="ReMove v4.3 Yerleşik Terimler ve Kullanım Rehberi Sekmesi" width="100%"> |

<p align="center">
  <img src="docs/images/16_arayuz_kalibrasyon_uyarisi.png" alt="ReMove v4.3 Düşük Kalibrasyon Anlık Kırmızı Uyarı Sistemi" width="92%">
  <br>
  <em><strong>Anlık Kalibrasyon Denetimi:</strong> Herhangi bir sensörde pusula doğruluğu <code>K &lt; 2</code> seviyesine düştüğünde panel kırmızı uyarı verir; tek tıkla manyetik korumalı <strong>6-Eksen</strong> moduna geçilebilir.</em>
</p>

### Tek Tıkla İndirilebilir Klinik Rapor Çıktıları

| Görsel Klinik Seans Karnesi (Etkileşimli HTML / PDF) | Renkli Türkçe Klinik Excel Raporu (`.xls`) |
| :---: | :---: |
| <img src="docs/images/17_gorsel_klinik_karne.png" alt="ReMove Görsel Klinik Seans Karnesi" width="100%"> | <img src="docs/images/18_rapor_excel_detay.png" alt="ReMove Renkli Türkçe Excel Klinik Raporu" width="100%"> |

---

## 4. Öne Çıkan Mühendislik ve `v4.3` Özellikleri

* **Kütüphane Bağımsız 3× BNO085 SPI SHTP Sürücüsü & 6/9-Eksen Seçimi:** Her BNO085 sensörü kendi `BNO085_MultiSPI` nesnesiyle donanımsal **SPI2 (FSPI)** hattında yönetilir. Panelden tek tıkla **9-Eksen (Pusulalı)** veya metal/ekran yakınında manyetik etkilenmeye kapalı **6-Eksen (Manyetik Korumalı)** mod seçilebilir.
* **3 Modlu Otomatik Bölge İzolasyonu & Kifoz Takibi:**
  * **İzolasyon Kapalı:** Her bölge yere göre mutlak açısıyla ölçülür.
  * **Pelvis İzolasyonu (S1):** Alt bel (S1) eğimi orta ve üst sırttan çıkarılır.
  * **Kademeli İzolasyon (`3→2→1`):** Her segment yalnızca bir altındaki segmente göre ekstra büküldüğünde kendi motorunu tetikler; ayrıca üst sırt–orta sırt arası **Kifoz (kamburluk) farkı** sürekli hesaplanır.
* **Akıllı Yanlış Alarm ve Sistem Koruma Katmanı (`v4.3`):**
  * **Hızlı Hareket Koruması (`>60°/sn`):** Öksürük, ani sarsıntı veya hızlı uzanma geçişlerinde alarm sayacını geçici bekletir.
  * **400 ms Motor Körleme:** Titreşim durduktan hemen sonra mekanik sarsıntıdan doğabilecek sahte ikinci uyarıyı engeller.
  * **2 Kademeli Watchdog (`1.5 sn` Yumuşak → `4.0 sn` Sert):** Tek bir sensör veri keserse önce diğer iki sensörü hiç bozmadan yalnızca o sensörü kurtarır; yanıt gelmezse donanımsal reset uygular.
  * **Kişiselleştirilmiş `0°` Tare (`2s / 5s / 10s`):** Kapaktaki mavi butondan (`GPIO 16`) veya web panelinden kullanıcının dik duruşunu ortalamayla sıfırlar ve salınımı (`≤ 2.5° STABIL`) doğrular.
* **İzole SPI3 MicroSD Kayıt & Uzun Seans Koruması:** Ayrı **SPI3 (HSPI)** hattında çalışan 32 GB FAT32 MicroSD kart, sensör akışını kesintiye uğratmadan **20 Hz** kayıt tutar. Uzun seanslarda (30 dk / 36.000 satır) sabit tamponlu tek geçişli analiz ve akıllı Excel özetiyle tarayıcıyı kilitlemeden rapor indirir (`WiFi.setSleep(false)` ile kararlı yayın).
* **20 kHz Sessiz PWM & Aralıklı Nabız Haptik Sürücü:** 3× 1027 coin motor, `IRLZ44NPBF` MOSFET'ler, `1N5819` diyotlar ve `10 µH + 470 µF` LC filtresi üzerinden insan kulağının duymadığı 20 kHz frekansla sürülür; **Aralıklı Nabız** modu cildin sabit titreşime alışmasını önler.
* **Modüler, Sıfır-Metal ve Yük Paylaşımlı Donanım:** `TP4056` + `NDP6020P` + `1N5819` yük paylaşım katı ve `Pololu PL-2872` 3.3V regülatörüyle 2500 mAh Li-Po üzerinde **~11 saat** çalışma sağlar. Tüm kart ve kablolar JST-XH / dişi header ile tak-çıkar yapıdadır; kutular M3 naylon vidalı PETG'dir ve ON/OFF anahtarı yanlışlıkla kapanmayı önlemek için yan duvara gömülüdür.

---

## 5. Sistem Mimarisi

```text
                      ┌─────────────────────────────────────────┐
                      │         GÜÇ VE ŞARJ KATI (ÜNİTE 4)      │
                      │  2500 mAh Li-Po (~11 sa) ──► TP4056     │
                      │  NDP6020P + 1N5819 (Yük Paylaşımı)      │
                      │  Pololu PL-2872 (3.3V Buck-Boost)       │
                      │  Gömülü Yan ON/OFF Sürgülü Anahtar      │
                      └───────────────────┬─────────────────────┘
                                          │ +3.3V (Temiz Dijital & LC Filtreli Motor Hattı)
                                          ▼
┌────────────────────────────────────────────────────────────────────────────────┐
│                      ÜNİTE 4 — ANA KONTROL KARTI (FR4)                         │
│                           ESP32-S3 (N16R8) MCU                                 │
│          Kapak Arayüzü: Mavi Tare Butonu (GPIO 16) + RGB LED (GPIO 18)         │
├──────────────────────┬──────────────────────────┬──────────────────────────────┤
│  SPI2 (FSPI) — IMU   │   SPI3 (HSPI) — KAYIT    │   LEDC 20 kHz PWM — HAPTİK   │
│  33 Ω Seri + 10 kΩ   │   WeMos MicroSD Shield   │   3× IRLZ44NPBF + 1N5819     │
│  Pull-Up Dağıtım     │   32 GB FAT32 · 20 Hz    │   10 µH + 470 µF LC Filtre   │
└──────────┬───────────┴────────────┬─────────────┴──────────────┬───────────────┘
           │ 3× 8-Pin JST-XH        │ MicroSD                    │ 3× 2-Pin JST-XH
           ▼                        ▼                            ▼
┌─────────────────────┐  ┌─────────────────────┐      ┌──────────────────────────┐
│  3× BNO085 (6/9-DOF)│  │  Klinik Çıktılar    │      │  3× 1027 Coin Motor      │
│  • Kutu 1: T1–T2 1↑ │  │  • 20 Hz Ham CSV    │      │  • M1: T1–T2 (Üst Sırt)  │
│  • Kutu 2: T12   2↑ │  │  • Renkli Excel XLS │      │  • M2: T12   (Orta Sırt) │
│  • Kutu 3: S1    3↑ │  │  • Görsel Karne PDF │      │  • M3: S1    (Alt Bel)   │
└─────────────────────┘  └─────────────────────┘      └──────────────────────────┘
                                    ▲
                                    │ Wi-Fi AP (ReMove_Panel · 192.168.4.1)
                         ┌──────────┴──────────┐
                         │  ReMove v4.3 Panel  │
                         │ (Telefon / PC / Pad)│
                         └─────────────────────┘
```

---

## 6. Donanım ve Pin Haritası Özeti

> Tüm FR4 delik koordinatları, dış port fotoğrafları ve lehim standartları için [`docs/pin_haritasi.md`](docs/pin_haritasi.md), eksiksiz bileşen listesi için [`docs/malzeme_listesi.md`](docs/malzeme_listesi.md) dokümanını inceleyebilirsiniz.

| Ünite / Bölge | Kapak İşareti | 8-Pin IMU Soketi & Kablo (Sağ / J Kenarı) | 2-Pin Motor Soketi & Kablo (Sol Kenar) |
| :--- | :---: | :--- | :--- |
| **Ünite 1 — Üst Sırt (T1–T2)** | `1` ve `↑` | **Siyah** (En uzun) · Soket 1 (`J37–J44`) · `CS:10 / INT:6` | **Kırmızı** (Uzun) · `M1` (`Sıra 36–37`) · `GPIO 1` |
| **Ünite 2 — Orta Sırt (T12)** | `2` ve `↑` | **Mavi** (Orta boy) · Soket 2 (`J46–J53`) · `CS:9 / INT:5` | **Mavi** (Uzun) · `M2` (`Sıra 41–42`) · `GPIO 2` |
| **Ünite 3 — Alt Bel (S1)** | `3` ve `↑` | **Kırmızı** (En kısa) · Soket 3 (`J55–J62`) · `CS:14 / INT:7` | **Siyah** (Kısa) · `M3` (`Sıra 46–47`) · `GPIO 42` |

* **Ortak SPI2 (IMU):** `SCK: GPIO 12` · `MISO: GPIO 13` · `MOSI: GPIO 11` · `RST: GPIO 15`
* **İzole SPI3 (MicroSD):** `MOSI: GPIO 38` · `SCK: GPIO 39` · `MISO: GPIO 40` · `CS: GPIO 21`
* **Kapak Arayüzü:** Mavi Tare Butonu `GPIO 16` (`INPUT_PULLUP`) · WS2812B RGB Durum LED'i `GPIO 18` · Yedek `BOOT: GPIO 0`

---

## 7. Depo Klasör Yapısı

```text
ReMove-Wearable-Feedback/
├── firmware/
│   └── remove_esp32s3/
│       └── remove_esp32s3.ino                  # ESP32-S3 ana yazılımı (ReMove v4.3)
├── cad/
│   ├── 3mf/                                    # Bambu Studio hazır baskı tablaları (PETG profilli)
│   ├── stl/                                    # Evrensel 3B modeller (GitHub 3B önizleme uyumlu)
│   └── README.md                               # 3B baskı parametreleri ve montaj rehberi
├── docs/
│   ├── images/                                 # Prototip, devre, arayüz ve rapor görselleri (19 dosya)
│   ├── sample_data/                            # Geliştirici doğrulama verileri (.csv, .xls, karne .pdf)
│   ├── ReMove_Kullanim_ve_Tanitim_Kilavuzu.pdf # Resimli son kullanıcı kullanım ve tanıtım kılavuzu
│   ├── pin_haritasi.md                         # Detaylı GPIO, FR4 delik ve kablo bağlantı haritası
│   └── malzeme_listesi.md                      # Tam malzeme listesi (BOM)
├── .gitignore                                  # Sistem ve geçici dosya dışlamaları
├── README.md                                   # Türkçe proje dokümantasyonu (bu dosya)
└── README_EN.md                                # İngilizce proje dokümantasyonu
```

---

## 8. Kurulum ve Derleme (Arduino IDE)

Yazılım harici bir `Adafruit_BNO08x` kütüphanesi gerektirmez; ESP32 Arduino çekirdeğiyle gelen yerleşik kütüphaneleri (`SPI`, `SD`, `WiFi`, `WebServer`, `Preferences`) kullanır.

> **Donanım Güvenliği:** Yazılım yüklerken yan sürgülü anahtarı **OFF** konumuna alın ve **ESP32-S3'ü Ünite 4 dişi yuvasından çıkarıp** masada tek başına UART Type-C portundan bilgisayara bağlayın.

1. Arduino IDE'de **ESP32 by Espressif Systems** kart paketini kurun.
2. `firmware/remove_esp32s3/remove_esp32s3.ino` dosyasını açın.
3. **Araçlar (Tools)** menüsünden aşağıdaki kart yapılandırmasını seçin:
   * **Board:** `ESP32S3 Dev Module`
   * **Flash Size:** `16MB (128Mb)`
   * **PSRAM:** `OPI PSRAM`
   * **USB CDC On Boot:** `Enabled` *(Seri monitör tanı çıktısı için)*
4. Uygun COM portunu seçip **Yükle (Upload)** butonuna basın; yükleme bitince kabloyu çıkarıp ESP32-S3'ü yuvasına geri takın.

---

## 9. Hızlı Kullanım ve Klinik Seans İş Akışı

1. **Yerleştirin ve Açın:** 3 sensör kutusunu (`1` üst sırt, `2` orta sırt, `3` alt bel — tüm **`↑`** okları başa bakacak şekilde) elastik kayışlara, 3 titreşim diskini ise ilgili sensörlerden 4–5 cm uzağa yerleştirin. Ünite 4'ün sol yanındaki gömülü sürgüyü ince bir aletle sonuna kadar **ON** konumuna itin ve durum LED'inin **Sabit Yeşil** olmasını bekleyin.
2. **Web Paneline Bağlanın:** Telefon veya bilgisayardan **`ReMove_Panel`** Wi-Fi ağına bağlanın *(internet yok uyarısında "Bağlı kal" seçin)* ve tarayıcıda **`http://192.168.4.1`** adresini açın.
3. **Kalibrasyon Kontrolü:** 9-Eksen modunda sensörlerin `K:2/3` veya `K:3/3` olduğunu doğrulayın; yoğun metal/ekran yakınındaysanız tek tıkla **6-Eksen (Manyetik Korumalı)** moduna geçin.
4. **Duruş Sıfırlama (`0°` Tare — Her Açılışta Zorunlu):** Dik ve rahat pozisyonda kapaktaki mavi butona 1 sn basın veya panelden **`0°` Duruşu Sıfırla** (`2s / 5s / 10s`) tuşuna tıklayın. Beyaz LED onayı ve kısa titreşimle başlangıç duruşu kilitlenir.
5. **Seans Kaydı ve Raporlama:** **Seansı Başlat** ile 20 Hz MicroSD kaydını başlatın; seans sonunda tek tıkla **Görsel Klinik Karne (PDF/Yazdır)**, **Renkli Excel (`.xls`)** ve **Ham Veri (`.csv`)** çıktılarını indirin.

---

## 10. Doğrulanmış Sistem Performansı ve Örnek Veriler

Geliştirici üzerinde gerçekleştirilen `v4.3` tam sistem doğrulama seanslarına ait ham veri ve otomatik rapor çıktıları [`docs/sample_data/`](docs/sample_data/) klasöründe incelenebilir *(gerçek hasta verisi içermez)*:

* **20 Hz Ham Kinematik Veri (2.870 satır):** [`docs/sample_data/hasta1_seans1_TR.csv`](docs/sample_data/hasta1_seans1_TR.csv)
* **Otomatik Renkli Excel Raporu:** [`docs/sample_data/hasta1_seans1_RAPOR.xls`](docs/sample_data/hasta1_seans1_RAPOR.xls)
* **5 Sayfalık Görsel Klinik Seans Karnesi (PDF):** [`docs/sample_data/ReMove_Ornek_Klinik_Seans_Karnesi.pdf`](docs/sample_data/ReMove_Ornek_Klinik_Seans_Karnesi.pdf)

| Performans Metriği | Ölçülen Değer (`v4.3`) | Not |
| :--- | :---: | :--- |
| **Kesintisiz Kayıt (CSV / XLS Doğrulaması)** | `2.870 satır` (`145,85 sn`) | 20 Hz hedef frekans · 22 sütun |
| **Ortalama Örnekleme Aralığı** | `50,82 ms` | Medyan: `50,00 ms` · Maksimum: `68,00 ms` · SS: `2,10 ms` |
| **Görsel Karne Doğrulama Seansı (PDF)** | `2.924 örnek` (`147,7 sn`) | 35 duruş bozulması · 45 otomatik güvenlik koruması |
| **Tare (Sıfırlama) Kararlılığı** | `0,1° – 0,6°` (`STABIL`) | Eşik `≤ 2,5°` · 2s / 5s / 10s ortalama destekli |
| **2-Kademeli Watchdog (Yumuşak / Sert)** | `0 / 0` | 3× BNO085 + 32 GB MicroSD + Wi-Fi eşzamanlı |
| **Batarya Ömrü** | `~11 saat` | 3.7V 2500 mAh Li-Po (Pololu 3.3V buck-boost) |

---

## 11. Yol Haritası

- [x] 3× BNO085 kütüphane bağımsız SPI2 SHTP sürücüsü, 6/9-Eksen modu ve 2-Kademeli Watchdog
- [x] İzole SPI3 WeMos 32 GB MicroSD 20 Hz kayıt ve uzun seans bellek koruması
- [x] 3× 1027 motor 20 kHz sessiz PWM, aralıklı nabız ve LC güç filtresi
- [x] Yük paylaşımlı TP4056 + NDP6020P + Pololu 3.3V güç katı ve gömülü yan ON/OFF anahtarı
- [x] Kapak üstü mavi Tare butonu (`GPIO 16`) ve WS2812B RGB durum LED'i (`GPIO 18`) entegrasyonu
- [x] Sıfır-metal PETG 3B muhafazalar, `cad/` (`.stl` / `.3mf`) dosyaları ve baskı rehberi
- [x] `ReMove v4.3` canlı 3B web paneli, bölge izolasyonu, Görsel Klinik Karne ve renkli Excel raporlama
- [x] Resimli Kullanım Kılavuzu PDF'i, detaylı pin haritası, BOM ve doğrulama veri seti
- [ ] Pilot kullanıcı grubu ile saha / klinik uygulanabilirlik değerlendirmesi ve eşik optimizasyonu

---

## 12. Geliştirici

* **Burak Demirkol** — Donanım Mimarisi, Gömülü Yazılım (ESP32-S3) & 3B Muhafaza Tasarımı · [@talbion1](https://github.com/talbion1)

> *Tüm hakları saklıdır. Bu depo, inme rehabilitasyonuna yönelik giyilebilir vibrotaktil geri bildirim sistemi Ar-Ge ve prototipleme çalışmaları kapsamında geliştirilmektedir. Sertifikalı bir tıbbi cihaz değildir ve tek başına klinik tanı veya tedavi yerine geçmez.*