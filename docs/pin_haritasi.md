# ReMove — Donanım Pin Haritası ve Bağlantı Standardı

Bu doküman, **ReMove (v4.3)** sistemindeki **ESP32-S3 (N16R8)** ana denetleyicisi, **3× BNO085 (SPI2)** IMU üniteleri, **WeMos MicroSD (SPI3)** kayıt modülü, **3× 1027 titreşim motoru**, kapak **Tare butonu + WS2812B RGB LED** arayüzü ve **5.2 × 17.2 cm FR4** ana kart (Ünite 4) üzerindeki tüm elektriksel bağlantıları tanımlar.

> **Modüler Tak-Çıkar Tasarım:** ESP32-S3, Pololu regülatör, WeMos MicroSD, 3× BNO085 sensörü ve 3× titreşim motoru; dişi header ve kilitli JST-XH soketler üzerinden bağlandığı için olası bir arızada lehim gerektirmeden kolayca değiştirilebilir.

---

## 1. Ünite 4 Dış Bağlantı Portları ve Fiziksel Arayüz

| Sağ Yan: 3× 8-Pin IMU & MicroSD Yuvası | Sol Yan: 3× Motor Soketi & Gömülü ON/OFF | Alt Uç: USB Type-C Şarj Portu |
| :---: | :---: | :---: |
| <img src="images/07_unite4_yan_soketler.jpg" alt="Ünite 4 Sağ Yan 8-Pin IMU ve MicroSD Soketleri" width="100%"> | <img src="images/19_unite4_motor_ve_guc_anahtari.jpg" alt="Ünite 4 Sol Yan Motor Soketleri ve Korumalı ON/OFF Anahtarı" width="100%"> | <img src="images/08_unite4_usbc_port.jpg" alt="Ünite 4 Alt Uç USB Type-C Şarj Girişi" width="100%"> |

* **Korumalı Gömülü ON/OFF Anahtarı:** Kullanıcının sandalyeye yaslanması sırasında cihazın yanlışlıkla kapanmasını önlemek amacıyla sürgülü anahtar (`A54–A55`) sol yan duvarda motor soketlerinin hemen yanındaki gömülü aralıktan ince uçlu bir aletle kontrol edilir.

---

## 2. ESP32-S3 (N16R8) GPIO Özeti

| Alt Sistem | Sinyal | ESP32-S3 GPIO | Donanım / Pasif Koruma |
| :--- | :--- | :---: | :--- |
| **SPI2 (IMU Ortak)** | `SCK` (BNO `SCL`) | `GPIO 12` | Her IMU koluna ayrı `33 Ω` seri direnç (3 adet) + kenar yumuşatma |
| **SPI2 (IMU Ortak)** | `MISO` (BNO `SDA`) | `GPIO 13` | `33 Ω` seri direnç |
| **SPI2 (IMU Ortak)** | `MOSI` (BNO `DI`) | `GPIO 11` | `33 Ω` seri direnç |
| **SPI2 (IMU Ortak)** | `RST` (Ortak Reset) | `GPIO 15` | `10 kΩ` pull-up (`+3.3V`) |
| **IMU 1 (T1–T2)** | `CS1` / `INT1` | `GPIO 10` / `GPIO 6` | Her iki hatta `10 kΩ` pull-up (`+3.3V`) |
| **IMU 2 (T12)** | `CS2` / `INT2` | `GPIO 9` / `GPIO 5` | Her iki hatta `10 kΩ` pull-up (`+3.3V`) |
| **IMU 3 (S1)** | `CS3` / `INT3` | `GPIO 14` / `GPIO 7` | Her iki hatta `10 kΩ` pull-up (`+3.3V`) |
| **SPI3 (MicroSD)** | `MOSI` / `SCK` / `MISO` / `CS` | `38` / `39` / `40` / `21` | `CS` üzerinde `10 kΩ` pull-up; `100 nF + 10 µF` dekuplaj |
| **Haptik (20 kHz PWM)** | `Motor M1` (T1–T2) | `GPIO 1` | `33 Ω` seri Gate + `10 kΩ` pull-down + `IRLZ44NPBF` + `1N5819` |
| **Haptik (20 kHz PWM)** | `Motor M2` (T12) | `GPIO 2` | `33 Ω` seri Gate + `10 kΩ` pull-down + `IRLZ44NPBF` + `1N5819` |
| **Haptik (20 kHz PWM)** | `Motor M3` (S1) | `GPIO 42` | `33 Ω` seri Gate + `10 kΩ` pull-down + `IRLZ44NPBF` + `1N5819` |
| **Kapak Arayüzü** | Harici Tare Butonu / Yedek BOOT | `GPIO 16` / `GPIO 0` | `INPUT_PULLUP` (1 sn basılı tutma korumalı) |
| **Kapak Arayüzü** | WS2812B RGB Durum LED'i (`DIN`) | `GPIO 18` | `+3.3V` besleme (3.3V lojik uyumlu) |

> **Yasaklı Pin Kuralı (N16R8 OPI PSRAM & Strapping):** `GPIO 0, 3, 19, 20, 35, 36, 37, 43, 44, 45, 46` pinlerine harici donanım bağlanmaz (`GPIO 35–37` dahili OPI PSRAM tarafından kullanılır).

---

## 3. Kapak Tare Butonu ve WS2812B RGB Durum LED'i

| Kapak Arayüzü: Beyaz LED (Tare Tamamlandı) | Kapak Arayüzü: Sarı LED (Açılış / Sensör Kontrolü) |
| :---: | :---: |
| <img src="images/02_unite4_on_yuz_beyaz_led.jpg" alt="Ünite 4 Ön Yüz Mavi Tare Butonu ve Beyaz LED" width="100%"> | <img src="images/03_unite4_on_yuz_sari_led.jpg" alt="Ünite 4 Ön Yüz Mavi Tare Butonu ve Sarı LED" width="100%"> |

| Bileşen | Uç | FR4 Sütun & Sıra | ESP32-S3 Pini | Montaj Notu |
| :--- | :--- | :---: | :---: | :--- |
| **WS2812B RGB LED** | `DIN` (`IN`) | `J12` *(veya `H12`)* | `GPIO 18` (`I12`) | Mutlaka veri giriş (`IN/DIN`) ucuna bağlanır |
| **WS2812B RGB LED** | `VCC` / `GND` | Sıra 12 `+` / `-` barası | `+3.3V` / `GND` | Pilde doğrudan `+3.3V` barasından çalışır |
| **12×12 mm Tare Butonu** | 1. Bacak / 2. Çapraz Bacak | `J14` / Sıra 14 `-` barası | `GPIO 16` (`I14`) / `GND` | Harici direnç gerekmez (`INPUT_PULLUP`) |

---

## 4. Kesinleştirilmiş Kutu, Kablo ve Ünite 4 Soket Eşleşmesi

Ünite 4 ana kartı (`5.2 × 17.2 cm`, 63 sıralı FR4) üzerinde **Sıra 1** ESP32-S3 USB-C kenarı, **Sıra 63** ise Li-Po batarya giriş kenarıdır.

| Ünite / Bölge | Kapak İşareti | 8-Pin IMU Soketi & Kablo (Sağ / J Kenarı) | 2-Pin Motor Soketi & Kablo (Sol Kenar) |
| :--- | :---: | :--- | :--- |
| **Ünite 1 — Üst Sırt (T1–T2)** | `1` ve `↑` | **Siyah** (En uzun) · Soket 1 (`J37–J44`) · `CS:10 / INT:6` | **Kırmızı** (Uzun) · `M1` (`Sıra 36–37`) · `GPIO 1` |
| **Ünite 2 — Orta Sırt (T12)** | `2` ve `↑` | **Mavi** (Orta boy) · Soket 2 (`J46–J53`) · `CS:9 / INT:5` | **Mavi** (Uzun) · `M2` (`Sıra 41–42`) · `GPIO 2` |
| **Ünite 3 — Alt Bel (S1)** | `3` ve `↑` | **Kırmızı** (En kısa) · Soket 3 (`J55–J62`) · `CS:14 / INT:7` | **Siyah** (Kısa) · `M3` (`Sıra 46–47`) · `GPIO 42` |

> **Kablo Eşleştirme Notu:** Ünite 1 (Siyah IMU + Kırmızı Motor) ve Ünite 3 (Kırmızı IMU + Siyah Motor) makaron renkleri çapraz eşleşmiştir. Saha kurulumunda karışıklık olmaması için motor disklerinin arka yüzleri `1`, `2`, `3` olarak işaretlenmiştir.

---

## 5. 8-Pin JST-XH Kablo Standardı ve Tak-Çıkar Bağlantı

| 8-Pin Tak-Çıkar IMU Soket Detayı | Ünite 4 FR4 Ana Kart Arka Lehim Yüzü |
| :---: | :---: |
| <img src="images/10_imu_tak_cikar_soket.jpg" alt="IMU Kutusu 8-Pin JST-XH Tak-Çıkar Soketi" width="100%"> | <img src="images/06_unite4_lehim_yuzu.jpg" alt="Ünite 4 FR4 Ana Kart Arka Lehim Yüzü ve Batarya" width="100%"> |

Üç IMU kablosunda da Pin 1'den Pin 8'e sinyal sırası birebir aynıdır:

| Pin No | Sinyal | Standart Tel Rengi | Kablolama Kuralı |
| :---: | :--- | :--- | :--- |
| **1** | `+3.3V` | Kırmızı | Yerel `100 nF + 10 µF` dekuplaj kondansatörleri ile filtrelenir |
| **2** | `GND` | Siyah | **Pin 3 (`SCK`) ile burulu çift** (her 5 cm'de 2–3 tur) |
| **3** | `SCK` | Sarı | Yalnızca `GND` ile burulur; asla `MOSI`/`MISO` ile burulmaz |
| **4** | `MISO` | Yeşil | Düz hat |
| **5** | `MOSI` | Mavi | Düz hat |
| **6** | `CS` | Turuncu | Kart üzerinde `10 kΩ` pull-up |
| **7** | `INT` | Mor | Kart üzerinde `10 kΩ` pull-up |
| **8** | `RST` | Beyaz | Ortak reset hattı (`10 kΩ` pull-up) |

---

## 6. Ünite 4 Sağ Yaka (SPI2 Dağıtım) Delik Haritası (`F–J`, Sıra `30–62`)

| Sıra | Görev | Bağlantı Özeti |
| :---: | :--- | :--- |
| **30** | `MOSI` Giriş | `F30 ← ESP32 IO11` · `33 Ω`: `G30 → G33` |
| **31** | `MISO` Giriş | `F31 ← ESP32 IO13` · `33 Ω`: `H31 → H34` |
| **33** | `MOSI` Dağıtım | `G33` üzerinden 3 sokete (`F41`, `F50`, `F59`) |
| **34** | `MISO` Dağıtım | `H34` üzerinden 3 sokete (`F40`, `F49`, `F58`) |
| **35** | Ortak `RST` | `H35 ← IO15` · `10 kΩ` (`I35 → +3.3V`) · 3 sokete (`F44`, `F53`, `F62`) |
| **36** | `SCK` Ana Durak | `H36 ← IO12` · `33 Ω #1`: `G36 → G39` · Dağıtım: `F36 → F45`, `I36 → F54` |
| **37–44** | **Soket 1 (T1–T2)** | `J37–J44` (Pin 1→8) · `CS10` (`42`), `INT6` (`43`) + `10 kΩ` pull-up |
| **45** | `SCK` Durak #2 | `F45 ← F36` · `33 Ω #2`: `G45 → G48` |
| **46–53** | **Soket 2 (T12)** | `J46–J53` (Pin 1→8) · `CS9` (`51`), `INT5` (`52`) + `10 kΩ` pull-up |
| **54** | `SCK` Durak #3 | `F54 ← I36` · `33 Ω #3`: `G54 → G57` |
| **55–62** | **Soket 3 (S1)** | `J55–J62` (Pin 1→8) · `CS14` (`60`), `INT7` (`61`) + `10 kΩ` pull-up |

---

## 7. 3× BNO085 Sensör Kartı Yerleşimi

Her BNO085 breakout kartında SPI modunu aktif etmek için **`P0` ve `P1` pinleri `+3.3V`'a köprülenir**. İkinci `5.2 × 17.2 cm` FR4 plaket 3 parçaya kesilerek hazırlanmıştır:

| Kart | Sıra Aralığı | 8-Pin 90° Soket (`J`) | Dekuplaj (`100 nF + 10 µF`) | BNO085 6+6 Dişi Header |
| :--- | :---: | :---: | :---: | :---: |
| **1. Kart (Üst — T1–T2)** | `1 – 19` | `J1 – J8` | Sıra `9 – 10` | Sıra `12 – 17` |
| **2. Kart (Orta — T12)** | `21 – 41` | `J21 – J28` | Sıra `29 – 30` *(30–31 bara köprülü)* | Sıra `33 – 38` *(32. vida deliği açık)* |
| **3. Kart (Alt — S1)** | `43 – 63` | `J43 – J50` | Sıra `51 – 52` | Sıra `54 – 59` *(63. vida deliği açık)* |

---

## 8. Güç, Yük Paylaşımı ve Haptik Filtre Katı

* **Yük Paylaşımı (Load Sharing):** `TP4056` Type-C şarj modülü, `NDP6020P` P-MOSFET (`10 kΩ` Gate–GND direnci) ve `1N5819` Schottky diyot ile beslenir; USB takılıyken sistem harici 5V üzerinden çalışır, batarya bağımsız şarj olur.
* **Voltaj Regülasyonu:** `Pololu PL-2872 (S9V11F3S5)` buck-boost regülatörü tüm dijital sisteme kararlı `+3.3V` sağlar (çıkışında `100 nF` filtre).
* **Motor LC Filtresi:** 3 motorun ortak `+3.3V` besleme hattı, dijital sensör hattından **`10 µH` bobin + `470 µF` elektrolitik kondansatör** ile izole edilir; her motor soketinde ayrıca `100 nF` yüksek frekans kondansatörü ve `1N5819` serbest geçiş diyodu bulunur.
* **Güvenlik Kuralı:** Sürgülü anahtar `ON` konumundayken ESP32-S3'ün kendi USB-C portuna kablo bağlanmamalıdır; şarj işlemi daima kutu alt ucundaki korumalı TP4056 Type-C portundan, yazılım yükleme ise ESP32-S3 yuvadan çıkarılarak yapılmalıdır.