# Tester Arus Charger HP — ESP32 + INA219 + OLED

Charger HP lambat padahal batoknya ngaku 2 ampere? Alat ini dipasang
di tengah, antara charger yang diuji dan HP, lalu mengukur tegangan,
arus, dan daya yang benar-benar lewat. Tombol memilih klaim batok
(1/2/3 ampere); bila arus di bawah separuh klaim selama 10 detik,
LED merah dan buzzer menyala.

Video YouTube (Short): https://youtube.com/shorts/-BbPR2E6K-8
Video YouTube (tutorial lengkap): https://www.youtube.com/watch?v=IyrfkdvtW34
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. Colok charger yang diuji ke USB masuk, kabel HP ke USB keluar.
2. Jalur VBUS melewati shunt 0,1 ohm modul INA219; ESP32 membaca
   tegangan dan arus lewat I2C, OLED menampilkan V, A, W, arus
   puncak, dan mAh terkirim.
3. Jalur D+ dan D- diteruskan lurus supaya HP dan charger tetap
   bisa negosiasi mode pengisian.
4. Uji saat baterai HP di bawah 70%. Ganti satu variabel tiap
   pengujian (charger ATAU kabel) supaya biang lambatnya ketahuan.

## Wiring

| Bagian | Pin | Tujuan |
|---|---|---|
| USB masuk | VBUS | INA219 VIN+ |
| INA219 | VIN- | USB keluar VBUS (ke HP) |
| USB masuk | D- / D+ | USB keluar D- / D+ (terus lurus) |
| INA219 | VCC / GND | 3V3 / GND ESP32 |
| INA219 | SDA / SCL | GPIO21 / GPIO22 |
| OLED SSD1306 | VCC / GND / SDA / SCL | 3V3 / GND / GPIO21 / GPIO22 |
| Tombol klaim | kaki 1 / kaki 2 | GPIO33 / GND (pull-up internal) |
| LED hijau | anoda seri 220 ohm / katoda | GPIO26 / GND |
| LED merah | anoda seri 220 ohm / katoda | GPIO27 / GND |
| Buzzer aktif HIGH | + / - | GPIO25 / GND |
| Daya ESP32 | VIN / GND | 5V sumber terpisah / GND gabungan |

ESP32 diberi daya dari sumber terpisah supaya konsumsinya tidak ikut
terukur sebagai arus ke HP. GND tetap digabung.

## Batas jujur

- Hanya untuk charger USB 5 volt, arus maksimum 3 ampere.
  JANGAN untuk fast charging 9/12/20 volt (USB PD / Quick Charge).
- Arus kecil belum tentu charger palsu: baterai hampir penuh, HP
  panas, atau kabel jelek juga membatasi arus.
- Belum dites fisik; yang terverifikasi adalah compile sketch dan
  skema (cek + recheck). Compile: sketch 332.677 byte (25% flash),
  RAM global 24.848 byte (7%), ESP32 core 4.0.0.
- Library yang dipakai ada di folder `libraries/` (Adafruit INA219,
  Adafruit SSD1306, Adafruit GFX, Adafruit BusIO).

## Lisensi

MIT — lihat LICENSE.
