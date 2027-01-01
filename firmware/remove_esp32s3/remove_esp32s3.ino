// ============================================================================
// ReMove v4.3 — Final Klinik Postur, Canli Sag Durum Tablosu & Zoomlu Grafik
// - Ana ekranda her zaman gorunur sag "Canli Durum & Korumalar" tablosu (kirmizi uyari)
// - Gorsel Karnede zoom/pan/serileri ac-kapa destekli etkilesimli zaman grafigi
//   (Saatlik -> Dakikalik -> Saniyelik otomatik X-ekseni + dinamik Y-ekseni)
// - 2 Kademeli Watchdog (1.5s Yumusak -> 4s Sert), Hizli Hareket & 400ms Korleme
// - WiFi.setSleep(false), tek gecisli CSV analizi, Uzun Seans Akilli Excel
// - Dogrulanmis sabit pinler: 1:(CS10/INT6), 2:(CS9/INT5), 3:(CS14/INT7)
// - Arduino IDE 1.8.19 (ctags) & ESP32 Core 3.3.12 / 2.x %100 uyumlu
// ============================================================================

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// =========== 0. VERI YAPILARI (ARDUINO 1.8.x ICIN EN USTTE) =================
struct Quaternion {
  float w, x, y, z;
};

struct SensorEsik {
  float one;
  float arka;
  float yan;
  float don;
  bool  aktif;
};

struct Epizot {
  float    basSn;
  float    bitSn;
  uint32_t basDataIdx;
  float    tepeAci;
  char     sebep[44];
  char     motorMask[4];
};

struct KorumaKayit {
  float sn;
  char  tur[24];
  char  detay[44];
};

struct DiagOlay {
  uint32_t upSn;
  uint8_t  tip; // 0:KALIBRASYON, 1:KORUMA, 2:WATCHDOG, 3:HATA
  char     mesaj[76];
};

struct CsvAnaliz {
  uint32_t totalRows;
  uint32_t errRows;
  uint32_t regErr[3];
  float    durSn;
  float    maxOn[3];
  float    maxYan[3];
  float    maxDon[3];
  float    maxKifoz;
  uint32_t kalSum[3];
  uint32_t kal3[3];
  uint32_t kalLow[3];
  uint32_t korHizSatir;
  uint32_t korBlkSatir;
  uint32_t korKalSatir;
  uint32_t korWdYum;
  uint32_t korWdSert;
  uint16_t epCount;
  Epizot   eps[200];
  uint16_t korCount;
  KorumaKayit korOlay[80];
  char     izoAd[28];
};

// ======================= 1. DOGRULANMIS DONANIM PINLERI =====================
#define BNO_SCK_PIN    12
#define BNO_MISO_PIN   13
#define BNO_MOSI_PIN   11
#define BNO_RST_PIN    15
#define BNO_SPI_HZ     100000

#define IMU1_CS_PIN    10   // 1: Ust Sirt (T1-T2) · Siyah 8P
#define IMU1_INT_PIN   6
#define IMU2_CS_PIN    9    // 2: Orta Sirt (T12)  · Mavi 8P
#define IMU2_INT_PIN   5
#define IMU3_CS_PIN    14   // 3: Alt Bel (S1)     · Kirmizi 8P
#define IMU3_INT_PIN   7

#define SD_CS_PIN      21
#define SD_MOSI_PIN    38
#define SD_SCK_PIN     39
#define SD_MISO_PIN    40

const uint8_t MOT_PINS[3] = { 1, 2, 42 };
#define MOT_PWM_FREQ   20000
#define MOT_PWM_RES    8

#define TARE_BTN_PIN   16
#define BOOT_BTN_PIN   0
#define LED_PIN        18

const char* AP_SSID = "ReMove_Panel";
const char* AP_PASS = "12345678";

#define LOG_KAL 0
#define LOG_KOR 1
#define LOG_WD  2
#define LOG_ERR 3

// ================== 2. CORE 2.x / 3.x UYUMLULUK YARDIMCILARI ================
void motorPwmInit() {
  for (int i = 0; i < 3; i++) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(MOT_PINS[i], MOT_PWM_FREQ, MOT_PWM_RES);
    ledcWrite(MOT_PINS[i], 0);
#else
    ledcSetup(i, MOT_PWM_FREQ, MOT_PWM_RES);
    ledcAttachPin(MOT_PINS[i], i);
    ledcWrite(i, 0);
#endif
  }
}

void motorPwmYaz(uint8_t idx, uint8_t duty) {
  if (idx > 2) return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(MOT_PINS[idx], duty);
#else
  ledcWrite(idx, duty);
#endif
}

void ledYaz(uint8_t r, uint8_t g, uint8_t b) {
  static uint8_t lr = 255, lg = 255, lb = 255;
  if (r == lr && g == lg && b == lb) return;
  lr = r; lg = g; lb = b;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(LED_PIN, r, g, b);
#else
  neopixelWrite(LED_PIN, r, g, b);
#endif
}

// ======================= 3. KUATERNIYON MATEMATIGI ==========================
Quaternion quatNormalize(Quaternion q) {
  float n = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  if (n < 0.0001f) return {1.0f, 0.0f, 0.0f, 0.0f};
  return {q.w / n, q.x / n, q.y / n, q.z / n};
}

Quaternion quatConjugate(Quaternion q) {
  return {q.w, -q.x, -q.y, -q.z};
}

Quaternion quatMultiply(Quaternion a, Quaternion b) {
  Quaternion r;
  r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
  r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
  r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
  r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
  return r;
}

float quatAngleDeg(Quaternion a, Quaternion b) {
  float dot = fabsf(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z);
  dot = constrain(dot, 0.0f, 1.0f);
  return 2.0f * acosf(dot) * 57.29578f;
}

void quatToSpineAngles(Quaternion q, float &oneArka, float &yana, float &donme, uint8_t mnt) {
  q = quatNormalize(q);
  if (q.w < 0.0f) { q.w = -q.w; q.x = -q.x; q.y = -q.y; q.z = -q.z; }
  float w = q.w, x = q.x, y = q.y, z = q.z;

  float r00 = 1.0f - 2.0f * (y * y + z * z);
  float r01 = 2.0f * (x * y - w * z);
  float r02 = 2.0f * (x * z + w * y);
  float r10 = 2.0f * (x * y + w * z);
  float r11 = 1.0f - 2.0f * (x * x + z * z);
  float r20 = 2.0f * (x * z - w * y);
  float r21 = 2.0f * (y * z + w * x);
  float r22 = 1.0f - 2.0f * (x * x + y * y);

  float o, s, d;
  if (mnt == 1) {
    o =  atan2f(r21, r22) * 57.29578f;
    s =  asinf(constrain(r20, -1.0f, 1.0f)) * 57.29578f;
    d = -atan2f(r10, r00) * 57.29578f;
  } else {
    o =  atan2f(r21, r11) * 57.29578f;
    s =  asinf(constrain(r01, -1.0f, 1.0f)) * 57.29578f;
    d =  atan2f(r02, r00) * 57.29578f;
  }

  oneArka = isfinite(o) ? constrain(o, -180.0f, 180.0f) : 0.0f;
  yana    = isfinite(s) ? constrain(s,  -90.0f,  90.0f) : 0.0f;
  donme   = isfinite(d) ? constrain(d, -180.0f, 180.0f) : 0.0f;
}

// =================== 4. BAGIMSIZ BNO085 SPI SHTP SURUCUSU ===================
class BNO085_MultiSPI {
public:
  const char* ad;
  const char* kod;
  uint8_t csPin;
  uint8_t intPin;

  Quaternion qRaw = {1, 0, 0, 0};
  Quaternion qRef = {1, 0, 0, 0};
  uint8_t accuracy = 0;
  bool hasData = false;
  uint32_t lastPacketMs = 0;
  uint32_t packetCount = 0;
  uint32_t badPacketCount = 0;
  uint32_t ch2AckCount = 0;
  uint8_t firstHdr[4] = {0, 0, 0, 0};
  bool gotAnyHdr = false;
  uint8_t reportIdTarget = 0x05;

  BNO085_MultiSPI(const char* a, const char* k, uint8_t cs, uint8_t intr)
    : ad(a), kod(k), csPin(cs), intPin(intr) {}

  void initPins(uint8_t rId) {
    reportIdTarget = rId;
    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);
    pinMode(intPin, INPUT_PULLUP);
    seqCh2 = 0;
    hasData = false;
    packetCount = 0;
    badPacketCount = 0;
    ch2AckCount = 0;
    lastRetryMs = 0;
    lastPacketMs = 0;
    gotAnyHdr = false;
    for (int i = 0; i < 4; i++) firstHdr[i] = 0;
  }

  bool readFirstAdvertisement(uint32_t timeoutMs = 250) {
    uint32_t t0 = millis();
    while (millis() - t0 < timeoutMs) {
      if (digitalRead(intPin) == LOW) {
        if (transferSHTP(nullptr, 0) > 0) return true;
        delay(8);
      }
      delay(1);
    }
    return false;
  }

  void requestRotationVector(uint32_t intervalUs = 25000) {
    uint8_t cmd[21] = {0};
    cmd[0] = 21; cmd[1] = 0; cmd[2] = 0x02; cmd[3] = seqCh2++;
    cmd[4] = 0xFD; cmd[5] = reportIdTarget;
    cmd[9]  = (uint8_t)(intervalUs & 0xFF);
    cmd[10] = (uint8_t)((intervalUs >> 8) & 0xFF);
    cmd[11] = (uint8_t)((intervalUs >> 16) & 0xFF);
    cmd[12] = (uint8_t)((intervalUs >> 24) & 0xFF);

    uint32_t t0 = millis();
    while (digitalRead(intPin) == HIGH && millis() - t0 < 80) delay(1);
    transferSHTP(cmd, 21);
    lastRetryMs = millis();
  }

  void poll() {
    uint8_t guard = 0;
    while (digitalRead(intPin) == LOW && guard < 4) {
      transferSHTP(nullptr, 0);
      guard++;
    }
    if (!hasData && millis() - lastRetryMs >= 1000) {
      requestRotationVector(25000);
    }
  }

  bool isAlive() const {
    return hasData && (millis() - lastPacketMs < 1800);
  }

private:
  static constexpr uint16_t RX_BUF_SIZE = 128;
  uint8_t rxBuf[RX_BUF_SIZE];
  uint8_t seqCh2 = 0;
  uint32_t lastRetryMs = 0;

  uint16_t transferSHTP(const uint8_t* txBuf, uint16_t txLen) {
    SPI.beginTransaction(SPISettings(BNO_SPI_HZ, MSBFIRST, SPI_MODE3));
    digitalWrite(csPin, LOW);
    delayMicroseconds(25);

    uint8_t hdr[4];
    for (uint8_t i = 0; i < 4; i++) {
      uint8_t outB = (txBuf && i < txLen) ? txBuf[i] : 0x00;
      hdr[i] = SPI.transfer(outB);
    }

    if (!gotAnyHdr && !(hdr[0] == 0 && hdr[1] == 0 && hdr[2] == 0 && hdr[3] == 0) &&
        !(hdr[0] == 0xFF && hdr[1] == 0xFF)) {
      for (int i = 0; i < 4; i++) firstHdr[i] = hdr[i];
      gotAnyHdr = true;
    }

    uint16_t rawRxLen = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
    uint16_t rxLen = (rawRxLen == 0xFFFF || rawRxLen == 0x0000) ? 0 : (rawRxLen & 0x7FFF);
    if (rxLen > 512) {
      rxLen = 0;
      badPacketCount++;
    }

    uint16_t totalLen = (txLen > rxLen) ? txLen : rxLen;
    for (uint16_t i = 4; i < totalLen; i++) {
      uint8_t outB = (txBuf && i < txLen) ? txBuf[i] : 0x00;
      uint8_t inB = SPI.transfer(outB);
      if (i < rxLen && i < RX_BUF_SIZE) rxBuf[i] = inB;
    }

    delayMicroseconds(12);
    digitalWrite(csPin, HIGH);
    SPI.endTransaction();

    if (rxLen >= 5) {
      uint8_t ch = hdr[2];
      if (ch == 1 && rxBuf[4] == 0x01) {
        hasData = false;
        if (txLen == 0) lastRetryMs = 0;
      } else if (ch == 2) {
        if (rxBuf[4] == 0xFC) ch2AckCount++;
      } else if (ch == 3) {
        parseInputReports(rxLen < RX_BUF_SIZE ? rxLen : RX_BUF_SIZE);
      }
    }
    return rxLen;
  }

  void parseInputReports(uint16_t len) {
    uint16_t idx = 4;
    while (idx < len) {
      uint8_t rId = rxBuf[idx];
      if (rId == 0xFB || rId == 0xFA) {
        idx += 5;
      } else if (rId == 0x05 || rId == 0x08) {
        uint8_t repSize = (rId == 0x05) ? 14 : 12;
        if (idx + 12 > len) break;
        uint8_t acc = rxBuf[idx + 2] & 0x03;
        int16_t qi = (int16_t)(rxBuf[idx + 4]  | (rxBuf[idx + 5]  << 8));
        int16_t qj = (int16_t)(rxBuf[idx + 6]  | (rxBuf[idx + 7]  << 8));
        int16_t qk = (int16_t)(rxBuf[idx + 8]  | (rxBuf[idx + 9]  << 8));
        int16_t qr = (int16_t)(rxBuf[idx + 10] | (rxBuf[idx + 11] << 8));

        Quaternion q = {qr / 16384.0f, qi / 16384.0f, qj / 16384.0f, qk / 16384.0f};
        float norm2 = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
        if (norm2 > 0.7f && norm2 < 1.3f) {
          qRaw = quatNormalize(q);
          accuracy = acc;
          hasData = true;
          lastPacketMs = millis();
          packetCount++;
        } else {
          badPacketCount++;
        }
        idx += repSize;
      } else {
        break;
      }
    }
  }
};

BNO085_MultiSPI imu[3] = {
  BNO085_MultiSPI("1: Ust Sirt (T1-T2)",  "T1", IMU1_CS_PIN, IMU1_INT_PIN),
  BNO085_MultiSPI("2: Orta Sirt (T12)",   "T2", IMU2_CS_PIN, IMU2_INT_PIN),
  BNO085_MultiSPI("3: Alt Bel (S1)",      "S1", IMU3_CS_PIN, IMU3_INT_PIN)
};

// =================== 5. KLINIK AYARLAR VE KORUMA SAYACLARI ==================
SensorEsik esik[3] = {
  { 10.0f, 12.0f,  8.0f, 15.0f, true },
  { 10.0f, 12.0f,  8.0f, 15.0f, true },
  { 12.0f, 12.0f, 10.0f, 15.0f, true }
};

uint8_t  izolasyonModu   = 2;
uint8_t  montajModu      = 0;
uint8_t  dofModu         = 9;
uint8_t  tareSureSn      = 5;
uint16_t sureMs          = 500;
float    histerezisDeg   = 1.5f;
uint16_t motionGateDegS  = 60;
uint8_t  motorGucPct     = 85;
bool     otoMotorAktif   = true;
bool     nabizModu       = true;
bool     korlemeAktif    = true;
bool     motionGateAktif = true;

Quaternion qGlobal[3];
float gPitch[3] = {0}, gRoll[3] = {0}, gYaw[3] = {0};
float ePitch[3] = {0}, eRoll[3] = {0}, eYaw[3] = {0};

Quaternion prevQ[3]       = {{1,0,0,0},{1,0,0,0},{1,0,0,0}};
uint32_t   prevQMs[3]     = {0, 0, 0};
uint32_t   prevPktCnt[3]  = {0, 0, 0};
float      angVelDegS[3]  = {0, 0, 0};
bool       gateActiveNow[3]  = {false, false, false};
bool       blankActiveNow[3] = {false, false, false};
bool       wasGateLatch[3]   = {false, false, false};
uint32_t   lastGateLogMs[3]  = {0, 0, 0};
uint32_t   lastBlkLogMs[3]   = {0, 0, 0};

uint8_t  prevKal[3]      = {3, 3, 3};
uint32_t lastKalLogMs[3] = {0, 0, 0};

uint32_t overSince[3][6];
bool     chActive[3][6];
uint32_t motorBlankUntil[3] = {0, 0, 0};

bool     sensorTared[3]    = {false, false, false};
bool     ihlalAktif[3]     = {false, false, false};
String   ihlalSebep[3]     = {"OK", "OK", "OK"};
String   ihlalTr[3]        = {"Duzgun", "Duzgun", "Duzgun"};
bool     motorCikis[3]     = {false, false, false};

uint32_t manuelMotBitis[3] = {0, 0, 0};
bool     siraliTestAktif   = false;
uint32_t siraliTestBasla   = 0;
uint32_t tareOnayBitisMs   = 0;

bool       tareAktif       = false;
uint32_t   tareBaslangicMs = 0;
Quaternion tareSum[3];
Quaternion tareFirst[3];
float      tareMaxSway[3]  = {0, 0, 0};
float      sonTareSapmaDeg = 0.0f;
uint32_t   tareSayisi      = 0;
uint32_t   sonTareUpSn     = 0;
uint16_t   tareCount[3]    = {0, 0, 0};

uint32_t motionGateCount   = 0;
uint32_t blankCount        = 0;
uint32_t txProtectCount    = 0;
uint32_t kalLowEventCount  = 0;
uint32_t softWdCount       = 0;
uint32_t hardWdCount       = 0;
bool     softWdTried[3]    = {false, false, false};
uint8_t  wdSrc             = 0;
uint8_t  pendingWdCsvFlag  = 0;
uint32_t sonResetMs        = 0;

static constexpr uint8_t MAX_DIAG_LOG = 32;
DiagOlay diagLog[MAX_DIAG_LOG];
uint8_t  diagLogSayisi     = 0;

SPIClass spiSD(HSPI);
bool     sdHazir           = false;
uint32_t sdToplamMB        = 0;
String   sdDurumMetni      = "Kontrol edilmedi";

bool     kayitAktif        = false;
File     kayitDosyasi;
String   aktifHasta        = "hasta1";
String   aktifSeans        = "seans1";
String   sonDosyaAdi       = "";
uint32_t kayitBaslangicMs  = 0;
uint32_t sonKayitMs        = 0;
uint32_t sonFlushMs        = 0;
uint32_t toplamSatir       = 0;
uint16_t aktifEpizotNo     = 0;
bool     epizotAcik        = false;

WebServer   server(80);
Preferences prefs;

// ==================== 6. ARIZA/KORUMA GUNLUGU, AKTARIM & NVS ================
void motorlariSustur() {
  for (int i = 0; i < 3; i++) {
    motorPwmYaz(i, 0);
    motorCikis[i] = false;
  }
}

void arkaPlanServis() {
  for (int i = 0; i < 3; i++) imu[i].poll();
  yield();
}

void aktarimBitir() {
  uint32_t now = millis();
  sonResetMs = now;
  for (int i = 0; i < 3; i++) {
    imu[i].poll();
    if (imu[i].hasData) imu[i].lastPacketMs = now;
    motorBlankUntil[i] = now + 500;
    softWdTried[i] = false;
  }
}

String formatUptime(uint32_t sec) {
  char b[16];
  snprintf(b, sizeof(b), "%02lu:%02lu:%02lu",
           (unsigned long)(sec / 3600),
           (unsigned long)((sec % 3600) / 60),
           (unsigned long)(sec % 60));
  return String(b);
}

void logOlay(uint8_t tip, const char* msg) {
  if (diagLogSayisi >= MAX_DIAG_LOG) {
    for (uint8_t i = 1; i < MAX_DIAG_LOG; i++) diagLog[i - 1] = diagLog[i];
    diagLogSayisi = MAX_DIAG_LOG - 1;
  }
  diagLog[diagLogSayisi].upSn = millis() / 1000;
  diagLog[diagLogSayisi].tip  = tip;
  strncpy(diagLog[diagLogSayisi].mesaj, msg, sizeof(diagLog[0].mesaj) - 1);
  diagLog[diagLogSayisi].mesaj[sizeof(diagLog[0].mesaj) - 1] = '\0';
  diagLogSayisi++;
}

void ayarlariYukle() {
  prefs.begin("remove_v42", true);
  izolasyonModu   = prefs.getUChar("izo", 2);
  if (izolasyonModu > 2) izolasyonModu = 2;
  montajModu      = prefs.getUChar("mnt", 0);
  if (montajModu > 1) montajModu = 0;
  dofModu         = prefs.getUChar("dof", 9);
  if (dofModu != 6 && dofModu != 9) dofModu = 9;
  tareSureSn      = prefs.getUChar("tdur", 5);
  if (tareSureSn != 2 && tareSureSn != 5 && tareSureSn != 10) tareSureSn = 5;
  sureMs          = prefs.getUShort("sure", 500);
  histerezisDeg   = prefs.getFloat("hist", 1.5f);
  motionGateDegS  = prefs.getUShort("mgate", 60);
  motorGucPct     = prefs.getUChar("mguc", 85);
  otoMotorAktif   = prefs.getBool("oto", true);
  nabizModu       = prefs.getBool("nabiz", true);
  korlemeAktif    = prefs.getBool("blk", true);
  motionGateAktif = prefs.getBool("mgon", true);

  for (int i = 0; i < 3; i++) {
    char k[12];
    snprintf(k, sizeof(k), "s%d_on", i);   esik[i].one   = prefs.getFloat(k, esik[i].one);
    snprintf(k, sizeof(k), "s%d_ar", i);   esik[i].arka  = prefs.getFloat(k, esik[i].arka);
    snprintf(k, sizeof(k), "s%d_yn", i);   esik[i].yan   = prefs.getFloat(k, esik[i].yan);
    snprintf(k, sizeof(k), "s%d_dn", i);   esik[i].don   = prefs.getFloat(k, esik[i].don);
    snprintf(k, sizeof(k), "s%d_ak", i);   esik[i].aktif = prefs.getBool(k, true);
  }
  prefs.end();
}

void ayarlariKaydet() {
  prefs.begin("remove_v42", false);
  prefs.putUChar("izo", izolasyonModu);
  prefs.putUChar("mnt", montajModu);
  prefs.putUChar("dof", dofModu);
  prefs.putUChar("tdur", tareSureSn);
  prefs.putUShort("sure", sureMs);
  prefs.putFloat("hist", histerezisDeg);
  prefs.putUShort("mgate", motionGateDegS);
  prefs.putUChar("mguc", motorGucPct);
  prefs.putBool("oto", otoMotorAktif);
  prefs.putBool("nabiz", nabizModu);
  prefs.putBool("blk", korlemeAktif);
  prefs.putBool("mgon", motionGateAktif);

  for (int i = 0; i < 3; i++) {
    char k[12];
    snprintf(k, sizeof(k), "s%d_on", i);   prefs.putFloat(k, esik[i].one);
    snprintf(k, sizeof(k), "s%d_ar", i);   prefs.putFloat(k, esik[i].arka);
    snprintf(k, sizeof(k), "s%d_yn", i);   prefs.putFloat(k, esik[i].yan);
    snprintf(k, sizeof(k), "s%d_dn", i);   prefs.putFloat(k, esik[i].don);
    snprintf(k, sizeof(k), "s%d_ak", i);   prefs.putBool(k, esik[i].aktif);
  }
  prefs.end();
}

const char* izolasyonAdi(uint8_t m) {
  if (m == 0) return "KAPALI (Mutlak)";
  if (m == 1) return "PELVIS (S1 Cikar)";
  return "KADEMELI (3->2->1)";
}

// ==================== 7. SENSOR RESET VE ORTALAMA TARE ======================
void motorlariVeIhlaliTemizle(bool tareSil) {
  motorlariSustur();
  for (int i = 0; i < 3; i++) {
    ihlalAktif[i] = false;
    ihlalSebep[i] = "OK";
    ihlalTr[i] = "Duzgun";
    manuelMotBitis[i] = 0;
    motorBlankUntil[i] = 0;
    gateActiveNow[i] = false;
    blankActiveNow[i] = false;
    wasGateLatch[i] = false;
    softWdTried[i] = false;
    for (int c = 0; c < 6; c++) {
      overSince[i][c] = 0;
      chActive[i][c] = false;
    }
    if (tareSil) {
      sensorTared[i] = false;
      imu[i].qRef = {1.0f, 0.0f, 0.0f, 0.0f};
    }
  }
  siraliTestAktif = false;
  tareAktif = false;
}

void tumImulariBaslat(bool tareSil) {
  motorlariVeIhlaliTemizle(tareSil);
  uint8_t rId = (dofModu == 6) ? 0x08 : 0x05;
  for (int i = 0; i < 3; i++) {
    imu[i].initPins(rId);
    prevPktCnt[i] = 0;
    prevQMs[i] = 0;
    angVelDegS[i] = 0.0f;
  }

  pinMode(BNO_RST_PIN, OUTPUT);
  digitalWrite(BNO_RST_PIN, HIGH); delay(20);
  digitalWrite(BNO_RST_PIN, LOW);  delay(30);
  digitalWrite(BNO_RST_PIN, HIGH); delay(180);

  for (int i = 0; i < 3; i++) {
    imu[i].readFirstAdvertisement(250);
    delay(10);
  }
  delay(15);
  for (int i = 0; i < 3; i++) {
    imu[i].requestRotationVector(25000);
    delay(15);
  }
  sonResetMs = millis();
}

void tareBaslat() {
  motorlariVeIhlaliTemizle(false);
  tareAktif = true;
  tareBaslangicMs = millis();
  for (int i = 0; i < 3; i++) {
    tareSum[i] = {0, 0, 0, 0};
    tareFirst[i] = {1, 0, 0, 0};
    tareMaxSway[i] = 0.0f;
    tareCount[i] = 0;
  }
}

void tareGuncelle() {
  if (!tareAktif) return;
  for (int i = 0; i < 3; i++) {
    if (imu[i].isAlive()) {
      Quaternion q = imu[i].qRaw;
      if (tareCount[i] == 0) {
        tareFirst[i] = q;
      } else {
        float dot = tareSum[i].w * q.w + tareSum[i].x * q.x + tareSum[i].y * q.y + tareSum[i].z * q.z;
        if (dot < 0.0f) { q.w = -q.w; q.x = -q.x; q.y = -q.y; q.z = -q.z; }
        float sw = quatAngleDeg(tareFirst[i], q);
        if (sw > tareMaxSway[i]) tareMaxSway[i] = sw;
      }
      tareSum[i].w += q.w; tareSum[i].x += q.x; tareSum[i].y += q.y; tareSum[i].z += q.z;
      tareCount[i]++;
    }
  }
  uint32_t hedefMs = (uint32_t)tareSureSn * 1000UL;
  if (millis() - tareBaslangicMs >= hedefMs) {
    float maxS = 0.0f;
    for (int i = 0; i < 3; i++) {
      if (tareCount[i] > 0) {
        imu[i].qRef = quatNormalize(tareSum[i]);
        sensorTared[i] = true;
        if (tareMaxSway[i] > maxS) maxS = tareMaxSway[i];
      }
    }
    sonTareSapmaDeg = maxS;
    tareSayisi++;
    sonTareUpSn = millis() / 1000;
    tareAktif = false;
    tareOnayBitisMs = millis() + 220;

    char msg[76];
    snprintf(msg, sizeof(msg), "Tare #%lu (%us): Sapma %.1f deg (%s) | K:%u/%u/%u",
             (unsigned long)tareSayisi, tareSureSn, sonTareSapmaDeg,
             (sonTareSapmaDeg <= 2.5f) ? "STABIL" : "HAREKETLI",
             imu[0].accuracy, imu[1].accuracy, imu[2].accuracy);
    logOlay(LOG_KAL, msg);
  }
}

void butonKontrol() {
  static uint32_t basmaBaslangic = 0;
  static bool tetiklendi = false;
  bool basili = (digitalRead(TARE_BTN_PIN) == LOW) || (digitalRead(BOOT_BTN_PIN) == LOW);
  if (basili) {
    if (basmaBaslangic == 0) basmaBaslangic = millis();
    if (!tetiklendi && !tareAktif && (millis() - basmaBaslangic >= 1000)) {
      tetiklendi = true;
      tareBaslat();
    }
  } else {
    basmaBaslangic = 0;
    tetiklendi = false;
  }
}

// ======= 8. IZOLASYON, HIZ KORUMASI, KALIBRASYON TAKIBI & 18 KANAL =========
void acilariVeMotorlariGuncelle() {
  uint32_t now = millis();

  for (int i = 0; i < 3; i++) {
    if (imu[i].hasData) {
      if (imu[i].packetCount != prevPktCnt[i]) {
        if (prevQMs[i] > 0) {
          float dt = (now - prevQMs[i]) / 1000.0f;
          if (dt >= 0.01f && dt <= 0.5f) {
            float v = quatAngleDeg(prevQ[i], imu[i].qRaw) / dt;
            angVelDegS[i] = 0.55f * angVelDegS[i] + 0.45f * v;
          }
        }
        prevQ[i] = imu[i].qRaw;
        prevQMs[i] = now;
        prevPktCnt[i] = imu[i].packetCount;
      }

      if (dofModu == 9 && sensorTared[i] && imu[i].isAlive()) {
        if (imu[i].accuracy < 2 && prevKal[i] >= 2 && (now - lastKalLogMs[i] > 8000)) {
          kalLowEventCount++;
          lastKalLogMs[i] = now;
          char m[76];
          snprintf(m, sizeof(m), "%s kalibrasyon dustu (K:%u/3) - Manyetik etki", imu[i].kod, imu[i].accuracy);
          logOlay(LOG_KAL, m);
        } else if (imu[i].accuracy == 3 && prevKal[i] < 3 && (now - lastKalLogMs[i] > 3000)) {
          lastKalLogMs[i] = now;
          char m[76];
          snprintf(m, sizeof(m), "%s tam kalibre oldu (K:3/3)", imu[i].kod);
          logOlay(LOG_KAL, m);
        }
        prevKal[i] = imu[i].accuracy;
      }

      qGlobal[i] = quatNormalize(quatMultiply(quatConjugate(imu[i].qRef), imu[i].qRaw));
      quatToSpineAngles(qGlobal[i], gPitch[i], gRoll[i], gYaw[i], montajModu);
    } else {
      qGlobal[i] = {1, 0, 0, 0};
      gPitch[i] = gRoll[i] = gYaw[i] = 0.0f;
      angVelDegS[i] = 0.0f;
    }
  }

  Quaternion qEval[3];
  qEval[2] = qGlobal[2];

  if (izolasyonModu == 0) {
    qEval[1] = qGlobal[1];
    qEval[0] = qGlobal[0];
  } else if (izolasyonModu == 1) {
    if (imu[2].isAlive()) {
      Quaternion qS1Inv = quatConjugate(qGlobal[2]);
      qEval[1] = quatMultiply(qS1Inv, qGlobal[1]);
      qEval[0] = quatMultiply(qS1Inv, qGlobal[0]);
    } else {
      qEval[1] = qGlobal[1];
      qEval[0] = qGlobal[0];
    }
  } else {
    qEval[1] = imu[2].isAlive() ? quatMultiply(quatConjugate(qGlobal[2]), qGlobal[1]) : qGlobal[1];
    if (imu[1].isAlive()) {
      qEval[0] = quatMultiply(quatConjugate(qGlobal[1]), qGlobal[0]);
    } else if (imu[2].isAlive()) {
      qEval[0] = quatMultiply(quatConjugate(qGlobal[2]), qGlobal[0]);
    } else {
      qEval[0] = qGlobal[0];
    }
  }

  for (int i = 0; i < 3; i++) {
    if (imu[i].hasData) {
      quatToSpineAngles(qEval[i], ePitch[i], eRoll[i], eYaw[i], montajModu);
    } else {
      ePitch[i] = eRoll[i] = eYaw[i] = 0.0f;
    }
  }

  uint8_t dutyHedef = (uint8_t)map(constrain((int)motorGucPct, 30, 100), 0, 100, 0, 255);
  bool nabizAcik = (!nabizModu) || ((now % 380) < 220);

  if (siraliTestAktif) {
    uint32_t dt = now - siraliTestBasla;
    if (dt < 450)       { manuelMotBitis[0] = now + 50; }
    else if (dt < 550)  {}
    else if (dt < 1000) { manuelMotBitis[1] = now + 50; }
    else if (dt < 1100) {}
    else if (dt < 1550) { manuelMotBitis[2] = now + 50; }
    else                { siraliTestAktif = false; }
  }

  const char* kodSuffix[6] = {"_ON", "_ARKA", "_SAG", "_SOL", "_DONSAG", "_DONSOL"};
  const char* trSuffix[6]  = {"One Egilme", "Arkaya Yaslanma", "Saga Egilme", "Sola Egilme", "Saga Donme", "Sola Donme"};

  for (int i = 0; i < 3; i++) {
    bool blanking = korlemeAktif && (now < motorBlankUntil[i]) && !ihlalAktif[i];
    bool fastMove = motionGateAktif && (angVelDegS[i] > (float)motionGateDegS) && !ihlalAktif[i];
    bool canCheck = !tareAktif && sensorTared[i] && esik[i].aktif && imu[i].isAlive();

    blankActiveNow[i] = blanking;
    gateActiveNow[i]  = false;

    float vals[6] = { ePitch[i], -ePitch[i], eRoll[i], -eRoll[i], eYaw[i], -eYaw[i] };
    float ths[6]  = { esik[i].one, esik[i].arka, esik[i].yan, esik[i].yan, esik[i].don, esik[i].don };

    bool anyOn = false;
    bool gateBlockedAny = false;
    String sebep = "";
    String trStr = "";

    for (int c = 0; c < 6; c++) {
      if (!canCheck || ths[c] <= 0.1f) {
        overSince[i][c] = 0;
        chActive[i][c] = false;
        continue;
      }
      float lim = chActive[i][c] ? fmaxf(0.5f, ths[c] - histerezisDeg) : ths[c];
      if (vals[c] > lim) {
        if (!chActive[i][c]) {
          if (fastMove) {
            overSince[i][c] = now;
            gateBlockedAny = true;
          } else if (!blanking) {
            if (overSince[i][c] == 0) overSince[i][c] = now;
            if (now - overSince[i][c] >= sureMs) chActive[i][c] = true;
          }
        }
      } else {
        overSince[i][c] = 0;
        chActive[i][c] = false;
      }
      if (chActive[i][c]) {
        anyOn = true;
        if (sebep.length()) sebep += " ";
        sebep += String(imu[i].kod) + kodSuffix[c];
        if (trStr.length()) trStr += ", ";
        trStr += trSuffix[c];
      }
    }

    if (gateBlockedAny) {
      gateActiveNow[i] = true;
      if (!wasGateLatch[i]) {
        wasGateLatch[i] = true;
        motionGateCount++;
        if (now - lastGateLogMs[i] > 3500) {
          lastGateLogMs[i] = now;
          char m[76];
          snprintf(m, sizeof(m), "%s hizli hareket (%.0f deg/sn) -> Yanlis alarm ertelendi",
                   imu[i].kod, angVelDegS[i]);
          logOlay(LOG_KOR, m);
        }
      }
    } else {
      wasGateLatch[i] = false;
    }

    bool prevIhlal = ihlalAktif[i];
    ihlalAktif[i] = anyOn;
    ihlalSebep[i] = anyOn ? sebep : "OK";
    ihlalTr[i]    = anyOn ? trStr : "Duzgun";
    if (prevIhlal && !anyOn && korlemeAktif) {
      motorBlankUntil[i] = now + 400;
      blankCount++;
      if (now - lastBlkLogMs[i] > 4000) {
        lastBlkLogMs[i] = now;
        char m[76];
        snprintf(m, sizeof(m), "%s 400ms motor titresim korlemesi devreye alindi", imu[i].kod);
        logOlay(LOG_KOR, m);
      }
    }

    bool manuelAktif = (manuelMotBitis[i] > now);
    bool onayAktif   = (i == 0 && tareOnayBitisMs > now);
    bool otoTetik    = (otoMotorAktif && sensorTared[i] && ihlalAktif[i]);

    if (manuelAktif || onayAktif) {
      motorCikis[i] = true;
      motorPwmYaz(i, dutyHedef);
    } else if (otoTetik) {
      motorCikis[i] = true;
      motorPwmYaz(i, nabizAcik ? dutyHedef : 0);
    } else {
      motorCikis[i] = false;
      motorPwmYaz(i, 0);
    }
  }
}

void ledDurumGuncelle() {
  uint32_t now = millis();
  if (tareOnayBitisMs > now) { ledYaz(45, 45, 45); return; }
  if (tareAktif) {
    bool blink = ((now / 110) % 2) == 0;
    ledYaz(0, blink ? 38 : 0, blink ? 42 : 0);
    return;
  }
  bool hepsiCanli = imu[0].isAlive() && imu[1].isAlive() && imu[2].isAlive();
  bool herhangiIhlal = ihlalAktif[0] || ihlalAktif[1] || ihlalAktif[2];

  if (!hepsiCanli) {
    bool blink = ((now / 350) % 2) == 0;
    ledYaz(blink ? 42 : 0, blink ? 28 : 0, 0);
  } else if (herhangiIhlal) {
    ledYaz(48, 4, 0);
  } else if (kayitAktif) {
    ledYaz(0, 12, 48);
  } else {
    ledYaz(0, 40, 8);
  }
}

// ==================== 9. MICROSD VE 20 Hz SEANS KAYDI =======================
bool sdBaslatVeTestEt() {
  SD.end();
  spiSD.end();
  delay(20);
  spiSD.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  if (!SD.begin(SD_CS_PIN, spiSD, 4000000)) {
    sdHazir = false; sdToplamMB = 0;
    sdDurumMetni = "HATA: Kart/Modul bulunamadi";
    logOlay(LOG_ERR, "SD: Kart/Modul algilanamadi");
    return false;
  }
  if (SD.cardType() == CARD_NONE) {
    sdHazir = false; sdToplamMB = 0;
    sdDurumMetni = "HATA: SD kart takili degil";
    logOlay(LOG_ERR, "SD: Kart takili degil");
    return false;
  }
  File tf = SD.open("/_rm_test.tmp", FILE_WRITE);
  if (!tf) {
    sdHazir = false;
    sdDurumMetni = "HATA: Yazma izni yok";
    logOlay(LOG_ERR, "SD: Yazma testi basarisiz");
    return false;
  }
  tf.println("OK"); tf.close();
  SD.remove("/_rm_test.tmp");

  sdToplamMB = (uint32_t)(SD.cardSize() / (1024ULL * 1024ULL));
  sdHazir = true;
  sdDurumMetni = "HAZIR (" + String(sdToplamMB) + " MB — OK)";
  return true;
}

String dosyaAdiTemizle(String s) {
  String out = "";
  for (size_t i = 0; i < s.length() && out.length() < 18; i++) {
    char c = s[i];
    if (isalnum(c) || c == '_' || c == '-') out += c;
  }
  return out.length() ? out : "seans";
}

String trFloat(float v, int dec = 2) {
  String s = String(v, dec);
  s.replace('.', ',');
  return s;
}

float parseTrFloatC(const char* s) {
  if (!s) return 0.0f;
  char tmp[24];
  size_t i = 0;
  while (s[i] && i < sizeof(tmp) - 1) {
    tmp[i] = (s[i] == ',') ? '.' : s[i];
    i++;
  }
  tmp[i] = '\0';
  return (float)atof(tmp);
}

int splitCsvInPlace(char* line, char* cols[], int maxCols) {
  int cnt = 0;
  char* p = line;
  while (cnt < maxCols) {
    cols[cnt++] = p;
    char* sc = strchr(p, ';');
    if (!sc) break;
    *sc = '\0';
    p = sc + 1;
  }
  return cnt;
}

String sebepAcikla(const char* raw) {
  String s = String(raw);
  s.replace("T1_ON", "Ust Sirt One");
  s.replace("T1_ARKA", "Ust Sirt Arkaya");
  s.replace("T1_SAG", "Ust Sirt Saga");
  s.replace("T1_SOL", "Ust Sirt Sola");
  s.replace("T1_DONSAG", "Ust Sirt Saga Don");
  s.replace("T1_DONSOL", "Ust Sirt Sola Don");
  s.replace("T2_ON", "Orta Sirt One");
  s.replace("T2_ARKA", "Orta Sirt Arkaya");
  s.replace("T2_SAG", "Orta Sirt Saga");
  s.replace("T2_SOL", "Orta Sirt Sola");
  s.replace("T2_DONSAG", "Orta Sirt Saga Don");
  s.replace("T2_DONSOL", "Orta Sirt Sola Don");
  s.replace("S1_ON", "Alt Bel One");
  s.replace("S1_ARKA", "Alt Bel Arkaya");
  s.replace("S1_SAG", "Alt Bel Saga");
  s.replace("S1_SOL", "Alt Bel Sola");
  s.replace("S1_DONSAG", "Alt Bel Saga Don");
  s.replace("S1_DONSOL", "Alt Bel Sola Don");
  return s;
}

bool kayitBaslat(String hasta, String seans) {
  if (kayitAktif) return true;
  if (!sdHazir && !sdBaslatVeTestEt()) return false;

  aktifHasta = dosyaAdiTemizle(hasta);
  aktifSeans = dosyaAdiTemizle(seans);

  String temel = "/" + aktifHasta + "_" + aktifSeans;
  String yol = temel + "_TR.csv";
  int idx = 2;
  while (SD.exists(yol) && idx < 99) yol = temel + "_" + String(idx++) + "_TR.csv";

  kayitDosyasi = SD.open(yol, FILE_WRITE);
  if (!kayitDosyasi) {
    sdDurumMetni = "HATA: Dosya acilamadi";
    logOlay(LOG_ERR, "SD: Seans dosyasi acilamadi");
    return false;
  }

  kayitDosyasi.write((const uint8_t*)"\xEF\xBB\xBF", 3);
  kayitDosyasi.println(
    "Sure_sn;Zaman_ms;Izolasyon;Durum;Hata_No;Motor_123;"
    "T1_On;T1_Yan;T1_Don;T2_On;T2_Yan;T2_Don;S1_On;S1_Yan;S1_Don;"
    "Ham_T1_On;Ham_T2_On;Ham_S1_On;Kifoz;Kal_T1;Kal_T2;Kal_S1;Koruma"
  );
  kayitDosyasi.flush();

  sonDosyaAdi = yol;
  kayitAktif = true;
  kayitBaslangicMs = millis();
  sonKayitMs = kayitBaslangicMs;
  sonFlushMs = kayitBaslangicMs;
  toplamSatir = 0;
  aktifEpizotNo = 0;
  epizotAcik = false;
  return true;
}

void kayitDurdur() {
  if (!kayitAktif) return;
  kayitDosyasi.flush();
  kayitDosyasi.close();
  kayitAktif = false;
  epizotAcik = false;
}

void kayitSatirYaz() {
  if (!kayitAktif) return;
  uint32_t now = millis();
  if (now - sonKayitMs < 50) return;
  sonKayitMs = now;

  uint32_t dtMs = now - kayitBaslangicMs;
  float sn = dtMs / 1000.0f;
  toplamSatir++;

  bool anyErr = ihlalAktif[0] || ihlalAktif[1] || ihlalAktif[2];
  String durum = "";
  uint16_t hataNo = 0;
  if (anyErr) {
    if (!epizotAcik) {
      aktifEpizotNo++;
      epizotAcik = true;
    }
    hataNo = aktifEpizotNo;
    for (int i = 0; i < 3; i++) {
      if (ihlalAktif[i]) {
        if (durum.length()) durum += " | ";
        durum += ihlalSebep[i];
      }
    }
  } else {
    epizotAcik = false;
    durum = "OK";
  }

  char mMask[4] = {
    motorCikis[0] ? '1' : '0',
    motorCikis[1] ? '1' : '0',
    motorCikis[2] ? '1' : '0',
    '\0'
  };

  char korBuf[40] = "";
  bool anyGate = gateActiveNow[0] || gateActiveNow[1] || gateActiveNow[2];
  bool anyBlk  = blankActiveNow[0] || blankActiveNow[1] || blankActiveNow[2];
  bool anyKalL = (dofModu == 9) && ((imu[0].accuracy < 2) || (imu[1].accuracy < 2) || (imu[2].accuracy < 2));
  if (anyGate) strcat(korBuf, "HIZ_ERTELE");
  if (anyBlk) {
    if (korBuf[0]) strcat(korBuf, "+");
    strcat(korBuf, "MOT_KOR");
  }
  if (pendingWdCsvFlag == 1) {
    if (korBuf[0]) strcat(korBuf, "+");
    strcat(korBuf, "WD_YUM");
    pendingWdCsvFlag = 0;
  } else if (pendingWdCsvFlag == 2) {
    if (korBuf[0]) strcat(korBuf, "+");
    strcat(korBuf, "WD_SERT");
    pendingWdCsvFlag = 0;
  }
  if (anyKalL && !korBuf[0]) strcpy(korBuf, "KAL_DUSUK");
  if (!korBuf[0]) strcpy(korBuf, "-");

  float kifozFark = (imu[0].isAlive() && imu[1].isAlive()) ? (gPitch[0] - gPitch[1]) : 0.0f;
  kayitDosyasi.printf(
    "%s;%lu;%s;%s;%u;%s;%s;%s;%s;%s;%s;%s;%s;%s;%s;%s;%s;%s;%s;%u;%u;%u;%s\r\n",
    trFloat(sn, 2).c_str(), (unsigned long)dtMs, izolasyonAdi(izolasyonModu),
    durum.c_str(), hataNo, mMask,
    trFloat(ePitch[0]).c_str(), trFloat(eRoll[0]).c_str(), trFloat(eYaw[0]).c_str(),
    trFloat(ePitch[1]).c_str(), trFloat(eRoll[1]).c_str(), trFloat(eYaw[1]).c_str(),
    trFloat(ePitch[2]).c_str(), trFloat(eRoll[2]).c_str(), trFloat(eYaw[2]).c_str(),
    trFloat(gPitch[0]).c_str(), trFloat(gPitch[1]).c_str(), trFloat(gPitch[2]).c_str(),
    trFloat(kifozFark).c_str(),
    imu[0].accuracy, imu[1].accuracy, imu[2].accuracy, korBuf
  );

  if (now - sonFlushMs >= 1000) { kayitDosyasi.flush(); sonFlushMs = now; }
}

// ======= 10. TEK GECISLI SIFIR-HEAP CHAR-TAMPON CSV ANALIZ MOTORU ===========
bool analizEtCsv(const String &yol, CsvAnaliz &an) {
  memset(&an, 0, sizeof(an));
  strcpy(an.izoAd, izolasyonAdi(izolasyonModu));
  if (!sdHazir || !yol.length() || !SD.exists(yol)) return false;

  File f = SD.open(yol, FILE_READ);
  if (!f) return false;

  static char lineBuf[260];
  char* cols[24];
  bool epOpen = false;
  uint32_t idx = 0;
  float lastKorLogSn = -10.0f;

  f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);

  while (f.available()) {
    size_t n = f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
    while (n > 0 && (lineBuf[n - 1] == '\r' || lineBuf[n - 1] == ' ')) n--;
    lineBuf[n] = '\0';
    if (n < 10) continue;

    int nc = splitCsvInPlace(lineBuf, cols, 24);
    if (nc < 22) continue;

    idx++;
    if ((idx & 31) == 0) arkaPlanServis();

    an.totalRows = idx;
    float sn = parseTrFloatC(cols[0]);
    an.durSn = sn;
    if (idx == 1 && cols[2][0]) {
      strncpy(an.izoAd, cols[2], sizeof(an.izoAd) - 1);
    }

    bool isErr = (strcmp(cols[3], "OK") != 0);
    if (isErr) an.errRows++;

    float on[3]  = { parseTrFloatC(cols[6]), parseTrFloatC(cols[9]),  parseTrFloatC(cols[12]) };
    float yan[3] = { parseTrFloatC(cols[7]), parseTrFloatC(cols[10]), parseTrFloatC(cols[13]) };
    float don[3] = { parseTrFloatC(cols[8]), parseTrFloatC(cols[11]), parseTrFloatC(cols[14]) };
    float kif    = parseTrFloatC(cols[18]);
    uint8_t kal[3] = {
      (uint8_t)atoi(cols[19]),
      (uint8_t)atoi(cols[20]),
      (uint8_t)atoi(cols[21])
    };
    const char* korStr = (nc >= 23) ? cols[22] : "-";

    bool hasHiz = (strstr(korStr, "HIZ_ERTELE") != nullptr);
    bool hasBlk = (strstr(korStr, "MOT_KOR")    != nullptr);
    bool hasWdY = (strstr(korStr, "WD_YUM")     != nullptr);
    bool hasWdS = (strstr(korStr, "WD_SERT")    != nullptr);
    bool hasKal = (strstr(korStr, "KAL_DUSUK")  != nullptr);

    if (hasHiz) an.korHizSatir++;
    if (hasBlk) an.korBlkSatir++;
    if (hasWdY) an.korWdYum++;
    if (hasWdS) an.korWdSert++;
    if (hasKal) an.korKalSatir++;

    if ((hasHiz || hasBlk || hasWdY || hasWdS) && an.korCount < 80 && (sn - lastKorLogSn >= 1.5f || hasWdY || hasWdS)) {
      KorumaKayit &kk = an.korOlay[an.korCount++];
      kk.sn = sn;
      if (hasWdS)      { strcpy(kk.tur, "Sert Watchdog");       strcpy(kk.detay, "4sn kesinti -> Otomatik donanim reseti"); }
      else if (hasWdY) { strcpy(kk.tur, "Yumusak Kurtarma");    strcpy(kk.detay, "1.5sn kesinti -> Tekil sensor kurtarma"); }
      else if (hasHiz) { strcpy(kk.tur, "Hizli Hareket Koruma");strcpy(kk.detay, "Ani hareket (>60 deg/sn) -> Alarm ertelendi"); }
      else             { strcpy(kk.tur, "400ms Motor Korleme"); strcpy(kk.detay, "Titresim sonrasi sahte alarm engellendi"); }
      lastKorLogSn = sn;
    }

    if (fabsf(kif) > an.maxKifoz) an.maxKifoz = fabsf(kif);
    for (int i = 0; i < 3; i++) {
      if (fabsf(on[i])  > an.maxOn[i])  an.maxOn[i]  = fabsf(on[i]);
      if (fabsf(yan[i]) > an.maxYan[i]) an.maxYan[i] = fabsf(yan[i]);
      if (fabsf(don[i]) > an.maxDon[i]) an.maxDon[i] = fabsf(don[i]);
      an.kalSum[i] += kal[i];
      if (kal[i] >= 3) an.kal3[i]++;
      if (kal[i] < 2)  an.kalLow[i]++;
    }

    bool rErr[3] = {
      (strstr(cols[3], "T1_") != nullptr) || (cols[5][0] == '1'),
      (strstr(cols[3], "T2_") != nullptr) || (cols[5][0] && cols[5][1] == '1'),
      (strstr(cols[3], "S1_") != nullptr) || (cols[5][0] && cols[5][1] && cols[5][2] == '1')
    };
    for (int i = 0; i < 3; i++) if (rErr[i]) an.regErr[i]++;

    float maxCur = 0.0f;
    for (int i = 0; i < 3; i++) {
      if (rErr[i]) {
        maxCur = fmaxf(maxCur, fabsf(on[i]));
        maxCur = fmaxf(maxCur, fabsf(yan[i]));
        maxCur = fmaxf(maxCur, fabsf(don[i]));
      }
    }

    if (isErr) {
      if (!epOpen && an.epCount < 200) {
        Epizot &e = an.eps[an.epCount++];
        e.basSn = sn; e.bitSn = sn; e.basDataIdx = idx; e.tepeAci = maxCur;
        strncpy(e.sebep, cols[3], sizeof(e.sebep) - 1);
        e.sebep[sizeof(e.sebep) - 1] = '\0';
        strncpy(e.motorMask, cols[5], 3);
        e.motorMask[3] = '\0';
        epOpen = true;
      } else if (epOpen && an.epCount > 0) {
        Epizot &e = an.eps[an.epCount - 1];
        e.bitSn = sn;
        if (maxCur > e.tepeAci) e.tepeAci = maxCur;
        for (int i = 0; i < 3; i++) {
          if (cols[5][i] == '1') e.motorMask[i] = '1';
        }
      }
    } else {
      epOpen = false;
    }
  }
  f.close();
  return an.totalRows > 0;
}

// ===== 11A. ANA PANEL ARAYUZU (SAGDA CANLI DURUM TABLOSU — ARDUINO 1.8.19) ==
const char INDEX_HTML[] PROGMEM =
"<!DOCTYPE html><html lang='tr'><head><meta charset='utf-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>ReMove v4.3 — Klinik Postur Paneli</title>"
"<style>"
":root{--bg:#f1f5f9;--card:#ffffff;--line:#e2e8f0;--txt:#0f172a;--mut:#64748b;--pri:#0284c7;--teal:#0d9488;--ok:#16a34a;--okbg:#dcfce7;--err:#dc2626;--errbg:#fee2e2;--warn:#d97706;--warnbg:#fef3c7;--pur:#7e22ce;--purbg:#f3e8ff}"
"*{box-sizing:border-box;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif}"
"body{margin:0;background:var(--bg);color:var(--txt);padding:12px;max-width:1260px;margin:auto;line-height:1.45}"
".hdr{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:8px;margin-bottom:10px}"
".brand{display:flex;align-items:center;gap:9px}"
".logo{width:36px;height:36px;border-radius:10px;background:linear-gradient(135deg,#0284c7,#0d9488);color:#fff;display:flex;align-items:center;justify-content:center;font-weight:800;font-size:1.05rem}"
".chips{display:flex;gap:6px;flex-wrap:wrap}"
".chip{font-size:.75rem;font-weight:600;padding:4px 10px;border-radius:99px;background:#fff;border:1px solid var(--line);color:var(--mut)}"
".chip.ok{background:var(--okbg);color:#166534;border-color:#86efac}.chip.warn{background:var(--warnbg);color:#92400e;border-color:#fcd34d}.chip.err{background:var(--errbg);color:#991b1b;border-color:#fca5a5}"
".hero{border-radius:14px;padding:13px 16px;margin-bottom:12px;display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:12px;border:1px solid var(--line);background:#fff;box-shadow:0 1px 3px rgba(15,23,42,.05)}"
".hero.ok{background:linear-gradient(90deg,#f0fdf4,#fff);border-color:#86efac}.hero.err{background:linear-gradient(90deg,#fef2f2,#fff);border-color:#fca5a5}.hero.warn{background:linear-gradient(90deg,#fffbeb,#fff);border-color:#fcd34d}.hero.tare{background:linear-gradient(90deg,#ecfeff,#fff);border-color:#67e8f9}"
".htitle{font-size:1.12rem;font-weight:800;margin:0}.hsub{font-size:.82rem;color:var(--mut);margin-top:2px}"
".acts{display:flex;gap:7px;flex-wrap:wrap;align-items:center}"
".tseg{display:inline-flex;background:#e2e8f0;border-radius:9px;padding:2px;gap:2px}"
".tseg button{padding:5px 8px;font-size:.74rem;border-radius:7px;background:transparent;color:var(--mut)}"
".tseg button.sel{background:#fff;color:var(--pri);box-shadow:0 1px 2px rgba(0,0,0,.08)}"
"button{border:none;border-radius:10px;padding:9px 14px;font-weight:700;cursor:pointer;font-size:.84rem;transition:.15s;background:#e2e8f0;color:var(--txt)}"
"button:active{transform:scale(.97)}"
"button.pri{background:var(--pri);color:#fff}button.ok{background:var(--ok);color:#fff}button.err{background:var(--err);color:#fff}button.warn{background:var(--warn);color:#fff}button.pur{background:var(--pur);color:#fff}"
"button.sm{padding:5px 9px;font-size:.75rem;border-radius:8px}"
".main3{display:grid;grid-template-columns:1.12fr 1fr 0.86fr;gap:12px;margin-bottom:12px;align-items:start}"
"@media(max-width:1040px){.main3{grid-template-columns:1fr 1fr}.sidecard{grid-column:1/-1}}"
"@media(max-width:720px){.main3{grid-template-columns:1fr}}"
".card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px;margin-bottom:12px;box-shadow:0 1px 3px rgba(15,23,42,.04)}"
".ctitle{font-size:.94rem;font-weight:800;margin:0 0 8px;display:flex;justify-content:space-between;align-items:center;gap:6px;flex-wrap:wrap}"
".cvwrap{position:relative}"
"#cv3d{width:100%;height:320px;background:radial-gradient(circle at 50% 42%,#ffffff,#e2e8f0);border-radius:12px;border:1px solid var(--line);display:block;touch-action:none;cursor:grab}"
".zctrl{position:absolute;top:8px;right:8px;display:flex;gap:4px;align-items:center;background:rgba(255,255,255,.92);border:1px solid var(--line);border-radius:8px;padding:3px;box-shadow:0 1px 2px rgba(15,23,42,.08)}"
".zctrl button{padding:3px 8px;font-size:.82rem;border-radius:6px;background:#e2e8f0;min-width:26px}"
".zctrl span{font-size:.72rem;font-weight:700;color:var(--mut);min-width:36px;text-align:center}"
".camrow,.mntrow{display:flex;gap:5px;flex-wrap:wrap;align-items:center}"
".camrow{margin-top:8px}.mntrow{margin-bottom:8px}"
".camrow button.sel,.mntrow button.sel{background:var(--pri);color:#fff}"
".scard{border:1px solid var(--line);border-radius:12px;padding:10px 12px;margin-bottom:8px;background:#f8fafc;transition:.15s}"
".scard:last-child{margin-bottom:0}.scard.err{background:#fef2f2;border-color:#f87171;box-shadow:0 0 0 2px rgba(220,38,38,.12)}.scard.off{background:#fffbeb;border-color:#fcd34d}.scard.prot{border-color:#38bdf8;background:#f0f9ff}"
".shead{display:flex;justify-content:space-between;align-items:center;margin-bottom:6px;gap:6px;flex-wrap:wrap}"
".sname{font-weight:800;font-size:.88rem}.sbadges{display:flex;gap:4px;align-items:center;flex-wrap:wrap}"
".mbadge{font-size:.7rem;font-weight:700;padding:2px 8px;border-radius:99px;background:#e2e8f0;color:#475569}.mbadge.on{background:var(--err);color:#fff}"
".pbadge{font-size:.67rem;font-weight:700;padding:2px 7px;border-radius:99px;background:#e0f2fe;color:#0369a1;display:none}.pbadge.show{display:inline-block}"
".kbadge{font-size:.68rem;font-weight:700;padding:2px 7px;border-radius:99px;background:#e2e8f0;color:#475569}"
".kbadge.good{background:var(--okbg);color:#166534}.kbadge.mid{background:var(--errbg);color:#991b1b;border:1px solid #f87171}.kbadge.bad{background:var(--err);color:#fff}"
".ang3{display:grid;grid-template-columns:repeat(3,1fr);gap:6px;text-align:center}"
".ab{background:#fff;border:1px solid var(--line);border-radius:8px;padding:6px 4px}"
".ab small{display:block;color:var(--mut);font-size:.67rem}.ab b{font-size:1.01rem;color:var(--txt)}.ab .dir{font-size:.66rem;color:var(--pri);font-weight:600;min-height:13px}"
".stbl{display:flex;flex-direction:column;gap:7px}"
".srow{border:1.5px solid var(--line);border-radius:10px;padding:8px 10px;background:#f8fafc;transition:.15s}"
".srow-top{display:flex;justify-content:space-between;align-items:center;gap:6px}"
".srow-lbl{font-size:.77rem;font-weight:700;color:var(--mut)}"
".srow-val{font-size:.82rem;font-weight:800;color:var(--txt)}"
".srow-sub{font-size:.72rem;color:var(--mut);margin-top:2px}"
".srow.ok{background:#f0fdf4;border-color:#86efac}.srow.ok .srow-val{color:#166534}"
".srow.warn{background:#fffbeb;border-color:#fbbf24}.srow.warn .srow-val{color:#92400e}"
".srow.err{background:#fef2f2;border-color:#ef4444;box-shadow:0 0 0 2px rgba(239,68,68,.18)}.srow.err .srow-lbl,.srow.err .srow-val,.srow.err .srow-sub{color:#991b1b}"
".srow.info{background:#e0f2fe;border-color:#38bdf8}.srow.info .srow-val{color:#0369a1}"
".srow.pur{background:#f3e8ff;border-color:#c084fc}.srow.pur .srow-val{color:#6b21a8}"
".tabs{display:flex;gap:6px;border-bottom:2px solid var(--line);padding-bottom:8px;margin-bottom:12px;flex-wrap:wrap}"
".tabs button{background:transparent;color:var(--mut);padding:7px 12px;border-radius:9px}"
".tabs button.sel{background:#e0f2fe;color:var(--pri)}"
".tpane{display:none}.tpane.on{display:block}"
".iso3{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-bottom:12px}@media(max-width:600px){.iso3{grid-template-columns:1fr}}"
".ibtn{text-align:left;padding:10px 12px;border-radius:10px;border:2px solid var(--line);background:#f8fafc;color:var(--txt);font-weight:600}"
".ibtn small{display:block;font-weight:400;color:var(--mut);font-size:.75rem;margin-top:2px}.ibtn.sel{border-color:var(--pri);background:#e0f2fe}"
"table{width:100%;border-collapse:collapse;font-size:.83rem}th,td{border-bottom:1px solid var(--line);padding:7px 4px;text-align:center}th{color:var(--mut);font-weight:700;font-size:.75rem}"
"input[type=number],input[type=text],select{border:1px solid #cbd5e1;border-radius:8px;padding:6px 8px;font-size:.84rem;background:#fff;color:var(--txt)}"
"input[type=number]{width:66px;text-align:center}input[type=text]{width:135px}input[type=checkbox]{transform:scale(1.22);accent-color:var(--ok)}"
".row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.hint{font-size:.79rem;color:var(--mut);margin-top:6px}"
".diag{font-family:monospace;font-size:.76rem;background:#0f172a;color:#e2e8f0;padding:10px;border-radius:10px;margin-top:8px;line-height:1.58;overflow-x:auto}"
".logbox{font-family:monospace;font-size:.75rem;background:#f8fafc;border:1px solid var(--line);color:#334155;padding:9px;border-radius:10px;margin-top:8px;max-height:210px;overflow-y:auto;line-height:1.55}"
".tag{display:inline-block;padding:1px 6px;border-radius:5px;font-weight:700;font-size:.69rem;margin-right:4px}"
".tag.t-kal{background:#dcfce7;color:#166534}.tag.t-kor{background:#e0f2fe;color:#0369a1}.tag.t-wd{background:#fef3c7;color:#92400e}.tag.t-err{background:#fee2e2;color:#991b1b}"
".frow{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:6px;padding:8px 10px;border:1px solid var(--line);border-radius:10px;margin-top:6px;background:#f8fafc;font-size:.83rem}"
".frow .fbtns{display:flex;gap:5px;flex-wrap:wrap;align-items:center}"
".ggrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(270px,1fr));gap:10px}"
".gbox{background:#f8fafc;border:1px solid var(--line);border-radius:11px;padding:11px 13px}"
".gbox h4{margin:0 0 5px;font-size:.9rem;color:var(--pri)}.gbox p{margin:0;font-size:.81rem;color:#334155;line-height:1.5}"
"</style></head><body>"

"<div class='hdr'>"
"<div class='brand'><div class='logo'>R</div><div><div style='font-weight:800;font-size:1.1rem'>ReMove <small style='font-weight:600;color:var(--pri)'>v4.3</small></div><div style='font-size:.74rem;color:var(--mut)'>Giyilebilir Postur ve Rehabilitasyon Paneli</div></div></div>"
"<div class='chips'><span id='chSens' class='chip'>Sensorler: -</span><span id='chSd' class='chip'>SD: -</span><span id='chKif' class='chip'>Kifoz: 0.0&deg;</span><span id='chUp' class='chip'>00:00:00</span></div>"
"</div>"

"<div id='hero' class='hero ok'>"
"<div><div id='hTitle' class='htitle'>Sistem Hazirlaniyor...</div><div id='hSub' class='hsub'>Baglanti kuruluyor</div></div>"
"<div class='acts'>"
"<div class='tseg' title='Sifirlama ortalama suresi'><button id='td2' onclick='setTDur(2)'>2s</button><button id='td5' class='sel' onclick='setTDur(5)'>5s</button><button id='td10' onclick='setTDur(10)'>10s</button></div>"
"<button class='pri' onclick='cmd(\"/api/tare\")'>0&deg; Durusu Sifirla</button>"
"<button id='recBtn' class='ok' onclick='toggleRec()'>Seansi Baslat</button>"
"</div></div>"

"<div class='main3'>"
"<div class='card' style='margin-bottom:0'>"
"<div class='ctitle'><span>Canli 3D Omurga</span><small style='font-weight:500;color:var(--mut)'>Surukle: cevir &middot; Tekerlek: zoom</small></div>"
"<div class='cvwrap'><canvas id='cv3d' width='480' height='320'></canvas>"
"<div class='zctrl'><button type='button' title='Uzaklastir' onclick='adjZoom(-0.18)'>&minus;</button><span id='zLbl'>100%</span><button type='button' title='Yakinlastir' onclick='adjZoom(0.18)'>+</button><button type='button' title='Sifirla' onclick='rstZoom()'>&#8634;</button></div></div>"
"<div class='camrow'>"
"<button id='cam0' class='sm sel' onclick='setCam(0)'>3D Capraz</button>"
"<button id='cam1' class='sm' onclick='setCam(1)'>Yandan (Kifoz)</button>"
"<button id='cam2' class='sm' onclick='setCam(2)'>Arkadan (Yana)</button>"
"<button id='cam3' class='sm' onclick='setCam(3)'>Ustten (Donme)</button>"
"</div></div>"

"<div class='card' style='margin-bottom:0'>"
"<div class='ctitle'><span>Bolgesel Durus Olcumu</span><small id='isoTag' style='color:var(--pri);font-weight:700'></small></div>"
"<div class='mntrow'><small style='color:var(--mut);font-weight:700'>Durus:</small>"
"<button id='mnt0' class='sm sel' onclick='setMnt(0)'>Sirtta Dik (&uarr;)</button>"
"<button id='mnt1' class='sm' onclick='setMnt(1)'>Masada Yatay</button></div>"
"<div id='sc0' class='scard'><div class='shead'><span class='sname'>1 &middot; Ust Sirt (T1-T2)</span><div class='sbadges'><span id='pr0' class='pbadge'></span><span id='k0' class='kbadge'>-</span><span id='m0' class='mbadge'>M1</span></div></div><div class='ang3'><div class='ab'><small>One / Arka</small><b id='p0'>0.0&deg;</b><div id='pd0' class='dir'></div></div><div class='ab'><small>Saga / Sola</small><b id='r0'>0.0&deg;</b><div id='rd0' class='dir'></div></div><div class='ab'><small>Donme</small><b id='y0'>0.0&deg;</b><div id='yd0' class='dir'></div></div></div></div>"
"<div id='sc1' class='scard'><div class='shead'><span class='sname'>2 &middot; Orta Sirt (T12)</span><div class='sbadges'><span id='pr1' class='pbadge'></span><span id='k1' class='kbadge'>-</span><span id='m1' class='mbadge'>M2</span></div></div><div class='ang3'><div class='ab'><small>One / Arka</small><b id='p1'>0.0&deg;</b><div id='pd1' class='dir'></div></div><div class='ab'><small>Saga / Sola</small><b id='r1'>0.0&deg;</b><div id='rd1' class='dir'></div></div><div class='ab'><small>Donme</small><b id='y1'>0.0&deg;</b><div id='yd1' class='dir'></div></div></div></div>"
"<div id='sc2' class='scard'><div class='shead'><span class='sname'>3 &middot; Alt Bel (S1)</span><div class='sbadges'><span id='pr2' class='pbadge'></span><span id='k2' class='kbadge'>-</span><span id='m2' class='mbadge'>M3</span></div></div><div class='ang3'><div class='ab'><small>One / Arka</small><b id='p2'>0.0&deg;</b><div id='pd2' class='dir'></div></div><div class='ab'><small>Saga / Sola</small><b id='r2'>0.0&deg;</b><div id='rd2' class='dir'></div></div><div class='ab'><small>Donme</small><b id='y2'>0.0&deg;</b><div id='yd2' class='dir'></div></div></div></div>"
"</div>"

"<div class='card sidecard' style='margin-bottom:0'>"
"<div class='ctitle'><span>Canli Durum &amp; Korumalar</span><small id='dofTag' style='color:var(--pri);font-weight:700'>9-Eksen</small></div>"
"<div class='stbl'>"
"<div id='srKal' class='srow'><div class='srow-top'><span class='srow-lbl'>Anlik Kalibrasyon</span><span id='svKal' class='srow-val'>-</span></div><div id='ssKal' class='srow-sub'>Sensorler okunuyor...</div></div>"
"<div id='srTare' class='srow'><div class='srow-top'><span class='srow-lbl'>0&deg; Sifirlama (Tare)</span><span id='svTare' class='srow-val'>Bekleniyor</span></div><div id='ssTare' class='srow-sub'>Sifirlama yapilana kadar motor kapali</div></div>"
"<div id='srGate' class='srow'><div class='srow-top'><span class='srow-lbl'>Hizli Hareket Korumasi</span><span id='svGate' class='srow-val'>0 kez</span></div><div id='ssGate' class='srow-sub'>Ani uzanma/oksuruk ertelemesi</div></div>"
"<div id='srBlk' class='srow'><div class='srow-top'><span class='srow-lbl'>400ms Motor Korleme</span><span id='svBlk' class='srow-val'>0 kez</span></div><div id='ssBlk' class='srow-sub'>Sahte ikinci alarm korumasi</div></div>"
"<div id='srWd' class='srow ok'><div class='srow-top'><span class='srow-lbl'>2 Kademeli Watchdog</span><span id='svWd' class='srow-val'>0 Yum / 0 Sert</span></div><div id='ssWd' class='srow-sub'>1.5s tekil &rarr; 4s donanim</div></div>"
"<div id='srSd' class='srow'><div class='srow-top'><span class='srow-lbl'>MicroSD &amp; Aktarim</span><span id='svSd' class='srow-val'>-</span></div><div id='ssSd' class='srow-sub'>Wi-Fi kesintisiz &middot; Aktarim koruma: 0</div></div>"
"</div></div>"
"</div>"

"<div class='card'>"
"<div class='tabs'>"
"<button id='tb0' class='sel' onclick='setTab(0)'>Esikler &amp; Izolasyon</button>"
"<button id='tb1' onclick='setTab(1)'>Seans &amp; Klinik Raporlar</button>"
"<button id='tb2' onclick='setTab(2)'>Teknik Tani &amp; Olay Gunlugu</button>"
"<button id='tb3' onclick='setTab(3)'>Terimler &amp; Kullanim Rehberi</button>"
"</div>"

"<div id='tp0' class='tpane on'>"
"<div class='ctitle'><span>Bolge Izolasyonu (Otomatik Aci Ayristirma)</span></div>"
"<div class='iso3'>"
"<button id='iso0' class='ibtn' onclick='setIso(0)'>Izolasyon Kapali<small>Her bolge yere gore bagimsiz olculur. Blok egilmede hepsi uyarir.</small></button>"
"<button id='iso1' class='ibtn' onclick='setIso(1)'>Pelvis Izolasyonu (S1)<small>Alt belin (3) hareketi orta ve ust sirttan cikarilir.</small></button>"
"<button id='iso2' class='ibtn' onclick='setIso(2)'>Kademeli Izolasyon (3&rarr;2&rarr;1)<small>2. bolge 3ten, 1. bolge 2den fazla bukulurse kendi motoru titrer.</small></button>"
"</div>"
"<div class='ctitle'><span>Bolge Bazli Esik Degerleri ve Kendi Motoru</span><small style='font-weight:500;color:var(--mut)'>0 yazilan yon kapatilir</small></div>"
"<div style='overflow-x:auto'><table>"
"<tr><th>Bolge &rarr; Motor</th><th>Aktif</th><th>One (&deg;)</th><th>Arkaya (&deg;)</th><th>Yana (&deg;)</th><th>Donme (&deg;)</th></tr>"
"<tr><td><b>1 &middot; Ust Sirt &rarr; M1</b></td><td><input type='checkbox' id='ak0' checked></td><td><input type='number' step='0.5' id='on0' value='10'></td><td><input type='number' step='0.5' id='ar0' value='12'></td><td><input type='number' step='0.5' id='yn0' value='8'></td><td><input type='number' step='0.5' id='dn0' value='15'></td></tr>"
"<tr><td><b>2 &middot; Orta Sirt &rarr; M2</b></td><td><input type='checkbox' id='ak1' checked></td><td><input type='number' step='0.5' id='on1' value='10'></td><td><input type='number' step='0.5' id='ar1' value='12'></td><td><input type='number' step='0.5' id='yn1' value='8'></td><td><input type='number' step='0.5' id='dn1' value='15'></td></tr>"
"<tr><td><b>3 &middot; Alt Bel &rarr; M3</b></td><td><input type='checkbox' id='ak2' checked></td><td><input type='number' step='0.5' id='on2' value='12'></td><td><input type='number' step='0.5' id='ar2' value='12'></td><td><input type='number' step='0.5' id='yn2' value='10'></td><td><input type='number' step='0.5' id='dn2' value='15'></td></tr>"
"</table></div>"
"<div class='row' style='margin-top:12px'>"
"<label>Bekleme (ms): <input type='number' id='sure' value='500'></label>"
"<label>Kapanma Payi (&deg;): <input type='number' step='0.5' id='hist' value='1.5'></label>"
"<label>Hiz Limiti (&deg;/sn): <input type='number' id='mgate' min='20' max='300' value='60'></label>"
"<label>Titresim (%): <input type='number' id='mguc' min='30' max='100' value='85'></label>"
"<label>Sensor Modu: <select id='dof'><option value='9'>9-Eksen (Pusulali)</option><option value='6'>6-Eksen (Manyetik Korumali)</option></select></label>"
"</div>"
"<div class='row' style='margin-top:8px'>"
"<label><input type='checkbox' id='oto' checked> Otomatik Titresim (Tare sonrasi)</label>"
"<label><input type='checkbox' id='nabiz' checked> Aralikli Nabiz (Onerilen)</label>"
"<label><input type='checkbox' id='blk' checked> 400 ms Motor Korleme</label>"
"<label><input type='checkbox' id='mgon' checked> Hizli Hareket Korumasi</label>"
"</div>"
"<div class='row' style='margin-top:12px'>"
"<button class='ok' onclick='saveCfg()'>Ayarlari Uygula &amp; Kaydet</button>"
"<button class='sm' onclick='cmd(\"/api/mtest?m=0\")'>M1 Dene</button>"
"<button class='sm' onclick='cmd(\"/api/mtest?m=1\")'>M2 Dene</button>"
"<button class='sm' onclick='cmd(\"/api/mtest?m=2\")'>M3 Dene</button>"
"<button class='sm' onclick='cmd(\"/api/mtest?m=9\")'>Sirayla Dene</button>"
"</div></div>"

"<div id='tp1' class='tpane'>"
"<div class='row'>"
"<label>Hasta: <input type='text' id='hasta' value='hasta1'></label>"
"<label>Seans: <input type='text' id='seans' value='seans1'></label>"
"<a id='aHtml' href='/rapor_html' target='_blank'><button class='pur' type='button'>Gorsel Karne (Etkilesimli Grafik)</button></a>"
"<a id='aXls' href='/rapor_xls'><button class='warn' type='button'>Renkli Excel (.xls)</button></a>"
"<button class='sm' type='button' onclick='loadFiles()'>Listeyi Yenile</button>"
"</div>"
"<div id='recInfo' class='hint'>Henuz kayit baslatilmadi. Gorsel Karne icindeki grafik buyutulup kucultulebilir ve cizgiler tek tek acilip kapatilabilir.</div>"
"<div id='files' style='margin-top:8px'></div>"
"</div>"

"<div id='tp2' class='tpane'>"
"<div class='row'>"
"<button class='sm pri' type='button' onclick='cmd(\"/api/resetimu\")'>Sensorleri Yeniden Baslat</button>"
"<button class='sm' type='button' onclick='cmd(\"/api/sdtest\")'>SD Kart Testi</button>"
"<button class='sm' type='button' onclick='cmd(\"/api/clearlog\")'>Olay Gunlugunu Temizle</button>"
"</div>"
"<div id='diagBox' class='diag'>Veri bekleniyor...</div>"
"<div style='font-weight:700;font-size:.84rem;margin-top:10px'>Canli Kalibrasyon, Koruma &amp; Watchdog Olay Akisi (Raporlara Otomatik Eklenir)</div>"
"<div id='logBox' class='logbox'>Henuz olay kaydi yok.</div>"
"</div>"

"<div id='tp3' class='tpane'>"
"<div class='ggrid'>"
"<div class='gbox'><h4>1. Kifoz (Kamburluk) Farki Nedir?</h4><p>Ust sirt (1 &middot; T1-T2) ile orta sirt (2 &middot; T12) arasindaki one egilme acisi farkidir. Pelvis sabitken sadece sirtin yuvarlanmasini (kamburlasmayi) olcer. 0&deg; civari dik durusu, yuksek arti degerler one kamburlasmayi gosterir.</p></div>"
"<div class='gbox'><h4>2. Omurga Bolgeleri (T1-T2, T12, S1)</h4><p><b>1 &middot; Ust Sirt (T1-T2):</b> Kurek kemikleri ustu, omuz ve ust govde egimini izler (Motor M1).<br><b>2 &middot; Orta Sirt (T12):</b> Sirt-bel gecis bolgesini izler (Motor M2).<br><b>3 &middot; Alt Bel / Pelvis (S1):</b> Kalca ve bel tabaninin kaymasini izler (Motor M3).</p></div>"
"<div class='gbox'><h4>3. Bolge Izolasyonu Modlari</h4><p><b>Kapali:</b> Her bolge yere gore bagimsiz olculur.<br><b>Pelvis (S1) Izole:</b> Alt belin (3) hareketi 1 ve 2den cikarilir.<br><b>Kademeli (3&rarr;2&rarr;1):</b> 2. bolge 3ten, 1. bolge ise 2den ekstra bukulurse yalnizca ilgili bolgenin motoru titrer.</p></div>"
"<div class='gbox'><h4>4. Hizli Hareket Korumasi (&gt;60&deg;/sn)</h4><p>Kisi bir bardaga hizla uzanirken veya oksururken olusan gecici sarsintida uyari sayaci kisa sure bekletilir. Durus bozuklugu gercekten kaliciysa (or. 500 ms) motor titrer; boylece yanlis alarmlar onlenir.</p></div>"
"<div class='gbox'><h4>5. 2 Kademeli Watchdog &amp; 400ms Korleme</h4><p><b>Yumusak Kurtarma (1.5 sn):</b> Tek bir sensor paket keserse diger 2 sensoru resetlemeden sadece o sensore yeniden akis komutu gider.<br><b>400 ms Korleme:</b> Motor durduktan sonraki 0.4 sn boyunca mekanik sarsintinin sahte ikinci alarm uretmesini engeller.</p></div>"
"<div class='gbox'><h4>6. Kalibrasyon (K:0/3 &rarr; K:3/3) &amp; 6/9-Eksen</h4><p>Sagdaki Canli Durum tablosunda herhangi bir sensorun pusula kalibrasyonu K&lt;2 ise satir <b>KIRMIZI</b> yanar. Kutuyu havada 8 cizer gibi cevirin veya metal/ekran yakininda <b>6-Eksen (Manyetik Korumali)</b> moduna gecin.</p></div>"
"</div></div>"
"</div>"

"<script>"
"var curIso=2,curMnt=0,curTDur=5,recOn=false,cfgLoaded=false,camYaw=0.55,camPit=0.30,camZoom=1.0,drag=false,lx=0,ly=0,pDist=0;"
"var diagMeta={tcnt:0,ttime:'-',txc:0,klc:0};"
"var tgt=[{p:0,r:0,y:0,e:0,m:0,ok:0,t:0},{p:0,r:0,y:0,e:0,m:0,ok:0,t:0},{p:0,r:0,y:0,e:0,m:0,ok:0,t:0}];"
"var sm=[{p:0,r:0,y:0},{p:0,r:0,y:0},{p:0,r:0,y:0}];"
"var cv=document.getElementById('cv3d'),ctx=cv.getContext('2d');"
"var isoShort=['Izolasyon Kapali','Pelvis (S1) Izole','Kademeli (3->2->1)'];"
"var setTab=function(n){for(var i=0;i<4;i++){document.getElementById('tb'+i).classList.toggle('sel',i===n);document.getElementById('tp'+i).classList.toggle('on',i===n);}if(n===1)loadFiles();if(n===2)loadDiag();};"
"var paintIso=function(m){curIso=m;for(var i=0;i<3;i++)document.getElementById('iso'+i).classList.toggle('sel',i===m);document.getElementById('isoTag').textContent=isoShort[m];};"
"var paintMnt=function(m){curMnt=m;for(var i=0;i<2;i++)document.getElementById('mnt'+i).classList.toggle('sel',i===m);};"
"var paintTDur=function(s){curTDur=s;[2,5,10].forEach(function(v){document.getElementById('td'+v).classList.toggle('sel',v===s);});};"
"var paintZoom=function(){document.getElementById('zLbl').textContent=Math.round(camZoom*100)+'%';};"
"var adjZoom=function(d){camZoom=Math.max(0.55,Math.min(2.4,camZoom+d));paintZoom();};"
"var rstZoom=function(){camZoom=1.0;paintZoom();};"
"var setIso=async function(m){paintIso(m);await fetch('/api/iso?m='+m);};"
"var setMnt=async function(m){paintMnt(m);await fetch('/api/mnt?m='+m);};"
"var setTDur=async function(s){paintTDur(s);await fetch('/api/tdur?s='+s);};"
"var cmd=async function(u){await fetch(u);loadFiles();loadDiag();};"
"var delFile=async function(f){if(!confirm(f.substring(1)+' kaydi kalici olarak silinsin mi?'))return;var r=await fetch('/api/del?f='+encodeURIComponent(f));if(!r.ok)alert(await r.text());loadFiles();};"
"var setCam=function(c){for(var i=0;i<4;i++)document.getElementById('cam'+i).classList.toggle('sel',i===c);if(c===0){camYaw=0.55;camPit=0.30;}if(c===1){camYaw=1.57;camPit=0.08;}if(c===2){camYaw=0.0;camPit=0.10;}if(c===3){camYaw=0.0;camPit=1.40;}};"
"cv.addEventListener('pointerdown',function(e){if(e.pointerType==='touch')return;drag=true;lx=e.clientX;ly=e.clientY;cv.setPointerCapture(e.pointerId);});"
"cv.addEventListener('pointermove',function(e){if(!drag||e.pointerType==='touch')return;camYaw-=(e.clientX-lx)*0.01;camPit=Math.max(-0.35,Math.min(1.50,camPit+(e.clientY-ly)*0.01));lx=e.clientX;ly=e.clientY;});"
"cv.addEventListener('pointerup',function(){drag=false;});"
"cv.addEventListener('wheel',function(e){e.preventDefault();adjZoom(e.deltaY>0?-0.12:0.12);},{passive:false});"
"cv.addEventListener('touchstart',function(e){if(e.touches.length===1){drag=true;pDist=0;lx=e.touches[0].clientX;ly=e.touches[0].clientY;}else if(e.touches.length===2){drag=false;var dx=e.touches[0].clientX-e.touches[1].clientX,dy=e.touches[0].clientY-e.touches[1].clientY;pDist=Math.hypot(dx,dy);}},{passive:true});"
"cv.addEventListener('touchmove',function(e){if(e.touches.length===1&&drag){e.preventDefault();camYaw-=(e.touches[0].clientX-lx)*0.01;camPit=Math.max(-0.35,Math.min(1.50,camPit+(e.touches[0].clientY-ly)*0.01));lx=e.touches[0].clientX;ly=e.touches[0].clientY;}else if(e.touches.length===2&&pDist>0){e.preventDefault();var dx=e.touches[0].clientX-e.touches[1].clientX,dy=e.touches[0].clientY-e.touches[1].clientY;var nd=Math.hypot(dx,dy);camZoom=Math.max(0.55,Math.min(2.4,camZoom*(nd/pDist)));pDist=nd;paintZoom();}},{passive:false});"
"cv.addEventListener('touchend',function(e){if(e.touches.length===0){drag=false;pDist=0;}});"
"var rot3=function(v,pDeg,rDeg,yDeg){var d=Math.PI/180,px=pDeg*d,rz=-rDeg*d,yy=yDeg*d;var x=v[0],y=v[1],z=v[2];var y1=y*Math.cos(px)-z*Math.sin(px),z1=y*Math.sin(px)+z*Math.cos(px),x1=x;var x2=x1*Math.cos(rz)-y1*Math.sin(rz),y2=x1*Math.sin(rz)+y1*Math.cos(rz),z2=z1;var x3=x2*Math.cos(yy)+z2*Math.sin(yy),z3=-x2*Math.sin(yy)+z2*Math.cos(yy),y3=y2;return [x3,y3,z3];};"
"var proj=function(v){var cy=Math.cos(camYaw),sy=Math.sin(camYaw),cp=Math.cos(camPit),sp=Math.sin(camPit);var yc=v[1]-108;var x1=v[0]*cy+v[2]*sy,z1=-v[0]*sy+v[2]*cy;var y2=yc*cp+z1*sp,z2=-yc*sp+z1*cp;var sc=(390*camZoom)/(440+z2);return [cv.width*0.5+x1*sc,cv.height*0.52-y2*sc,sc];};"
"var drawSeg=function(a,b,col,w){var p1=proj(a),p2=proj(b);ctx.strokeStyle=col;ctx.lineWidth=Math.max(1.5,w*p1[2]);ctx.lineCap='round';ctx.beginPath();ctx.moveTo(p1[0],p1[1]);ctx.lineTo(p2[0],p2[1]);ctx.stroke();};"
"var drawNode=function(p,col,lbl,vib){var q=proj(p);if(vib){var rr=11*q[2]+((Date.now()/16)%12);ctx.strokeStyle='rgba(220,38,38,0.45)';ctx.lineWidth=2.5;ctx.beginPath();ctx.arc(q[0],q[1],rr,0,6.28);ctx.stroke();}ctx.fillStyle=col;ctx.beginPath();ctx.arc(q[0],q[1],Math.max(4,9*q[2]),0,6.28);ctx.fill();ctx.strokeStyle='#fff';ctx.lineWidth=2;ctx.stroke();ctx.fillStyle='#0f172a';ctx.font='700 11px sans-serif';ctx.fillText(lbl,q[0]+11,q[1]+4);};"
"var render3D=function(){for(var i=0;i<3;i++){var use=(tgt[i].ok&&tgt[i].t);var tp=use?tgt[i].p:0,tr=use?tgt[i].r:0,ty=use?tgt[i].y:0;sm[i].p+=(tp-sm[i].p)*0.22;sm[i].r+=(tr-sm[i].r)*0.22;sm[i].y+=(ty-sm[i].y)*0.22;}ctx.clearRect(0,0,cv.width,cv.height);ctx.strokeStyle='#cbd5e1';ctx.lineWidth=1;for(var g=-120;g<=120;g+=40){var a=proj([g,0,-120]),b=proj([g,0,120]);ctx.beginPath();ctx.moveTo(a[0],a[1]);ctx.lineTo(b[0],b[1]);ctx.stroke();var c=proj([-120,0,g]),d=proj([120,0,g]);ctx.beginPath();ctx.moveTo(c[0],c[1]);ctx.lineTo(d[0],d[1]);ctx.stroke();}var fP=proj([0,0,108]);ctx.fillStyle='#0284c7';ctx.font='700 11px sans-serif';ctx.fillText('ON TARAF',fP[0]-28,fP[1]+4);"
"var pS1=[0,20,0];var vL=rot3([0,78,0],sm[2].p,sm[2].r,sm[2].y);var pT12=[pS1[0]+vL[0],pS1[1]+vL[1],pS1[2]+vL[2]];var vU=rot3([0,84,0],sm[1].p,sm[1].r,sm[1].y);var pT1=[pT12[0]+vU[0],pT12[1]+vU[1],pT12[2]+vU[2]];var vH=rot3([0,34,0],sm[0].p,sm[0].r,sm[0].y);var pHead=[pT1[0]+vH[0],pT1[1]+vH[1],pT1[2]+vH[2]];"
"var hipL=rot3([-42,0,0],sm[2].p,sm[2].r,sm[2].y),hipR=rot3([42,0,0],sm[2].p,sm[2].r,sm[2].y);drawSeg([pS1[0]+hipL[0],pS1[1]+hipL[1],pS1[2]+hipL[2]],[pS1[0]+hipR[0],pS1[1]+hipR[1],pS1[2]+hipR[2]],tgt[2].e?'#dc2626':'#475569',7);"
"var shL=rot3([-56,0,0],sm[0].p,sm[0].r,sm[0].y),shR=rot3([56,0,0],sm[0].p,sm[0].r,sm[0].y);drawSeg([pT1[0]+shL[0],pT1[1]+shL[1],pT1[2]+shL[2]],[pT1[0]+shR[0],pT1[1]+shR[1],pT1[2]+shR[2]],tgt[0].e?'#dc2626':'#0284c7',8);"
"var nose=rot3([0,0,22],sm[0].p,sm[0].r,sm[0].y);drawSeg(pHead,[pHead[0]+nose[0],pHead[1]+nose[1],pHead[2]+nose[2]],'#0284c7',4);"
"drawSeg(pS1,pT12,tgt[2].e?'#dc2626':'#0d9488',7);drawSeg(pT12,pT1,tgt[1].e?'#dc2626':'#0284c7',7);drawSeg(pT1,pHead,'#94a3b8',4);"
"var qH=proj(pHead);ctx.fillStyle='#cbd5e1';ctx.beginPath();ctx.arc(qH[0],qH[1],Math.max(6,13*qH[2]),0,6.28);ctx.fill();ctx.strokeStyle='#64748b';ctx.lineWidth=2;ctx.stroke();"
"drawNode(pS1,tgt[2].ok?(tgt[2].e?'#dc2626':'#16a34a'):'#d97706','3 · Alt Bel (S1)',!!tgt[2].m);"
"drawNode(pT12,tgt[1].ok?(tgt[1].e?'#dc2626':'#16a34a'):'#d97706','2 · Orta Sirt (T12)',!!tgt[1].m);"
"drawNode(pT1,tgt[0].ok?(tgt[0].e?'#dc2626':'#16a34a'):'#d97706','1 · Ust Sirt (T1-T2)',!!tgt[0].m);"
"requestAnimationFrame(render3D);};"
"var dirTxt=function(v,pos,neg){if(Math.abs(v)<1.2)return 'Duzgun';return v>0?pos:neg;};"
"var kalTxt=function(ok,k,dof){if(!ok)return ['Bagli Degil','bad'];if(dof===6)return ['6-Eksen OK','good'];if(k>=3)return ['Kalibre (3/3)','good'];if(k===2)return ['Iyi (2/3)','good'];return ['Dusuk K:'+k+'/3!','mid'];};"
"var fmtUp=function(s){var h=Math.floor(s/3600),m=Math.floor((s%3600)/60),sc=s%60;return (h<10?'0':'')+h+':'+(m<10?'0':'')+m+':'+(sc<10?'0':'')+sc;};"
"var setRow=function(id,cls,val,sub){document.getElementById('sr'+id).className='srow '+cls;document.getElementById('sv'+id).textContent=val;document.getElementById('ss'+id).textContent=sub;};"
"var saveCfg=async function(){var p=new URLSearchParams();p.set('izo',curIso);p.set('mnt',curMnt);p.set('tdur',curTDur);p.set('sure',document.getElementById('sure').value);p.set('hist',document.getElementById('hist').value);p.set('mgate',document.getElementById('mgate').value);p.set('mguc',document.getElementById('mguc').value);p.set('dof',document.getElementById('dof').value);p.set('oto',document.getElementById('oto').checked?1:0);p.set('nabiz',document.getElementById('nabiz').checked?1:0);p.set('blk',document.getElementById('blk').checked?1:0);p.set('mgon',document.getElementById('mgon').checked?1:0);for(var i=0;i<3;i++){p.set('on'+i,document.getElementById('on'+i).value);p.set('ar'+i,document.getElementById('ar'+i).value);p.set('yn'+i,document.getElementById('yn'+i).value);p.set('dn'+i,document.getElementById('dn'+i).value);p.set('ak'+i,document.getElementById('ak'+i).checked?1:0);}var r=await fetch('/api/cfg?'+p.toString());if(r.ok){alert('Ayarlar uygulandi ve kalici kaydedildi.');loadDiag();}};"
"var toggleRec=async function(){if(!recOn){var h=encodeURIComponent(document.getElementById('hasta').value);var s=encodeURIComponent(document.getElementById('seans').value);await fetch('/api/rec?act=start&h='+h+'&s='+s);}else{await fetch('/api/rec?act=stop');}loadFiles();loadDiag();};"
"var loadCfg=async function(){var r=await fetch('/api/getcfg');var d=await r.json();paintIso(d.izo);paintMnt(d.mnt);paintTDur(d.tdur);document.getElementById('sure').value=d.sure;document.getElementById('hist').value=d.hist;document.getElementById('mgate').value=d.mgate;document.getElementById('mguc').value=d.mguc;document.getElementById('dof').value=d.dof;document.getElementById('oto').checked=!!d.oto;document.getElementById('nabiz').checked=!!d.nabiz;document.getElementById('blk').checked=!!d.blk;document.getElementById('mgon').checked=!!d.mgon;for(var i=0;i<3;i++){document.getElementById('on'+i).value=d.s[i].on;document.getElementById('ar'+i).value=d.s[i].ar;document.getElementById('yn'+i).value=d.s[i].yn;document.getElementById('dn'+i).value=d.s[i].dn;document.getElementById('ak'+i).checked=!!d.s[i].ak;}cfgLoaded=true;};"
"var loadFiles=async function(){try{var r=await fetch('/api/files');document.getElementById('files').innerHTML=await r.text();}catch(e){}};"
"var loadDiag=async function(){try{var r=await fetch('/api/diag');var d=await r.json();diagMeta=d;document.getElementById('diagBox').innerHTML=d.diag;document.getElementById('logBox').innerHTML=d.logs;}catch(e){}};"
"var tick=async function(){try{var r=await fetch('/api/state');var d=await r.json();if(!cfgLoaded)loadCfg();if(d.izo!==curIso)paintIso(d.izo);if(d.mnt!==curMnt)paintMnt(d.mnt);if(d.tdur!==curTDur)paintTDur(d.tdur);"
"var alive=0,errs=[],anyGate=false,anyBlk=false,lowK=[],missS=[];"
"for(var i=0;i<3;i++){var s=d.im[i];if(s.ok){alive++;if(d.dof===9&&s.k<2)lowK.push((i+1)+'.(K:'+s.k+')');}else{missS.push((i+1)+'.');}if(s.err)errs.push((i===0?'Ust Sirt':(i===1?'Orta Sirt':'Alt Bel'))+': '+s.tr);if(s.gt)anyGate=true;if(s.bl)anyBlk=true;tgt[i]={p:s.gp,r:s.gr,y:s.gy,e:s.err,m:s.m,ok:s.ok,t:s.t};"
"if(!s.t&&s.ok){document.getElementById('p'+i).textContent='0.0'+String.fromCharCode(176);document.getElementById('r'+i).textContent='0.0'+String.fromCharCode(176);document.getElementById('y'+i).textContent='0.0'+String.fromCharCode(176);document.getElementById('pd'+i).textContent='Sifirla';document.getElementById('rd'+i).textContent='Sifirla';document.getElementById('yd'+i).textContent='Sifirla';}else{"
"document.getElementById('p'+i).textContent=s.p.toFixed(1)+String.fromCharCode(176);document.getElementById('r'+i).textContent=s.r.toFixed(1)+String.fromCharCode(176);document.getElementById('y'+i).textContent=s.y.toFixed(1)+String.fromCharCode(176);"
"document.getElementById('pd'+i).textContent=dirTxt(s.p,'One','Arkaya');document.getElementById('rd'+i).textContent=dirTxt(s.r,'Saga','Sola');document.getElementById('yd'+i).textContent=dirTxt(s.y,'Saga Don','Sola Don');}"
"var kt=kalTxt(s.ok,s.k,d.dof),ke=document.getElementById('k'+i);ke.textContent=kt[0];ke.className='kbadge '+kt[1];"
"var pe=document.getElementById('pr'+i);if(s.gt){pe.textContent='HIZ ERTELEME';pe.className='pbadge show';}else if(s.bl){pe.textContent='400ms KORLEME';pe.className='pbadge show';}else{pe.className='pbadge';}"
"var sc=document.getElementById('sc'+i);sc.className='scard'+(s.err?' err':(!s.ok?' off':((s.gt||s.bl)?' prot':'')));"
"var mb=document.getElementById('m'+i);mb.className='mbadge'+(s.m?' on':'');mb.textContent=s.m?('M'+(i+1)+' Titriyor'):('M'+(i+1));}"
"var cs=document.getElementById('chSens');cs.textContent='Sensorler: '+alive+'/3';cs.className='chip '+(alive===3?'ok':'err');"
"var csd=document.getElementById('chSd');csd.textContent='SD: '+(d.sdok?'Hazir':'Yok');csd.className='chip '+(d.sdok?'ok':'err');"
"document.getElementById('chKif').textContent='Kifoz: '+d.kif.toFixed(1)+String.fromCharCode(176);document.getElementById('chUp').textContent=fmtUp(d.up);"
"document.getElementById('dofTag').textContent=(d.dof===6?'6-Eksen (Korumali)':'9-Eksen (Pusulali)');"
"if(missS.length){setRow('Kal','err','SENSOR YOK ('+missS.join(',')+')','Baglanti kopuk! Kablo/soketi kontrol edin.');}"
"else if(d.dof===6){setRow('Kal','ok','6-Eksen Aktif','Manyetik parazitten bagimsiz · Dusus: '+diagMeta.klc);}"
"else if(lowK.length){setRow('Kal','err','DUSUK: '+lowK.join(' '),'8 cizerek kalibre edin veya 6-Eksen secin · Kayit: '+diagMeta.klc);}"
"else{setRow('Kal','ok','1:K'+d.im[0].k+' · 2:K'+d.im[1].k+' · 3:K'+d.im[2].k,'Tum sensorler kalibre · Gecmis dusus: '+diagMeta.klc);}"
"if(d.tare){setRow('Tare','info','Aliniyor ('+d.tleft.toFixed(1)+'s)','Lutfen sabit ve dik durun...');}"
"else if(!d.tared){setRow('Tare','warn','Sifirlama Gerekli','Guvenlik kilidi: motorlar Tare sonrasi acilir');}"
"else if(d.tsway>2.5){setRow('Tare','err','HAREKETLI '+d.tsway.toFixed(1)+String.fromCharCode(176),'2.5'+String.fromCharCode(176)+' ustu salinim! Tekrar sifirlayin ('+diagMeta.tcnt+' kez)');}"
"else{setRow('Tare','ok','STABIL '+d.tsway.toFixed(1)+String.fromCharCode(176),'Toplam '+diagMeta.tcnt+' kez · Son: '+diagMeta.ttime);}"
"setRow('Gate',anyGate?'info':(d.gc>0?'ok':''),anyGate?'AKTIF! Ertelendi':(d.gc+' kez'),'Ani hareket (>60'+String.fromCharCode(176)+'/sn) yanlis alarm korumasi');"
"setRow('Blk',anyBlk?'pur':(d.bc>0?'ok':''),anyBlk?'AKTIF! 400ms':(d.bc+' kez'),'Titresim sonrasi sahte ikinci alarm korumasi');"
"var wdCls=d.wdh>0?'err':(d.wds>0?'warn':'ok');"
"setRow('Wd',wdCls,d.wds+' Yum / '+d.wdh+' Sert',d.wdh>0?'Sert reset oldu! Kablo temasini kontrol edin':(d.wds>0?'Tekil yumusak kurtarma yapildi':'Kopma veya reset yok'));"
"setRow('Sd',d.sdok?'ok':'err',d.sdok?'SD Hazir':'SD KART YOK!','Wi-Fi kesintisiz · Aktarim koruma: '+diagMeta.txc+' kez');"
"var h=document.getElementById('hero'),ht=document.getElementById('hTitle'),hs=document.getElementById('hSub');"
"if(d.tare){h.className='hero tare';ht.textContent='Durus Sifirlaniyor ('+d.tleft.toFixed(1)+' sn)...';hs.textContent='Lutfen dik ve sabit durun. Ortalama aliniyor.';}"
"else if(alive<3){h.className='hero err';ht.textContent='Sensor Baglantisi Eksik ('+alive+'/3 Aktif)';hs.textContent='Sagdaki Canli Durum tablosunu ve Teknik Tani sekmesini kontrol edin.';}"
"else if(!d.tared){h.className='hero tare';ht.textContent='3/3 Sensor Hazir — 0'+String.fromCharCode(176)+' Sifirlama Bekleniyor';hs.textContent='Guvenlik kilidi aktif: sifirlama yapilana kadar otomatik motor calismaz.';}"
"else if(errs.length){h.className='hero err';ht.textContent='Durus Bozuldu — Lutfen Diklesin';hs.textContent=errs.join(' · ');}"
"else{h.className='hero ok';ht.textContent='Durus Duzgun';var ts=(d.tsway<=2.5)?('STABIL ('+d.tsway.toFixed(1)+String.fromCharCode(176)+')'):('HAREKETLI ('+d.tsway.toFixed(1)+String.fromCharCode(176)+' - Tekrarlayin)');hs.textContent=(d.rec?('Seans kaydi suruyor ('+d.rows+' satir) · '):'')+'Tare: '+ts+(anyGate?' · Hizli hareket koruma aktif':'');}"
"recOn=!!d.rec;var rb=document.getElementById('recBtn');rb.textContent=recOn?'Seansi Bitir':'Seansi Baslat';rb.className=recOn?'err':'ok';"
"document.getElementById('recInfo').textContent=recOn?('Kaydediliyor: '+d.file+' · '+d.rows+' satir · '+d.ep+' uyari'):(d.file?('Son kayit: '+d.file+' ('+d.rows+' satir, '+d.ep+' uyari)'):'Henuz kayit baslatilmadi.');"
"if(d.file){var ef=encodeURIComponent(d.file);document.getElementById('aHtml').href='/rapor_html?f='+ef;document.getElementById('aXls').href='/rapor_xls?f='+ef;}}catch(e){}};"
"loadCfg();loadFiles();loadDiag();paintZoom();render3D();setInterval(tick,150);setInterval(loadDiag,1500);"
"</script></body></html>";

// ===== 11B. ETKILESIMLI GORSEL KARNE GRAFIK MOTORU (PROGMEM — CTAGS UYUMLU) =
const char REPORT_JS[] PROGMEM =
"var cv=document.getElementById('chCv'),ctx=cv.getContext('2d'),rd=document.getElementById('chRead'),rn=document.getElementById('chRange');"
"var vis=[1,1,1,1,1,1],autoY=1,v0=0,v1=1,maxT=1,drg=0,lx=0,hIdx=-1,pD=0;"
"if(D.length){maxT=Math.max(1,D[D.length-1][0]);v1=maxT;}"
"var fmtT=function(s,sp){if(s<0)s=0;if(sp>=3600){var h=Math.floor(s/3600),m=Math.floor((s%3600)/60);return (h<10?'0':'')+h+':'+(m<10?'0':'')+m+' sa';}if(sp>=90){var m=Math.floor(s/60),sc=Math.floor(s%60);return (m<10?'0':'')+m+':'+(sc<10?'0':'')+sc;}if(sp>=12)return Math.round(s)+' sn';return s.toFixed(1)+' sn';};"
"var scaleTag=function(sp){if(sp>=3600)return 'Saatlik Olcek';if(sp>=90)return 'Dakikalik Olcek';return 'Saniyelik Olcek';};"
"var niceStep=function(sp){var a=[0.5,1,2,5,10,15,30,60,120,300,600,900,1800,3600];var tg=sp/7;for(var i=0;i<a.length;i++)if(a[i]>=tg)return a[i];return 3600;};"
"var clampV=function(){var sp=v1-v0;if(sp<2){var mid=(v0+v1)/2;v0=mid-1;v1=mid+1;}if(v1-v0>maxT){v0=0;v1=maxT;}if(v0<0){v1-=v0;v0=0;}if(v1>maxT){v0-=(v1-maxT);v1=maxT;if(v0<0)v0=0;}};"
"var zoomAt=function(fac,frac){var sp=v1-v0,ns=Math.max(2,Math.min(maxT,sp*fac)),piv=v0+sp*frac;v0=piv-ns*frac;v1=v0+ns;clampV();drawCh();};"
"var panBy=function(frac){var sh=(v1-v0)*frac;v0+=sh;v1+=sh;clampV();drawCh();};"
"var setWin=function(sec){if(sec<=0||sec>=maxT){v0=0;v1=maxT;}else{var mid=(v0+v1)/2;v0=mid-sec/2;v1=mid+sec/2;clampV();}drawCh();};"
"var togS=function(idx,el){vis[idx]=vis[idx]?0:1;el.classList.toggle('off',!vis[idx]);drawCh();};"
"var togY=function(el){autoY=autoY?0:1;el.textContent=autoY?'Y-Ekseni: Oto':('Y-Ekseni: '+String.fromCharCode(177)+'45'+String.fromCharCode(176));drawCh();};"
"var drawCh=function(){var dpr=window.devicePixelRatio||1,W=cv.clientWidth||760,H=280;if(cv.width!==Math.round(W*dpr)||cv.height!==Math.round(H*dpr)){cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);}ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,W,H);"
"var pl=48,pr=16,pt=16,pb=40,pw=W-pl-pr,ph=H-pt-pb;var sp=Math.max(0.5,v1-v0);"
"rn.textContent='Gorunen: '+fmtT(v0,sp)+' - '+fmtT(v1,sp)+' ('+scaleTag(sp)+' · '+Math.round(maxT/sp*100)+'% Yakin)';"
"var yMax=45;if(autoY){yMax=25;for(var i=0;i<D.length;i++){var t=D[i][0];if(t<v0||t>v1)continue;for(var s=0;s<4;s++)if(vis[s])yMax=Math.max(yMax,Math.abs(D[i][s+1]));}yMax=Math.ceil(yMax/10)*10;if(yMax>180)yMax=180;}"
"var xOf=function(t){return pl+((t-v0)/sp)*pw;};var yOf=function(v){return pt+ph*0.5-(Math.max(-yMax,Math.min(yMax,v))/yMax)*(ph*0.46);};"
"ctx.fillStyle='#f8fafc';ctx.fillRect(pl,pt,pw,ph);"
"var i0=0,i1=D.length-1;while(i0<D.length-1&&D[i0+1][0]<v0)i0++;while(i1>0&&D[i1-1][0]>v1)i1--;"
"for(var i=i0;i<=i1;i++){var x1=xOf(D[i][0]),x2=(i<D.length-1)?xOf(D[i+1][0]):(x1+2),bw=Math.max(2,x2-x1);if(vis[4]&&D[i][5]){ctx.fillStyle='rgba(220,38,38,0.14)';ctx.fillRect(x1,pt,bw,ph);}else if(vis[5]&&D[i][6]){ctx.fillStyle='rgba(2,132,199,0.16)';ctx.fillRect(x1,pt,bw,ph);}}"
"var ys=[-yMax,-yMax/2,0,yMax/2,yMax];ctx.font='11px sans-serif';ctx.textAlign='right';for(var k=0;k<ys.length;k++){var yy=yOf(ys[k]);ctx.strokeStyle=ys[k]===0?'#94a3b8':'#e2e8f0';ctx.lineWidth=1;ctx.setLineDash(ys[k]===0?[4,4]:[]);ctx.beginPath();ctx.moveTo(pl,yy);ctx.lineTo(pl+pw,yy);ctx.stroke();ctx.fillStyle='#64748b';ctx.fillText((ys[k]>0?'+':'')+Math.round(ys[k])+String.fromCharCode(176),pl-6,yy+4);}ctx.setLineDash([]);"
"var ts=niceStep(sp),tStart=Math.ceil(v0/ts)*ts;ctx.textAlign='center';for(var tt=tStart;tt<=v1+0.001;tt+=ts){var xx=xOf(tt);if(xx<pl||xx>pl+pw)continue;ctx.strokeStyle='#e2e8f0';ctx.beginPath();ctx.moveTo(xx,pt);ctx.lineTo(xx,pt+ph);ctx.stroke();ctx.fillStyle='#475569';ctx.fillText(fmtT(tt,sp),xx,pt+ph+16);}"
"var cols=['#0284c7','#16a34a','#d97706','#7e22ce'];ctx.save();ctx.beginPath();ctx.rect(pl,pt,pw,ph);ctx.clip();"
"for(var s=0;s<4;s++){if(!vis[s])continue;ctx.strokeStyle=cols[s];ctx.lineWidth=2.1;ctx.beginPath();var st=0;for(var i=i0;i<=i1;i++){var xx=xOf(D[i][0]),yy=yOf(D[i][s+1]);if(!st){ctx.moveTo(xx,yy);st=1;}else ctx.lineTo(xx,yy);}ctx.stroke();}ctx.restore();"
"ctx.strokeStyle='#cbd5e1';ctx.lineWidth=1;ctx.strokeRect(pl,pt,pw,ph);"
"var sbY=H-8,sbX=pl+(v0/maxT)*pw,sbW=Math.max(18,(sp/maxT)*pw);ctx.fillStyle='#e2e8f0';ctx.fillRect(pl,sbY,pw,5);ctx.fillStyle='#0284c7';ctx.fillRect(sbX,sbY,sbW,5);"
"if(hIdx>=0&&hIdx<D.length){var p=D[hIdx],hx=xOf(p[0]);if(hx>=pl&&hx<=pl+pw){ctx.strokeStyle='#0f172a';ctx.lineWidth=1;ctx.setLineDash([3,3]);ctx.beginPath();ctx.moveTo(hx,pt);ctx.lineTo(hx,pt+ph);ctx.stroke();ctx.setLineDash([]);for(var s=0;s<4;s++)if(vis[s]){ctx.fillStyle=cols[s];ctx.beginPath();ctx.arc(hx,yOf(p[s+1]),4,0,6.28);ctx.fill();}var fl=p[5]?'UYARI / TITRESIM':(p[6]?'GUVENLIK KORUMASI':'Duzgun');rd.innerHTML='<b>Zaman:</b> '+fmtT(p[0],sp)+' &middot; <b style=color:#0284c7>1·Ust: '+p[1].toFixed(1)+'&deg;</b> &middot; <b style=color:#16a34a>2·Orta: '+p[2].toFixed(1)+'&deg;</b> &middot; <b style=color:#d97706>3·Bel: '+p[3].toFixed(1)+'&deg;</b> &middot; <b style=color:#7e22ce>Kifoz: '+p[4].toFixed(1)+'&deg;</b> &middot; <b>'+fl+'</b>';}}};"
"var pickAt=function(cx){if(!D.length)return;var rc=cv.getBoundingClientRect(),pl=48,pr=16,pw=rc.width-pl-pr;var t=v0+((cx-rc.left-pl)/pw)*(v1-v0);var lo=0,hi=D.length-1;while(lo<hi){var m=(lo+hi)>>1;if(D[m][0]<t)lo=m+1;else hi=m;}hIdx=lo;drawCh();};"
"cv.addEventListener('wheel',function(e){e.preventDefault();var rc=cv.getBoundingClientRect(),fr=Math.max(0,Math.min(1,(e.clientX-rc.left-48)/(rc.width-64)));zoomAt(e.deltaY>0?1.35:0.74,fr);},{passive:false});"
"cv.addEventListener('pointerdown',function(e){if(e.pointerType==='touch')return;drg=1;lx=e.clientX;cv.setPointerCapture(e.pointerId);});"
"cv.addEventListener('pointermove',function(e){if(e.pointerType==='touch')return;if(drg){var rc=cv.getBoundingClientRect(),dx=e.clientX-lx;lx=e.clientX;panBy(-dx/(rc.width-64));}else{pickAt(e.clientX);}});"
"cv.addEventListener('pointerup',function(){drg=0;});"
"cv.addEventListener('touchstart',function(e){if(e.touches.length===1){drg=1;pD=0;lx=e.touches[0].clientX;pickAt(lx);}else if(e.touches.length===2){drg=0;pD=Math.abs(e.touches[0].clientX-e.touches[1].clientX);}},{passive:true});"
"cv.addEventListener('touchmove',function(e){if(e.touches.length===1&&drg){e.preventDefault();var rc=cv.getBoundingClientRect(),dx=e.touches[0].clientX-lx;lx=e.touches[0].clientX;panBy(-dx/(rc.width-64));}else if(e.touches.length===2&&pD>10){e.preventDefault();var nd=Math.abs(e.touches[0].clientX-e.touches[1].clientX);zoomAt(pD/nd,0.5);pD=nd;}},{passive:false});"
"cv.addEventListener('touchend',function(e){if(e.touches.length===0){drg=0;pD=0;}});"
"window.addEventListener('resize',drawCh);drawCh();";

// ===================== 12. HAFIF /api/state VE AYRI /api/diag ===============
void handleState() {
  int allAliveTared = 1;
  for (int i = 0; i < 3; i++) {
    if (imu[i].isAlive() && !sensorTared[i]) allAliveTared = 0;
  }
  float kifozFark = (imu[0].isAlive() && imu[1].isAlive() && sensorTared[0] && sensorTared[1])
                    ? (gPitch[0] - gPitch[1]) : 0.0f;
  float tleft = 0.0f;
  if (tareAktif) {
    uint32_t el = millis() - tareBaslangicMs;
    uint32_t tot = (uint32_t)tareSureSn * 1000UL;
    tleft = (el < tot) ? ((tot - el) / 1000.0f) : 0.0f;
  }

  static char buf[1280];
  snprintf(buf, sizeof(buf),
    "{\"izo\":%u,\"mnt\":%u,\"dof\":%u,\"tdur\":%u,\"up\":%lu,\"tare\":%d,\"tleft\":%.1f,\"tared\":%d,\"tsway\":%.2f,"
    "\"rec\":%d,\"rows\":%lu,\"ep\":%u,\"sdok\":%d,\"kif\":%.2f,\"file\":\"%s\","
    "\"gc\":%lu,\"bc\":%lu,\"wds\":%lu,\"wdh\":%lu,\"im\":["
    "{\"ok\":%d,\"t\":%d,\"k\":%u,\"p\":%.2f,\"r\":%.2f,\"y\":%.2f,\"gp\":%.2f,\"gr\":%.2f,\"gy\":%.2f,\"err\":%d,\"m\":%d,\"gt\":%d,\"bl\":%d,\"tr\":\"%s\"},"
    "{\"ok\":%d,\"t\":%d,\"k\":%u,\"p\":%.2f,\"r\":%.2f,\"y\":%.2f,\"gp\":%.2f,\"gr\":%.2f,\"gy\":%.2f,\"err\":%d,\"m\":%d,\"gt\":%d,\"bl\":%d,\"tr\":\"%s\"},"
    "{\"ok\":%d,\"t\":%d,\"k\":%u,\"p\":%.2f,\"r\":%.2f,\"y\":%.2f,\"gp\":%.2f,\"gr\":%.2f,\"gy\":%.2f,\"err\":%d,\"m\":%d,\"gt\":%d,\"bl\":%d,\"tr\":\"%s\"}"
    "]}",
    izolasyonModu, montajModu, dofModu, tareSureSn, (unsigned long)(millis() / 1000),
    tareAktif ? 1 : 0, tleft, allAliveTared, sonTareSapmaDeg,
    kayitAktif ? 1 : 0, (unsigned long)toplamSatir, aktifEpizotNo, sdHazir ? 1 : 0,
    kifozFark, sonDosyaAdi.c_str(),
    (unsigned long)motionGateCount, (unsigned long)blankCount, (unsigned long)softWdCount, (unsigned long)hardWdCount,
    imu[0].isAlive(), sensorTared[0], imu[0].accuracy, ePitch[0], eRoll[0], eYaw[0], gPitch[0], gRoll[0], gYaw[0], ihlalAktif[0], motorCikis[0], gateActiveNow[0] ? 1 : 0, blankActiveNow[0] ? 1 : 0, ihlalTr[0].c_str(),
    imu[1].isAlive(), sensorTared[1], imu[1].accuracy, ePitch[1], eRoll[1], eYaw[1], gPitch[1], gRoll[1], gYaw[1], ihlalAktif[1], motorCikis[1], gateActiveNow[1] ? 1 : 0, blankActiveNow[1] ? 1 : 0, ihlalTr[1].c_str(),
    imu[2].isAlive(), sensorTared[2], imu[2].accuracy, ePitch[2], eRoll[2], eYaw[2], gPitch[2], gRoll[2], gYaw[2], ihlalAktif[2], motorCikis[2], gateActiveNow[2] ? 1 : 0, blankActiveNow[2] ? 1 : 0, ihlalTr[2].c_str()
  );
  server.send(200, "application/json", buf);
}

void handleDiag() {
  static char diag[760];
  snprintf(diag, sizeof(diag),
    "SPI: %d Hz (%u-Eksen) | Wi-Fi Sleep: KAPALI | WD: %lu Yum / %lu Sert (Son:%u) | SD: %s<br>"
    "1 (CS:%u INT:%u=%d) HDR:%02X %02X %02X %02X | ACK:%lu Pkt:%lu Hata:%lu | Hiz:%.0f&deg;/s | K:%u/3<br>"
    "2 (CS:%u INT:%u=%d) HDR:%02X %02X %02X %02X | ACK:%lu Pkt:%lu Hata:%lu | Hiz:%.0f&deg;/s | K:%u/3<br>"
    "3 (CS:%u INT:%u=%d) HDR:%02X %02X %02X %02X | ACK:%lu Pkt:%lu Hata:%lu | Hiz:%.0f&deg;/s | K:%u/3<br>"
    "Ham INT -&gt; GPIO5:%d | GPIO6:%d | GPIO7:%d",
    BNO_SPI_HZ, dofModu, (unsigned long)softWdCount, (unsigned long)hardWdCount, wdSrc, sdDurumMetni.c_str(),
    imu[0].csPin, imu[0].intPin, digitalRead(imu[0].intPin), imu[0].firstHdr[0], imu[0].firstHdr[1], imu[0].firstHdr[2], imu[0].firstHdr[3], (unsigned long)imu[0].ch2AckCount, (unsigned long)imu[0].packetCount, (unsigned long)imu[0].badPacketCount, angVelDegS[0], imu[0].accuracy,
    imu[1].csPin, imu[1].intPin, digitalRead(imu[1].intPin), imu[1].firstHdr[0], imu[1].firstHdr[1], imu[1].firstHdr[2], imu[1].firstHdr[3], (unsigned long)imu[1].ch2AckCount, (unsigned long)imu[1].packetCount, (unsigned long)imu[1].badPacketCount, angVelDegS[1], imu[1].accuracy,
    imu[2].csPin, imu[2].intPin, digitalRead(imu[2].intPin), imu[2].firstHdr[0], imu[2].firstHdr[1], imu[2].firstHdr[2], imu[2].firstHdr[3], (unsigned long)imu[2].ch2AckCount, (unsigned long)imu[2].packetCount, (unsigned long)imu[2].badPacketCount, angVelDegS[2], imu[2].accuracy,
    digitalRead(5), digitalRead(6), digitalRead(7)
  );

  const char* tagCls[4] = {"t-kal", "t-kor", "t-wd", "t-err"};
  const char* tagLbl[4] = {"KALIBRASYON", "KORUMA", "WATCHDOG", "HATA"};
  String logsHtml = "";
  if (diagLogSayisi == 0) {
    logsHtml = "Henuz kalibrasyon, koruma veya ariza olayi kaydedilmedi.";
  } else {
    int startIdx = (diagLogSayisi > 16) ? (diagLogSayisi - 16) : 0;
    for (int i = diagLogSayisi - 1; i >= startIdx; i--) {
      if (logsHtml.length()) logsHtml += "<br>";
      uint8_t t = (diagLog[i].tip < 4) ? diagLog[i].tip : 1;
      logsHtml += "[" + formatUptime(diagLog[i].upSn) + "] <span class='tag " + String(tagCls[t]) + "'>" + String(tagLbl[t]) + "</span> " + String(diagLog[i].mesaj);
    }
  }

  String tt = tareSayisi ? formatUptime(sonTareUpSn) : String("-");
  static char buf[3600];
  snprintf(buf, sizeof(buf),
    "{\"tcnt\":%lu,\"tsway\":%.2f,\"ttime\":\"%s\",\"gc\":%lu,\"bc\":%lu,\"wds\":%lu,\"wdh\":%lu,\"txc\":%lu,\"klc\":%lu,\"diag\":\"%s\",\"logs\":\"%s\"}",
    (unsigned long)tareSayisi, sonTareSapmaDeg, tt.c_str(),
    (unsigned long)motionGateCount, (unsigned long)blankCount,
    (unsigned long)softWdCount, (unsigned long)hardWdCount,
    (unsigned long)txProtectCount, (unsigned long)kalLowEventCount,
    diag, logsHtml.c_str()
  );
  server.send(200, "application/json", buf);
}

void handleGetCfg() {
  static char buf[600];
  snprintf(buf, sizeof(buf),
    "{\"izo\":%u,\"mnt\":%u,\"dof\":%u,\"tdur\":%u,\"sure\":%u,\"hist\":%.1f,\"mgate\":%u,\"mguc\":%u,\"oto\":%d,\"nabiz\":%d,\"blk\":%d,\"mgon\":%d,\"s\":["
    "{\"on\":%.1f,\"ar\":%.1f,\"yn\":%.1f,\"dn\":%.1f,\"ak\":%d},"
    "{\"on\":%.1f,\"ar\":%.1f,\"yn\":%.1f,\"dn\":%.1f,\"ak\":%d},"
    "{\"on\":%.1f,\"ar\":%.1f,\"yn\":%.1f,\"dn\":%.1f,\"ak\":%d}]}",
    izolasyonModu, montajModu, dofModu, tareSureSn, sureMs, histerezisDeg, motionGateDegS, motorGucPct,
    otoMotorAktif ? 1 : 0, nabizModu ? 1 : 0, korlemeAktif ? 1 : 0, motionGateAktif ? 1 : 0,
    esik[0].one, esik[0].arka, esik[0].yan, esik[0].don, esik[0].aktif ? 1 : 0,
    esik[1].one, esik[1].arka, esik[1].yan, esik[1].don, esik[1].aktif ? 1 : 0,
    esik[2].one, esik[2].arka, esik[2].yan, esik[2].don, esik[2].aktif ? 1 : 0
  );
  server.send(200, "application/json", buf);
}

void handleCfg() {
  uint8_t prevDof = dofModu;
  if (server.hasArg("izo"))   izolasyonModu   = (uint8_t)constrain((int)server.arg("izo").toInt(), 0, 2);
  if (server.hasArg("mnt"))   montajModu      = (uint8_t)constrain((int)server.arg("mnt").toInt(), 0, 1);
  if (server.hasArg("tdur")) {
    int t = server.arg("tdur").toInt();
    if (t == 2 || t == 5 || t == 10) tareSureSn = (uint8_t)t;
  }
  if (server.hasArg("dof")) {
    int d = server.arg("dof").toInt();
    if (d == 6 || d == 9) dofModu = (uint8_t)d;
  }
  if (server.hasArg("sure"))  sureMs          = (uint16_t)constrain((int)server.arg("sure").toInt(), 0, 5000);
  if (server.hasArg("hist"))  histerezisDeg   = constrain((float)server.arg("hist").toFloat(), 0.0f, 10.0f);
  if (server.hasArg("mgate")) motionGateDegS  = (uint16_t)constrain((int)server.arg("mgate").toInt(), 20, 300);
  if (server.hasArg("mguc"))  motorGucPct     = (uint8_t)constrain((int)server.arg("mguc").toInt(), 30, 100);
  if (server.hasArg("oto"))   otoMotorAktif   = (server.arg("oto").toInt() != 0);
  if (server.hasArg("nabiz")) nabizModu       = (server.arg("nabiz").toInt() != 0);
  if (server.hasArg("blk"))   korlemeAktif    = (server.arg("blk").toInt() != 0);
  if (server.hasArg("mgon"))  motionGateAktif = (server.arg("mgon").toInt() != 0);

  for (int i = 0; i < 3; i++) {
    String idx = String(i);
    if (server.hasArg("on" + idx)) esik[i].one   = constrain((float)server.arg("on" + idx).toFloat(), 0.0f, 90.0f);
    if (server.hasArg("ar" + idx)) esik[i].arka  = constrain((float)server.arg("ar" + idx).toFloat(), 0.0f, 90.0f);
    if (server.hasArg("yn" + idx)) esik[i].yan   = constrain((float)server.arg("yn" + idx).toFloat(), 0.0f, 90.0f);
    if (server.hasArg("dn" + idx)) esik[i].don   = constrain((float)server.arg("dn" + idx).toFloat(), 0.0f, 90.0f);
    if (server.hasArg("ak" + idx)) esik[i].aktif = (server.arg("ak" + idx).toInt() != 0);
  }
  ayarlariKaydet();
  if (dofModu != prevDof) {
    char m[64];
    snprintf(m, sizeof(m), "Sensor modu degisti: %u-Eksen (%s)", dofModu, dofModu == 6 ? "Manyetik Korumali" : "Pusulali");
    logOlay(LOG_KAL, m);
    tumImulariBaslat(true);
  }
  server.send(200, "text/plain", "OK");
}

void handleIso() {
  if (server.hasArg("m")) {
    izolasyonModu = (uint8_t)constrain((int)server.arg("m").toInt(), 0, 2);
    ayarlariKaydet();
  }
  server.send(200, "text/plain", "OK");
}

void handleMnt() {
  if (server.hasArg("m")) {
    montajModu = (uint8_t)constrain((int)server.arg("m").toInt(), 0, 1);
    ayarlariKaydet();
  }
  server.send(200, "text/plain", "OK");
}

void handleTDur() {
  if (server.hasArg("s")) {
    int s = server.arg("s").toInt();
    if (s == 2 || s == 5 || s == 10) {
      tareSureSn = (uint8_t)s;
      ayarlariKaydet();
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleMTest() {
  int m = server.hasArg("m") ? (int)server.arg("m").toInt() : -1;
  uint32_t now = millis();
  if (m >= 0 && m <= 2) {
    manuelMotBitis[m] = now + 500;
  } else if (m == 9) {
    siraliTestAktif = true;
    siraliTestBasla = now;
  }
  server.send(200, "text/plain", "OK");
}

void handleRec() {
  String act = server.arg("act");
  if (act == "start") {
    bool ok = kayitBaslat(server.arg("h"), server.arg("s"));
    server.send(ok ? 200 : 500, "text/plain", ok ? "STARTED" : sdDurumMetni);
  } else {
    kayitDurdur();
    server.send(200, "text/plain", "STOPPED");
  }
}

void handleFiles() {
  if (!sdHazir) { server.send(200, "text/html", "<small>SD kart hazir degil.</small>"); return; }
  File root = SD.open("/");
  String out = "<b>Kayitli Seanslar (SD Kart):</b>";
  int cnt = 0;
  while (File f = root.openNextFile()) {
    String nm = String(f.name());
    if (!f.isDirectory() && nm.endsWith(".csv")) {
      if (!nm.startsWith("/")) nm = "/" + nm;
      String sh = nm.substring(1);
      bool isAct = (kayitAktif && nm == sonDosyaAdi);
      out += "<div class='frow'><span><b>" + sh + "</b> (" + String(f.size() / 1024) + " KB)" + String(isAct ? " <small style='color:#16a34a'>[KAYITTA]</small>" : "") + "</span><span class='fbtns'>"
             "<a href='/rapor_html?f=" + nm + "' target='_blank'><button class='sm pur' type='button'>Gorsel Karne</button></a>"
             "<a href='/rapor_xls?f=" + nm + "'><button class='sm warn' type='button'>Renkli Excel</button></a>"
             "<a href='/dl?f=" + nm + "'><button class='sm' type='button'>CSV</button></a>"
             "<button class='sm err' type='button' onclick=\"delFile('" + nm + "')\">Sil</button>"
             "</span></div>";
      cnt++;
    }
    f.close();
  }
  root.close();
  if (cnt == 0) out += "<div class='hint'>Henuz kayitli seans yok.</div>";
  server.send(200, "text/html", out);
}

void handleDelete() {
  if (!sdHazir || !server.hasArg("f")) { server.send(400, "text/plain", "Gecersiz istek"); return; }
  String p = server.arg("f");
  if (!p.startsWith("/")) p = "/" + p;
  if (p.indexOf("..") >= 0 || !p.endsWith(".csv")) { server.send(400, "text/plain", "Gecersiz dosya"); return; }
  if (kayitAktif && p == sonDosyaAdi) { server.send(409, "text/plain", "Aktif kayit dosyasi once durdurulmalidir."); return; }
  if (!SD.exists(p)) { server.send(404, "text/plain", "Dosya bulunamadi"); return; }
  if (SD.remove(p)) {
    if (p == sonDosyaAdi) sonDosyaAdi = "";
    server.send(200, "text/plain", "Silindi");
  } else {
    server.send(500, "text/plain", "Dosya silinemedi");
  }
}

void handleDownload() {
  if (!sdHazir || !server.hasArg("f")) { server.send(404, "text/plain", "Bulunamadi"); return; }
  String p = server.arg("f");
  if (!p.startsWith("/")) p = "/" + p;
  if (!SD.exists(p)) { server.send(404, "text/plain", "Dosya yok"); return; }

  motorlariSustur();
  txProtectCount++;
  logOlay(LOG_KOR, "CSV aktarimi -> Motorlar guvenle duraklatildi");
  if (kayitAktif && p == sonDosyaAdi) kayitDosyasi.flush();
  File f = SD.open(p, FILE_READ);
  if (!f) { aktarimBitir(); server.send(500, "text/plain", "Dosya acilamadi"); return; }

  server.sendHeader("Content-Disposition", "attachment; filename=" + p.substring(1));
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/csv; charset=utf-8", "");

  static char chunk[1025];
  while (f.available()) {
    size_t n = f.read((uint8_t*)chunk, 1024);
    if (n > 0) {
      chunk[n] = '\0';
      server.sendContent(chunk);
    }
    arkaPlanServis();
  }
  f.close();
  server.sendContent("");
  aktarimBitir();
}

String seciliDosyaYolu() {
  String p = server.hasArg("f") ? server.arg("f") : sonDosyaAdi;
  if (p.length() && !p.startsWith("/")) p = "/" + p;
  return p;
}

// ---------- RAPOR 1: ETKILESIMLI ZOOMLU GRAFIKLI GORSEL KLINIK KARNE --------
void handleRaporHtml() {
  motorlariSustur();
  txProtectCount++;
  String yol = seciliDosyaYolu();
  if (kayitAktif && yol == sonDosyaAdi) kayitDosyasi.flush();

  static CsvAnaliz an;
  bool ok = analizEtCsv(yol, an);
  if (!ok) {
    aktarimBitir();
    server.send(200, "text/html; charset=utf-8",
      "<!DOCTYPE html><html><meta charset='utf-8'><body style='font-family:sans-serif;padding:24px'>"
      "<h2>Rapor olusturulacak kayit bulunamadi</h2>"
      "<p>Once en az bir seans kaydi baslatip durdurun veya SD listesinden bir dosya secin.</p></body></html>");
    return;
  }

  float dogruPct = 100.0f * (an.totalRows - an.errRows) / (float)an.totalRows;
  int puan = (int)roundf(dogruPct);
  const char* pRenk   = (puan >= 80) ? "#16a34a" : ((puan >= 55) ? "#d97706" : "#dc2626");
  const char* pDerece = (puan >= 80) ? "Cok Iyi / Dengeli Durus" : ((puan >= 55) ? "Orta / Gelistirilmeli" : "Yogun Destek Gerekli");
  float uyariDk = (an.durSn > 1.0f) ? (an.epCount * 60.0f / an.durSn) : 0.0f;
  float errSn = an.errRows * 0.05f;
  float dashOff = 282.74f * (1.0f - (puan / 100.0f));

  float rPct[3];
  const char* rCol[3];
  const char* rBg[3];
  int enCokBolge = 0;
  for (int i = 0; i < 3; i++) {
    rPct[i] = 100.0f * an.regErr[i] / (float)an.totalRows;
    rCol[i] = (rPct[i] < 10.0f) ? "#16a34a" : ((rPct[i] < 30.0f) ? "#d97706" : "#dc2626");
    rBg[i]  = (rPct[i] < 10.0f) ? "#dcfce7" : ((rPct[i] < 30.0f) ? "#fef3c7" : "#fee2e2");
    if (rPct[i] > rPct[enCokBolge]) enCokBolge = i;
  }

  String klinikOzet = "Bu seansta kullanici toplam <b>" + String(an.durSn, 1) + " saniye</b> (" + String(an.totalRows) +
    " ornek) boyunca izlenmis ve surenin <b>%" + String(dogruPct, 1) + "</b> bolumunde dogru posturunu korumustur (<b>" + String(pDerece) + "</b>). ";
  if (an.epCount == 0) {
    klinikOzet += "Seans boyunca esik asimi ve titresim uyarisi olusmamistir. ";
  } else {
    klinikOzet += "Toplam <b>" + String(an.epCount) + " kez</b> durus bozulmasi tespit edilmis; en fazla uyari <b>" +
      String(imu[enCokBolge].ad) + "</b> bolgesinde (<b>%" + String(rPct[enCokBolge], 1) + "</b>) gorulmustur. "
      "Maksimum kamburluk (kifoz) farki <b>" + String(an.maxKifoz, 1) + "&deg;</b> olculmustur. ";
  }
  if (an.korCount > 0) {
    klinikOzet += "Guvenlik katmani seans icinde <b>" + String(an.korCount) + " kez</b> devreye girerek yanlis alarmlari veya veri kesintilerini engellemistir.";
  }

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  server.sendContent(
    "<!DOCTYPE html><html lang='tr'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ReMove Gorsel Klinik Karne</title>"
    "<style>"
    "body{font-family:-apple-system,Segoe UI,sans-serif;max-width:960px;margin:18px auto;padding:0 14px;color:#0f172a;background:#fff;line-height:1.45}"
    ".top{display:flex;justify-content:space-between;align-items:center;border-bottom:2px solid #e2e8f0;padding-bottom:12px;gap:12px;flex-wrap:wrap}"
    ".sum{background:#f0f9ff;border:1px solid #bae6fd;border-left:5px solid #0284c7;border-radius:10px;padding:12px 14px;margin:14px 0;font-size:.9rem}"
    ".kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:8px;margin:12px 0}"
    ".kpi{border:1px solid #e2e8f0;border-radius:10px;padding:10px;background:#f8fafc;text-align:center}"
    ".kpi small{display:block;color:#64748b;font-size:.73rem}.kpi b{font-size:1.08rem}"
    ".sec{display:grid;grid-template-columns:230px 1fr;gap:14px;align-items:center;margin:12px 0}@media(max-width:680px){.sec{grid-template-columns:1fr}}"
    ".card{border:1px solid #e2e8f0;border-radius:12px;padding:13px;margin-bottom:14px;page-break-inside:avoid}"
    "h3{margin:0 0 8px;font-size:1rem;color:#0f172a}"
    "table{width:100%;border-collapse:collapse;font-size:.82rem}th,td{border:1px solid #cbd5e1;padding:6px;text-align:center}th{background:#f1f5f9}"
    ".chbar{display:flex;gap:5px;flex-wrap:wrap;align-items:center;justify-content:space-between;margin-bottom:8px}"
    ".chbtns{display:flex;gap:5px;flex-wrap:wrap;align-items:center}"
    ".cbtn{border:1px solid #cbd5e1;background:#f8fafc;color:#0f172a;padding:5px 9px;border-radius:7px;font-size:.76rem;font-weight:700;cursor:pointer}"
    ".cbtn:hover{background:#e2e8f0}"
    ".readout{background:#f1f5f9;border:1px solid #e2e8f0;border-radius:8px;padding:7px 10px;font-size:.8rem;margin-bottom:8px;color:#334155}"
    "#chCv{width:100%;height:280px;display:block;border-radius:8px;cursor:crosshair;touch-action:none}"
    ".leg{display:flex;gap:6px;font-size:.77rem;margin-top:9px;flex-wrap:wrap}"
    ".lchip{display:inline-flex;align-items:center;gap:5px;padding:4px 9px;border-radius:99px;border:1px solid #cbd5e1;background:#fff;cursor:pointer;font-weight:600;user-select:none;transition:.15s}"
    ".lchip.off{opacity:.35;text-decoration:line-through}"
    ".dot{display:inline-block;width:10px;height:10px;border-radius:50%}"
    ".ggrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:9px;margin-top:8px}"
    ".gbox{background:#f8fafc;border:1px solid #e2e8f0;border-radius:9px;padding:9px 11px;font-size:.8rem;color:#334155}"
    ".gbox b{color:#0284c7;display:block;margin-bottom:3px}"
    ".pill{display:inline-block;padding:2px 8px;border-radius:99px;font-size:.74rem;font-weight:700;background:#e0f2fe;color:#0369a1}"
    "@media print{.noprint{display:none}body{margin:0}}"
    "</style></head><body>"
  );

  String head =
    "<div class='top'><div><h1 style='margin:0;font-size:1.38rem'>ReMove Gorsel Klinik Seans Karnesi</h1>"
    "<p style='margin:4px 0;color:#475569;font-size:.88rem'>Kayit: <b>" + yol.substring(1) + "</b> &middot; Izolasyon: <b>" + String(an.izoAd) + "</b> &middot; Sensor: <b>" + String(dofModu) + "-Eksen</b></p>"
    "<span style='display:inline-block;padding:3px 10px;border-radius:99px;font-size:.78rem;font-weight:700;background:#f1f5f9;color:" + String(pRenk) + ";border:1px solid " + String(pRenk) + "'>" + String(pDerece) + "</span>"
    "<p class='noprint' style='margin:9px 0 0'><button onclick='window.print()' style='padding:8px 14px;background:#0284c7;color:#fff;border:none;border-radius:8px;font-weight:700;cursor:pointer'>PDF Olarak Kaydet / Yazdir</button></p></div>"
    "<div style='text-align:center'><svg width='116' height='116' viewBox='0 0 112 112'>"
    "<circle cx='56' cy='56' r='45' fill='none' stroke='#e2e8f0' stroke-width='11'/>"
    "<circle cx='56' cy='56' r='45' fill='none' stroke='" + String(pRenk) + "' stroke-width='11' stroke-linecap='round' stroke-dasharray='282.74' stroke-dashoffset='" + String(dashOff, 1) + "' transform='rotate(-90 56 56)'/>"
    "<text x='56' y='60' text-anchor='middle' font-size='26' font-weight='800' fill='" + String(pRenk) + "'>" + String(puan) + "</text>"
    "<text x='56' y='76' text-anchor='middle' font-size='9.5' fill='#64748b'>POSTUR PUANI</text></svg></div></div>"
    "<div class='sum'><b>Seans Degerlendirme Ozeti:</b> " + klinikOzet + "</div>";
  server.sendContent(head);

  String kpiHtml =
    "<div class='kpis'>"
    "<div class='kpi'><small>Toplam Sure</small><b>" + String(an.durSn, 1) + " sn</b></div>"
    "<div class='kpi'><small>Hatali Sure</small><b style='color:#dc2626'>" + String(errSn, 1) + " sn (%" + String(100.0f - dogruPct, 1) + ")</b></div>"
    "<div class='kpi'><small>Uyari Sayisi</small><b>" + String(an.epCount) + " (" + String(uyariDk, 1) + "/dk)</b></div>"
    "<div class='kpi'><small>Maks Kifoz Farki</small><b>" + String(an.maxKifoz, 1) + "&deg;</b></div>"
    "<div class='kpi'><small>Sifirlama (Tare)</small><b>" + String(sonTareSapmaDeg, 1) + "&deg; (" + String(tareSureSn) + "s)</b></div>"
    "<div class='kpi'><small>Watchdog (Yum / Sert)</small><b>" + String(softWdCount) + " / " + String(hardWdCount) + "</b></div>"
    "</div>";
  server.sendContent(kpiHtml);
  arkaPlanServis();

  // Etkilesimli Zoom / Pan / Katman Ac-Kapa Grafigi (En one alindi!)
  server.sendContent(
    "<div class='card'><h3>Zaman Icerisinde Omurga Egilme, Kifoz ve Koruma Grafigi (Etkilesimli)</h3>"
    "<p style='margin:0 0 8px;font-size:.8rem;color:#475569'><b>Nasil okunur?</b> Fare tekerlegi veya <b>+ / &minus;</b> ile buyutup kucultun; surukleyerek zaman cizelgesinde gezinin. Ust uste binen cizgileri ayirmak icin alttaki renkli etiketlere tiklayip gizleyebilirsiniz.</p>"
    "<div class='chbar noprint'><div class='chbtns'>"
    "<button class='cbtn' type='button' onclick='zoomAt(0.6,0.5)'>+ Yakinlastir</button>"
    "<button class='cbtn' type='button' onclick='zoomAt(1.65,0.5)'>&minus; Uzaklastir</button>"
    "<button class='cbtn' type='button' onclick='panBy(-0.25)'>&#9664; Sola</button>"
    "<button class='cbtn' type='button' onclick='panBy(0.25)'>Saga &#9654;</button>"
    "<button class='cbtn' type='button' onclick='setWin(15)'>15 sn</button>"
    "<button class='cbtn' type='button' onclick='setWin(60)'>1 dk</button>"
    "<button class='cbtn' type='button' onclick='setWin(300)'>5 dk</button>"
    "<button class='cbtn' type='button' onclick='setWin(0)'>Tumu</button>"
    "<button class='cbtn' type='button' onclick='togY(this)'>Y-Ekseni: Oto</button>"
    "</div><small id='chRange' style='color:#0284c7;font-weight:700'></small></div>"
    "<div id='chRead' class='readout'>Detayli degerleri gormek icin grafigin uzerinde gezinin veya dokunun.</div>"
    "<canvas id='chCv'></canvas>"
    "<div class='leg'>"
    "<span class='lchip' onclick='togS(0,this)'><i class='dot' style='background:#0284c7'></i>1 &middot; Ust Sirt</span>"
    "<span class='lchip' onclick='togS(1,this)'><i class='dot' style='background:#16a34a'></i>2 &middot; Orta Sirt</span>"
    "<span class='lchip' onclick='togS(2,this)'><i class='dot' style='background:#d97706'></i>3 &middot; Alt Bel</span>"
    "<span class='lchip' onclick='togS(3,this)'><i class='dot' style='background:#7e22ce'></i>Kifoz Farki</span>"
    "<span class='lchip' onclick='togS(4,this)'><i class='dot' style='background:#fca5a5'></i>Uyari / Titresim</span>"
    "<span class='lchip' onclick='togS(5,this)'><i class='dot' style='background:#7dd3fc'></i>Guvenlik Korumasi</span>"
    "</div></div>"
  );

  // Guvenlik Korumalari & Kalibrasyon Ozeti
  String protCard =
    "<div class='card' style='border-color:#7dd3fc;background:#f8fafc'><h3>Guvenlik Korumalari &amp; Kalibrasyon Ozeti (Seans Icinde Neler Korundu?)</h3>"
    "<div class='kpis'>"
    "<div class='kpi' style='background:#fff'><small>Tare Kalitesi</small><b>" + String(sonTareSapmaDeg <= 2.5f ? "STABIL" : "HAREKETLI") + " (" + String(sonTareSapmaDeg, 1) + "&deg;)</b></div>"
    "<div class='kpi' style='background:#fff'><small>Hizli Hareket Korumasi</small><b>" + String(an.korHizSatir) + " ornek (" + String(an.korHizSatir * 0.05f, 1) + " sn)</b></div>"
    "<div class='kpi' style='background:#fff'><small>400ms Motor Korleme</small><b>" + String(an.korBlkSatir) + " ornek (" + String(an.korBlkSatir * 0.05f, 1) + " sn)</b></div>"
    "<div class='kpi' style='background:#fff'><small>Seans Ici WD (Yum/Sert)</small><b>" + String(an.korWdYum) + " / " + String(an.korWdSert) + "</b></div>"
    "<div class='kpi' style='background:#fff'><small>Dusuk Kalibrasyon (K&lt;2)</small><b>" + String(an.korKalSatir) + " ornek</b></div>"
    "</div>";
  if (an.korCount > 0) {
    protCard += "<table><tr><th>#</th><th>Zaman (sn)</th><th>Devreye Giren Koruma</th><th>Ne Yapildi?</th></tr>";
    for (uint16_t i = 0; i < an.korCount; i++) {
      protCard += "<tr><td>" + String(i + 1) + "</td><td><b>" + String(an.korOlay[i].sn, 2) + " sn</b></td>"
                  "<td><span class='pill'>" + String(an.korOlay[i].tur) + "</span></td>"
                  "<td style='text-align:left'>" + String(an.korOlay[i].detay) + "</td></tr>";
      if ((i & 15) == 0) arkaPlanServis();
    }
    protCard += "</table>";
  } else {
    protCard += "<p style='margin:4px 0 0;font-size:.82rem;color:#166534'><b>Not:</b> Bu seans boyunca acil koruma mudahalesi gerekmedi (tum korumalar aktif ve beklemede).</p>";
  }
  protCard += "</div>";
  server.sendContent(protCard);
  arkaPlanServis();

  // Sirt Isi Haritasi + Kalibrasyon
  String heat =
    "<div class='card'><h3>Sirt Isi Haritasi ve Bolgesel Kalibrasyon Analizi</h3>"
    "<p style='margin:0 0 8px;font-size:.81rem;color:#475569'>Renk kodlari: <b style='color:#16a34a'>Yesil (%0-10)</b> dengeli, <b style='color:#d97706'>Sari (%10-30)</b> dikkat gerektirir, <b style='color:#dc2626'>Kirmizi (%30+)</b> sik durus bozulmasi anlamina gelir.</p>"
    "<div class='sec'>"
    "<svg width='220' height='220' viewBox='0 0 220 220' style='margin:auto;display:block'>"
    "<circle cx='110' cy='26' r='16' fill='#e2e8f0' stroke='#64748b' stroke-width='2'/>"
    "<path d='M58 58 Q110 44 162 58 L150 184 Q110 198 70 184 Z' fill='#f8fafc' stroke='#94a3b8' stroke-width='2'/>"
    "<line x1='110' y1='48' x2='110' y2='184' stroke='#cbd5e1' stroke-width='6' stroke-linecap='round'/>"
    "<rect x='66' y='58' width='88' height='36' rx='10' fill='" + String(rBg[0]) + "' stroke='" + String(rCol[0]) + "' stroke-width='2.5'/>"
    "<text x='110' y='74' text-anchor='middle' font-size='11' font-weight='700' fill='#0f172a'>1 &middot; T1-T2 (M1)</text>"
    "<text x='110' y='88' text-anchor='middle' font-size='11' font-weight='800' fill='" + String(rCol[0]) + "'>%" + String(rPct[0], 1) + " ihlal</text>"
    "<rect x='70' y='102' width='80' height='36' rx='10' fill='" + String(rBg[1]) + "' stroke='" + String(rCol[1]) + "' stroke-width='2.5'/>"
    "<text x='110' y='118' text-anchor='middle' font-size='11' font-weight='700' fill='#0f172a'>2 &middot; T12 (M2)</text>"
    "<text x='110' y='132' text-anchor='middle' font-size='11' font-weight='800' fill='" + String(rCol[1]) + "'>%" + String(rPct[1], 1) + " ihlal</text>"
    "<rect x='72' y='146' width='76' height='36' rx='10' fill='" + String(rBg[2]) + "' stroke='" + String(rCol[2]) + "' stroke-width='2.5'/>"
    "<text x='110' y='162' text-anchor='middle' font-size='11' font-weight='700' fill='#0f172a'>3 &middot; S1 (M3)</text>"
    "<text x='110' y='176' text-anchor='middle' font-size='11' font-weight='800' fill='" + String(rCol[2]) + "'>%" + String(rPct[2], 1) + " ihlal</text>"
    "</svg>"
    "<div><table><tr><th>Bolge</th><th>Ihlal %</th><th>Maks On / Yan / Don</th><th>Ort. Kalibrasyon</th><th>Guvenilirlik</th></tr>";
  for (int i = 0; i < 3; i++) {
    float avgK = an.kalSum[i] / (float)an.totalRows;
    float k3p  = 100.0f * an.kal3[i] / (float)an.totalRows;
    String kNot = (dofModu == 6) ? "6-Eksen (Stabil)" : ((avgK >= 2.2f) ? "Yuksek" : ((avgK >= 1.2f) ? "Orta" : "Dusuk (8 Ciz)"));
    heat += "<tr style='background:" + String(rBg[i]) + "'><td><b>" + String(imu[i].ad) + "</b></td><td><b>%" + String(rPct[i], 1) + "</b></td>"
            "<td>" + String(an.maxOn[i], 1) + "&deg; / " + String(an.maxYan[i], 1) + "&deg; / " + String(an.maxDon[i], 1) + "&deg;</td>"
            "<td>" + String(avgK, 2) + "/3 (%" + String(k3p, 0) + " tam)</td><td><b>" + kNot + "</b></td></tr>";
  }
  heat += "</table></div></div></div>";
  server.sendContent(heat);
  arkaPlanServis();

  // Hata Epizotlari
  server.sendContent(
    "<div class='card'><h3>Durus Bozulma (Hata) Zaman Cizelgesi (" + String(an.epCount) + " Olay)</h3>"
    "<table><tr><th>#</th><th>Baslangic</th><th>Bitis</th><th>Sure</th><th>Tepe Aci</th><th>Titreyen Motor</th><th>Aciklama</th></tr>"
  );
  if (an.epCount == 0) {
    server.sendContent("<tr><td colspan='7' style='color:#16a34a;font-weight:700'>Seans boyunca durus bozulmasi tespit edilmedi.</td></tr>");
  } else {
    for (uint16_t i = 0; i < an.epCount; i++) {
      Epizot &e = an.eps[i];
      String mTxt = "";
      if (e.motorMask[0] == '1') mTxt += "M1 ";
      if (e.motorMask[1] == '1') mTxt += "M2 ";
      if (e.motorMask[2] == '1') mTxt += "M3";
      if (!mTxt.length()) mTxt = "-";
      server.sendContent(
        "<tr><td>" + String(i + 1) + "</td><td>" + String(e.basSn, 2) + " sn</td><td>" + String(e.bitSn, 2) + " sn</td>"
        "<td>" + String(e.bitSn - e.basSn, 2) + " sn</td><td><b>" + String(e.tepeAci, 1) + "&deg;</b></td>"
        "<td><b>" + mTxt + "</b></td><td style='text-align:left'>" + sebepAcikla(e.sebep) + " <small style='color:#64748b'>(" + String(e.sebep) + ")</small></td></tr>"
      );
      if ((i & 15) == 0) arkaPlanServis();
    }
  }
  server.sendContent("</table></div>");

  // Terimler ve Okuma Rehberi
  server.sendContent(
    "<div class='card'><h3>Terimler ve Rapor Okuma Rehberi</h3><div class='ggrid'>"
    "<div class='gbox'><b>Kifoz (Kamburluk) Farki</b>Ust sirt (T1-T2) ile orta sirt (T12) arasindaki one egilme acisi farkidir. Bel sabitken ust sirtin yuvarlanip kamburlasmasini gosterir.</div>"
    "<div class='gbox'><b>Bolge Izolasyonu Modlari</b><b>Kapali:</b> Yere gore mutlak egim. <b>Pelvis Izole:</b> Alt bel (3) cikarilir. <b>Kademeli (3&rarr;2&rarr;1):</b> Her bolge sadece bir altindaki bolgeye gore ekstra bukuldugunde uyarir.</div>"
    "<div class='gbox'><b>Hizli Hareket Korumasi (&gt;60&deg;/sn)</b>Ani uzanma, oksuruk veya sarsinti anlarinda uyari sayacini gecici bekletir; yanlis alarmlari onler.</div>"
    "<div class='gbox'><b>400 ms Motor Korleme &amp; 2 Kademeli Watchdog</b>Korleme, titresim sonrasi sahte ikinci alarmi engeller. Yumusak Watchdog tekil sensor kesintisini diger 2 sensoru bozmadan kurtarir.</div>"
    "<div class='gbox'><b>Kalibrasyon (K:0/3 &rarr; K:3/3)</b>Pusula dogrulugunu gosterir (0-1 dusuk, 2 iyi, 3 tam). Metal/ekran yaninda 6-Eksen modu manyetik parazitten korur.</div>"
    "<div class='gbox'><b>0&deg; Sifirlama (Tare) &amp; Postur Puani</b>5 sn ortalama Tare 1 tam nefes dongusunu dengeler (&le;2.5&deg; STABIL). Puan: 80+ Cok Iyi, 55-79 Gelistirilmeli, &lt;55 Destek Gerekli.</div>"
    "</div></div>"
  );

  // Canli Cihaz Olay Gunlugu
  const char* tagLbl[4] = {"KALIBRASYON", "KORUMA", "WATCHDOG", "HATA"};
  server.sendContent("<div class='card'><h3>Cihaz Kalibrasyon, Koruma &amp; Watchdog Olay Gunlugu</h3><div style='font-family:monospace;font-size:.8rem'>");
  if (diagLogSayisi == 0) {
    server.sendContent("Calisma suresince ozel olay veya ariza kaydi olusmadi.");
  } else {
    for (uint8_t i = 0; i < diagLogSayisi; i++) {
      uint8_t t = (diagLog[i].tip < 4) ? diagLog[i].tip : 1;
      server.sendContent("[" + formatUptime(diagLog[i].upSn) + "] [" + String(tagLbl[t]) + "] " + String(diagLog[i].mesaj) + "<br>");
    }
  }
  server.sendContent("</div></div>");

  // Grafik verisini SD'den dogrudan kompakt JS dizisi olarak stream et (en fazla 1500 nokta)
  server.sendContent("<script>var D=[");
  File f = SD.open(yol, FILE_READ);
  if (f) {
    static char lineBuf[260];
    static char outChunk[700];
    char* cols[24];
    uint32_t step = (an.totalRows > 1500) ? (an.totalRows / 1500) : 1;
    uint32_t rowIdx = 0;
    size_t cPos = 0;
    bool firstPt = true;
    f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);

    while (f.available()) {
      size_t n = f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
      while (n > 0 && (lineBuf[n - 1] == '\r' || lineBuf[n - 1] == ' ')) n--;
      lineBuf[n] = '\0';
      if (n < 10) continue;
      int nc = splitCsvInPlace(lineBuf, cols, 24);
      if (nc < 22) continue;

      rowIdx++;
      if ((rowIdx - 1) % step != 0 && rowIdx != an.totalRows) {
        if ((rowIdx & 31) == 0) arkaPlanServis();
        continue;
      }
      float sn  = parseTrFloatC(cols[0]);
      float t1  = parseTrFloatC(cols[6]);
      float t2  = parseTrFloatC(cols[9]);
      float s1  = parseTrFloatC(cols[12]);
      float kif = parseTrFloatC(cols[18]);
      int er    = (strcmp(cols[3], "OK") != 0) ? 1 : 0;
      const char* ks = (nc >= 23) ? cols[22] : "-";
      int kr    = (strcmp(ks, "-") != 0 && strcmp(ks, "KAL_DUSUK") != 0) ? 1 : 0;

      char item[64];
      int ilen = snprintf(item, sizeof(item), "%s[%.2f,%.1f,%.1f,%.1f,%.1f,%d,%d]",
                          firstPt ? "" : ",", sn, t1, t2, s1, kif, er, kr);
      firstPt = false;
      if (cPos + ilen >= sizeof(outChunk) - 1) {
        outChunk[cPos] = '\0';
        server.sendContent(outChunk);
        cPos = 0;
        arkaPlanServis();
      }
      memcpy(outChunk + cPos, item, ilen);
      cPos += ilen;
    }
    if (cPos > 0) {
      outChunk[cPos] = '\0';
      server.sendContent(outChunk);
    }
    f.close();
  }
  server.sendContent("];");
  server.sendContent_P(REPORT_JS);
  server.sendContent("</script></body></html>");
  server.sendContent("");
  aktarimBitir();
}

// ---------- RAPOR 2: RENKLI EXCEL (.xls — UZUN SEANS AKILLI MOD + 0 KAYMA) --
void handleRaporXls() {
  motorlariSustur();
  txProtectCount++;
  String yol = seciliDosyaYolu();
  if (kayitAktif && yol == sonDosyaAdi) kayitDosyasi.flush();

  static CsvAnaliz an;
  bool ok = analizEtCsv(yol, an);
  if (!ok) {
    aktarimBitir();
    server.send(404, "text/plain", "Excel olusturulacak CSV bulunamadi.");
    return;
  }

  String dlAd = yol.substring(1);
  dlAd.replace("_TR.csv", "_RAPOR.xls");
  if (!dlAd.endsWith(".xls")) dlAd += ".xls";

  bool smartMode = (an.totalRows > 3000);
  uint16_t epRows = (an.epCount > 0) ? an.epCount : 1;
  uint32_t dataHeaderOffset = 19 + epRows;

  float dogruPct = 100.0f * (an.totalRows - an.errRows) / (float)an.totalRows;
  float uyariDk  = (an.durSn > 1.0f) ? (an.epCount * 60.0f / an.durSn) : 0.0f;

  server.sendHeader("Content-Disposition", "attachment; filename=" + dlAd);
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/vnd.ms-excel; charset=utf-8", "");
  server.sendContent(
    "\xEF\xBB\xBF<html xmlns:o='urn:schemas-microsoft-com:office:office' xmlns:x='urn:schemas-microsoft-com:office:excel'>"
    "<head><meta charset='utf-8'><style>"
    "table{border-collapse:collapse;font-family:Calibri,Arial,sans-serif;font-size:10pt}"
    "th,td{border:1px solid #cbd5e1;padding:4px 6px;text-align:center}"
    ".ttl{background:#0f172a;color:#fff;font-size:13pt;font-weight:bold;text-align:left}"
    ".sec{background:#1e3a8a;color:#fff;font-weight:bold;text-align:left}"
    ".hdr{background:#e2e8f0;font-weight:bold;color:#0f172a}"
    ".ok{background:#dcfce7;color:#166534;font-weight:bold}"
    ".er{background:#fee2e2;color:#991b1b}"
    ".eh{background:#fca5a5;color:#7f1d1d;font-weight:bold}"
    ".pr{background:#e0f2fe;color:#0369a1;font-weight:bold}"
    ".kw{background:#fef3c7;color:#92400e;font-weight:bold}"
    ".kg{background:#dcfce7;color:#166534}"
    "</style></head><body><table>"
  );

  server.sendContent("<tr><td colspan='22' class='ttl'>ReMove Klinik Omurga Postur Raporu — " + yol.substring(1) + "</td></tr>");
  server.sendContent(
    "<tr class='hdr'><th colspan='2'>Izolasyon Modu</th><th colspan='2'>Sensor Modu</th><th colspan='2'>Toplam Sure (sn)</th>"
    "<th colspan='2'>Dogru Postur (%)</th><th colspan='2'>Hatali Sure (sn)</th><th colspan='2'>Toplam Epizot</th>"
    "<th colspan='2'>Uyari / dk</th><th colspan='2'>Maks Kifoz</th><th colspan='3'>Tare Sapmasi</th><th colspan='3'>WD (Yum / Sert)</th></tr>"
    "<tr><td colspan='2'>" + String(an.izoAd) + "</td><td colspan='2'>" + String(dofModu) + "-Eksen</td><td colspan='2'>" + trFloat(an.durSn) + "</td>"
    "<td colspan='2' class='" + String(dogruPct >= 80.0f ? "ok" : "er") + "'>%" + trFloat(dogruPct, 1) + "</td>"
    "<td colspan='2'>" + trFloat(an.errRows * 0.05f) + "</td><td colspan='2'>" + String(an.epCount) + "</td>"
    "<td colspan='2'>" + trFloat(uyariDk, 1) + "</td><td colspan='2'>" + trFloat(an.maxKifoz, 1) + "</td>"
    "<td colspan='3'>" + trFloat(sonTareSapmaDeg, 1) + " (" + String(tareSureSn) + "s)</td>"
    "<td colspan='3'>" + String(softWdCount) + " / " + String(hardWdCount) + "</td></tr>"
    "<tr><td colspan='22'></td></tr>"
  );

  server.sendContent(
    "<tr><td colspan='22' class='sec'>BOLGE BAZLI ESIKLER, IHLAL VE KALIBRASYON OZETI</td></tr>"
    "<tr class='hdr'><th colspan='3'>Bolge</th><th colspan='2'>Motor</th><th colspan='3'>Esikler (On/Arka/Yan/Don)</th>"
    "<th colspan='2'>Ihlal (%)</th><th colspan='2'>Maks On</th><th colspan='2'>Maks Yan</th><th colspan='2'>Maks Don</th>"
    "<th colspan='3'>Ort. Kalibrasyon</th><th colspan='3'>K:3/3 Orani</th></tr>"
  );
  for (int i = 0; i < 3; i++) {
    float pct = 100.0f * an.regErr[i] / (float)an.totalRows;
    float avgK = an.kalSum[i] / (float)an.totalRows;
    float k3p = 100.0f * an.kal3[i] / (float)an.totalRows;
    server.sendContent(
      "<tr><td colspan='3'><b>" + String(imu[i].ad) + "</b></td><td colspan='2'>M" + String(i + 1) + (esik[i].aktif ? "" : " (Pasif)") + "</td>"
      "<td colspan='3'>" + trFloat(esik[i].one, 1) + " / " + trFloat(esik[i].arka, 1) + " / " + trFloat(esik[i].yan, 1) + " / " + trFloat(esik[i].don, 1) + "</td>"
      "<td colspan='2' class='" + String(pct < 10.0f ? "ok" : "er") + "'>%" + trFloat(pct, 1) + "</td>"
      "<td colspan='2'>" + trFloat(an.maxOn[i], 1) + "</td><td colspan='2'>" + trFloat(an.maxYan[i], 1) + "</td><td colspan='2'>" + trFloat(an.maxDon[i], 1) + "</td>"
      "<td colspan='3' class='" + String(avgK >= 2.0f ? "kg" : "kw") + "'>" + trFloat(avgK, 2) + "/3</td><td colspan='3'>%" + trFloat(k3p, 0) + "</td></tr>"
    );
  }
  server.sendContent("<tr><td colspan='22'></td></tr>");

  server.sendContent(
    "<tr><td colspan='22' class='sec'>GUVENLIK KORUMALARI VE KALIBRASYON OZETI (BURADA NE KORUNDU?)</td></tr>"
    "<tr class='hdr'><th colspan='4'>Hizli Hareket Erteleme (&gt;60 deg/sn)</th><th colspan='4'>400ms Motor Korleme</th>"
    "<th colspan='4'>Seans Ici WD (Yum / Sert)</th><th colspan='4'>Dusuk Kalibrasyon (K&lt;2)</th><th colspan='3'>Tare Sayisi / Sapma</th><th colspan='3'>Excel Modu</th></tr>"
    "<tr class='pr'><td colspan='4'>" + String(an.korHizSatir) + " ornek (" + trFloat(an.korHizSatir * 0.05f, 1) + " sn)</td>"
    "<td colspan='4'>" + String(an.korBlkSatir) + " ornek (" + trFloat(an.korBlkSatir * 0.05f, 1) + " sn)</td>"
    "<td colspan='4'>" + String(an.korWdYum) + " / " + String(an.korWdSert) + "</td>"
    "<td colspan='4'>" + String(an.korKalSatir) + " ornek</td>"
    "<td colspan='3'>" + String(tareSayisi) + " kez / " + trFloat(sonTareSapmaDeg, 1) + "</td>"
    "<td colspan='3'>" + String(smartMode ? "Akilli Ozet (>3000 satir)" : "Tam 20 Hz (0 Kayma)") + "</td></tr>"
    "<tr><td colspan='22'></td></tr>"
  );

  server.sendContent(
    "<tr><td colspan='22' class='sec'>HATA (KOMPANSASYON) ZAMAN CIZELGESI</td></tr>"
    "<tr class='hdr'><th>#</th><th colspan='2'>Bas (sn)</th><th colspan='2'>Bit (sn)</th><th colspan='2'>Sure (sn)</th>"
    "<th colspan='7'>Hata Nedeni</th><th colspan='2'>Tepe Aci</th><th colspan='3'>Motor (123)</th><th colspan='3'>" + String(smartMode ? "CSV Satir No" : "Excel Satir No") + "</th></tr>"
  );
  if (an.epCount == 0) {
    server.sendContent("<tr><td colspan='22' class='ok'>Seans boyunca hata tespit edilmedi.</td></tr>");
  } else {
    for (uint16_t i = 0; i < an.epCount; i++) {
      Epizot &e = an.eps[i];
      uint32_t rowRef = smartMode ? (e.basDataIdx + 1) : (dataHeaderOffset + e.basDataIdx);
      server.sendContent(
        "<tr class='er'><td>" + String(i + 1) + "</td><td colspan='2'>" + trFloat(e.basSn) + "</td><td colspan='2'>" + trFloat(e.bitSn) + "</td>"
        "<td colspan='2'>" + trFloat(e.bitSn - e.basSn) + "</td><td colspan='7'><b>" + sebepAcikla(e.sebep) + " (" + String(e.sebep) + ")</b></td>"
        "<td colspan='2'>" + trFloat(e.tepeAci, 1) + "</td><td colspan='3'>'" + String(e.motorMask) + "</td>"
        "<td colspan='3'><b>Satir " + String(rowRef) + "</b></td></tr>"
      );
      if ((i & 15) == 0) arkaPlanServis();
    }
  }
  server.sendContent("<tr><td colspan='22'></td></tr>");

  String tabTitle = smartMode
    ? "AKILLI OLCUM TABLOSU (TUM HATA + KORUMA ANLARI &amp; 1 Hz TEMEL — TAM 20 Hz VERI CSV DOSYASINDADIR)"
    : "20 Hz DETAYLI OLCUM TABLOSU (TUM ACILAR, KALIBRASYON VE KORUMALAR)";
  server.sendContent(
    "<tr><td colspan='22' class='sec'>" + tabTitle + "</td></tr>"
    "<tr class='hdr'><th>Sure (sn)</th><th>ms</th><th>Durum</th><th>Hata #</th><th>Motor</th>"
    "<th>T1 On</th><th>T1 Yan</th><th>T1 Don</th><th>T2 On</th><th>T2 Yan</th><th>T2 Don</th>"
    "<th>S1 On</th><th>S1 Yan</th><th>S1 Don</th><th>Ham T1</th><th>Ham T2</th><th>Ham S1</th>"
    "<th>Kifoz</th><th>Kal T1</th><th>Kal T2</th><th>Kal S1</th><th>Koruma</th></tr>"
  );

  File f = SD.open(yol, FILE_READ);
  if (f) {
    static char lineBuf[260];
    char* cols[24];
    f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
    uint32_t rowIdx = 0;
    uint32_t sentCnt = 0;

    while (f.available()) {
      size_t n = f.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
      while (n > 0 && (lineBuf[n - 1] == '\r' || lineBuf[n - 1] == ' ')) n--;
      lineBuf[n] = '\0';
      if (n < 10) continue;
      int nc = splitCsvInPlace(lineBuf, cols, 24);
      if (nc < 22) continue;

      rowIdx++;
      bool isErr = (strcmp(cols[3], "OK") != 0);
      const char* korStr = (nc >= 23) ? cols[22] : "-";
      bool hasKor = (strcmp(korStr, "-") != 0 && strcmp(korStr, "KAL_DUSUK") != 0);

      if (smartMode && !isErr && !hasKor && ((rowIdx % 20) != 1)) {
        if ((rowIdx & 31) == 0) arkaPlanServis();
        continue;
      }

      String row = isErr ? "<tr class='er'>" : (hasKor ? "<tr class='pr'>" : "<tr>");
      row += "<td>" + String(cols[0]) + "</td><td>" + String(cols[1]) + "</td>";
      row += "<td class='" + String(isErr ? "eh" : "ok") + "'>" + String(cols[3]) + "</td>";
      row += "<td>" + String(cols[4]) + "</td><td>'" + String(cols[5]) + "</td>";

      for (int i = 0; i < 3; i++) {
        float vo = parseTrFloatC(cols[6 + i * 3]);
        float vy = parseTrFloatC(cols[7 + i * 3]);
        float vd = parseTrFloatC(cols[8 + i * 3]);
        bool eo = isErr && ((esik[i].one > 0.1f && vo > esik[i].one) || (esik[i].arka > 0.1f && vo < -esik[i].arka));
        bool ey = isErr && (esik[i].yan > 0.1f && fabsf(vy) > esik[i].yan);
        bool ed = isErr && (esik[i].don > 0.1f && fabsf(vd) > esik[i].don);
        row += "<td" + String(eo ? " class='eh'" : "") + ">" + String(cols[6 + i * 3]) + "</td>";
        row += "<td" + String(ey ? " class='eh'" : "") + ">" + String(cols[7 + i * 3]) + "</td>";
        row += "<td" + String(ed ? " class='eh'" : "") + ">" + String(cols[8 + i * 3]) + "</td>";
      }
      row += "<td>" + String(cols[15]) + "</td><td>" + String(cols[16]) + "</td><td>" + String(cols[17]) + "</td><td>" + String(cols[18]) + "</td>";
      for (int k = 19; k <= 21; k++) {
        int kv = atoi(cols[k]);
        row += "<td class='" + String(kv < 2 ? "kw" : "kg") + "'>" + String(cols[k]) + "</td>";
      }
      row += "<td class='" + String(hasKor ? "pr" : "") + "'>" + String(korStr) + "</td></tr>";
      server.sendContent(row);
      sentCnt++;
      if ((sentCnt & 15) == 0) arkaPlanServis();
    }
    f.close();
  }

  const char* tagLbl[4] = {"KALIBRASYON", "KORUMA", "WATCHDOG", "HATA"};
  server.sendContent("<tr><td colspan='22'></td></tr><tr><td colspan='22' class='sec'>KALIBRASYON, KORUMA &amp; WATCHDOG OLAY GUNLUGU</td></tr>");
  if (diagLogSayisi == 0) {
    server.sendContent("<tr><td colspan='22' class='ok'>Ariza veya ozel koruma olayi kaydi yok.</td></tr>");
  } else {
    for (uint8_t i = 0; i < diagLogSayisi; i++) {
      uint8_t t = (diagLog[i].tip < 4) ? diagLog[i].tip : 1;
      server.sendContent("<tr><td colspan='3'>" + formatUptime(diagLog[i].upSn) + "</td><td colspan='3'><b>" + String(tagLbl[t]) + "</b></td><td colspan='16' style='text-align:left'>" + String(diagLog[i].mesaj) + "</td></tr>");
    }
  }
  server.sendContent("</table></body></html>");
  server.sendContent("");
  aktarimBitir();
}

// ============================ 13. SETUP & LOOP ==============================
void setup() {
  Serial.begin(115200);
  pinMode(TARE_BTN_PIN, INPUT_PULLUP);
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
  ledYaz(40, 28, 0);

  ayarlariYukle();
  motorPwmInit();

  SPI.begin(BNO_SCK_PIN, BNO_MISO_PIN, BNO_MOSI_PIN);
  gpio_set_drive_capability((gpio_num_t)BNO_SCK_PIN,  GPIO_DRIVE_CAP_1);
  gpio_set_drive_capability((gpio_num_t)BNO_MOSI_PIN, GPIO_DRIVE_CAP_1);
  tumImulariBaslat(true);

  sdBaslatVeTestEt();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setSleep(false);

  server.on("/",             []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state",    handleState);
  server.on("/api/diag",     handleDiag);
  server.on("/api/getcfg",   handleGetCfg);
  server.on("/api/cfg",      handleCfg);
  server.on("/api/iso",      handleIso);
  server.on("/api/mnt",      handleMnt);
  server.on("/api/tdur",     handleTDur);
  server.on("/api/mtest",    handleMTest);
  server.on("/api/rec",      handleRec);
  server.on("/api/files",    handleFiles);
  server.on("/api/del",      handleDelete);
  server.on("/api/tare",     []() { tareBaslat(); server.send(200, "text/plain", "OK"); });
  server.on("/api/sdtest",   []() { sdBaslatVeTestEt(); server.send(200, "text/plain", sdDurumMetni); });
  server.on("/api/resetimu", []() { logOlay(LOG_WD, "Manuel sensor yeniden baslatma (Tare korundu)"); tumImulariBaslat(false); server.send(200, "text/plain", "OK"); });
  server.on("/api/clearlog", []() { diagLogSayisi = 0; server.send(200, "text/plain", "OK"); });
  server.on("/dl",           handleDownload);
  server.on("/rapor_xls",    handleRaporXls);
  server.on("/rapor_html",   handleRaporHtml);
  server.begin();

  Serial.println("[ReMove v4.3] Hazir -> http://192.168.4.1");
}

void loop() {
  server.handleClient();
  butonKontrol();

  for (int i = 0; i < 3; i++) imu[i].poll();

  uint32_t now = millis();
  for (int i = 0; i < 3; i++) {
    if (imu[i].isAlive()) {
      softWdTried[i] = false;
    } else if (imu[i].packetCount > 5 && (now - sonResetMs > 3000)) {
      uint32_t silence = now - imu[i].lastPacketMs;
      if (silence > 1500 && !softWdTried[i]) {
        softWdTried[i] = true;
        softWdCount++;
        wdSrc = i + 1;
        pendingWdCsvFlag = 1;
        imu[i].requestRotationVector(25000);
        char msg[76];
        snprintf(msg, sizeof(msg), "Yumusak WD #%lu: %s 1.5sn sustu -> Tekil kurtarma",
                 (unsigned long)softWdCount, imu[i].kod);
        logOlay(LOG_WD, msg);
      } else if (silence > 4000 && (now - sonResetMs > 6000)) {
        hardWdCount++;
        wdSrc = i + 1;
        pendingWdCsvFlag = 2;
        char msg[76];
        snprintf(msg, sizeof(msg), "Sert WD #%lu: %s 4sn sustu -> Donanim Reset (Tare korundu)",
                 (unsigned long)hardWdCount, imu[i].kod);
        logOlay(LOG_ERR, msg);
        tumImulariBaslat(false);
        break;
      }
    }
  }

  tareGuncelle();
  acilariVeMotorlariGuncelle();
  kayitSatirYaz();
  ledDurumGuncelle();
}
