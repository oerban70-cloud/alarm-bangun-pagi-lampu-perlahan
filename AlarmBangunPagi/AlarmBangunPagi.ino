// Alarm Bangun Pagi — Lampu Perlahan + Buzzer (ESP32 + RTC DS3231)
//
// Cara kerja:
//  - RTC DS3231 menjaga jam tetap akurat (baterai CR2032, jam tetap jalan
//    walau listrik mati). Alarm default pukul 05:30, ubah di ALARM_JAM /
//    ALARM_MENIT di bawah.
//  - 15 menit sebelum alarm, lampu LED 12V mulai menyala pelan (fade-in
//    PWM lewat MOSFET IRFZ44N), seperti matahari terbit. Cahaya naik
//    sedikit demi sedikit sampai terang penuh tepat saat waktu alarm.
//  - Saat waktu alarm tiba, buzzer aktif berbunyi (lewat transistor
//    2N2222). Tekan tombol snooze = buzzer berhenti, bunyi lagi 5 menit
//    kemudian. Tanpa ditekan, buzzer berhenti sendiri setelah 2 menit.
//  - Lampu tetap terang penuh sampai 30 menit setelah alarm, lalu mati
//    sendiri. Besok pagi siklus berulang otomatis.
//
// Wiring:
//  - RTC DS3231 : SDA -> GPIO21, SCL -> GPIO22, VCC -> 3V3, GND -> GND
//  - MOSFET IRFZ44N : Gate -> GPIO25 (lewat resistor 220 ohm),
//    Gate -> resistor 10k -> GND (pull-down), Drain -> kaki (-) lampu,
//    Source -> GND
//  - Lampu LED strip 12V : (+) -> adaptor 12V, (-) -> Drain MOSFET.
//    GND adaptor 12V WAJIB digabung dengan GND ESP32.
//  - Buzzer aktif 5V : (+) -> VIN 5V, (-) -> Kolektor 2N2222
//  - Transistor 2N2222 : Basis -> GPIO26 (lewat resistor 1k),
//    Emitor -> GND, Kolektor -> kaki (-) buzzer
//  - Tombol snooze : GPIO14 -> GND (INPUT_PULLUP, aktif LOW)
//
// Library yang dibutuhkan (semua tersedia di Library Manager):
//  - RTClib 2.1.4
// Compile: arduino-cli compile --fqbn esp32:esp32:esp32 AlarmBangunPagi

#include <Wire.h>
#include <RTClib.h>

// ---------- KONFIGURASI ----------
#define ALARM_JAM 5            // jam alarm (0..23)
#define ALARM_MENIT 30         // menit alarm (0..59)
#define FADE_MENIT 15          // lampu mulai menyala sekian menit sebelum alarm
#define SNOOZE_MENIT 5         // jeda snooze setelah tombol ditekan
#define BUZZER_MAKS_DETIK 120  // buzzer berhenti sendiri setelah sekian detik
#define LAMPU_TETAP_MENIT 30   // lampu tetap terang penuh sekian menit setelah alarm

#define PIN_GATE_MOSFET 25     // PWM ke gate MOSFET IRFZ44N
#define PIN_BUZZER_BASE 26     // basis transistor 2N2222 (buzzer aktif)
#define PIN_TOMBOL_SNOOZE 14   // tombol snooze, aktif LOW (INPUT_PULLUP)

#define PWM_FREKUENSI_HZ 5000  // frekuensi PWM lampu
#define PWM_RESOLUSI_BIT 8     // 0..255
#define PWM_MAKS 255
#define DEBOUNCE_MS 50         // debounce tombol snooze
#define CEK_INTERVAL_MS 200    // cek waktu tiap 200 ms

// ---------- STATE ----------
RTC_DS3231 rtc;

const int menitAlarm = ALARM_JAM * 60 + ALARM_MENIT;  // alarm dalam menit sejak 00:00
int menitBunyiBerikutnya = menitAlarm;                // jadwal bunyi buzzer berikutnya
bool adaJadwalBunyi = true;                           // false bila buzzer sudah auto-stop
bool buzzerBerbunyi = false;                          // buzzer sedang bunyi
unsigned long buzzerMulaiMs = 0;                      // awal bunyi buzzer saat ini
unsigned long cekTerakhirMs = 0;                      // jadwal cek waktu terakhir
int tombolSebelumnya = HIGH;                          // status tombol di cek sebelumnya
unsigned long tombolBerubahMs = 0;                    // waktu perubahan tombol terakhir

// Selisih menit modular (0..1439) — aman melewati tengah malam.
int selisihMenit(int sekarang, int target) {
  return (sekarang - target + 1440) % 1440;
}

void aturLampu(int kecerahan) {
  ledcWrite(PIN_GATE_MOSFET, constrain(kecerahan, 0, PWM_MAKS));
}

void buzzerNyala() {
  digitalWrite(PIN_BUZZER_BASE, HIGH);
  buzzerBerbunyi = true;
  buzzerMulaiMs = millis();
}

void buzzerMati() {
  digitalWrite(PIN_BUZZER_BASE, LOW);
  buzzerBerbunyi = false;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER_BASE, OUTPUT);
  digitalWrite(PIN_BUZZER_BASE, LOW);
  pinMode(PIN_TOMBOL_SNOOZE, INPUT_PULLUP);
  ledcAttach(PIN_GATE_MOSFET, PWM_FREKUENSI_HZ, PWM_RESOLUSI_BIT);
  aturLampu(0);

  if (!rtc.begin()) {
    Serial.println("RTC DS3231 tidak ketemu! Periksa wiring SDA/SCL.");
    while (true) {
      delay(1000);
    }
  }
  if (rtc.lostPower()) {
    // RTC kehilangan daya (baterai habis / pertama kali): isi jam dari
    // waktu compile sketch ini, lalu ganti baterai CR2032.
    Serial.println("RTC kehilangan daya, isi jam dari waktu compile.");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  DateTime sekarang = rtc.now();
  Serial.print("Alarm aktif pukul ");
  Serial.print(ALARM_JAM);
  Serial.print(":");
  Serial.println(ALARM_MENIT);
  Serial.print("Jam RTC sekarang: ");
  Serial.println(sekarang.timestamp());
}

void loop() {
  if (millis() - cekTerakhirMs < CEK_INTERVAL_MS) {
    return;
  }
  cekTerakhirMs = millis();

  DateTime sekarang = rtc.now();
  int menitSekarang = sekarang.hour() * 60 + sekarang.minute();
  int selisihAlarm = selisihMenit(menitSekarang, menitAlarm);
  int menitFadeMulai = (menitAlarm - FADE_MENIT + 1440) % 1440;
  int selisihFade = selisihMenit(menitSekarang, menitFadeMulai);

  // --- Fase FADE: 15 menit sebelum alarm, cahaya naik 0 -> 255 ---
  if (selisihFade < FADE_MENIT) {
    int detikFade = selisihFade * 60 + sekarang.second();
    int totalDetikFade = FADE_MENIT * 60;
    aturLampu(map(detikFade, 0, totalDetikFade, 0, PWM_MAKS));
    return;
  }

  // --- Fase ALARM: alarm sampai 30 menit sesudahnya, lampu terang penuh ---
  if (selisihAlarm < LAMPU_TETAP_MENIT) {
    aturLampu(PWM_MAKS);

    // Bunyikan buzzer saat jadwal bunyi tiba.
    int selisihBunyi = selisihMenit(menitSekarang, menitBunyiBerikutnya);
    if (adaJadwalBunyi && selisihBunyi < 2 && !buzzerBerbunyi) {
      buzzerNyala();
      Serial.println("Buzzer bunyi!");
    }
    // Buzzer berhenti sendiri setelah 2 menit tanpa ditekan.
    if (buzzerBerbunyi && millis() - buzzerMulaiMs >= (unsigned long)BUZZER_MAKS_DETIK * 1000UL) {
      buzzerMati();
      adaJadwalBunyi = false;
      Serial.println("Buzzer berhenti sendiri (2 menit).");
    }

    // Tombol snooze (tekan = falling edge, debounce 50 ms).
    int tombol = digitalRead(PIN_TOMBOL_SNOOZE);
    if (tombol != tombolSebelumnya) {
      tombolBerubahMs = millis();
      tombolSebelumnya = tombol;
    }
    if (tombol == LOW && millis() - tombolBerubahMs >= DEBOUNCE_MS && buzzerBerbunyi) {
      buzzerMati();
      menitBunyiBerikutnya = (menitSekarang + SNOOZE_MENIT) % 1440;
      Serial.print("Snooze! Buzzer bunyi lagi pukul ");
      Serial.print(menitBunyiBerikutnya / 60);
      Serial.print(":");
      Serial.println(menitBunyiBerikutnya % 60);
      // Tunggu sampai tombol dilepas supaya satu tekanan = satu snooze.
      while (digitalRead(PIN_TOMBOL_SNOOZE) == LOW) {
        delay(10);
      }
    }
    return;
  }

  // --- Di luar fase fade & alarm: lampu mati, buzzer mati, reset jadwal ---
  aturLampu(0);
  if (buzzerBerbunyi) {
    buzzerMati();
  }
  menitBunyiBerikutnya = menitAlarm;
  adaJadwalBunyi = true;
}
