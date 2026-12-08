#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "DHT.h"
#include <LittleFS.h> // Library sakti untuk akses memori internal ESP8266

// ==========================================
// 1. KONFIGURASI HARDWARE
// ==========================================
#define DHTPIN D4          
#define DHTTYPE DHT22      
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2); 

// ==========================================
// 2. KONFIGURASI JARINGAN & SERVER
// ==========================================
const char* ssid       = "YOUR_WIFI_SSID";        
const char* password   = "YOUR_WIFI_PASSWORD";    
const char* serverIP   = "YOUR_SERVER_IP";     // IP Mac lu
const char* folderPath = "/";               

unsigned long previousMillis = 0;
const long interval = 30000; // Kirim tiap 1 menit

void setup() {
  Serial.begin(115200);
  dht.begin();
  Wire.begin(D2, D1); 
  lcd.init();
  lcd.backlight();
  
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");

  // ==========================================
  // PERBAIKAN: AUTO-FORMAT JIKA MEMORI BELUM SIAP
  // ==========================================
  Serial.println("\n[FS] Mencoba mengaktifkan Memori Internal...");
  if(!LittleFS.begin()){
    Serial.println("[FS] Gagal membaca memori! Mencoba MEMFORMAT memori internal (proses ini butuh waktu beberapa detik)...");
    
    // Melakukan format otomatis jika pertama kali pakai
    LittleFS.format(); 
    
    if(LittleFS.begin()){
      Serial.println("[FS] Format Berhasil! Memori Internal Aktif.");
    } else {
      Serial.println("[FS] Gagal total mengaktifkan memori internal, tapi WiFi tetep dijalankan.");
    }
  } else {
    Serial.println("[FS] Memori Internal Aktif & Siap.");
  }

  // ==========================================
  // SEKARANG WI-FI DIJAMIN TETEP BERJALAN
  // ==========================================
  WiFi.begin(ssid, password);
  Serial.print("Connecting to Wi-Fi");
  int counter = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    lcd.setCursor(counter % 16, 1);
    lcd.print(".");
    counter++;
  }
  
  Serial.println("\nConnected to Wi-Fi!");
  lcd.clear();
  lcd.print("WiFi Connected!");
  delay(2000);
  lcd.clear();
}


bool kirimKeServer(float s, float k, int a) {
  WiFiClient client; // Pakai client biasa, BUKAN WiFiClientSecure
  HTTPClient http;
  
  // Ganti IP_MAC_LU dengan angka dari langkah 1 tadi
  String serverPath = "http://YOUR_SERVER_IP:8000/kirim-data.php?suhu=" + String(s) + "&kelembapan=" + String(k) + "&nilai_adc=" + String(a);
  
  http.begin(client, serverPath);
  
  // Header bypass Ngrok udah gak perlu lagi, hapus aja
  
  int httpResponseCode = http.GET();
  
  Serial.print("[HTTP] Respon dari Server Lokal: ");
  Serial.println(httpResponseCode);
  
  http.end();
  
  return (httpResponseCode == 200); 
}

// FUNGSI MENGURAS DATA KETIKA SERVER ONLINE KEMBALI
void kurasDataOffline() {
  if (LittleFS.exists("/buffer.txt")) {
    File file = LittleFS.open("/buffer.txt", "r");
    if (!file) return;

    Serial.println("\n[BUFFER] Menemukan data offline! Mencoba mengirim ke TablePlus...");
    String baris;
    String sisaData = "";
    bool semuaSukses = true;

    while (file.available()) {
      baris = file.readStringUntil('\n');
      baris.trim();
      if (baris.length() == 0) continue;

      // Memecah kembali data suhu, kelembapan, adc dari file teks
      int koma1 = baris.indexOf(',');
      int koma2 = baris.indexOf(',', koma1 + 1);
      
      if (koma1 != -1 && koma2 != -1) {
        float s = baris.substring(0, koma1).toFloat();
        float k = baris.substring(koma1 + 1, koma2).toFloat();
        int a = baris.substring(koma2 + 1).toInt();

        // Coba kirim data offline ini ke Mac
        if (kirimKeServer(s, k, a)) {
          Serial.println("[BUFFER] Data tertunda sukses terkirim: " + baris);
          delay(200); // Jeda aman antar request
        } else {
          // Jika gagal lagi (misal Wi-Fi putus mendadak), antrekan kembali
          sisaData += baris + "\n";
          semuaSukses = false;
        }
      }
    }
    file.close();

    // Hapus file antrean lama
    LittleFS.remove("/buffer.txt");

    // Jika ada data yang gagal terkirim, tulis ulang ke memori biar gak hilang
    if (!semuaSukses && sisaData.length() > 0) {
      File writeFile = LittleFS.open("/buffer.txt", "w");
      if (writeFile) {
        writeFile.print(sisaData);
        writeFile.close();
      }
    }
  }
}

void loop() {
  float suhu = dht.readTemperature();
  float kelembapan = dht.readHumidity();
  int nilai_adc = analogRead(A0);
  
  // Tampilan LCD Realtime (Tetap hidup walau laptop mati)
  if (!isnan(suhu) && !isnan(kelembapan)) {
    lcd.setCursor(0, 0);
    lcd.print("Temp: " + String(suhu, 1) + " C   ");
    lcd.setCursor(0, 1);
    lcd.print("Humi: " + String(kelembapan, 1) + " %   ");
  } else {
    lcd.setCursor(0, 0);
    lcd.print("Sensor Error!   ");
  }

  // Cek interval pengiriman data
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    
    if (WiFi.status() == WL_CONNECTED && !isnan(suhu) && !isnan(kelembapan)) {
      
      // LOGIKA: Coba kirim data saat ini secara realtime
      bool sukses = kirimKeServer(suhu, kelembapan, nilai_adc);
      
      if (sukses) {
        Serial.println("[HTTP] Server Online. Data Realtime Sukses Dikirim!");
        // Kalau sukses, langsung kuras data offline (jika kemarin ada yang menumpuk)
        kurasDataOffline();
      } else {
        // JIKA GAGAL (LAPTOP MATI / SERVER DISCONNECT)
        Serial.println("[SERVER DOWN] Mac offline. Mengamankan data ke memori internal...");
        
        // Simpan baris data ke dalam file teks internal
        File file = LittleFS.open("/buffer.txt", "a"); // 'a' = append (nambah baris baru di bawah)
        if (file) {
          file.println(String(suhu) + "," + String(kelembapan) + "," + String(nilai_adc));
          file.close();
          Serial.println("[BUFFER] Data berhasil diamankan secara offline.");
        } else {
          Serial.println("[BUFFER] Gagal membuka file memori internal!");
        }
      }
    }
  }
}