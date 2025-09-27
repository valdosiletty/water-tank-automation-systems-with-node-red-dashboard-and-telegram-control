#include <ESP8266WiFi.h>
#include <PubSubClient.h>

// WiFi credentials
const char* ssid = "V'iPhone";
const char* password = "123456789";

// MQTT broker
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// MQTT topics
const char* topic_jarak = "sensor/jarak";
const char* topic_relay = "sensor/relay";
const char* topic_mode = "sensor/mode";
const char* topic_manual = "sensor/manual";

// Pin setup
const int trigPin = 5;   // D1
const int echoPin = 4;   // D2
const int relayPin = 14; // D5

// Variabel global
long duration;
int distance;
bool relayState = false;
String mode = "otomatis"; // default mode
unsigned long lastModeChange = 0;
const unsigned long debounceDelay = 1000; // 1 detik jeda

WiFiClient espClient;
PubSubClient client(espClient);

// Koneksi WiFi
void setup_wifi() {
  Serial.print("Menghubungkan ke WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nTerhubung ke WiFi");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

// Callback MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }

  Serial.print("Pesan diterima [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(msg);

  if (String(topic) == topic_mode) {
    if (millis() - lastModeChange > debounceDelay) {
      mode = msg;
      lastModeChange = millis();
      Serial.print("Mode diubah ke: ");
      Serial.println(mode);
      if (mode == "manual") {
        Serial.println("Mode MANUAL aktif. Pompa dikendalikan secara manual melalui tombol.");
      } else {
        Serial.println("Mode OTOMATIS aktif. Pompa akan dikontrol otomatis berdasarkan sensor.");
      }
    } else {
      Serial.println("Perubahan mode diabaikan karena debounce.");
    }
  }

  if (String(topic) == topic_manual && mode == "manual") {
    if (msg == "ON") {
      digitalWrite(relayPin, LOW); // Aktifkan pompa
      relayState = true;
      Serial.println("Tombol manual ON diterima.");
      Serial.println("Pompa BERHASIL dinyalakan secara manual.");
      client.publish(topic_relay, "ON");
    } else if (msg == "OFF") {
      digitalWrite(relayPin, HIGH); // Matikan pompa
      relayState = false;
      Serial.println("Tombol manual OFF diterima.");
      Serial.println("Pompa BERHASIL dimatikan secara manual.");
      client.publish(topic_relay, "OFF");
    } else {
      Serial.println("Perintah manual tidak dikenali.");
    }
  }
}

// Reconnect MQTT
void reconnect() {
  while (!client.connected()) {
    Serial.print("Menghubungkan ke MQTT... ");
    String clientId = "ESP8266Client-" + String(ESP.getChipId());
    if (client.connect(clientId.c_str())) {
      Serial.println("Terhubung!");
      client.subscribe(topic_mode);
      client.subscribe(topic_manual);
    } else {
      Serial.print("Gagal, rc=");
      Serial.print(client.state());
      Serial.println(" Coba lagi dalam 5 detik...");
      delay(5000);
    }
  }
}

// Fungsi baca sensor & kontrol otomatis
void readSensorAndSend() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  duration = pulseIn(echoPin, HIGH, 30000); // timeout 30ms
  if (duration == 0) {
    Serial.println("Sensor tidak merespons.");
    return;
  }

  distance = duration * 0.034 / 2;

  Serial.println("-----");
  Serial.print("Mode: ");
  Serial.println(mode);
  Serial.print("Jarak terukur: ");
  Serial.print(distance);
  Serial.println(" cm");

  client.publish(topic_jarak, String(distance).c_str());

  if (mode == "otomatis" && (millis() - lastModeChange > debounceDelay)) {
    bool prevRelayState = relayState;

    if (distance > 100) {
      digitalWrite(relayPin, LOW); // Pompa ON
      relayState = true;
      Serial.println("Jarak > 100 cm → Pompa DINYALAKAN.");
    } else if (distance < 10) {
      digitalWrite(relayPin, HIGH); // Pompa OFF
      relayState = false;
      Serial.println("Jarak < 10 cm → Pompa DIMATIKAN.");
    } else {
      Serial.println("Jarak antara 10 - 100 cm → Tidak ada aksi pada pompa.");
    }

    if (relayState != prevRelayState) {
      client.publish(topic_relay, relayState ? "ON" : "OFF");
    }

    Serial.print("Status Pompa: ");
    Serial.println(relayState ? "AKTIF (otomatis)" : "NONAKTIF (otomatis)");
  } else if (mode == "manual") {
    Serial.println("Pompa dikontrol manual. Tidak ada aksi otomatis.");
  } else {
    Serial.println("Menunggu stabilisasi mode...");
  }

  // Dihapus agar mode tidak berubah sendiri
  // client.publish(topic_mode, mode.c_str());
}

// Setup awal
void setup() {
  Serial.begin(115200);
  setup_wifi();

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, HIGH); // Default pompa OFF

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

// Loop utama
void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  readSensorAndSend();
  delay(1000);
}
