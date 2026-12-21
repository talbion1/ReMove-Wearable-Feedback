<div align="center">
<p>
  <strong>🇹🇷 Türkçe</strong> &nbsp;|&nbsp; <a href="README_EN.md">🇬🇧 English</a>
</p>
# ReMove — Giyilebilir Vibrotaktil Postür Geri Bildirim Sistemi

**ESP32-S3 ve 3× BNO085 (9-DOF) tabanlı, inme sonrası rehabilitasyonda kompansatuar omurga hareketlerini gerçek zamanlı izleyen ve düzelten giyilebilir biyomekanik sistem.**

![Platform](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-00979D?style=for-the-badge&logo=espressif&logoColor=white)
![Sensors](https://img.shields.io/badge/IMU-3x%20BNO085%20(9--DOF)-1E88E5?style=for-the-badge)
![Bus](https://img.shields.io/badge/Bus-Isolated%20SPI2%20%2B%20SPI3-43A047?style=for-the-badge)
![Haptics](https://img.shields.io/badge/Haptics-20%20kHz%20Silent%20PWM-FB8C00?style=for-the-badge)
![Logging](https://img.shields.io/badge/MicroSD-20%20Hz%20CSV%20%2F%20XLS-8E24AA?style=for-the-badge)
![UI](https://img.shields.io/badge/Web%20Panel-Wi--Fi%20AP%20(192.168.4.1)-3949AB?style=for-the-badge)

</div>

---

## 1. Proje Özeti ve Klinik Amaç

İnme (felç) sonrası nörolojik rehabilitasyon sürecinde bireyler, terapist gözetimi dışında yaptıkları egzersizlerde ve günlük aktivitelerde gövde eğilmesi, rotasyon veya pelvik kaçış gibi **kompansatuar hareket paternleri** geliştirme eğilimindedir. Bu yanlış tekrarlar uzun vadede motor öğrenmeyi olumsuz etkiler.

**ReMove**, omurganın üç kritik anatomik referans noktasına (**T1–T2 Üst Sırt**, **T12 Orta Sırt** ve **S1 Pelvis**) yerleştirilen 9 eksenli IMU sensörleri aracılığıyla gövde kinematiğini gerçek zamanlı olarak izler. Klinik eşik değerleri aşılıp belirlenen süre filtresini geçtiğinde, kullanıcının dikkatini dağıtmadan ilgili anatomik bölgedeki titreşim motorunu tetikleyerek anlık **vibrotaktil geri bildirim** sağlar ve tüm seans verilerini klinik analiz için MicroSD karta kaydeder.

---

## 2. Prototip, Arayüz ve Klinik Rapor Görselleri

### Donanım ve Prototip

| Tam Sistem Prototipi (Ünite 4, 3× IMU & Kablolama) | Ünite 4 FR4 Ana Kart İç Devresi |
| :---: | :---: |
| <img src="docs/images/Son%20Hali.jpg" alt="ReMove Tam Sistem Prototipi" width="100%"> | <img src="docs/images/Ana%20Ünite.jpg" alt="Ünite 4 FR4 Ana Kart İç Devresi" width="100%"> |

### `ReMove_Panel` Web Arayüzü ve Canlı Hata Algılama

| Ana Arayüz ve 3B Omurga Görünümü | Canlı Açı, Kalibrasyon ve Eşik İzleme |
| :---: | :---: |
| <img src="docs/images/Arayüz.jpeg" alt="ReMove Panel Ana Arayüz" width="100%"> | <img src="docs/images/Ölçümler.png" alt="Canlı Ölçümler ve Eşik Ayarları" width="100%"> |
| **Tekil Hatalı Hareket ve Uyarı Tetikleme** | **Çoklu Bölge Eşzamanlı Hatalı Hareket Algılama** |
| <img src="docs/images/Hatalı%20hareket.png" alt="Tekil Hatalı Hareket Tespiti" width="100%"> | <img src="docs/images/Birden%20çok%20hatalı%20hareket.png" alt="Birden Çok Hatalı Hareket Tespiti" width="100%"> |

### Otomatik Klinik Rapor Çıktısı

<p align="center">
  <img src="docs/images/Rapor%20örneği.png" alt="Seans Sonu Türkçe XLS Klinik Rapor Örneği" width="85%">
  <br>
  <em>Seans sonunda MicroSD karttan tek tıkla indirilen Türkçe <code>.xls</code> klinik özet raporu ve 20 Hz kinematik tablo örneği.</em>
</p>

---

## 3. Öne Çıkan Mühendislik Özellikleri

* **Kütüphane Çakışmasız Bağımsız 3× BNO085 SPI SHTP Sürücüsü:** Standart tekil kütüphane kısıtlarını aşmak için her BNO085 sensörü kendi bağımsız `BNO085_MultiSPI` nesnesi üzerinden yönetilir; paket başlık doğrulaması, kuaterniyon norm kontrolü ve otomatik **Watchdog** kurtarma mekanizması içerir.
* **Elektriksel Olarak İzole Çift SPI Mimarisi:** Sensörler donanımsal **SPI2 (FSPI)** hattında, MicroSD kayıt modülü ise tamamen ayrı **SPI3 (HSPI)** hattında çalışır. Böylece kart yazma gecikmeleri sensör akışını kesintiye uğratmaz.
* **Gimbal Lock'suz Kuaterniyon Kinematiği ve Kişiselleştirilmiş Sıfırlama (Tare):** Her kullanıcının başlangıç duruşu (kifoz/asimetri dahil) tek tuşla veya web panelinden `0.0°` referansına kilitlenir; öne/arkaya eğilme, sağa/sola eğilme ve eksenel dönme açıları bağımsız olarak izlenir.
* **20 kHz Sessiz PWM Vibrotaktil Sürücü:** 3 adet 1027 coin titreşim motoru, `IRLZ44NPBF` lojik-seviye N-MOSFET'ler, `1N5819` Schottky serbest geçiş diyotları ve `10 µH + 470 µF` LC güç filtresi üzerinden insan kulağının duymadığı 20 kHz PWM frekansıyla sürülür.
* **Kablosuz Klinik Kontrol Paneli ve Tek Tıkla Raporlama:** ESP32-S3 üzerinde çalışan `ReMove_Panel` Wi-Fi erişim noktası (`http://192.168.4.1`) sayesinde harici uygulama gerekmeden canlı açı/kalibrasyon takibi, eşik ve süre filtresi ayarı, motor testi ve Türkçe `.csv` / `.xls` klinik rapor indirme imkânı sunar.
* **Yük Paylaşımlı (Load-Sharing) Güç Mimarisi:** `TP4056` + `NDP6020P` P-MOSFET + `1N5819` yük paylaşım devresi ve `Pololu PL-2872 (S9V11F3S5)` 3.3V buck-boost regülatörü ile 2500 mAh Li-Po batarya üzerinde uzun süreli kesintisiz ve güvenli saha kullanımı sağlar.
* **Sıfır-Metal 3B Baskı PETG Muhafazalar:** Manyetometre sapmalarını önlemek için metal vida kullanılmayan geçmeli PETG kutular, yatay kayış uyumlu geometri ve dokunsal yön işaretleri (`↑`, `○`, `↓`) ile tasarlanmıştır.

---

## 4. Sistem Mimarisi

```text
                      ┌─────────────────────────────────────────┐
                      │            GÜÇ VE ŞARJ KATI             │
                      │  2500 mAh Li-Po ──► TP4056 (Type-C)     │
                      │  NDP6020P + 1N5819 (Load Sharing)       │
                      │  Pololu PL-2872 (3.3V Buck-Boost)       │
                      └───────────────────┬─────────────────────┘
                                          │ +3.3V (Temiz Dijital & LC Filtreli Motor Hattı)
                                          ▼
┌────────────────────────────────────────────────────────────────────────────────┐
│                      ÜNİTE 4 — ANA KONTROL KARTI (FR4)                         │
│                           ESP32-S3 (N16R8) MCU                                 │
├──────────────────────┬──────────────────────────┬──────────────────────────────┤
│  SPI2 (FSPI) — IMU   │   SPI3 (HSPI) — KAYIT    │   LEDC 20 kHz PWM — HAPTİK   │
│  33 Ω Seri + 10 kΩ   │   WeMos MicroSD Shield   │   3× IRLZ44NPBF + 1N5819     │
│  Pull-Up Dağıtım     │   FAT32 · 20 Hz Kayıt    │   10 µH + 470 µF LC Filtre   │
└──────────┬───────────┴────────────┬─────────────┴──────────────┬───────────────┘
           │ 3× 8-Pin JST-XH        │ MicroSD                    │ 3× 2-Pin JST-XH
           ▼                        ▼                            ▼
┌─────────────────────┐  ┌─────────────────────┐      ┌──────────────────────────┐
│  3× BNO085 (9-DOF)  │  │  Seans Kayıtları    │      │  3× 1027 Coin Motor      │
│  • Kutu 1: T1–T2 ↑  │  │  • 20 Hz Ham Veri   │      │  • M1: T1–T2 (Üst Sırt)  │
│  • Kutu 2: T12   ○  │  │  • Türkçe .csv/.xls │      │  • M2: T12   (Orta Sırt) │
│  • Kutu 3: S1    ↓  │  │  • Hata Epizotları  │      │  • M3: S1    (Alt Bel)   │
└─────────────────────┘  └─────────────────────┘      └──────────────────────────┘
                                    ▲
                                    │ Wi-Fi AP (ReMove_Panel · 192.168.4.1)
                         ┌──────────┴──────────┐
                         │  Klinik Web Paneli  │
                         │ (Telefon / PC / Pad)│
                         └─────────────────────┘
```

---

## 5. Donanım ve Pin Haritası Özeti

> Tüm FR4 delik koordinatları, 8-pin JST-XH kablo renk standartları ve bileşen adetleri için ayrıntılı dokümanlara göz atabilirsiniz:
> * **Detaylı Pin ve Soket Haritası:** [`docs/pin_haritasi.md`](docs/pin_haritasi.md)
> * **Tam Malzeme Listesi (BOM):** [`docs/malzeme_listesi.md`](docs/malzeme_listesi.md)

### 5.1. Anatomik Yerleşim ve Ünite 4 FR4 Soket Eşleşmesi

Ünite 4 ana kartı (`5.2 × 17.2 cm`, 63 sıralı FR4) üzerinde **Sıra 1** ESP32-S3'ün USB-C tarafında, **Sıra 63** ise Li-Po batarya girişi tarafındadır.

#### 8-Pin IMU Soketleri (Sağ / J Kenarı — SPI2)

| Ünite / Kutu | Anatomik Bölge | Kapak İşareti | FR4 Sıra Aralığı | Kablo Renk Kodu | Yaklaşık Kablo Boyu | CS Pini | INT Pini |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Kutu 1** | **T1–T2** (Üst Sırt) | `↑` | `J37 – J44` | Siyah | ~60 cm | `GPIO 10` | `GPIO 6` |
| **Kutu 2** | **T12** (Orta Sırt) | `○` | `J46 – J53` | Mavi | ~45 cm | `GPIO 9` | `GPIO 5` |
| **Kutu 3** | **S1** (Pelvis / Alt Bel) | `↓` | `J55 – J62` | Kırmızı | ~35 cm | `GPIO 14` | `GPIO 7` |

> **8-Pin JST-XH Kablo Standardı:** `Pin 1: +3.3V` · `Pin 2–3: GND + SCK (Burulu Çift)` · `Pin 4–8: MISO, MOSI, CS, INT, RST`. Her sensör kartında `P0` ve `P1` bacakları `+3.3V` hattına bağlıdır (SPI modu) ve yerel `100 nF + 10 µF` dekuplaj kondansatörleri bulunur.

#### 2-Pin Titreşim Motoru ve Güç Soketleri (Sol / A Kenarı)

| Kanal | Anatomik Bölge | FR4 Sıra Aralığı | Kablo Renk Kodu | Yaklaşık Kablo Boyu | ESP32-S3 Pini |
| :--- | :--- | :---: | :---: | :---: | :---: |
| **Motor M1** | **T1–T2** (Üst Sırt) | `36 – 37` | Kırmızı | ~65 cm | `GPIO 1` |
| **Motor M2** | **T12** (Orta Sırt) | `41 – 42` | Mavi | ~50 cm | `GPIO 2` |
| **Motor M3** | **S1** (Pelvis / Alt Bel) | `46 – 47` | Siyah | ~45 cm | `GPIO 42` |
| **Batarya** | 3.7V Li-Po Girişi | `62 – 63` | Beyaz 2-Pin JST | — | TP4056 / Yük Paylaşım |

### 5.2. Ortak Hatlar ve Yardımcı Pinler

| Alt Sistem | Sinyal | ESP32-S3 GPIO | Donanım Detayı |
| :--- | :--- | :---: | :--- |
| **SPI2 (IMU Ortak)** | `SCK` (BNO `SCL`) | `GPIO 12` | Her kola ayrı `33 Ω` seri direnç |
| **SPI2 (IMU Ortak)** | `MISO` (BNO `SDA`) | `GPIO 13` | `33 Ω` seri direnç |
| **SPI2 (IMU Ortak)** | `MOSI` (BNO `DI`) | `GPIO 11` | `33 Ω` seri direnç |
| **SPI2 (IMU Ortak)** | `RST` (Ortak Reset) | `GPIO 15` | `10 kΩ` pull-up (`+3.3V`) |
| **SPI3 (MicroSD)** | `MOSI` / `SCK` / `MISO` / `CS` | `38` / `39` / `40` / `21` | `CS` üzerinde `10 kΩ` pull-up, `100 nF + 10 µF` filtre |
| **Kullanıcı Arayüzü** | Harici Tare / Dahili BOOT | `GPIO 16` / `GPIO 0` | `INPUT_PULLUP` (1 sn basılı tutma korumalı) |

---

## 6. Mekanik Tasarım ve 3B Baskı Standartları

> Tüm baskı tablaları, Bambu Studio (Bambu Lab P2S / PETG) ayarları ve montaj talimatları için [`cad/README.md`](cad/README.md) rehberini inceleyebilirsiniz.

* **Sıfır-Metal PETG Muhafazalar:** Manyetometre sapmalarını önlemek için metal vida kullanılmaz; tüm kutular `0.20 mm` katman yüksekliğinde PETG filamentle basılır ve M3 naylon vida/somunlarla birleştirilir.
* **Yatay Kayış Yerleşimi:** 3 adet IMU kutusu elastik göğüs/bel kayışlarına yatay olarak takılır; 8-pin kablo çıkışları aşağıya (bele/zemine), kapalı düz üst kenar ise yukarıya (başa) bakar.
* **Dokunsal Konum İşaretleri:** Kapak dış yüzeylerine `0.40 mm` (2 katman) derinliğinde içe oyma (`Cut`) yöntemiyle **T1–T2 için `↑`**, **T12 için `○`**, **S1 için `↓`** sembolleri işlenmiştir.
* **Haptik Amplifikatör Diskleri:** 1027 coin motorlar `%100` dolu `Ø 20 mm` bombeli PETG disk yuvalarına sabitlenir; arka yüzlerine yapıştırılan `2 mm` EVA sünger titreşimi doğrudan cilde yönlendirir.

---

## 7. Depo Klasör Yapısı

```text
ReMove-Wearable-Feedback/
├── firmware/
│   └── remove_esp32s3/         # ESP32-S3 ana yazılımı (.ino)
├── cad/
│   ├── 3mf/                    # Bambu Studio hazır baskı tablaları (PETG profilli)
│   ├── stl/                    # Evrensel 3B modeller (GitHub 3B önizleme uyumlu)
│   └── README.md               # 3B baskı parametreleri ve montaj rehberi
├── docs/
│   ├── images/                 # Prototip, devre, web paneli ve klinik rapor görselleri
│   ├── pin_haritasi.md         # Detaylı GPIO, FR4 delik ve kablo bağlantı haritası
│   └── malzeme_listesi.md      # Tam malzeme listesi (BOM)
└── README.md                   # Proje vitrini ve genel dokümantasyon
```

---

## 8. Kurulum ve Derleme (Arduino IDE)

Kod, harici bir `Adafruit_BNO08x` kütüphanesi gerektirmez; ESP32 Arduino çekirdeğiyle gelen standart `SPI`, `SD`, `WiFi` ve `WebServer` kütüphanelerini kullanır.

1. Arduino IDE'de **ESP32 by Espressif Systems** kart paketini kurun.
2. `firmware/remove_esp32s3/` klasöründeki `.ino` dosyasını açın.
3. **Araçlar (Tools)** menüsünden aşağıdaki kart yapılandırmasını seçin:
   * **Board:** `ESP32S3 Dev Module`
   * **Flash Size:** `16MB (128Mb)`
   * **PSRAM:** `OPI PSRAM`
   * **USB CDC On Boot:** `Enabled` *(Seri monitör çıktısı için)*
4. Kartı USB-C üzerinden bağlayıp uygun COM portunu seçin ve **Yükle (Upload)** butonuna basın.

---

## 9. Kullanım ve Klinik Seans İş Akışı

1. **Güç ve Açılış Doğrulaması:** Ünite 4 üzerindeki anahtarı **ON** konumuna getirin. Başlangıçta motorların sırayla kısa titreşim vermesi ve MicroSD onay uyarısı donanımın hazır olduğunu gösterir.
2. **Manyetometre Kalibrasyonu (`K:3/3`):** Metal yüzeylerden ve dizüstü bilgisayardan en az `50 cm` uzakta durarak IMU kutularını 10–15 saniye boyunca havada "8" çizer gibi tüm eksenlerde hareket ettirin; web panelinde her 3 sensörün de `K:3/3` durumuna ulaştığını doğrulayın.
3. **Web Paneline Bağlanma:** Telefon veya bilgisayardan **`ReMove_Panel`** Wi-Fi ağına bağlanın ve tarayıcıda **`http://192.168.4.1`** adresini açın.
4. **Klinik Parametrelerin Ayarlanması:**
   * Vücut üzerinde yapılan gerçek seanslarda anlık öksürük veya sarsıntı kaynaklı yanlış tetiklemeleri önlemek için **Süre Filtresini `300 – 500 ms`** aralığına ayarlayıp **Eşikleri Uygula** butonuna basın.
   * İlgili egzersiz için bölge bazlı açı eşiklerini belirleyin.
5. **Duruş Sıfırlama (Tare) ve Kayıt:** Kullanıcı nötr/dik pozisyondayken paneldeki **Sıfırla (Tare)** butonuna (veya harici `GPIO 16` butonuna) basın, ardından seans kaydını başlatın.
6. **Rapor Alma:** Seans sonunda panel üzerinden tek tıkla zaman çizelgeli Türkçe **`.xls` özet raporunu** ve **20 Hz `.csv` ham kinematik verisini** indirin.

---

## 10. Doğrulanmış Sistem Performansı

Prototip donanımı üzerinde gerçekleştirilen 87,19 saniyelik tam sistem doğrulama seansından (`hasta1_seans1_TR.csv` & `hasta1_seans1_RAPOR.xls`) elde edilen ölçüm sonuçları:

| Performans Metriği | Ölçülen Değer | Not |
| :--- | :---: | :--- |
| **Toplam Kayıt Satırı (20 Hz)** | `1.732 satır` | 87,19 sn kesintisiz kayıt |
| **Ortalama Örnekleme Aralığı** | `50,34 ms` | Medyan: `50,00 ms` · Maksimum: `63,00 ms` |
| **Zamanlama Standart Sapması** | `1,24 ms` | 75 ms üzeri gecikme: `0` |
| **SPI Paket Hatası / Watchdog Sıfırlaması** | `0` / `0` | 3× BNO085 + MicroSD eşzamanlı |
| **Çoklu Yön & Motor Doğrulaması** | `17 epizot` | Tekil (`100/010/001`) ve eşzamanlı (`111/101/011`) |
| **Rapor – Ham Veri Satır Hizası** | `0 satır kayma` | Epizot indeksleri ile 20 Hz tablo birebir eşleşti |

Geliştirici üzerinde gerçekleştirilen 87,19 saniyelik tam sistem doğrulama seansının ham verisi ve otomatik raporu [`docs/sample_data/`](docs/sample_data/) klasöründe incelenebilir *(gerçek hasta verisi içermez)*:

* **20 Hz Ham Kinematik Veri:** [`docs/sample_data/hasta1_seans1_TR.csv`](docs/sample_data/hasta1_seans1_TR.csv)
* **Otomatik Türkçe Klinik Rapor:** [`docs/sample_data/hasta1_seans1_RAPOR.xls`](docs/sample_data/hasta1_seans1_RAPOR.xls)
---

## 11. Yol Haritası

- [x] 3× BNO085 kütüphane bağımsız SPI2 SHTP sürücüsü ve Watchdog kurtarma
- [x] İzole SPI3 WeMos MicroSD 20 Hz kayıt altyapısı
- [x] 3× 1027 motor 20 kHz sessiz PWM sürücü katı ve LC güç filtresi
- [x] Yük paylaşımlı TP4056 + NDP6020P + Pololu 3.3V güç katı
- [x] Sıfır-metal PETG 3B muhafazalar, yatay kayış ergonomisi ve `cad/` (`.stl` / `.3mf`) dokümantasyonu
- [x] Kablosuz `ReMove_Panel` web arayüzü ve `.csv` / `.xls` klinik raporlama
- [x] Detaylı pin haritası (`docs/pin_haritasi.md`) ve malzeme listesi (`docs/malzeme_listesi.md`)
- [ ] Harici `GPIO 16` Tare butonu ve opsiyonel WS2812B durum LED'i kapak entegrasyonu
- [ ] Pilot kullanıcı grubu ile saha / klinik uygulanabilirlik değerlendirmesi

---

## 12. Geliştirici

* **Burak Demirkol** — Donanım Mimarisi, Gömülü Yazılım (ESP32-S3) & 3B Muhafaza Tasarımı · [@talbion1](https://github.com/talbion1)

> *Bu depo, inme rehabilitasyonuna yönelik giyilebilir vibrotaktil geri bildirim sistemi Ar-Ge ve prototipleme çalışmaları kapsamında geliştirilmektedir. Klinik kullanım ve tıbbi karar verme amacıyla tek başına bir tıbbi cihaz yerine geçmez.*