#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include <driver/gpio.h>

// =========================================================================
// 0. VERİ YAPILARI (Arduino IDE 1.8.x ve 2.x uyumu için en üstte)
// =========================================================================
struct Quaternion {
  float w, x, y, z;
};

struct EsikAyar {
  float on;
  float arka;
  float yan;
  float donme;
  float kifoz;         // Bağımsız Torasik Kifoz (|T1 - T12|) eşiği (0 = kapalı)
  uint16_t sureMs;
  float histerezis;
  bool pelvisIzole;
  bool haptikAktif;
  uint8_t motorMod;    // 0: Yön Bazlı (Anatomik), 1: Eksen Bazlı, 2: Bölge Bazlı
};

// =========================================================================
// 1. ÜNİTE 4 KESİN DONANIM PİN HARİTASI (KOD 2 — 3-MODLU KLİNİK)
// =========================================================================
#define BNO_SCK_PIN         12
#define BNO_MISO_PIN        13
#define BNO_MOSI_PIN        11
#define BNO_RST_PIN         15

#define T1_CS_PIN           10   // Soket 1 (37-44 · Siyah)   -> Kutu 1: T1-T2
#define T1_INT_PIN          6
#define T2_CS_PIN           9    // Soket 2 (46-53 · Mavi)    -> Kutu 2: T12
#define T2_INT_PIN          5
#define S1_CS_PIN           14   // Soket 3 (55-62 · Kırmızı) -> Kutu 3: S1
#define S1_INT_PIN          7

#define M1_PIN              1    // 36-37 (Kırmızı · Uzun)
#define M2_PIN              2    // 41-42 (Mavi · Uzun)
#define M3_PIN              42   // 46-47 (Siyah · Kısa)
#define MOTOR_PWM_FREQ      20000
#define MOTOR_PWM_RES       8
#define MOTOR_GUC_DUTY      225

#define SD_MOSI_PIN         38
#define SD_SCK_PIN          39
#define SD_MISO_PIN         40
#define SD_CS_PIN           21

// Kapak Elemanları (Ünite 4 FR4: H14 = GPIO 16, H12 = GPIO 18)
#define TARE_BTN_PIN        16
#define BOOT_BTN_PIN        0
#define EXT_LED_PIN         18

#define BNO_SPI_HZ          100000
#define REPORT_INTERVAL_US  25000
#define WATCHDOG_TIMEOUT_MS 2500
#define SD_KAYIT_PERIYOT_MS 50
#define SD_FLUSH_PERIYOT_MS 1000

const char* AP_SSID = "ReMove_Panel";
const char* AP_PASS = "12345678";

// =========================================================================
// 2. BNO085 ÇOKLU SPI SHTP SÜRÜCÜSÜ
// =========================================================================
class BNO085_Socket {
public:
  const char* kod;
  const char* etiket;
  uint8_t csPin;
  uint8_t intPin;

  Quaternion qRaw = {1.0f, 0.0f, 0.0f, 0.0f};
  Quaternion qRef = {1.0f, 0.0f, 0.0f, 0.0f};
  Quaternion qRel = {1.0f, 0.0f, 0.0f, 0.0f};

  float pitch = 0.0f, roll = 0.0f, yaw = 0.0f;
  float absPitch = 0.0f, absRoll = 0.0f, absYaw = 0.0f;

  uint8_t accuracy = 0;
  bool detected = false;
  bool badHdr = false;
  bool hasRotData = false;
  uint32_t lastValidPacketMs = 0;
  uint32_t packetCount = 0;
  uint32_t badPacketCount = 0;
  uint8_t lastHdr[4] = {0, 0, 0, 0};

  BNO085_Socket(const char* k, const char* e, uint8_t cs, uint8_t intr)
    : kod(k), etiket(e), csPin(cs), intPin(intr) {}

  void initPins() {
    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);
    pinMode(intPin, INPUT_PULLUP);
    seqCh2 = 0;
    detected = false; badHdr = false; hasRotData = false;
    lastRetryMs = 0; lastValidPacketMs = millis();
    memset(lastHdr, 0, sizeof(lastHdr));
  }

  bool isLive() const { return detected && hasRotData && ((millis() - lastValidPacketMs) <= WATCHDOG_TIMEOUT_MS); }
  bool isStale() const { return detected && ((millis() - lastValidPacketMs) > WATCHDOG_TIMEOUT_MS); }

  bool readSinglePacketWhenReady(uint32_t timeoutMs = 220) {
    uint32_t t0 = millis();
    while (digitalRead(intPin) == HIGH && millis() - t0 < timeoutMs) delay(1);
    if (digitalRead(intPin) == LOW) {
      transferSHTP(nullptr, 0);
      bool allZero = (lastHdr[0] == 0x00 && lastHdr[1] == 0x00 && lastHdr[2] == 0x00 && lastHdr[3] == 0x00);
      bool allFF   = (lastHdr[0] == 0xFF && lastHdr[1] == 0xFF && lastHdr[2] == 0xFF && lastHdr[3] == 0xFF);
      detected = (!allZero && !allFF);
      badHdr = !detected;
      return true;
    }
    return false;
  }

  bool sendReportWhenIntLow(uint8_t reportId, uint32_t intervalUs = REPORT_INTERVAL_US, uint32_t timeoutMs = 250) {
    uint8_t cmd[21] = {0};
    cmd[0] = 21; cmd[1] = 0; cmd[2] = 0x02; cmd[3] = seqCh2++;
    cmd[4] = 0xFD; cmd[5] = reportId;
    cmd[9]  = (uint8_t)(intervalUs & 0xFF);
    cmd[10] = (uint8_t)((intervalUs >> 8) & 0xFF);
    cmd[11] = (uint8_t)((intervalUs >> 16) & 0xFF);
    cmd[12] = (uint8_t)((intervalUs >> 24) & 0xFF);
    uint32_t t0 = millis();
    while (digitalRead(intPin) == HIGH && millis() - t0 < timeoutMs) delay(1);
    bool intWasLow = (digitalRead(intPin) == LOW);
    transferSHTP(cmd, 21);
    lastRetryMs = millis();
    return intWasLow;
  }

  void poll() {
    if (!detected) return;
    uint8_t guard = 0;
    while (digitalRead(intPin) == LOW && guard < 5) {
      if (!hasRotData && millis() - lastRetryMs >= 140) sendReportWhenIntLow(0x05, REPORT_INTERVAL_US, 1);
      else transferSHTP(nullptr, 0);
      guard++;
    }
  }

private:
  static constexpr uint16_t RX_BUF_SIZE = 256;
  uint8_t rxBuf[RX_BUF_SIZE];
  uint8_t seqCh2 = 0;
  uint32_t lastRetryMs = 0;

  void transferSHTP(const uint8_t* txBuf, uint16_t txLen) {
    SPI.beginTransaction(SPISettings(BNO_SPI_HZ, MSBFIRST, SPI_MODE3));
    digitalWrite(csPin, LOW);
    delayMicroseconds(40);
    uint8_t hdr[4];
    for (uint8_t i = 0; i < 4; i++) {
      uint8_t outByte = (txBuf && i < txLen) ? txBuf[i] : 0x00;
      hdr[i] = SPI.transfer(outByte);
      lastHdr[i] = hdr[i];
    }
    uint16_t rawRxLen = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
    bool isContinuation = (rawRxLen & 0x8000) != 0;
    uint16_t rxLen = (rawRxLen == 0xFFFF || rawRxLen == 0x0000) ? 0 : (rawRxLen & 0x7FFF);
    bool headerCorrupt = false;
    if (rxLen > 512) { badPacketCount++; headerCorrupt = true; rxLen = 0; }
    uint16_t totalLen = (txLen > rxLen) ? txLen : rxLen;
    for (uint16_t i = 4; i < totalLen; i++) {
      uint8_t outByte = (txBuf && i < txLen) ? txBuf[i] : 0x00;
      uint8_t inByte = SPI.transfer(outByte);
      if (i < rxLen && i < RX_BUF_SIZE) rxBuf[i] = inByte;
    }
    delayMicroseconds(20);
    digitalWrite(csPin, HIGH);
    SPI.endTransaction();
    delayMicroseconds(100);
    if (headerCorrupt || isContinuation || rxLen < 5) return;
    uint8_t channel = hdr[2];
    if (channel == 1 && rxBuf[4] == 0x01) { hasRotData = false; lastRetryMs = 0; }
    else if (channel == 3) parseInputReports(rxLen < RX_BUF_SIZE ? rxLen : RX_BUF_SIZE);
  }

  void parseInputReports(uint16_t len) {
    uint16_t idx = 4;
    while (idx < len) {
      uint8_t reportId = rxBuf[idx];
      if (reportId == 0xFB || reportId == 0xFA) {
        if (idx + 5 > len) break;
        idx += 5;
      } else if (reportId == 0x05) {
        if (idx + 14 > len) break;
        int16_t qi = (int16_t)(rxBuf[idx + 4]  | (rxBuf[idx + 5]  << 8));
        int16_t qj = (int16_t)(rxBuf[idx + 6]  | (rxBuf[idx + 7]  << 8));
        int16_t qk = (int16_t)(rxBuf[idx + 8]  | (rxBuf[idx + 9]  << 8));
        int16_t qr = (int16_t)(rxBuf[idx + 10] | (rxBuf[idx + 11] << 8));
        float nx = qi / 16384.0f, ny = qj / 16384.0f, nz = qk / 16384.0f, nw = qr / 16384.0f;
        float norm = sqrtf(nw * nw + nx * nx + ny * ny + nz * nz);
        if (norm >= 0.90f && norm <= 1.10f) {
          accuracy = rxBuf[idx + 2] & 0x03;
          qRaw = { nw / norm, nx / norm, ny / norm, nz / norm };
          hasRotData = true;
          packetCount++;
          lastValidPacketMs = millis();
        } else badPacketCount++;
        idx += 14;
      } else break;
    }
  }
};

BNO085_Socket imu[3] = {
  BNO085_Socket("T1", "Kutu 1: T1-T2 (Üst Sırt)", T1_CS_PIN, T1_INT_PIN),
  BNO085_Socket("T2", "Kutu 2: T12 (Orta Sırt)",  T2_CS_PIN, T2_INT_PIN),
  BNO085_Socket("S1", "Kutu 3: S1 (Pelvis/Bel)",  S1_CS_PIN, S1_INT_PIN)
};

// =========================================================================
// 3. KLİNİK AYARLAR, SEGMENT FARKLARI VE GLOBAL DURUM
// =========================================================================
EsikAyar ayar = {
  10.0f,  // Öne (+°)
  12.0f,  // Arka (-°)
  8.0f,   // Yan (±°)
  15.0f,  // Dönme (±°)
  12.0f,  // Torasik Kifoz (|T1 - T12|) eşiği (°)
  300,    // Tolerans süresi (ms)
  1.5f,   // Histerezis (°)
  false,  // Pelvis (S1) İzolasyonu
  true,   // Haptik Uyarı AÇIK
  0       // Varsayılan Motor Modu: 0 = Yön Bazlı (Anatomik)
};

// 3 Segment Biyomekanik Farkı
float torasikKifoz = 0.0f; // T1 Ön/Arka - T12 Ön/Arka
float lomberEgim   = 0.0f; // T12 Ön/Arka - S1 Ön/Arka
float safGovdeDon  = 0.0f; // T1 Dönme - S1 Dönme

const uint8_t motorPins[3] = { M1_PIN, M2_PIN, M3_PIN };
uint32_t motorManualUntil[3] = { 0, 0, 0 };
bool motorSuAnAktif[3] = { false, false, false };

bool seqAktif = false;
uint8_t seqAdim = 0;
uint32_t seqBasMs = 0;

uint32_t ihlalAdayBasMs[3] = { 0, 0, 0 };
bool sensorIhlal[3] = { false, false, false };
String sensorIhlalEtiket[3] = { "", "", "" };
uint8_t sensorIhlalMask[3] = { 0, 0, 0 }; // bit0:ON, bit1:ARKA, bit2:SAG, bit3:SOL, bit4:DONSAG, bit5:DONSOL

uint32_t kifozAdayBasMs = 0;
bool kifozIhlal = false;

bool genelIhlalAktif = false;
bool oncekiGenelIhlal = false;
String genelIhlalMetni = "OK";

SPIClass spiSD(HSPI);
File logDosya;
bool sdHazir = false;
String sdDurumMesaj = "Hazırlanıyor...";

bool kayitAktif = false;
String hastaAdi = "hasta1";
String seansAdi = "seans1";
char aktifDosyaAdi[64] = "";
uint32_t kayitBasMs = 0;
uint32_t kayitSatirSayisi = 0;
uint32_t seansHataSayisi = 0;
uint32_t aktifHataNo = 0;
uint32_t sonSdYazimMs = 0;
uint32_t sonSdFlushMs = 0;

uint32_t watchdogSayac = 0;
uint32_t sonWatchdogMs = 0;

uint32_t tareLedFlashUntil = 0;
uint32_t sonLedMs = 0;
uint8_t sonLedR = 255, sonLedG = 255, sonLedB = 255;

WebServer server(80);

// =========================================================================
// 4. HARİCİ WS2812B LED SÜRÜCÜSÜ
// =========================================================================
void ledRenkYaz(uint8_t r, uint8_t g, uint8_t b) {
  if (r == sonLedR && g == sonLedG && b == sonLedB) return;
  sonLedR = r; sonLedG = g; sonLedB = b;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  rgbLedWrite(EXT_LED_PIN, r, g, b);
#else
  neopixelWrite(EXT_LED_PIN, r, g, b);
#endif
}

void ledGuncelle() {
  uint32_t now = millis();
  if (now - sonLedMs < 100) return;
  sonLedMs = now;
  if (now < tareLedFlashUntil) { ledRenkYaz(35, 35, 35); return; }
  if (!(imu[0].isLive() && imu[1].isLive() && imu[2].isLive())) {
    bool a = ((now % 600) < 300);
    ledRenkYaz(a ? 35 : 0, a ? 22 : 0, 0);
    return;
  }
  if (genelIhlalAktif) { ledRenkYaz(45, 0, 0); return; }
  if (kayitAktif) {
    bool p = ((now % 1000) < 750);
    ledRenkYaz(0, p ? 10 : 2, p ? 45 : 10);
    return;
  }
  ledRenkYaz(0, 32, 0);
}

// =========================================================================
// 5. KUATERNİYON VE SEGMENT FARKLARI
// =========================================================================
Quaternion quatConjugate(Quaternion q) { return { q.w, -q.x, -q.y, -q.z }; }
Quaternion quatMultiply(Quaternion a, Quaternion b) {
  return {
    a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
    a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
    a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w
  };
}

void kuaterniyondanOmurgaAcisi(Quaternion q, float &oneArka, float &yana, float &donme) {
  if (q.w < 0.0f) { q.w = -q.w; q.x = -q.x; q.y = -q.y; q.z = -q.z; }
  float w = q.w, x = q.x, y = q.y, z = q.z;
  float r00 = 1.0f - 2.0f * (y * y + z * z);
  float r01 = 2.0f * (x * y - w * z);
  float r02 = 2.0f * (x * z + w * y);
  float r11 = 1.0f - 2.0f * (x * x + z * z);
  float r21 = 2.0f * (y * z + w * x);
  float p = atan2f(r21, r11) * 57.29578f;
  float r = asinf(constrain(r01, -1.0f, 1.0f)) * 57.29578f;
  float d = atan2f(r02, r00) * 57.29578f;
  oneArka = isfinite(p) ? constrain(p, -180.0f, 180.0f) : 0.0f;
  yana    = isfinite(r) ? constrain(r, -180.0f, 180.0f) : 0.0f;
  donme   = isfinite(d) ? constrain(d, -180.0f, 180.0f) : 0.0f;
}

void tumAcilariGuncelle() {
  for (int i = 0; i < 3; i++) {
    if (imu[i].hasRotData) {
      imu[i].qRel = quatMultiply(quatConjugate(imu[i].qRef), imu[i].qRaw);
      kuaterniyondanOmurgaAcisi(imu[i].qRel, imu[i].absPitch, imu[i].absRoll, imu[i].absYaw);
    }
  }
  bool s1Hazir = imu[2].isLive();
  for (int i = 0; i < 3; i++) {
    if (!imu[i].hasRotData) continue;
    if (ayar.pelvisIzole && s1Hazir && i < 2) {
      Quaternion qIso = quatMultiply(quatConjugate(imu[2].qRel), imu[i].qRel);
      kuaterniyondanOmurgaAcisi(qIso, imu[i].pitch, imu[i].roll, imu[i].yaw);
    } else {
      imu[i].pitch = imu[i].absPitch;
      imu[i].roll  = imu[i].absRoll;
      imu[i].yaw   = imu[i].absYaw;
    }
  }
  torasikKifoz = (imu[0].isLive() && imu[1].isLive()) ? (imu[0].absPitch - imu[1].absPitch) : 0.0f;
  lomberEgim   = (imu[1].isLive() && imu[2].isLive()) ? (imu[1].absPitch - imu[2].absPitch) : 0.0f;
  safGovdeDon  = (imu[0].isLive() && imu[2].isLive()) ? (imu[0].absYaw   - imu[2].absYaw)   : 0.0f;
}

// =========================================================================
// 6. MOTOR KONTROL VE 3-MODLU KLİNİK HAPTİK YÖNLENDİRME
// =========================================================================
void motorlariBaslat() {
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(motorPins[i], OUTPUT);
    digitalWrite(motorPins[i], LOW);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(motorPins[i], MOTOR_PWM_FREQ, MOTOR_PWM_RES);
    ledcWrite(motorPins[i], 0);
#else
    ledcSetup(i, MOTOR_PWM_FREQ, MOTOR_PWM_RES);
    ledcAttachPin(motorPins[i], i);
    ledcWrite(i, 0);
#endif
  }
}

void motorGucYaz(uint8_t idx, uint8_t duty) {
  if (idx >= 3) return;
  motorSuAnAktif[idx] = (duty > 0);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(motorPins[idx], duty);
#else
  ledcWrite(idx, duty);
#endif
}

void tumMotorlariDurdur() {
  seqAktif = false;
  for (uint8_t i = 0; i < 3; i++) {
    motorManualUntil[i] = 0;
    sensorIhlal[i] = false;
    sensorIhlalMask[i] = 0;
    ihlalAdayBasMs[i] = 0;
    motorGucYaz(i, 0);
  }
  kifozIhlal = false;
  kifozAdayBasMs = 0;
  genelIhlalAktif = false;
  genelIhlalMetni = "OK";
}

void klinikIhlalVeHaptikGuncelle() {
  uint32_t now = millis();
  String tumEtiketler = "";
  bool herhangi = false;
  uint8_t ortakMask = 0;

  for (int i = 0; i < 3; i++) {
    if (!imu[i].isLive()) {
      sensorIhlal[i] = false; sensorIhlalMask[i] = 0; ihlalAdayBasMs[i] = 0; sensorIhlalEtiket[i] = "";
      continue;
    }

    float h = sensorIhlal[i] ? ayar.histerezis : 0.0f;
    String et = "";
    uint8_t mask = 0;

    if (ayar.on > 0.1f && imu[i].pitch >= (ayar.on - h))        { et += String(imu[i].kod) + "_ON ";    mask |= 0x01; }
    else if (ayar.arka > 0.1f && imu[i].pitch <= -(ayar.arka - h)) { et += String(imu[i].kod) + "_ARKA "; mask |= 0x02; }

    if (ayar.yan > 0.1f && imu[i].roll >= (ayar.yan - h))       { et += String(imu[i].kod) + "_SAG ";   mask |= 0x04; }
    else if (ayar.yan > 0.1f && imu[i].roll <= -(ayar.yan - h)) { et += String(imu[i].kod) + "_SOL ";   mask |= 0x08; }

    if (ayar.donme > 0.1f && imu[i].yaw >= (ayar.donme - h))    { et += String(imu[i].kod) + "_DONSAG "; mask |= 0x10; }
    else if (ayar.donme > 0.1f && imu[i].yaw <= -(ayar.donme - h)) { et += String(imu[i].kod) + "_DONSOL "; mask |= 0x20; }

    et.trim();
    if (mask != 0) {
      if (ihlalAdayBasMs[i] == 0) ihlalAdayBasMs[i] = now;
      if ((now - ihlalAdayBasMs[i]) >= ayar.sureMs) {
        sensorIhlal[i] = true;
        sensorIhlalMask[i] = mask;
        sensorIhlalEtiket[i] = et;
      }
    } else {
      ihlalAdayBasMs[i] = 0;
      sensorIhlal[i] = false;
      sensorIhlalMask[i] = 0;
      sensorIhlalEtiket[i] = "";
    }

    if (sensorIhlal[i]) {
      herhangi = true;
      ortakMask |= sensorIhlalMask[i];
      if (tumEtiketler.length() > 0) tumEtiketler += " ";
      tumEtiketler += sensorIhlalEtiket[i];
    }
  }

  // Bağımsız Torasik Kifoz (|T1 - T12|) Kontrolü
  float hK = kifozIhlal ? ayar.histerezis : 0.0f;
  if (ayar.kifoz > 0.1f && imu[0].isLive() && imu[1].isLive() && fabsf(torasikKifoz) >= (ayar.kifoz - hK)) {
    if (kifozAdayBasMs == 0) kifozAdayBasMs = now;
    if ((now - kifozAdayBasMs) >= ayar.sureMs) kifozIhlal = true;
  } else {
    kifozAdayBasMs = 0;
    kifozIhlal = false;
  }

  if (kifozIhlal) {
    herhangi = true;
    ortakMask |= 0x01; // Öne/kifoz grubu
    if (tumEtiketler.length() > 0) tumEtiketler += " ";
    tumEtiketler += "KIFOZ";
  }

  genelIhlalAktif = herhangi;
  genelIhlalMetni = herhangi ? ("HATA: " + tumEtiketler) : "OK";

  if (kayitAktif) {
    if (genelIhlalAktif && !oncekiGenelIhlal) { seansHataSayisi++; aktifHataNo = seansHataSayisi; }
    else if (!genelIhlalAktif) aktifHataNo = 0;
  } else aktifHataNo = 0;
  oncekiGenelIhlal = genelIhlalAktif;

  if (seqAktif) {
    if (now - seqBasMs >= 650) {
      seqAdim++; seqBasMs = now;
      if (seqAdim >= 3) { seqAktif = false; for (uint8_t i = 0; i < 3; i++) motorGucYaz(i, 0); }
    }
    if (seqAktif) {
      for (uint8_t i = 0; i < 3; i++) motorGucYaz(i, (i == seqAdim && (now - seqBasMs) < 500) ? MOTOR_GUC_DUTY : 0);
      return;
    }
  }

  // İki farklı titreşim ritmi: Uzun darbe (eğilme) vs Hızlı çift tık (dönme)
  bool darbeUzun  = ((now % 500) < 300);
  bool darbeHizli = ((now % 200) < 120);

  uint8_t hedefDuty[3] = { 0, 0, 0 };
  if (ayar.haptikAktif) {
    if (ayar.motorMod == 0) {
      // MOD 0: YÖN BAZLI (ANATOMİK)
      // M1 (Üst Sırt): Öne / Arka / Kifoz
      if (ortakMask & 0x03) hedefDuty[0] = darbeUzun ? MOTOR_GUC_DUTY : 0;
      // M2 (Sol Sırt): Sola eğilme (uzun) veya Sola dönme (hızlı)
      if (ortakMask & 0x08)      hedefDuty[1] = darbeUzun  ? MOTOR_GUC_DUTY : 0;
      else if (ortakMask & 0x20) hedefDuty[1] = darbeHizli ? MOTOR_GUC_DUTY : 0;
      // M3 (Sağ Sırt): Sağa eğilme (uzun) veya Sağa dönme (hızlı)
      if (ortakMask & 0x04)      hedefDuty[2] = darbeUzun  ? MOTOR_GUC_DUTY : 0;
      else if (ortakMask & 0x10) hedefDuty[2] = darbeHizli ? MOTOR_GUC_DUTY : 0;
    } else if (ayar.motorMod == 1) {
      // MOD 1: EKSEN BAZLI
      // M1: Ön/Arka/Kifoz | M2: Yan (Sağ/Sol) | M3: Dönme (Sağ/Sol)
      if (ortakMask & 0x03) hedefDuty[0] = darbeUzun  ? MOTOR_GUC_DUTY : 0;
      if (ortakMask & 0x0C) hedefDuty[1] = darbeUzun  ? MOTOR_GUC_DUTY : 0;
      if (ortakMask & 0x30) hedefDuty[2] = darbeHizli ? MOTOR_GUC_DUTY : 0;
    } else {
      // MOD 2: BÖLGE BAZLI (M1: T1-T2/Kifoz, M2: T12, M3: S1)
      if (sensorIhlal[0] || kifozIhlal) hedefDuty[0] = darbeUzun ? MOTOR_GUC_DUTY : 0;
      if (sensorIhlal[1])               hedefDuty[1] = darbeUzun ? MOTOR_GUC_DUTY : 0;
      if (sensorIhlal[2])               hedefDuty[2] = darbeUzun ? MOTOR_GUC_DUTY : 0;
    }
  }

  for (uint8_t i = 0; i < 3; i++) {
    if (now < motorManualUntil[i]) motorGucYaz(i, MOTOR_GUC_DUTY);
    else motorGucYaz(i, hedefDuty[i]);
  }
}

// =========================================================================
// 7. MICROSD YÖNETİMİ (22 SÜTUNLU GELİŞMİŞ KLİNİK CSV)
// =========================================================================
String temizMetin(String s, const char* varsayilan) {
  String out = "";
  for (size_t i = 0; i < s.length() && out.length() < 18; i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '_' || c == '-') out += c;
    else if (c == ' ') out += '_';
  }
  return out.length() ? out : String(varsayilan);
}

bool sdDonanimBaslat() {
  pinMode(SD_CS_PIN, OUTPUT);
  digitalWrite(SD_CS_PIN, HIGH);
  pinMode(SD_MISO_PIN, INPUT_PULLUP);
  spiSD.end();
  spiSD.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  SD.end();
  if (!SD.begin(SD_CS_PIN, spiSD, 4000000)) { sdHazir = false; return false; }
  sdHazir = true;
  return true;
}

bool sdYazOkuTestYap() {
  if (kayitAktif) { sdDurumMesaj = "Kayıt aktifken SD testi yapılamaz"; return false; }
  if (!sdDonanimBaslat()) { sdDurumMesaj = "HATA: MicroSD algılanmadı (CS:21)"; return false; }
  const char* testYol = "/sd_test.txt";
  const char* beklenen = "REMOVE_KOD2_OK";
  SD.remove(testYol);
  File f = SD.open(testYol, FILE_WRITE);
  if (!f) { sdHazir = false; sdDurumMesaj = "HATA: Yazma açılamadı"; return false; }
  f.print(beklenen); f.flush(); f.close();
  File r = SD.open(testYol, FILE_READ);
  if (!r) { sdHazir = false; sdDurumMesaj = "HATA: Okuma açılamadı"; return false; }
  String okunan = r.readString(); r.close();
  bool silindi = SD.remove(testYol);
  if (okunan != beklenen || !silindi) { sdHazir = false; sdDurumMesaj = "HATA: Doğrulama başarısız"; return false; }
  uint64_t mb = SD.cardSize() / (1024ULL * 1024ULL);
  char buf[96];
  snprintf(buf, sizeof(buf), "HAZIR (%llu MB — Yaz/Oku/Sil OK)", (unsigned long long)mb);
  sdDurumMesaj = String(buf);
  sdHazir = true;
  return true;
}

bool seansKaydiBaslat(String h, String s) {
  if (kayitAktif) return true;
  if (!sdHazir && !sdDonanimBaslat()) { sdDurumMesaj = "HATA: MicroSD bulunamadı"; return false; }
  hastaAdi = temizMetin(h, "hasta1");
  seansAdi = temizMetin(s, "seans1");
  snprintf(aktifDosyaAdi, sizeof(aktifDosyaAdi), "/%s_%s.csv", hastaAdi.c_str(), seansAdi.c_str());
  if (SD.exists(aktifDosyaAdi)) {
    for (int k = 2; k <= 99; k++) {
      snprintf(aktifDosyaAdi, sizeof(aktifDosyaAdi), "/%s_%s_%d.csv", hastaAdi.c_str(), seansAdi.c_str(), k);
      if (!SD.exists(aktifDosyaAdi)) break;
    }
  }
  logDosya = SD.open(aktifDosyaAdi, FILE_WRITE);
  if (!logDosya) { sdDurumMesaj = "HATA: Dosya açılamadı"; return false; }
  // 22 Sütun: Standart 20 sütuna ek olarak lomber (T12-S1) ve saf_don (T1-S1)
  logDosya.println("sn,ms,hasta,seans,durum,hata_no,t1_on,t1_yan,t1_don,t2_on,t2_yan,t2_don,s1_on,s1_yan,s1_don,kifoz,lomber,saf_don,motor,k1,k2,k3");
  logDosya.flush();
  kayitAktif = true; kayitBasMs = millis(); kayitSatirSayisi = 0;
  seansHataSayisi = 0; aktifHataNo = 0; oncekiGenelIhlal = false;
  sonSdYazimMs = millis(); sonSdFlushMs = millis();
  return true;
}

void seansKaydiDurdur() {
  if (!kayitAktif) return;
  if (logDosya) { logDosya.flush(); logDosya.close(); }
  kayitAktif = false; aktifHataNo = 0;
}

void seansKaydiYaz() {
  if (!kayitAktif || !logDosya) return;
  uint32_t now = millis();
  if (now - sonSdYazimMs < SD_KAYIT_PERIYOT_MS) return;
  sonSdYazimMs = now;
  uint32_t gecenMs = now - kayitBasMs;
  char mStr[8];
  snprintf(mStr, sizeof(mStr), "%d%d%d", motorSuAnAktif[0]?1:0, motorSuAnAktif[1]?1:0, motorSuAnAktif[2]?1:0);
  logDosya.printf("%.2f,%lu,%s,%s,%s,%lu,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%s,%u,%u,%u\n",
                  gecenMs / 1000.0f, (unsigned long)gecenMs,
                  hastaAdi.c_str(), seansAdi.c_str(), genelIhlalMetni.c_str(), (unsigned long)aktifHataNo,
                  imu[0].pitch, imu[0].roll, imu[0].yaw,
                  imu[1].pitch, imu[1].roll, imu[1].yaw,
                  imu[2].pitch, imu[2].roll, imu[2].yaw,
                  torasikKifoz, lomberEgim, safGovdeDon, mStr,
                  (unsigned)imu[0].accuracy, (unsigned)imu[1].accuracy, (unsigned)imu[2].accuracy);
  kayitSatirSayisi++;
  if (now - sonSdFlushMs >= SD_FLUSH_PERIYOT_MS) { logDosya.flush(); sonSdFlushMs = now; }
}

// =========================================================================
// 8. SENSÖR BAŞLATMA VE SIFIRLAMA
// =========================================================================
void tumSensorleriOku() {
  for (int i = 0; i < 3; i++) imu[i].poll();
  tumAcilariGuncelle();
}

void sifirlaDurus(bool onayVer = true) {
  for (int i = 0; i < 3; i++) {
    if (imu[i].detected && imu[i].hasRotData) {
      imu[i].qRef = imu[i].qRaw;
      sensorIhlal[i] = false; sensorIhlalMask[i] = 0; ihlalAdayBasMs[i] = 0;
    }
  }
  kifozIhlal = false; kifozAdayBasMs = 0;
  tumAcilariGuncelle();
  if (onayVer) {
    motorManualUntil[0] = millis() + 180;
    tareLedFlashUntil = millis() + 350;
  }
}

void sensorleriBaslat(bool ilkAcilis) {
  tumMotorlariDurdur();
  for (int i = 0; i < 3; i++) imu[i].initPins();
  pinMode(BNO_RST_PIN, OUTPUT);
  digitalWrite(BNO_RST_PIN, HIGH); delay(20);
  digitalWrite(BNO_RST_PIN, LOW);  delay(100);
  digitalWrite(BNO_RST_PIN, HIGH);

  uint32_t tWake = millis();
  while (millis() - tWake < 350) {
    if (digitalRead(T1_INT_PIN) == LOW && digitalRead(T2_INT_PIN) == LOW && digitalRead(S1_INT_PIN) == LOW) break;
    delay(1);
  }
  delay(20);
  for (int i = 0; i < 3; i++) imu[i].readSinglePacketWhenReady(180);
  for (int i = 0; i < 3; i++) if (imu[i].detected) imu[i].sendReportWhenIntLow(0x05, REPORT_INTERVAL_US, 250);
  for (int i = 0; i < 3; i++) if (imu[i].detected) imu[i].sendReportWhenIntLow(0x05, REPORT_INTERVAL_US, 250);
  uint32_t t0 = millis();
  while (millis() - t0 < 450) { tumSensorleriOku(); delay(2); }
  if (ilkAcilis) sifirlaDurus(false);
  uint32_t now = millis();
  for (int i = 0; i < 3; i++) imu[i].lastValidPacketMs = now;
}

// =========================================================================
// 9. WEB PANELİ (250 ms PANEL + 100 ms 3D + 3 MOTOR MODU + SEGMENT FARKLARI)
// =========================================================================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="tr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ReMove | Klinik Panel + 3D + 3 Motor Modu (Kod 2)</title>
<style>
  body{font-family:system-ui,-apple-system,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:12px}
  .wrap{max-width:1100px;margin:0 auto}
  h1{font-size:1.25rem;margin:0 0 10px;color:#38bdf8}
  .card{background:#1e293b;border:1px solid #334155;border-radius:10px;padding:12px 14px;margin-bottom:12px}
  .row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:12px;margin-bottom:12px}
  .top-split{display:grid;grid-template-columns:340px 1fr;gap:12px;margin-bottom:12px}
  @media(max-width:860px){.top-split{grid-template-columns:1fr}}
  button{background:#2563eb;color:#fff;border:none;border-radius:8px;padding:7px 11px;font-weight:600;cursor:pointer;font-size:.84rem}
  button:hover{background:#1d4ed8}
  button.sec{background:#475569}
  button.ok{background:#16a34a}
  button.warn{background:#d97706}
  button.bad{background:#dc2626}
  input[type=text],input[type=number],select{background:#0f172a;color:#f8fafc;border:1px solid #475569;border-radius:6px;padding:5px 8px;font-size:.86rem}
  input[type=number]{width:60px}
  input[type=text]{width:104px}
  label{font-size:.8rem;color:#cbd5e1;display:flex;align-items:center;gap:5px}
  .badge{display:inline-block;padding:3px 9px;border-radius:999px;font-size:.76rem;font-weight:700}
  .b-ok{background:#14532d;color:#4ade80}
  .b-warn{background:#78350f;color:#fbbf24}
  .b-bad{background:#7f1d1d;color:#f87171}
  .b-off{background:#334155;color:#94a3b8}
  .val{font-family:ui-monospace,monospace;font-size:.89rem;line-height:1.55}
  .muted{color:#94a3b8;font-size:.8rem}
  .alert-bar{padding:10px 14px;border-radius:8px;font-weight:700;margin-bottom:10px;display:flex;flex-wrap:wrap;justify-content:space-between;gap:8px;align-items:center}
  .seg-bar{display:flex;flex-wrap:wrap;gap:12px;font-size:.88rem;background:#0f172a;border:1px solid #334155;padding:8px 12px;border-radius:8px;margin-bottom:10px}
  .f-row{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;padding:6px 0;border-bottom:1px solid #334155;gap:8px}
  canvas{width:100%;height:300px;background:#090f1d;border-radius:8px;border:1px solid #334155;display:block;cursor:grab;touch-action:none}
</style>
</head>
<body>
<div class="wrap">
  <h1>ReMove — Gelişmiş Klinik Panel + 3D Omurga (Kod 2: 3 Motor Modu)</h1>

  <div id="alertBar" class="alert-bar b-ok">
    <span id="alertTxt">POSTÜR NORMAL</span>
    <span id="modBadge" class="badge b-off">Mod: Yön Bazlı</span>
  </div>

  <div class="seg-bar">
    <div>Torasik Kifoz (T1−T12): <strong id="vKifoz" style="color:#38bdf8">0.0°</strong></div>
    <div>Lomber Eğim (T12−S1): <strong id="vLomb" style="color:#38bdf8">0.0°</strong></div>
    <div>Saf Üst Gövde Dönmesi (T1−S1): <strong id="vSafDon" style="color:#38bdf8">0.0°</strong></div>
  </div>

  <div class="top-split">
    <div class="card" style="margin-bottom:0">
      <div class="row" style="justify-content:space-between;margin-bottom:6px">
        <strong>Canlı 3D Omurga (100 ms)</strong>
        <span class="muted">Sürükle: Döndür</span>
      </div>
      <canvas id="cv3d" width="320" height="300"></canvas>
      <div class="row" style="margin-top:8px;justify-content:center">
        <button class="sec" onclick="setCam(-0.55,0.22)">3D</button>
        <button class="sec" onclick="setCam(0,0.05)">Arka (Yan)</button>
        <button class="sec" onclick="setCam(-1.57,0.05)">Yan (Kifoz)</button>
        <button class="sec" onclick="setCam(0,1.48)">Üst (Dönme)</button>
      </div>
    </div>

    <div>
      <div class="card">
        <div class="row" style="justify-content:space-between">
          <div class="row">
            <label>Hasta:<input id="inpH" type="text" value="hasta1"></label>
            <label>Seans:<input id="inpS" type="text" value="seans1"></label>
            <button id="recBtn" class="ok" onclick="toggleRec()">Seans Kaydı Başlat</button>
          </div>
          <div class="row">
            <button class="ok" onclick="api('/api/tare')">0° Sıfırla</button>
            <button class="sec" onclick="api('/api/sdtest')">SD Test</button>
            <button class="sec" onclick="api('/api/rescan')">Sensör Yenile</button>
          </div>
        </div>
        <div class="row muted" style="margin-top:8px;justify-content:space-between">
          <div>MicroSD: <span id="sdBadge" class="badge b-off">-</span> <span id="sdMsg"></span></div>
          <div>Satır: <strong id="recRows" style="color:#fff">0</strong> | Hata: <strong id="errCnt" style="color:#f87171">0</strong> | WD: <strong id="wd" style="color:#fff">0</strong></div>
        </div>
      </div>

      <div class="card" style="margin-bottom:0">
        <div class="row" style="justify-content:space-between;margin-bottom:8px">
          <label><strong>Motor Modu:</strong>
            <select id="selMod" onchange="saveMod()">
              <option value="0">0 — Yön Bazlı (M1:Ön/Arka · M2:Sol · M3:Sağ)</option>
              <option value="1">1 — Eksen Bazlı (M1:Ön/Arka · M2:Yan · M3:Dönme)</option>
              <option value="2">2 — Bölge Bazlı (M1:T1-T2 · M2:T12 · M3:S1)</option>
            </select>
          </label>
          <div class="row">
            <button id="hapBtn" class="ok" onclick="toggleOpt('hap')">Haptik: AÇIK</button>
            <button id="izoBtn" class="sec" onclick="toggleOpt('izo')">Pelvis İzole: KAPALI</button>
          </div>
        </div>
        <div id="modHint" class="muted" style="margin-bottom:8px">M1 (Üst Sırt): Öne/Arka/Kifoz | M2 (Sol): Sola Eğilme/Dönme | M3 (Sağ): Sağa Eğilme/Dönme</div>
        <div class="row">
          <label>Öne(+°):<input id="eOn" type="number" step="0.5" min="0" max="90" value="10"></label>
          <label>Arka(-°):<input id="eArka" type="number" step="0.5" min="0" max="90" value="12"></label>
          <label>Yan(±°):<input id="eYan" type="number" step="0.5" min="0" max="90" value="8"></label>
          <label>Dön(±°):<input id="eDon" type="number" step="0.5" min="0" max="90" value="15"></label>
          <label>Kifoz(°):<input id="eKif" type="number" step="0.5" min="0" max="90" value="12"></label>
          <label>Süre(ms):<input id="eSure" type="number" step="50" min="0" max="5000" value="300"></label>
          <button onclick="saveCfg()">Uygula</button>
        </div>
        <div class="row" style="margin-top:10px;padding-top:10px;border-top:1px solid #334155">
          <span class="muted">Motor Test:</span>
          <button class="sec" id="bM1" onclick="api('/api/motor?id=0')">M1</button>
          <button class="sec" id="bM2" onclick="api('/api/motor?id=1')">M2</button>
          <button class="sec" id="bM3" onclick="api('/api/motor?id=2')">M3</button>
          <button class="warn" onclick="api('/api/motor?id=seq')">M1→M2→M3</button>
        </div>
      </div>
    </div>
  </div>

  <div class="grid" id="sockets"></div>

  <div class="card">
    <div class="row" style="justify-content:space-between;margin-bottom:8px">
      <strong>Kayıtlı Seans Dosyaları (MicroSD)</strong>
      <button class="sec" onclick="loadFiles()">Listeyi Yenile</button>
    </div>
    <div id="files" class="muted">Yükleniyor...</div>
  </div>
</div>

<script>
let isRec = false, hapOn = true, izoOn = false, cfgLoaded = false;
let curCfg = {on:10, arka:12, yan:8, don:15, kif:12, mod:0};
let statusBusy = false, poseBusy = false;

// --- 3D OMURGA MOTORU (100 ms veri + 60 FPS yumuşak çizim) ---
let targetA = [0,0,0, 0,0,0, 0,0,0], smoothA = [0,0,0, 0,0,0, 0,0,0];
let poseIh = [0,0,0], poseM = [0,0,0];
let camYaw = -0.55, camPitch = 0.22;
const cv = document.getElementById('cv3d'), ctx = cv.getContext('2d');
let dragging = false, lastX = 0, lastY = 0;

function setCam(y, p){ camYaw = y; camPitch = p; }
cv.addEventListener('pointerdown', e => { dragging = true; lastX = e.clientX; lastY = e.clientY; cv.setPointerCapture(e.pointerId); });
cv.addEventListener('pointermove', e => {
  if(!dragging) return;
  camYaw += (e.clientX - lastX) * 0.012;
  camPitch = Math.max(-1.45, Math.min(1.5, camPitch + (e.clientY - lastY) * 0.012));
  lastX = e.clientX; lastY = e.clientY;
});
cv.addEventListener('pointerup', () => dragging = false);

function rotVec(v, pDeg, rDeg, yDeg){
  const p=pDeg*Math.PI/180, r=rDeg*Math.PI/180, y=yDeg*Math.PI/180;
  const cp=Math.cos(p), sp=Math.sin(p), cr=Math.cos(r), sr=Math.sin(r), cy=Math.cos(y), sy=Math.sin(y);
  const x1=v[0]*cy+v[2]*sy, y1=v[1], z1=-v[0]*sy+v[2]*cy;
  const x2=x1*cr+y1*sr, y2=-x1*sr+y1*cr, z2=z1;
  return [x2, y2*cp-z2*sp, y2*sp+z2*cp];
}
function addV(a,b){ return [a[0]+b[0], a[1]+b[1], a[2]+b[2]]; }
function proj(p){
  const cy=Math.cos(camYaw), sy=Math.sin(camYaw), cp=Math.cos(camPitch), sp=Math.sin(camPitch);
  const x1=p[0]*cy - p[2]*sy, z1=p[0]*sy + p[2]*cy;
  const y2=p[1]*cp + z1*sp,   z2=-p[1]*sp + z1*cp;
  const f = 340 / (5.2 + z2);
  return [cv.width/2 + x1*f, cv.height/2 - y2*f + 24, z2, f];
}
function line3(a,b,col,w=2,dash=[]){
  const p1=proj(a), p2=proj(b);
  ctx.save(); ctx.strokeStyle=col; ctx.lineWidth=w; ctx.setLineDash(dash);
  ctx.beginPath(); ctx.moveTo(p1[0],p1[1]); ctx.lineTo(p2[0],p2[1]); ctx.stroke(); ctx.restore();
}
function drawBox(center, ang, sx, sy, sz, fill, stroke, lbl){
  const c=[[-sx,-sy,-sz],[sx,-sy,-sz],[sx,sy,-sz],[-sx,sy,-sz],[-sx,-sy,sz],[sx,-sy,sz],[sx,sy,sz],[-sx,sy,sz]]
    .map(v => proj(addV(center, rotVec(v, ang[0], ang[1], ang[2]))));
  const faces=[[0,1,2,3],[4,5,6,7],[0,1,5,4],[2,3,7,6],[1,2,6,5],[0,3,7,4]];
  faces.sort((fa,fb)=>(fb.reduce((s,i)=>s+c[i][2],0))-(fa.reduce((s,i)=>s+c[i][2],0)));
  faces.forEach(f=>{
    ctx.beginPath(); ctx.moveTo(c[f[0]][0],c[f[0]][1]);
    for(let k=1;k<4;k++) ctx.lineTo(c[f[k]][0],c[f[k]][1]);
    ctx.closePath(); ctx.fillStyle=fill; ctx.fill(); ctx.strokeStyle=stroke; ctx.lineWidth=1.2; ctx.stroke();
  });
  const pc=proj(center);
  ctx.fillStyle='#f8fafc'; ctx.font='bold 10px sans-serif'; ctx.fillText(lbl, pc[0]+14, pc[1]+3);
}
function draw3D(){
  for(let i=0;i<9;i++) smoothA[i] += (targetA[i]-smoothA[i])*0.35;
  ctx.clearRect(0,0,cv.width,cv.height);

  for(let g=-1;g<=1;g+=0.5){
    line3([g,-1.05,-0.8],[g,-1.05,0.8],'#1e293b',1);
    line3([-1,-1.05,g*0.8],[1,-1.05,g*0.8],'#1e293b',1);
  }
  line3([0,-1.05,0],[0,1.25,0],'#22c55e55',1.5,[4,4]);
  line3([0,-1.05,0],[0,-1.05,0.95],'#38bdf866',1.5);
  const pf=proj([0,-1.05,1.05]), pr=proj([0.95,-1.05,0]);
  ctx.fillStyle='#38bdf8'; ctx.font='10px sans-serif';
  ctx.fillText('ÖN', pf[0]-8, pf[1]); ctx.fillText('SAĞ', pr[0]-8, pr[1]);

  const aT1=[smoothA[0],smoothA[1],smoothA[2]], aT2=[smoothA[3],smoothA[4],smoothA[5]], aS1=[smoothA[6],smoothA[7],smoothA[8]];
  const p0=[0,-0.95,0];
  const p1=addV(p0, rotVec([0,0.72,0], aS1[0], aS1[1], aS1[2]));
  const p2=addV(p1, rotVec([0,0.78,0], aT2[0], aT2[1], aT2[2]));
  const pHead=addV(p2, rotVec([0,0.42,0], aT1[0], aT1[1], aT1[2]));

  line3(addV(p0, rotVec([-0.48,0,0], aS1[0], aS1[1], aS1[2])), addV(p0, rotVec([0.48,0,0], aS1[0], aS1[1], aS1[2])), '#64748b', 4);
  line3(addV(p2, rotVec([-0.68,0,0], aT1[0], aT1[1], aT1[2])), addV(p2, rotVec([0.68,0,0], aT1[0], aT1[1], aT1[2])), poseIh[0]?'#f87171':'#38bdf8', 5);
  line3(p0, p1, poseIh[2]?'#ef4444':'#94a3b8', 5);
  line3(p1, p2, poseIh[1]?'#ef4444':'#cbd5e1', 5);
  line3(p2, pHead, '#94a3b8', 3);

  const ph=proj(pHead);
  ctx.beginPath(); ctx.arc(ph[0], ph[1], Math.max(8, ph[3]*0.18), 0, Math.PI*2);
  ctx.fillStyle='#334155'; ctx.fill(); ctx.strokeStyle='#94a3b8'; ctx.lineWidth=1.5; ctx.stroke();

  drawBox(p0, aS1, 0.20, 0.14, 0.08, poseIh[2]?'#dc2626cc':'#2563ebcc', '#e2e8f0', 'S1');
  drawBox(p1, aT2, 0.19, 0.14, 0.08, poseIh[1]?'#dc2626cc':'#0284c7cc', '#e2e8f0', 'T12');
  drawBox(p2, aT1, 0.19, 0.14, 0.08, poseIh[0]?'#dc2626cc':'#0ea5e9cc', '#e2e8f0', 'T1-T2');

  // Alt köşede aktif motor göstergesi
  ctx.fillStyle='#f8fafc'; ctx.font='bold 11px monospace';
  const ms = ['M1','M2','M3'].map((n,i)=> poseM[i] ? '['+n+' TİTRİYOR]' : n+':-').join('  ');
  ctx.fillText(ms, 8, cv.height - 10);

  requestAnimationFrame(draw3D);
}
requestAnimationFrame(draw3D);

async function pollPose(){
  if(poseBusy) return;
  poseBusy = true;
  try{
    const r = await fetch('/api/pose');
    const d = await r.json();
    if(d.a && d.a.length===9) targetA = d.a;
    if(d.ih) poseIh = d.ih;
    if(d.m) poseM = d.m;
  }catch(e){}
  poseBusy = false;
}

const MOD_INFO = [
  {ad:'Yön Bazlı',  hint:'M1 (Üst Sırt): Öne/Arka/Kifoz | M2 (Sol Sırt): Sola Eğilme (uzun) / Sola Dönme (hızlı) | M3 (Sağ Sırt): Sağa Eğilme / Dönme', btns:['M1 (Üst/Ön)','M2 (Sol)','M3 (Sağ)']},
  {ad:'Eksen Bazlı',hint:'M1 (Kırmızı): Öne/Arka/Kifoz | M2 (Mavi): Sağa/Sola Yan Eğilme | M3 (Siyah): Sağa/Sola Dönme', btns:['M1 (Ön/Arka)','M2 (Yan)','M3 (Dönme)']},
  {ad:'Bölge Bazlı',hint:'M1 (Kırmızı): T1-T2 & Kifoz | M2 (Mavi): T12 Orta Sırt | M3 (Siyah): S1 Pelvis', btns:['M1 (T1-T2)','M2 (T12)','M3 (S1)']}
];

async function api(u){ try{ await fetch(u); await pollStatus(); }catch(e){} }
async function toggleRec(){
  if(isRec){ await api('/api/rec?act=stop'); setTimeout(loadFiles, 350); }
  else {
    const h = encodeURIComponent(inpH.value || 'hasta1'), s = encodeURIComponent(inpS.value || 'seans1');
    await api(`/api/rec?act=start&h=${h}&s=${s}`);
  }
}
async function saveCfg(){
  const q = `on=${eOn.value}&arka=${eArka.value}&yan=${eYan.value}&don=${eDon.value}&kif=${eKif.value}&sure=${eSure.value}`;
  await api('/api/cfg?' + q);
}
async function saveMod(){ await api('/api/cfg?mod=' + selMod.value); }
async function toggleOpt(k){
  if(k==='hap') await api(`/api/cfg?hap=${hapOn?0:1}`);
  if(k==='izo') await api(`/api/cfg?izo=${izoOn?0:1}`);
}
async function delFile(fn){
  if(!confirm(fn + ' silinsin mi?')) return;
  await fetch('/api/del?f=' + encodeURIComponent(fn));
  loadFiles();
}
function trNum(v){ return String(v).replace('.', ','); }
function esc(s){ return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }

async function downloadTrCsv(fn){
  const r = await fetch('/download?f=' + encodeURIComponent(fn));
  const txt = await r.text();
  const lines = txt.trim().split(/\r?\n/);
  const out = lines.map((ln, idx) => {
    const cols = ln.split(',');
    if(idx === 0) return cols.join(';');
    return cols.map((c, ci) => (ci===0 || (ci>=6 && ci<=17)) ? trNum(c) : c).join(';');
  }).join('\r\n');
  const blob = new Blob(['\uFEFF' + out], {type:'text/csv;charset=utf-8;'});
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = fn.replace(/^\//,'').replace(/\.csv$/i,'_TR.csv');
  a.click();
}

async function downloadXls(fn){
  const r = await fetch('/download?f=' + encodeURIComponent(fn));
  const txt = await r.text();
  const lines = txt.trim().split(/\r?\n/);
  if(lines.length < 2){ alert('Dosyada veri satırı yok.'); return; }
  const rows = [];
  for(let i=1;i<lines.length;i++){ const c = lines[i].split(','); if(c.length >= 22) rows.push(c); }
  if(!rows.length){ alert('Kod 2 formatında (22 sütun) satır bulunamadı.'); return; }

  const hasta = rows[0][2], seans = rows[0][3];
  const topSure = parseFloat(rows[rows.length-1][0]) || 0;
  let hataliSatir = 0; const eps = []; let curEp = null;

  rows.forEach((c, idx) => {
    const sn = parseFloat(c[0]) || 0, hNo = parseInt(c[5]) || 0;
    if(hNo > 0){
      hataliSatir++;
      if(!curEp || curEp.no !== hNo){
        curEp = {no:hNo, startSn:sn, endSn:sn, durum:c[4], maxOn:Math.abs(parseFloat(c[6])||0), maxKif:Math.abs(parseFloat(c[15])||0), maxDon:Math.abs(parseFloat(c[17])||0), firstIdx:idx};
        eps.push(curEp);
      } else {
        curEp.endSn = sn;
        curEp.maxOn = Math.max(curEp.maxOn, Math.abs(parseFloat(c[6])||0));
        curEp.maxKif = Math.max(curEp.maxKif, Math.abs(parseFloat(c[15])||0));
        curEp.maxDon = Math.max(curEp.maxDon, Math.abs(parseFloat(c[17])||0));
      }
    } else curEp = null;
  });

  const hataliSn = hataliSatir * 0.05;
  const oran = rows.length ? (hataliSatir * 100.0 / rows.length) : 0;
  const epCount = Math.max(1, eps.length);
  const firstExcelRow = 10 + epCount;

  let h = `<html xmlns:o="urn:schemas-microsoft-com:office:office" xmlns:x="urn:schemas-microsoft-com:office:excel"><head><meta charset="UTF-8"><style>
    table{border-collapse:collapse;font-family:Calibri,Arial,sans-serif;font-size:10pt}
    th,td{border:1px solid #cbd5e1;padding:4px 7px;text-align:center}
    .ttl{background:#0f172a;color:#fff;font-size:12pt;font-weight:bold;text-align:left}
    .sec{background:#1e3a8a;color:#fff;font-weight:bold;text-align:left}
    .hdr{background:#e2e8f0;font-weight:bold}
    .ok{background:#dcfce7;color:#166534;font-weight:bold}
    .err{background:#fee2e2;color:#991b1b}
    .err-hi{background:#fca5a5;color:#7f1d1d;font-weight:bold}
    .warn{background:#fef9c3;color:#854d0e}
  </style></head><body><table>`;

  h += `<tr><th colspan="22" class="ttl">ReMove Klinik Omurga Raporu (Kod 2: ${MOD_INFO[curCfg.mod].ad}) — ${esc(hasta)} / ${esc(seans)}</th></tr>`;
  h += `<tr class="hdr"><th colspan="2">Hasta</th><th colspan="2">Seans</th><th colspan="2">Toplam Süre (sn)</th><th colspan="2">Toplam Hata</th><th colspan="3">Hatalı Süre (sn)</th><th colspan="3">Hata Oranı (%)</th><th colspan="3">Kayıt Satırı</th><th colspan="5">Eşikler (Ön/Arka/Yan/Dön/Kifoz)</th></tr>`;
  h += `<tr><td colspan="2">${esc(hasta)}</td><td colspan="2">${esc(seans)}</td><td colspan="2">${trNum(topSure.toFixed(2))}</td><td colspan="2">${eps.length}</td><td colspan="3">${trNum(hataliSn.toFixed(2))}</td><td colspan="3">%${trNum(oran.toFixed(1))}</td><td colspan="3">${rows.length}</td><td colspan="5">${curCfg.on}° / ${curCfg.arka}° / ${curCfg.yan}° / ${curCfg.don}° / ${curCfg.kif}°</td></tr>`;
  h += `<tr><td colspan="22"></td></tr>`;
  h += `<tr><th colspan="22" class="sec">HATA (KOMPANSASYON) ZAMAN ÇİZELGESİ</th></tr>`;
  h += `<tr class="hdr"><th>Hata #</th><th colspan="2">Başlangıç (sn)</th><th colspan="2">Bitiş (sn)</th><th colspan="2">Süre (sn)</th><th colspan="7">Hata Nedeni</th><th colspan="2">Tepe T1 Ön (°)</th><th colspan="2">Tepe Kifoz (°)</th><th colspan="2">Tepe Saf Dön (°)</th><th colspan="2">Excel Satır No</th></tr>`;

  if(!eps.length) h += `<tr><td colspan="22" class="ok">Bu seansta kompansasyon hatası tespit edilmedi.</td></tr>`;
  else eps.forEach(e => {
    const dur = Math.max(0.05, e.endSn - e.startSn + 0.05);
    h += `<tr class="err"><td>${e.no}</td><td colspan="2">${trNum(e.startSn.toFixed(2))}</td><td colspan="2">${trNum(e.endSn.toFixed(2))}</td><td colspan="2">${trNum(dur.toFixed(2))}</td><td colspan="7">${esc(e.durum)}</td><td colspan="2">${trNum(e.maxOn.toFixed(1))}</td><td colspan="2">${trNum(e.maxKif.toFixed(1))}</td><td colspan="2">${trNum(e.maxDon.toFixed(1))}</td><td colspan="2">Satır ${firstExcelRow + e.firstIdx}</td></tr>`;
  });

  h += `<tr><td colspan="22"></td></tr>`;
  h += `<tr><th colspan="22" class="sec">20 Hz DETAYLI ÖLÇÜM TABLOSU</th></tr>`;
  h += `<tr class="hdr"><th>Süre (sn)</th><th>ms</th><th>Hasta</th><th>Seans</th><th>Durum</th><th>Hata No</th><th>T1 Ön</th><th>T1 Yan</th><th>T1 Dön</th><th>T2 Ön</th><th>T2 Yan</th><th>T2 Dön</th><th>S1 Ön</th><th>S1 Yan</th><th>S1 Dön</th><th>Kifoz (T1-T2)</th><th>Lomber (T2-S1)</th><th>Saf Dön (T1-S1)</th><th>Motor (123)</th><th>Kal T1</th><th>Kal T2</th><th>Kal S1</th></tr>`;

  const cellCls = (val, tip, isErr) => {
    if(!isErr) return '';
    const v = parseFloat(val) || 0;
    if(tip==='on'  && ((curCfg.on>0 && v>=curCfg.on) || (curCfg.arka>0 && v<=-curCfg.arka))) return ' class="err-hi"';
    if(tip==='yan' && curCfg.yan>0 && Math.abs(v)>=curCfg.yan) return ' class="err-hi"';
    if(tip==='don' && curCfg.don>0 && Math.abs(v)>=curCfg.don) return ' class="err-hi"';
    if(tip==='kif' && curCfg.kif>0 && Math.abs(v)>=curCfg.kif) return ' class="err-hi"';
    return '';
  };

  rows.forEach(c => {
    const isErr = (parseInt(c[5]) || 0) > 0;
    const lowCal = (parseInt(c[19]) < 2 || parseInt(c[20]) < 2 || parseInt(c[21]) < 2);
    const trCls = isErr ? ' class="err"' : (lowCal ? ' class="warn"' : '');
    const stCls = isErr ? ' class="err-hi"' : ' class="ok"';
    h += `<tr${trCls}><td>${trNum(c[0])}</td><td>${c[1]}</td><td>${esc(c[2])}</td><td>${esc(c[3])}</td><td${stCls}>${esc(c[4])}</td><td>${c[5]}</td>`
      + `<td${cellCls(c[6],'on',isErr)}>${trNum(c[6])}</td><td${cellCls(c[7],'yan',isErr)}>${trNum(c[7])}</td><td${cellCls(c[8],'don',isErr)}>${trNum(c[8])}</td>`
      + `<td${cellCls(c[9],'on',isErr)}>${trNum(c[9])}</td><td${cellCls(c[10],'yan',isErr)}>${trNum(c[10])}</td><td${cellCls(c[11],'don',isErr)}>${trNum(c[11])}</td>`
      + `<td${cellCls(c[12],'on',isErr)}>${trNum(c[12])}</td><td${cellCls(c[13],'yan',isErr)}>${trNum(c[13])}</td><td${cellCls(c[14],'don',isErr)}>${trNum(c[14])}</td>`
      + `<td${cellCls(c[15],'kif',isErr)}>${trNum(c[15])}</td><td>${trNum(c[16])}</td><td>${trNum(c[17])}</td><td>'${esc(c[18])}</td><td>${c[19]}</td><td>${c[20]}</td><td>${c[21]}</td></tr>`;
  });

  h += `</table></body></html>`;
  const blob = new Blob(['\uFEFF' + h], {type:'application/vnd.ms-excel;charset=utf-8;'});
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = fn.replace(/^\//,'').replace(/\.csv$/i,'_RAPOR.xls');
  a.click();
}

async function loadFiles(){
  try{
    const r = await fetch('/api/files');
    const arr = await r.json();
    const el = document.getElementById('files');
    if(!arr.length){ el.innerHTML = 'Kayıtlı CSV seans dosyası yok.'; return; }
    el.innerHTML = arr.map(f => `
      <div class="f-row">
        <div><strong>${esc(f.n)}</strong> <span class="muted">(${f.s} bayt)</span></div>
        <div class="row">
          <button class="ok" onclick="downloadXls('${esc(f.n)}')">Renkli Excel (.xls)</button>
          <button class="sec" onclick="downloadTrCsv('${esc(f.n)}')">Türkçe CSV (;)</button>
          <button class="bad" onclick="delFile('${esc(f.n)}')">Sil</button>
        </div>
      </div>`).join('');
  }catch(e){}
}

function badgeCls(st){
  if(st==='CANLI') return 'b-ok';
  if(st==='KOPUK') return 'b-bad';
  if(st==='UYANDI / VERİ YOK') return 'b-warn';
  return 'b-off';
}

async function pollStatus(){
  if(statusBusy) return;
  statusBusy = true;
  try{
    const r = await fetch('/api/status');
    const d = await r.json();

    alertBar.className = 'alert-bar ' + (d.ihlal ? 'b-bad' : 'b-ok');
    alertTxt.textContent = d.ihlal ? d.ihlalTxt : 'POSTÜR NORMAL (Tüm Eksenler Sınır İçinde)';
    vKifoz.textContent = d.kifoz.toFixed(1) + '°';
    vLomb.textContent  = d.lomb.toFixed(1) + '°';
    vSafDon.textContent = d.safDon.toFixed(1) + '°';

    const mi = MOD_INFO[d.cfg.mod] || MOD_INFO[0];
    modBadge.textContent = 'Mod: ' + mi.ad;
    modHint.textContent = mi.hint;
    bM1.textContent = mi.btns[0]; bM2.textContent = mi.btns[1]; bM3.textContent = mi.btns[2];

    sdBadge.textContent = d.sdOk ? 'HAZIR' : 'HATA';
    sdBadge.className = 'badge ' + (d.sdOk ? 'b-ok' : 'b-bad');
    sdMsg.textContent = d.sdMsg;
    recRows.textContent = d.recRows; errCnt.textContent = d.hataSay; wd.textContent = d.wd;

    isRec = d.rec;
    recBtn.textContent = isRec ? ('Durdur (' + d.recFile + ')') : 'Seans Kaydı Başlat';
    recBtn.className = isRec ? 'bad' : 'ok';

    hapOn = d.cfg.hap; izoOn = d.cfg.izo;
    curCfg = {on:d.cfg.on, arka:d.cfg.arka, yan:d.cfg.yan, don:d.cfg.don, kif:d.cfg.kif, mod:d.cfg.mod};

    hapBtn.textContent = 'Haptik: ' + (hapOn ? 'AÇIK' : 'KAPALI');
    hapBtn.className = hapOn ? 'ok' : 'sec';
    izoBtn.textContent = 'Pelvis İzole: ' + (izoOn ? 'AÇIK' : 'KAPALI');
    izoBtn.className = izoOn ? 'ok' : 'sec';
    if(document.activeElement !== selMod) selMod.value = String(d.cfg.mod);

    if(!cfgLoaded){
      eOn.value = d.cfg.on; eArka.value = d.cfg.arka; eYan.value = d.cfg.yan;
      eDon.value = d.cfg.don; eKif.value = d.cfg.kif; eSure.value = d.cfg.sure;
      cfgLoaded = true;
    }

    sockets.innerHTML = d.s.map((x, idx) => `
      <div class="card" style="margin-bottom:0;border-color:${x.ih ? '#ef4444' : '#334155'}">
        <div class="row" style="justify-content:space-between;margin-bottom:6px">
          <strong>${x.n}</strong>
          <span class="badge ${badgeCls(x.st)}">${x.st}</span>
        </div>
        <div class="val">
          Ön/Arka: <strong>${x.p.toFixed(1)}°</strong> | Yan: <strong>${x.r.toFixed(1)}°</strong><br>
          Dönme: <strong>${x.y.toFixed(1)}°</strong> | Kal: <strong>K:${x.k}/3</strong><br>
          ${mi.btns[idx]}: <strong>${d.m[idx] ? 'TİTRİYOR' : 'Hazır'}</strong> | Hata: ${x.err}<br>
          <span class="muted">${x.ih ? x.ihTxt : 'Normal'} (CS:${x.cs}/INT:${x.ip})</span>
        </div>
      </div>`).join('');
  }catch(e){}
  statusBusy = false;
}

setInterval(pollStatus, 250);
setInterval(pollPose, 100);
pollStatus();
pollPose();
loadFiles();
</script>
</body>
</html>
)rawliteral";

// =========================================================================
// 10. WEB API UÇ NOKTALARI
// =========================================================================
void handleRoot() { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); }

void handleApiPose() {
  char buf[160];
  snprintf(buf, sizeof(buf),
           "{\"a\":[%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f],\"ih\":[%d,%d,%d],\"m\":[%d,%d,%d]}",
           imu[0].absPitch, imu[0].absRoll, imu[0].absYaw,
           imu[1].absPitch, imu[1].absRoll, imu[1].absYaw,
           imu[2].absPitch, imu[2].absRoll, imu[2].absYaw,
           (sensorIhlal[0] || kifozIhlal)?1:0, sensorIhlal[1]?1:0, sensorIhlal[2]?1:0,
           motorSuAnAktif[0]?1:0, motorSuAnAktif[1]?1:0, motorSuAnAktif[2]?1:0);
  server.send(200, "application/json", buf);
}

void handleApiStatus() {
  String j = "{";
  j += "\"sdOk\":" + String(sdHazir ? "true" : "false") + ",";
  j += "\"sdMsg\":\"" + sdDurumMesaj + "\",";
  j += "\"rec\":" + String(kayitAktif ? "true" : "false") + ",";
  j += "\"recFile\":\"" + String(kayitAktif ? aktifDosyaAdi : "") + "\",";
  j += "\"recRows\":" + String(kayitSatirSayisi) + ",";
  j += "\"hataSay\":" + String(seansHataSayisi) + ",";
  j += "\"wd\":" + String(watchdogSayac) + ",";
  j += "\"ihlal\":" + String(genelIhlalAktif ? "true" : "false") + ",";
  j += "\"ihlalTxt\":\"" + genelIhlalMetni + "\",";
  j += "\"kifoz\":" + String(torasikKifoz, 1) + ",";
  j += "\"lomb\":" + String(lomberEgim, 1) + ",";
  j += "\"safDon\":" + String(safGovdeDon, 1) + ",";
  j += "\"cfg\":{\"on\":" + String(ayar.on, 1) + ",\"arka\":" + String(ayar.arka, 1)
     + ",\"yan\":" + String(ayar.yan, 1) + ",\"don\":" + String(ayar.donme, 1)
     + ",\"kif\":" + String(ayar.kifoz, 1) + ",\"sure\":" + String(ayar.sureMs)
     + ",\"hap\":" + String(ayar.haptikAktif ? "true" : "false")
     + ",\"izo\":" + String(ayar.pelvisIzole ? "true" : "false")
     + ",\"mod\":" + String(ayar.motorMod) + "},";
  j += "\"m\":[" + String(motorSuAnAktif[0]?"true":"false") + "," + String(motorSuAnAktif[1]?"true":"false") + "," + String(motorSuAnAktif[2]?"true":"false") + "],";
  j += "\"s\":[";
  for (int i = 0; i < 3; i++) {
    const char* durum = "TAKILI DEĞİL";
    if (imu[i].detected) {
      if (imu[i].hasRotData && !imu[i].isStale()) durum = "CANLI";
      else if (imu[i].hasRotData && imu[i].isStale()) durum = "KOPUK";
      else durum = "UYANDI / VERİ YOK";
    } else if (imu[i].badHdr) durum = "UYANDI / VERİ YOK";
    if (i > 0) j += ",";
    j += "{\"n\":\"" + String(imu[i].etiket) + "\",\"cs\":" + String(imu[i].csPin) + ",\"ip\":" + String(imu[i].intPin)
       + ",\"st\":\"" + String(durum) + "\",\"p\":" + String(imu[i].pitch, 1) + ",\"r\":" + String(imu[i].roll, 1)
       + ",\"y\":" + String(imu[i].yaw, 1) + ",\"k\":" + String(imu[i].accuracy) + ",\"err\":" + String(imu[i].badPacketCount)
       + ",\"ih\":" + String((sensorIhlal[i] || (i==0 && kifozIhlal))?"true":"false")
       + ",\"ihTxt\":\"" + (sensorIhlalEtiket[i].length() ? sensorIhlalEtiket[i] : (i==0 && kifozIhlal ? "KIFOZ" : "")) + "\"}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

void handleCfg() {
  if (server.hasArg("on"))   ayar.on    = constrain(server.arg("on").toFloat(), 0.0f, 90.0f);
  if (server.hasArg("arka")) ayar.arka  = constrain(server.arg("arka").toFloat(), 0.0f, 90.0f);
  if (server.hasArg("yan"))  ayar.yan   = constrain(server.arg("yan").toFloat(), 0.0f, 90.0f);
  if (server.hasArg("don"))  ayar.donme = constrain(server.arg("don").toFloat(), 0.0f, 90.0f);
  if (server.hasArg("kif"))  ayar.kifoz = constrain(server.arg("kif").toFloat(), 0.0f, 90.0f);
  if (server.hasArg("sure")) ayar.sureMs = (uint16_t)constrain(server.arg("sure").toInt(), 0, 5000);
  if (server.hasArg("hap"))  ayar.haptikAktif = (server.arg("hap").toInt() != 0);
  if (server.hasArg("izo"))  ayar.pelvisIzole = (server.arg("izo").toInt() != 0);
  if (server.hasArg("mod"))  ayar.motorMod = (uint8_t)constrain(server.arg("mod").toInt(), 0, 2);
  server.send(200, "text/plain", "OK");
}
void handleSdTest() { sdYazOkuTestYap(); server.send(200, "text/plain", sdDurumMesaj); }
void handleMotor() {
  String id = server.arg("id");
  if (id == "seq") { seqAktif = true; seqAdim = 0; seqBasMs = millis(); }
  else { int idx = id.toInt(); if (idx >= 0 && idx < 3) { seqAktif = false; motorManualUntil[idx] = millis() + 1000; } }
  server.send(200, "text/plain", "OK");
}
void handleTare() { sifirlaDurus(true); server.send(200, "text/plain", "OK"); }
void handleRescan() { sensorleriBaslat(true); server.send(200, "text/plain", "OK"); }
void handleRec() {
  if (server.arg("act") == "start") seansKaydiBaslat(server.arg("h"), server.arg("s"));
  else seansKaydiDurdur();
  server.send(200, "text/plain", kayitAktif ? "REC" : "STOP");
}
void handleFiles() {
  if (!sdHazir) { server.send(200, "application/json", "[]"); return; }
  File root = SD.open("/"); String out = "["; bool first = true;
  if (root) {
    File e = root.openNextFile();
    while (e) {
      if (!e.isDirectory()) {
        String fn = String(e.name()); if (!fn.startsWith("/")) fn = "/" + fn;
        if (fn.endsWith(".csv") || fn.endsWith(".CSV")) {
          if (!first) out += ",";
          out += "{\"n\":\"" + fn + "\",\"s\":" + String((unsigned long)e.size()) + "}";
          first = false;
        }
      }
      e.close(); e = root.openNextFile();
    }
    root.close();
  }
  out += "]"; server.send(200, "application/json", out);
}
void handleDownload() {
  String fn = server.arg("f");
  if (!sdHazir || fn.length() == 0 || fn.indexOf("..") >= 0) { server.send(404, "text/plain", "Yok"); return; }
  if (!fn.startsWith("/")) fn = "/" + fn;
  File f = SD.open(fn, FILE_READ);
  if (!f) { server.send(404, "text/plain", "Acilamadi"); return; }
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fn.substring(1) + "\"");
  server.streamFile(f, "text/csv"); f.close();
}
void handleDelete() {
  String fn = server.arg("f");
  if (!sdHazir || kayitAktif || fn.length() == 0 || fn.indexOf("..") >= 0) { server.send(400, "text/plain", "ERR"); return; }
  if (!fn.startsWith("/")) fn = "/" + fn;
  server.send(SD.remove(fn) ? 200 : 404, "text/plain", "OK");
}

// =========================================================================
// 11. SETUP VE ANA DÖNGÜ
// =========================================================================
void setup() {
  Serial.begin(115200);
  delay(400);

  pinMode(TARE_BTN_PIN, INPUT_PULLUP);
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
  ledRenkYaz(30, 20, 0);

  motorlariBaslat();
  SPI.begin(BNO_SCK_PIN, BNO_MISO_PIN, BNO_MOSI_PIN);
  gpio_set_drive_capability((gpio_num_t)BNO_SCK_PIN, GPIO_DRIVE_CAP_1);

  sdYazOkuTestYap();
  sensorleriBaslat(true);
  sonWatchdogMs = millis();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  server.on("/", handleRoot);
  server.on("/api/status", handleApiStatus);
  server.on("/api/pose", handleApiPose);
  server.on("/api/cfg", handleCfg);
  server.on("/api/sdtest", handleSdTest);
  server.on("/api/motor", handleMotor);
  server.on("/api/tare", handleTare);
  server.on("/api/rescan", handleRescan);
  server.on("/api/rec", handleRec);
  server.on("/api/files", handleFiles);
  server.on("/download", handleDownload);
  server.on("/api/del", handleDelete);
  server.begin();
}

void loop() {
  server.handleClient();
  tumSensorleriOku();
  klinikIhlalVeHaptikGuncelle();
  seansKaydiYaz();
  ledGuncelle();

  static uint32_t tareBasMs = 0;
  static bool tareTetiklendi = false;
  bool btnBasili = (digitalRead(TARE_BTN_PIN) == LOW || digitalRead(BOOT_BTN_PIN) == LOW);
  if (btnBasili) {
    if (tareBasMs == 0) tareBasMs = millis();
    if (!tareTetiklendi && (millis() - tareBasMs >= 1000)) {
      sifirlaDurus(true);
      tareTetiklendi = true;
    }
  } else { tareBasMs = 0; tareTetiklendi = false; }

  bool donmaVar = false;
  for (int i = 0; i < 3; i++) if (imu[i].isStale()) { donmaVar = true; break; }
  if (donmaVar && (millis() - sonWatchdogMs >= 3500)) {
    watchdogSayac++;
    sonWatchdogMs = millis();
    sensorleriBaslat(false);
  }
}
