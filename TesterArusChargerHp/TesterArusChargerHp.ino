/*
 * Video YouTube (Short): https://youtube.com/shorts/-BbPR2E6K-8
 * Video YouTube (tutorial lengkap): https://www.youtube.com/watch?v=IyrfkdvtW34
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 *
 * Tester Arus Charger HP — ESP32 + INA219 + OLED SSD1306
 * Alat ukur inline: charger yang diuji -> INA219 -> HP.
 * Menampilkan tegangan, arus, daya, arus puncak, dan mAh terkirim,
 * lalu membandingkannya dengan klaim arus pada batok charger.
 *
 * PENTING:
 * - ESP32 diberi daya dari sumber TERPISAH (USB/powerbank lain) supaya
 *   konsumsi ESP32 tidak ikut terukur sebagai arus ke HP. GND tetap
 *   digabung dengan jalur charger yang diuji.
 * - Jalur D+ dan D- USB diteruskan lurus (pass-through) supaya HP dan
 *   charger tetap bisa negosiasi mode pengisian.
 * - Hanya untuk charger USB 5 volt. JANGAN untuk fast charging
 *   9/12/20 volt (USB PD / Quick Charge) — modul INA219 dan jalur
 *   breakout ini dirancang untuk 5 volt, arus maksimum 3 ampere.
 * - Arus kecil belum tentu charger palsu: HP membatasi arus saat
 *   baterai hampir penuh atau panas. Uji saat baterai di bawah 70%.
 */

#include <Wire.h>
#include <Adafruit_INA219.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- Konfigurasi pin ----------------
constexpr uint8_t PIN_SDA        = 21;  // I2C SDA (INA219 + OLED)
constexpr uint8_t PIN_SCL        = 22;  // I2C SCL (INA219 + OLED)
constexpr uint8_t PIN_TOMBOL     = 33;  // tombol ganti klaim / reset
constexpr uint8_t PIN_LED_HIJAU  = 26;  // LED hijau seri 220 ohm
constexpr uint8_t PIN_LED_MERAH  = 27;  // LED merah seri 220 ohm
constexpr uint8_t PIN_BUZZER     = 25;  // buzzer aktif HIGH

constexpr uint8_t ALAMAT_INA219  = 0x40;
constexpr uint8_t ALAMAT_OLED    = 0x3C;
constexpr int     LEBAR_OLED     = 128;
constexpr int     TINGGI_OLED    = 64;

// ---------------- Parameter pengukuran ----------------
// Klaim arus batok yang bisa dipilih tombol: 1 A, 2 A, 3 A.
constexpr float   PILIHAN_KLAIM_MA[] = {1000.0f, 2000.0f, 3000.0f};
constexpr uint8_t JUMLAH_KLAIM =
    sizeof(PILIHAN_KLAIM_MA) / sizeof(PILIHAN_KLAIM_MA[0]);

constexpr float    ARUS_MIN_BEBAN_MA   = 80.0f;   // di bawah ini = belum ada beban
constexpr float    RASIO_LEMAH         = 0.5f;    // di bawah 50% klaim = lemah
constexpr float    TEGANGAN_MIN_SEHAT  = 4.75f;   // batas bawah USB 5V yang wajar
constexpr uint32_t INTERVAL_UKUR_MS    = 250;
constexpr uint32_t INTERVAL_LAYAR_MS   = 500;
constexpr uint32_t TAHAN_VONIS_MS      = 10000;   // vonis lemah sesudah 10 dtk stabil
constexpr uint32_t DEBOUNCE_MS         = 40;
constexpr uint32_t TEKAN_LAMA_MS       = 1200;    // tekan lama = reset puncak + mAh

Adafruit_INA219 ina219(ALAMAT_INA219);
Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);

enum class Status : uint8_t { BELUM_BEBAN, MENGISI, LEMAH, TEGANGAN_JATUH };

uint8_t  indeksKlaim   = 1;        // mulai dari klaim 2 A (paling umum)
float    arusPuncakMa  = 0.0f;
float    muatanMah     = 0.0f;
uint32_t mulaiLemahMs  = 0;        // 0 = tidak sedang dalam keadaan lemah
bool     sudahBunyi    = false;    // buzzer vonis hanya sekali per kejadian

// Rata-rata bergerak sederhana supaya angka layar tidak melompat.
float rataTegangan = 0.0f;
float rataArusMa   = 0.0f;
bool  rataSiap     = false;

float klaimMa() { return PILIHAN_KLAIM_MA[indeksKlaim]; }

const char *namaStatus(Status s) {
  switch (s) {
    case Status::BELUM_BEBAN:    return "BELUM ADA BEBAN";
    case Status::MENGISI:        return "MENGISI NORMAL";
    case Status::LEMAH:          return "DI BAWAH KLAIM!";
    case Status::TEGANGAN_JATUH: return "TEGANGAN JATUH!";
  }
  return "?";
}

Status tentukanStatus(float tegangan, float arusMa, uint32_t sekarang) {
  if (arusMa < ARUS_MIN_BEBAN_MA) {
    mulaiLemahMs = 0;
    sudahBunyi = false;
    return Status::BELUM_BEBAN;
  }
  if (tegangan < TEGANGAN_MIN_SEHAT) return Status::TEGANGAN_JATUH;

  if (arusMa < klaimMa() * RASIO_LEMAH) {
    // Beri waktu: arus awal colok dan negosiasi memang naik-turun.
    if (mulaiLemahMs == 0) mulaiLemahMs = sekarang;
    if (sekarang - mulaiLemahMs >= TAHAN_VONIS_MS) return Status::LEMAH;
    return Status::MENGISI;
  }
  mulaiLemahMs = 0;
  sudahBunyi = false;
  return Status::MENGISI;
}

void tampilkan(float tegangan, float arusMa, Status status) {
  const float dayaW = tegangan * arusMa / 1000.0f;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.printf("%.2fV %.2fA", tegangan, arusMa / 1000.0f);
  oled.setTextSize(1);
  oled.setCursor(0, 20);
  oled.printf("Daya  : %.1f W", dayaW);
  oled.setCursor(0, 30);
  oled.printf("Puncak: %.2f A  %.0f mAh", arusPuncakMa / 1000.0f, muatanMah);
  oled.setCursor(0, 40);
  oled.printf("Klaim : %.0f A (tombol ganti)", klaimMa() / 1000.0f);
  oled.setCursor(0, 54);
  oled.print(namaStatus(status));
  oled.display();
}

void bunyiVonis() {
  for (int i = 0; i < 2; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(120);
    digitalWrite(PIN_BUZZER, LOW);
    delay(120);
  }
}

// Tombol: tekan singkat ganti klaim 1/2/3 A, tekan lama reset puncak+mAh.
void periksaTombol() {
  static bool     keadaanTerakhir = HIGH;
  static uint32_t mulaiTekanMs = 0;
  static uint32_t ubahTerakhirMs = 0;
  static bool     tekanLamaSudah = false;

  const uint32_t sekarang = millis();
  const bool keadaan = digitalRead(PIN_TOMBOL);
  if (keadaan != keadaanTerakhir && sekarang - ubahTerakhirMs >= DEBOUNCE_MS) {
    ubahTerakhirMs = sekarang;
    keadaanTerakhir = keadaan;
    if (keadaan == LOW) {           // tombol ke GND, pakai pull-up internal
      mulaiTekanMs = sekarang;
      tekanLamaSudah = false;
    } else if (!tekanLamaSudah) {   // lepas sebelum lama = tekan singkat
      indeksKlaim = (indeksKlaim + 1) % JUMLAH_KLAIM;
      mulaiLemahMs = 0;
      sudahBunyi = false;
      Serial.printf("Klaim diganti: %.0f A\n", klaimMa() / 1000.0f);
    }
  }
  if (keadaan == LOW && !tekanLamaSudah &&
      sekarang - mulaiTekanMs >= TEKAN_LAMA_MS) {
    tekanLamaSudah = true;
    arusPuncakMa = 0.0f;
    muatanMah = 0.0f;
    Serial.println("Puncak dan mAh direset");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(PIN_SDA, PIN_SCL);

  if (!oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan di 0x3C");
    while (true) delay(1000);
  }
  if (!ina219.begin()) {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println("INA219 tidak");
    oled.println("ditemukan di 0x40");
    oled.display();
    Serial.println("INA219 tidak ditemukan di 0x40");
    while (true) delay(1000);
  }
  // Kalibrasi 32V/2A: cocok untuk USB 5V sampai 2A dengan shunt 0,1 ohm
  // bawaan modul. Untuk klaim 3A angka puncak tetap terbaca sebagai
  // perbandingan, tetapi ketelitian terbaik di rentang 2A.
  ina219.setCalibration_32V_2A();

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("Tester Charger HP");
  oled.println("Colok charger -> alat");
  oled.println("-> HP. Uji baterai");
  oled.println("di bawah 70%.");
  oled.display();
  delay(1500);
}

void loop() {
  static uint32_t ukurTerakhirMs = 0;
  static uint32_t layarTerakhirMs = 0;
  const uint32_t sekarang = millis();

  periksaTombol();

  if (sekarang - ukurTerakhirMs >= INTERVAL_UKUR_MS) {
    const uint32_t selangMs = sekarang - ukurTerakhirMs;
    ukurTerakhirMs = sekarang;

    const float tegangan = ina219.getBusVoltage_V();
    float arusMa = ina219.getCurrent_mA();
    if (arusMa < 0.0f) arusMa = 0.0f;  // arah terbalik = bukan beban

    if (!rataSiap) {
      rataTegangan = tegangan;
      rataArusMa = arusMa;
      rataSiap = true;
    } else {
      rataTegangan += (tegangan - rataTegangan) * 0.35f;
      rataArusMa += (arusMa - rataArusMa) * 0.35f;
    }

    if (rataArusMa > arusPuncakMa) arusPuncakMa = rataArusMa;
    muatanMah += rataArusMa * (selangMs / 3600000.0f);  // mA * jam

    const Status status = tentukanStatus(rataTegangan, rataArusMa, sekarang);
    digitalWrite(PIN_LED_HIJAU, status == Status::MENGISI ? HIGH : LOW);
    digitalWrite(PIN_LED_MERAH,
                 (status == Status::LEMAH || status == Status::TEGANGAN_JATUH)
                     ? HIGH : LOW);
    if ((status == Status::LEMAH || status == Status::TEGANGAN_JATUH) &&
        !sudahBunyi) {
      sudahBunyi = true;
      bunyiVonis();
    }

    if (sekarang - layarTerakhirMs >= INTERVAL_LAYAR_MS) {
      layarTerakhirMs = sekarang;
      tampilkan(rataTegangan, rataArusMa, status);
      Serial.printf("%.2f V  %.0f mA  %.1f W  puncak %.0f mA  %s\n",
                    rataTegangan, rataArusMa,
                    rataTegangan * rataArusMa / 1000.0f, arusPuncakMa,
                    namaStatus(status));
    }
  }
}
