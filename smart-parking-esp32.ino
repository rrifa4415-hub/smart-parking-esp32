#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// =========================================================================
// 1. PENGATURAN WIFI (GANTI DENGAN HOTSPOT HP / WIFI ANDA)
// =========================================================================
const char* ssid     = "Rifa";
const char* password = "123123123";

WebServer server(80);

// =========================================================================
// 2. DEFINISI PIN (SESUAI RANGKAIAN + BUZZER)
// =========================================================================
#define PIN_SERVO       13   // Kabel Oranye Servo SG90 (Merah=5V, Cokelat=GND)
#define PIN_LED_MERAH   14   // Pin R (Merah) - Dinonaktifkan (Rusak)
#define PIN_LED_KUNING  27   // Pin Y (Kuning) - Menggantikan Merah (Standby/Tutup)
#define PIN_LED_HIJAU   33   // Pin G (Hijau) - Nyala saat Palang Terbuka
#define PIN_BUZZER      32   // Pin (+) / Signal Buzzer
#define PIN_SDA         25   // Pin SDA LCD 16x2 I2C
#define PIN_SCL         26   // Pin SCL LCD 16x2 I2C
#define PIN_IR_MASUK    34   // Pin OUT Sensor IR 1 (Pintu Masuk - 3.3V)
#define PIN_IR_KELUAR   35   // Pin OUT Sensor IR 2 (Pintu Keluar - 3.3V)

// =========================================================================
// 3. PENGATURAN KAPASITAS PARKIR & SUDUT PALANG
// =========================================================================
const int KAPASITAS_MAKSIMAL = 4;
int slotTersedia = KAPASITAS_MAKSIMAL;

const int SUDUT_TUTUP = 90;         // Posisi palang tertutup di bawah
const int SUDUT_BUKA  = 0;          // Posisi palang terbuka ke atas

// Status alur kendaraan:
// 0 = Standby (Palang tertutup, lampu kuning menyala)
// 1 = Kendaraan sedang proses masuk (Palang terbuka, lampu hijau, menunggu lewat IR 2)
// 2 = Kendaraan sedang proses keluar (Palang terbuka, lampu hijau, menunggu lewat IR 1)
int faseGerbang = 0;
String statusPalang = "TERTUTUP";

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo palangServo;

// Prototipe fungsi agar kompatibel dengan PlatformIO / compiler C++ standar
void bukaPalangHijau();
void tutupPalangKuning();
void tampilkanStatus();

// =========================================================================
// 4. FUNGSI SUARA BUZZER
// =========================================================================
void bunyiBip(int jumlah, int durasiMs) {
  for (int i = 0; i < jumlah; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(durasiMs);
    digitalWrite(PIN_BUZZER, LOW);
    if (i < jumlah - 1) {
      delay(durasiMs);
    }
  }
}

// =========================================================================
// 5. TAMPILAN WEBSITE (HTML + CSS + AUTO-REFRESH)
// =========================================================================
String halamanWeb() {
  String statusTeks = (slotTersedia > 0) ? "TERSEDIA" : "PENUH";
  String warnaBadge = (slotTersedia > 0) ? "#16a34a" : "#dc2626";
  int slotTerisi    = KAPASITAS_MAKSIMAL - slotTersedia;

  String html = "<!DOCTYPE html><html lang='id'><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<meta http-equiv='refresh' content='2'>";
  html += "<title>Smart Parking System</title>";
  html += "<style>";
  html += "body{font-family:'Segoe UI',Arial,sans-serif;background:#0f172a;color:#f8fafc;margin:0;padding:20px;display:flex;justify-content:center;}";
  html += ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:420px;width:100%;box-shadow:0 10px 25px rgba(0,0,0,0.4);text-align:center;}";
  html += "h1{font-size:22px;margin:0 0 6px;color:#38bdf8;}";
  html += "p.sub{font-size:13px;color:#94a3b8;margin:0 0 20px;}";
  html += ".badge{display:inline-block;padding:8px 20px;border-radius:999px;font-weight:bold;font-size:15px;background:" + warnaBadge + ";margin-bottom:20px;}";
  html += ".grid{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin-bottom:20px;}";
  html += ".box{background:#0f172a;padding:16px;border-radius:12px;border:1px solid #334155;}";
  html += ".num{font-size:32px;font-weight:bold;color:#f8fafc;}";
  html += ".lbl{font-size:12px;color:#94a3b8;margin-top:4px;}";
  html += ".info{background:#0f172a;padding:12px;border-radius:10px;font-size:14px;margin-bottom:20px;border:1px solid #334155;}";
  html += ".btn-group{display:flex;gap:10px;}";
  html += "a.btn{flex:1;padding:12px;border-radius:10px;text-decoration:none;font-weight:bold;font-size:14px;color:white;}";
  html += ".btn-open{background:#0284c7;} .btn-reset{background:#475569;}";
  html += "</style></head><body>";

  html += "<div class='card'>";
  html += "<h1>SISTEM PARKIR PINTAR</h1>";
  html += "<p class='sub'>Monitoring Real-Time & Kontrol Gerbang</p>";
  html += "<div class='badge'>STATUS: " + statusTeks + "</div>";

  html += "<div class='grid'>";
  html += "<div class='box'><div class='num'>" + String(slotTersedia) + "</div><div class='lbl'>SLOT TERSEDIA</div></div>";
  html += "<div class='box'><div class='num'>" + String(slotTerisi) + " / " + String(KAPASITAS_MAKSIMAL) + "</div><div class='lbl'>SLOT TERISI</div></div>";
  html += "</div>";

  html += "<div class='info'>Kondisi Palang Gerbang: <b>" + statusPalang + "</b></div>";

  html += "<div class='btn-group'>";
  html += "<a href='/buka' class='btn btn-open'>Buka Palang Manual</a>";
  html += "<a href='/reset' class='btn btn-reset'>Reset Slot</a>";
  html += "</div>";

  html += "</div></body></html>";
  return html;
}

// =========================================================================
// 6. ENDPOINT / RUTE URL WEBSITE
// =========================================================================
void handleRoot() {
  server.send(200, "text/html", halamanWeb());
}

void handleBukaManual() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("AKSES MANUAL WEB");
  lcd.setCursor(0, 1);
  lcd.print("SILAKAN LEWAT");

  bunyiBip(1, 100);
  bukaPalangHijau();
  delay(4000);
  tutupPalangKuning();
  faseGerbang = 0;
  tampilkanStatus();

  server.sendHeader("Location", "/");
  server.send(303);
}

void handleResetSlot() {
  slotTersedia = KAPASITAS_MAKSIMAL;
  faseGerbang = 0;
  bunyiBip(2, 80);
  tutupPalangKuning();
  tampilkanStatus();

  server.sendHeader("Location", "/");
  server.send(303);
}

// =========================================================================
// 7. SETUP
// =========================================================================
void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);

  pinMode(PIN_IR_MASUK, INPUT);
  pinMode(PIN_IR_KELUAR, INPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_KUNING, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED_MERAH, LOW); // Lampu merah dinonaktifkan

  palangServo.setPeriodHertz(50);
  palangServo.attach(PIN_SERVO, 500, 2400);
  
  // Kondisi awal: palang tertutup & lampu kuning menyala
  tutupPalangKuning();

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("MENGHUBUNGKAN");
  lcd.setCursor(0, 1);
  lcd.print("KE WIFI...");

  WiFi.begin(ssid, password);
  int percobaan = 0;
  while (WiFi.status() != WL_CONNECTED && percobaan < 30) {
    delay(500);
    percobaan++;
  }

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(WiFi.localIP());
    lcd.setCursor(0, 0);
    lcd.print("IP WEB SERVER:");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP());
    bunyiBip(2, 80);
    delay(3500);
  } else {
    lcd.setCursor(0, 0);
    lcd.print("WIFI OFFLINE");
    lcd.setCursor(0, 1);
    lcd.print("MODE LOKAL AKTIF");
    bunyiBip(1, 300);
    delay(1500);
  }

  server.on("/", handleRoot);
  server.on("/buka", handleBukaManual);
  server.on("/reset", handleResetSlot);
  server.begin();

  tampilkanStatus();
}

// =========================================================================
// 8. LOOP UTAMA (ALUR 2 SENSOR: BUKA DI IR 1, TUTUP SETELAH LEWAT IR 2)
// =========================================================================
void loop() {
  server.handleClient();

  int statusIR1 = digitalRead(PIN_IR_MASUK);
  int statusIR2 = digitalRead(PIN_IR_KELUAR);

  // -------------------- FASE 0: STANDBY (PALANG TERTUTUP, KUNING NYALA) --------------------
  if (faseGerbang == 0) {
    // Jika ada kendaraan terdeteksi di IR 1 (Masuk)
    if (statusIR1 == LOW) {
      if (slotTersedia > 0) {
        faseGerbang = 1; // Masuk ke mode menunggu kendaraan melewati IR 2
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SILAKAN MASUK");
        lcd.setCursor(0, 1);
        lcd.print("LAMPU HIJAU");

        bunyiBip(1, 100);
        bukaPalangHijau();
      } else {
        // Parkir penuh -> tetap tertutup dan lampu kuning berkedip peringatan
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("MAAF PARKIR");
        lcd.setCursor(0, 1);
        lcd.print("SUDAH PENUH!");

        for (int i = 0; i < 3; i++) {
          digitalWrite(PIN_LED_KUNING, LOW);
          digitalWrite(PIN_BUZZER, HIGH);
          delay(200);
          digitalWrite(PIN_LED_KUNING, HIGH);
          digitalWrite(PIN_BUZZER, LOW);
          delay(200);
        }
        tampilkanStatus();
      }
    }
    // Jika ada kendaraan dari dalam yang ingin keluar lewat IR 2 terlebih dahulu
    else if (statusIR2 == LOW) {
      if (slotTersedia < KAPASITAS_MAKSIMAL) {
        faseGerbang = 2; // Masuk ke mode keluar menunggu kendaraan melewati IR 1
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("TERIMA KASIH");
        lcd.setCursor(0, 1);
        lcd.print("SILAKAN KELUAR");

        bunyiBip(2, 80);
        bukaPalangHijau();
      }
    }
  }

  // -------------------- FASE 1: KENDARAAN MASUK, MENUNGGU LEWAT IR 2 --------------------
  else if (faseGerbang == 1) {
    // Tunggu sampai kendaraan menyentuh sensor IR kedua (IR 2)
    if (statusIR2 == LOW) {
      // Tunggu sampai seluruh bodi kendaraan selesai melewati IR 2
      while (digitalRead(PIN_IR_KELUAR) == LOW) {
        server.handleClient();
        delay(20);
      }
      delay(500); // Jeda aman setelah bodi kendaraan lewat IR 2

      tutupPalangKuning();
      slotTersedia--;
      faseGerbang = 0; // Kembali ke mode standby
      tampilkanStatus();
    }
  }

  // -------------------- FASE 2: KENDARAAN KELUAR, MENUNGGU LEWAT IR 1 --------------------
  else if (faseGerbang == 2) {
    // Tunggu sampai kendaraan menyentuh sensor IR pertama (IR 1)
    if (statusIR1 == LOW) {
      // Tunggu sampai seluruh bodi kendaraan selesai melewati IR 1
      while (digitalRead(PIN_IR_MASUK) == LOW) {
        server.handleClient();
        delay(20);
      }
      delay(500); // Jeda aman setelah bodi kendaraan lewat IR 1

      tutupPalangKuning();
      slotTersedia++;
      faseGerbang = 0; // Kembali ke mode standby
      tampilkanStatus();
    }
  }
}

// =========================================================================
// 9. FUNGSI KONTROL PALANG & LAMPU (HIJAU SAAT BUKA, KUNING SAAT TUTUP)
// =========================================================================
void bukaPalangHijau() {
  statusPalang = "TERBUKA";
  digitalWrite(PIN_LED_MERAH, LOW);
  digitalWrite(PIN_LED_KUNING, LOW);
  digitalWrite(PIN_LED_HIJAU, HIGH); // Hanya lampu hijau menyala

  palangServo.write(SUDUT_BUKA);
  delay(300);
}

void tutupPalangKuning() {
  statusPalang = "TERTUTUP";
  digitalWrite(PIN_LED_MERAH, LOW);
  digitalWrite(PIN_LED_HIJAU, LOW);
  digitalWrite(PIN_LED_KUNING, HIGH); // Hanya lampu kuning menyala

  palangServo.write(SUDUT_TUTUP);
  delay(300);
}

void tampilkanStatus() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SISA SLOT: ");
  lcd.print(slotTersedia);
  lcd.print("/");
  lcd.print(KAPASITAS_MAKSIMAL);

  lcd.setCursor(0, 1);
  if (slotTersedia > 0) {
    lcd.print("STATUS: TERSEDIA");
  } else {
    lcd.print("STATUS: PENUH");
  }
}
