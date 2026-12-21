# ReMove — 3B Baskı Muhafazaları ve Mekanik Tasarım (`cad/`)

Bu klasör, **ReMove** giyilebilir vibrotaktil postür geri bildirim sisteminin tüm 3B baskı muhafaza ve haptik disk dosyalarını içerir. Tüm parçalar **sıfır metal (anti-manyetik)** prensibiyle, **BNO085** 9-eksen manyetometrelerinde sapma oluşturmamak ve alkol/dezenfektan ile silinebilmek üzere **PETG** filament için tasarlanmıştır.

---

## 1. Klasör ve Dosya Yapısı

| Klasör | Format | Açıklama |
| :--- | :---: | :--- |
| `cad/stl/` | `.stl` | Evrensel 3B modeller — GitHub web arayüzünde doğrudan döndürülebilir 3B önizleme sunar ve tüm dilimleyicilerle uyumludur. |
| `cad/3mf/` | `.3mf` | Bambu Studio hazır proje tablaları — PETG profili, destek/brim ayarları, dolgu oranları ve kapak işaretleri gömülüdür. |

### Baskı Tablaları Özeti

| Sıra | Dosya Adı | İçerik | Dış Boyut (mm) | Hacim | Destek | Dolgu |
| :---: | :--- | :--- | :---: | :---: | :---: | :---: |
| **0** | `0_ON_TEST_HyperPETG_Tolerans_15dk` | M3 somun, buton kulesi, Type-C ve 1027 motor cebi hızlı tolerans testi (~15 dk) | `52.0 × 34.0 × 10.4` | `14.9 cm³` | Kapalı | `%25` |
| **1** | `1_TABLA_DestekACIK_Tum_Govdeler_4Parca` | Ünite 4 Üst Kat + 3× IMU ana gövde kutusu (T1–T2, T12, S1) | `210.6 × 197.0 × 35.5` | `174.2 cm³` | **Açık** | `%25` |
| **2** | `2_TABLA_DestekKAPALI_AltKat_ve_Tum_Kapaklar_6Parca` | Ünite 4 Alt Kat (TP4056) + Ünite 4 Kapağı + 3× IMU Kapağı (6 parça) | `246.5 × 211.2 × 29.6` | `116.2 cm³` | Kapalı | `%25` |
| **3** | `3_TABLA_Yuzde100Dolu_3xMotor1027_Diski` | 3× `Ø 20 mm` bombeli 1027 coin titreşim motoru amplifikatör diski | `72.0 × 20.0 × 4.4` | `3.0 cm³` | Kapalı | **`%100`** |

> **Öneri:** Ana tablalara geçmeden önce `0_ON_TEST` bloğunu basıp elinizdeki DIN 934 M3 plastik somunların, 12×12 mm butonun, USB-C fişinin ve 1027 motorun (`10.5 mm` cep) toleransını doğrulayın. Darlık varsa dilimleyiciden yalnızca *X-Y hole compensation* ayarı ile tüm tablaları tek seferde uyarlayabilirsiniz.

---

## 2. Bambu Studio Baskı Parametreleri

Referans baskılar **Bambu Lab P2S** (`256 × 256 mm` tabla, **Textured PEI Plate**, **0.4 mm nozul**) üzerinde **`Generic PETG HF`** ve **`0.20mm Standard @BBL P2S`** temel profiliyle doğrulanmıştır.

### Ortak Filament ve Dayanım Ayarları

| Bölüm / Sekme | Ayar | Değer | Not |
| :--- | :--- | :---: | :--- |
| **Filament** | Nozul / Tabla Sıcaklığı | `245 °C` / `75–80 °C` | Kullanılan PETG makara etiket aralığına göre doğrulayın |
| **Filament** | Flow Ratio | `0.97` | Somun yuvalarında ve geçmelerde aşırı taşmayı önler |
| **Process** | Advanced | **Açık** | Destek Z mesafesi ve duvar geçiş kontrolü için gerekli |
| **Quality** | Avoid crossing walls | **Açık** | PETG ipliklenmesini (stringing) soket pencerelerinden uzak tutar |
| **Strength** | Wall loops | **4** | İnce duvar ve kayış halkalarında kırılma direnci sağlar |
| **Strength** | Top / Bottom shell layers | **5 katman (`1.0 mm`)** | Kapak oyma ve vida baskı noktalarını güçlendirir |
| **Strength** | Sparse infill | **%25 Gyroid** | **3. Tabla (Motor Diskleri) için `%100` dolu** basılmalıdır |

### Sadece `1_TABLA` (Gövdeler) İçin Ek Destek ve Brim Ayarları

| Sekme | Ayar | Değer | Açıklama |
| :--- | :--- | :---: | :--- |
| **Support** | Enable support | **Açık** | Soket pencereleri ve somun yuvaları için |
| **Support** | Type | `tree(auto)` | Kolay temizlenen ağaç destek |
| **Support** | On build plate only | **Açık** | Kutu iç yüzeylerinde gereksiz destek izini önler |
| **Support** | Top Z distance | **`0.25 mm`** | PETG desteğinin tavan yüzeyine kaynamadan ayrılması için kritik |
| **Others** | Brim type / width | `Outer brim only` / `4 mm` | Uzun gövdelerde köşe kalkmasını (warping) engeller |

---

## 3. IMU Kapak İşaretleri (`↑` / `○` / `↓`)

3 IMU kutusunun klinik kurulum sırasında karışmaması için `2_TABLA`'daki 3 IMU kapağının tablayla temas eden dış üst yüzeyine (`Z = 0`) **`0.40 mm` (2 katman) derinliğinde içe oyma (`Cut`)** uygulanır. Kapak et kalınlığı `2.40 mm` olduğundan altta `2.00 mm` tam dolu plastik kalır; sırt yaslandığında batma yapmaz ve kolayca temizlenir.

| Kutu | Anatomik Bölge | Kapak Boyu | Sembol | Hizalama Referansı |
| :--- | :--- | :---: | :---: | :--- |
| **Kutu 1 (IMU 1)** | T1–T2 (Üst Sırt) | `78.90 mm` | **`↑`** | Ok ucu tek ayaklı (boş köşeli / soket) uca bakar |
| **Kutu 2 (IMU 2)** | T12 (Orta Sırt) | `77.65 mm` | **`○`** | Simetrik içi boş halka (3. katman köprüsü sarkmadan kapanır) |
| **Kutu 3 (IMU 3)** | S1 (Pelvis / Alt Bel) | `84.50 mm` | **`↓`** | Ok ucu çift ayaklı (soketsiz) uca bakar |

---

## 4. Montaj ve Mekanik Notlar

* **Sıfır-Metal Kuralı:** IMU kutularında (Kutu 1, 2, 3) manyetometre parazitini önlemek için kesinlikle metal vida kullanılmaz; yalnızca **M3 naylon (plastik) vida ve DIN 934 plastik somun** kullanılır.
* **Haptik Disk ve Yalıtım:** 1027 coin titreşim motorları `%100` dolu `Ø 20 mm` PETG disk yuvalarına sabitlenir. Titreşimin dışa kaçmasını önlemek için diskin arka yüzüne **`2 mm` EVA sünger** yapıştırılır ve her motor diski ilgili IMU kutusundan en az **3–5 cm** uzağa yerleştirilir.
* **Kablo Yönetimi:** Kablo çıkışları daralan makaronla gerilim korumasına alınır; artan kablo boyu manyetik döngü oluşturmaması için yuvarlak sarılmadan düz **"S" (zikzak)** şeklinde katlanır.
* **Bakım ve Depolama:** PETG nem çektiğinde yüzey pürüzü ve ipliklenme artar; baskı öncesinde filamentin kuru olduğundan emin olun.