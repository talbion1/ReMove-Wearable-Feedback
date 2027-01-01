# ReMove — Malzeme Listesi (BOM)

Bu liste, **ReMove (v4.3)** giyilebilir vibrotaktil postür geri bildirim sisteminin tam çalışan 4 üniteli (1× Ana Kontrol Ünitesi + 3× IMU Ünitesi) prototipini üretmek için gereken tüm elektronik, pasif, kablolama ve mekanik bileşenleri içerir.

---

## 1. Aktif Elektronik Modüller ve Enerji

| Bileşen | Adet | Teknik Özellik / Model | Kullanım Amacı |
| :--- | :---: | :--- | :--- |
| **Mikrodenetleyici** | 1 | ESP32-S3 DevKitC-1 (`N16R8`, 16MB Flash, 8MB OPI PSRAM) | Ana kontrol, çift SPI, 20 kHz PWM ve Wi-Fi AP Web Paneli |
| **9-DOF IMU Sensör** | 3 | Adafruit BNO085 (ARM Cortex-M0 sensör füzyonu) | T1–T2, T12 ve S1 omurga kuaterniyon yönelim ölçümü |
| **MicroSD Modülü** | 1 | WeMos D1 Mini MicroSD Shield | İzole SPI3 hattında 20 Hz seans veri kaydı |
| **MicroSD Kart** | 1 | 32 GB MicroSDHC (Class 10, `FAT32`) | `.csv` ham veri, `.xls` rapor ve görsel karne depolama |
| **3.3V Regülatör** | 1 | Pololu PL-2872 (`S9V11F3S5` Step-Up/Step-Down) | Batarya voltajı düşse dahi kararlı `+3.3V` besleme |
| **Şarj Modülü** | 1 | TP4056 Type-C (Korumalı Li-Po Şarj Kartı) | Batarya şarjı, aşırı deşarj ve kısa devre koruması |
| **Li-Po Batarya** | 1–2 | 3.7V `2500 mAh` Li-Po (~40 × 60 mm) | Taşınabilir enerji kaynağı (~11 saat kesintisiz çalışma) |
| **Titreşim Motoru** | 3 | `1027` Coin Titreşim Motoru (3V, Ø 10 mm × 2.7 mm) | Bölgesel vibrotaktil geri bildirim (+1 yedek önerilir) |
| **Güç Anahtarı** | 1 | 90° Sürgülü Switch (ON / OFF) | Ünite 4 sol kenarda gömülü ana güç kesici |
| **Kapak Tare Butonu** | 1 | `12 × 12 × 7.3 mm` Tactile Push Buton + Mavi Kapak | Kapak üzerinden tek tuşla `0°` duruş sıfırlama (`GPIO 16`) |
| **Durum LED'i** | 1 | WS2812B Tekli Adreslenebilir RGB LED Modülü | Açılış, hazır, sıfırlama ve uyarı durumu göstergesi (`GPIO 18`) |

---

## 2. Yarı İletkenler ve Pasif Bileşenler (Aktif Devre Adetleri)

| Bileşen | Değer / Kod | Adet | Devredeki Görevi |
| :--- | :--- | :---: | :--- |
| **P-Kanal MOSFET** | `NDP6020P` (TO-220, Lojik Seviye) | 1 | USB / Batarya otomatik yük paylaşımı (Load Sharing) |
| **N-Kanal MOSFET** | `IRLZ44NPBF` (TO-220, Lojik Seviye) | 3 | 3 adet titreşim motoru için 20 kHz PWM anahtarlama |
| **Schottky Diyot** | `1N5819` | 4 | 1× yük paylaşım katı + 3× motor ters EMF koruması |
| **Direnç (Seri)** | `33 Ω` Metal Film | 8 | 3× IMU `SCK` + 1× `MOSI` + 1× `MISO` + 3× Motor Gate |
| **Direnç (Pull-Up/Down)** | `10 kΩ` Metal Film | 12 | 1× `NDP6020P` Gate + 6× IMU `CS`/`INT` + 1× Ortak `RST` + 1× SD `CS` + 3× Motor Gate–GND |
| **Seramik Kondansatör** | `100 nF` (104) | 8 | 3× BNO085 + 3× Motor soketi + 1× Pololu çıkış + 1× MicroSD |
| **Kondansatör** | `10 µF` | 4 | 3× BNO085 yerel dekuplaj + 1× MicroSD güç filtresi |
| **İndüktör (Bobin)** | `10 µH` | 1 | Motor LC güç filtresi (dijital hattan parazit izolasyonu) |
| **Elektrolitik Kondansatör** | `470 µF` | 1 | Motor LC güç filtresi ve ani akım tamponu |

---

## 3. Plaket, Konnektör ve Kablolama

| Bileşen | Adet / Miktar | Detay |
| :--- | :---: | :--- |
| **FR4 Delikli Plaket** | 2 (+1 yedek) | `5.2 × 17.2 cm` (63 sıra, çift taraflı) — 1 tam Ünite 4, 1 adet 3'e bölünmüş IMU kartı |
| **Dişi Header (180°, 2.54 mm)** | 2–3 şerit (`1×40`) | ESP32-S3 (`2×22`), 3× BNO085 (`6×6`) ve Pololu (`1×5`) tak-çıkar yuvaları |
| **Erkek Header (180°, 2.54 mm)** | 1 şerit (`1×40`) | WeMos MicroSD ve TP4056 sabitleme pinleri |
| **8-Pin JST-XH (2.54 mm)** | 6 Erkek 90° + 6 Dişi | Ünite 4 ve 3× IMU arasındaki sökülebilir SPI2 bağlantıları |
| **2-Pin JST-XH (2.54 mm)** | 4 Erkek 90° + 4 Dişi | 3× Titreşim motoru + 1× Li-Po batarya bağlantısı |
| **Silikon Kablo** | ~10–22 m | `26 AWG` esnek çok renkli silikon kablo |
| **Isıyla Daralan Makaron** | 1 Set (3 Boy) | İnce (`Ø 1.5–2 mm`), Orta (`Ø 4–5 mm`), Geniş (`Ø 6–10 mm` — kablo demeti ve MOSFET kulak yalıtımı) |

---

## 4. Mekanik, 3B Baskı ve Giyilebilir Entegrasyon

| Bileşen | Miktar | Detay |
| :--- | :---: | :--- |
| **PETG Filament** | ~1 Makara (~310 cm³ baskı) | Ünite 4 iki katlı kutusu, 3× IMU kutusu ve 3× Ø 20 mm haptik disk (sıfır metal / anti-manyetik) |
| **Naylon Vida ve Somun** | 1 Set (`M3`) | DIN 934 plastik somun ve M3 naylon vidalar (manyetometre parazitini önlemek için metal vida kullanılmaz) |
| **EVA Sünger** | `2 mm` şerit | Motor disklerinin arka yüzünde titreşimi cilde yönlendiren akustik/mekanik yalıtım |
| **Elastik Kayış & Cırt Bant (Velcro)** | 1 Set | T1–T2, T12 ve S1 yatay kutu sabitleme kayışları ve kablo düzenleme |