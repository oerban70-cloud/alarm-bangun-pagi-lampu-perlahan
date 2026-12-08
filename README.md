# Alarm Bangun Pagi — Lampu Perlahan + Buzzer (ESP32 + RTC DS3231)

Susah bangun pagi, padahal alarm sudah bunyi tiga kali? Alat kecil ini
menyalakan lampu kamarmu perlahan, seperti matahari terbit, 15 menit
sebelum waktu bangun — lalu buzzer berbunyi saat waktunya tiba. Kamu
bangun dengan cahaya yang menenangkan, bukan dengan bunyi yang mengagetkan.

Jam RTC DS3231 menjaga waktu tetap akurat (baterai CR2032, jam tetap
jalan walau listrik mati). ESP32 menaikkan cahaya lampu sedikit demi
sedikit dengan PWM lewat MOSFET, dan tombol snooze memberi jeda 5 menit
kalau kamu masih ingin tidur sebentar.

Video penjelasan (60 detik):
https://youtube.com/shorts/dJO4aKpR8Lk

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| RTC DS3231 | Jam akurat + baterai CR2032 |
| MOSFET IRFZ44N | Saklar lampu 12V (PWM) |
| Lampu LED strip 12V | Cahaya bangun pagi |
| Buzzer aktif 5V | Bunyi alarm |
| Transistor 2N2222 | Driver buzzer |
| Tombol push button | Snooze 5 menit |
| Resistor 220 Ω | Seri gate MOSFET |
| Resistor 1k Ω | Seri basis transistor |
| Resistor 10k Ω | Pull-down gate MOSFET |
| Adaptor 12V 2A | Catu lampu LED |

## Wiring

| Dari | Ke |
|---|---|
| RTC SDA | ESP32 GPIO21 |
| RTC SCL | ESP32 GPIO22 |
| RTC VCC | ESP32 3V3 |
| MOSFET Gate | ESP32 GPIO25 (seri resistor 220 Ω) |
| MOSFET Gate | Resistor 10k Ω ke GND (pull-down) |
| MOSFET Drain | Kaki (-) lampu LED strip 12V |
| MOSFET Source | GND |
| Lampu LED (+) | Adaptor 12V |
| Buzzer (+) | ESP32 VIN 5V |
| Buzzer (-) | Kolektor 2N2222 |
| 2N2222 Basis | ESP32 GPIO26 (seri resistor 1k Ω) |
| 2N2222 Emitor | GND |
| Tombol snooze | ESP32 GPIO14 → GND (INPUT_PULLUP, aktif LOW) |
| Semua GND | Digabung (GND adaptor 12V + GND ESP32) |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. RTC DS3231 membaca waktu setiap 200 ms. Alarm default pukul 05:30
   (ubah `ALARM_JAM` / `ALARM_MENIT` di awal sketch).
2. 15 menit sebelum alarm (`FADE_MENIT`), ESP32 mulai menaikkan PWM
   gate MOSFET dari 0 sampai 255 — cahaya lampu naik pelan seperti
   matahari terbit.
3. Saat waktu alarm tiba, lampu sudah terang penuh dan buzzer aktif
   berbunyi (lewat transistor 2N2222).
4. Tekan tombol snooze → buzzer berhenti, bunyi lagi 5 menit kemudian.
   Tanpa ditekan, buzzer berhenti sendiri setelah 2 menit.
5. Lampu tetap terang penuh sampai 30 menit setelah alarm, lalu mati
   sendiri. Besok pagi siklus berulang otomatis.
6. Kalau RTC kehilangan daya (baterai habis / pertama kali dipakai),
   jam diisi dari waktu compile sketch — ganti baterai CR2032 supaya
   jam tidak hilang saat listrik mati.

## Konfigurasi (di awal sketch)

- `ALARM_JAM` (5) / `ALARM_MENIT` (30) — waktu alarm.
- `FADE_MENIT` (15) — lampu mulai menyala sekian menit sebelum alarm.
- `SNOOZE_MENIT` (5) — jeda snooze setelah tombol ditekan.
- `BUZZER_MAKS_DETIK` (120) — buzzer berhenti sendiri setelah sekian detik.
- `LAMPU_TETAP_MENIT` (30) — lampu tetap terang penuh sekian menit
  setelah alarm.
- `PIN_GATE_MOSFET` (25) / `PIN_BUZZER_BASE` (26) /
  `PIN_TOMBOL_SNOOZE` (14) — pin ESP32.

## Library yang dibutuhkan

| Library | Versi | Keterangan |
|---|---|---|
| RTClib | 2.1.4 | RTC DS3231 |

## Compile terverifikasi

- Sketch: 328.643 byte (25% flash), RAM 24.916 byte (7%)
- ESP32 core 4.0.0, arduino-cli 1.6.0, COMPILE_RC=0
- Tanggal verifikasi: 8 Desember 2026

## Peringatan

Lampu LED strip 12V WAJIB dicatu dari adaptor 12V sendiri — JANGAN dari
pin 5V ESP32. GND adaptor 12V harus digabung dengan GND ESP32 supaya
MOSFET bisa bekerja.
