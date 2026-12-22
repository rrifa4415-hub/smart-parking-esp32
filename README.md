# Sistem Parkir Pintar (ESP32)

Proyek gerbang parkir otomatis berbasis **ESP32** dengan 2 sensor IR, servo SG90, LCD 16x2 I2C, LED indikator, buzzer, dan halaman monitoring web real-time.

## Fitur

- **2 sensor IR** untuk alur masuk (IR 1 → IR 2) dan keluar (IR 2 → IR 1)
- Palang terbuka otomatis saat kendaraan terdeteksi, tutup setelah bodi kendaraan lewat sensor kedua
- Kapasitas parkir 4 slot, penghitung slot tersedia/terisi otomatis
- Peringatan visual (lampu kuning berkedip) + buzzer saat parkir penuh
- LCD 16x2 I2C menampilkan sisa slot, status, dan alamat IP
- Web server dengan auto-refresh setiap 2 detik:
  - `/` — monitoring status slot & palang
  - `/buka` — buka palang manual selama 4 detik
  - `/reset` — kembalikan jumlah slot ke kapasitas maksimal
- Mode lokal tetap berjalan meskipun WiFi gagal terhubung

## Rangkaian / Pinout

| Komponen | Pin ESP32 | Keterangan |
| --- | --- | --- |
| Servo SG90 (Oranye) | 13 | Merah = 5V, Cokelat = GND |
| LED Merah (R) | 14 | Dinonaktifkan (rusak) |
| LED Kuning (Y) | 27 | Standby / palang tertutup |
| LED Hijau (G) | 33 | Palang terbuka |
| Buzzer (+) | 32 | Signal |
| LCD SDA | 25 | Alamat I2C `0x27` |
| LCD SCL | 26 | Alamat I2C `0x27` |
| Sensor IR 1 (Masuk) | 34 | OUT, 3.3V, aktif LOW |
| Sensor IR 2 (Keluar) | 35 | OUT, 3.3V, aktif LOW |

## Library yang Dibutuhkan

Install melalui **Arduino IDE → Sketch → Include Library → Manage Libraries**:

- `ESP32Servo` (Kevin K.)
- `LiquidCrystal_I2C` (John Rickman) — atau library I2C LCD 16x2 yang kompatibel

Board: **ESP32 Dev Module** (ESP32 by Espressif Systems).

## Cara Upload

1. Ubah `ssid` dan `password` di `smart-parking-esp32.ino` sesuai WiFi / hotspot Anda.
2. Hubungkan ESP32 via USB, pilih board **ESP32 Dev Module** dan port COM yang sesuai.
3. Upload sketch.
4. Buka **Serial Monitor (115200)** atau lihat **LCD** untuk alamat IP, lalu akses `http://<alamat-IP>` dari perangkat yang terhubung di WiFi yang sama.

> **Catatan keamanan:** Kredensial WiFi saat ini ditanam langsung di kode dan repo ini bersifat public. Sebaiknya ganti password atau gunakan placeholder sebelum membagikan/mengunggah ulang kode ini.

## Alur Kerja

1. Standby: palang tertutup (90°), lampu kuning menyala.
2. Kendaraan muncul di IR 1 (dan slot tersedia): buzzer bip, lampu hijau, palang terbuka (0°).
3. Kendaraan melewati IR 2 → tunggu hingga sensor kembali HIGH + jeda 500 ms → palang tertutup, `slotTersedia--`.
4. Untuk keluar: kendaraan memicu IR 2 → palang terbuka → setelah melewati IR 1 → palang tertutup, `slotTersedia++`.
