
#include <DHT.h>
#include <WiFiS3.h>
#include <ArduinoHttpClient.h>

// WIFI INSTELLINGEN
const char ssid[] = "JOUW_WIFI_NAAM";
const char password[] = "JOUW_WIFI_WACHTWOORD";

// WEB SERVER
WiFiServer server(8000);
const int motorA_DIR = 12;
const int motorA_PWM = 3;
const int motorA_BRAKE = 9;

// HOME ASSISTANT
const char homeServer[] = "HOME_ASSISTANT_IP";
const int port = 80;
const char webhook[] = "/api/webhook/JOUW_WEBHOOK_ID";

// SENSOREN
const int sensorPin = A0;
String pomp = "uit";

#define DHTPIN 2
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

// WIFI EN HTTP
WiFiClient wifi;
HttpClient client(wifi, homeServer, port);

// POMP FUNCTIES
void pompAan() {
  digitalWrite(motorA_DIR, HIGH);
  digitalWrite(motorA_BRAKE, LOW);
  analogWrite(motorA_PWM, 255);
  pomp = "aan";
}

void pompUit() {
  analogWrite(motorA_PWM, 0);
  digitalWrite(motorA_BRAKE, HIGH);
  pomp = "uit";
}

void setup() {
  pinMode(motorA_DIR, OUTPUT);
  pinMode(motorA_PWM, OUTPUT);
  pinMode(motorA_BRAKE, OUTPUT);
  Serial.begin(9600);
  dht.begin();

  Serial.println("Arduino starten...");
  Serial.println("Verbinden met wifi...");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Bezig met verbinden...");
  }

  Serial.println();
  Serial.println("Wifi verbonden!");

  Serial.print("IP-adres Arduino: ");
  Serial.println(WiFi.localIP());

  server.begin();

  Serial.println("Webserver gestart!");
}

void loop() {

  // Sensorwaarden uitlezen en controlleren
  float temperatuur = dht.readTemperature();
  float luchtvochtigheid = dht.readHumidity();
  int waarde = analogRead(sensorPin);

  waarde = checkGroundSensor(waarde);
  checkDHTSensor(temperatuur, luchtvochtigheid);

  Serial.print("IP-adres Arduino: ");
  Serial.println(WiFi.localIP());

  // JSON maken
  String json = "{";

  json += "\"apparaat\":\"Arduino UNO R4\",";
  json += "\"water\":" + String(waarde) + ",";

  json += "\"temperatuur\":";
  json += isnan(temperatuur) ? "null" : String(temperatuur, 1);
  json += ",";

  // Pompstatus is tekst en moet daarom tussen aanhalingstekens staan
  json += "\"pompstatus\":\"";
  json += pomp;
  json += "\",";

  json += "\"luchtvochtigheid\":";
  json += isnan(luchtvochtigheid) ? "null" : String(luchtvochtigheid, 1);

  json += "}";

  // Gegevens versturen
  Serial.println("Sensorwaarden:");
  Serial.println(json);

  send(json);

  delay(5000);

  // Webserver controleren op pompcommando's
  WiFiClient webClient = server.available();

  if (webClient) {
    Serial.println("Nieuwe verbinding!");

    String request = webClient.readStringUntil('\r');
    Serial.println(request);

    // HTTP headers uitlezen
    while (webClient.connected()) {
      String header = webClient.readStringUntil('\n');
      if (header == "\r" || header.length() == 0) {
        break;
      }
    }

    String response = "Onbekende opdracht";

    if (request.indexOf("GET /pomp/aan ") >= 0) {
      pompAan();
      response = "Waterpomp staat AAN";
      Serial.println(response);
    }

    else if (request.indexOf("GET /pomp/uit ") >= 0) {
      pompUit();
      response = "Waterpomp staat UIT";
      Serial.println(response);
    }

    delay(10);
    webClient.stop();

    Serial.println("Verbinding gesloten");
  }
}

void send(String json) {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wifi niet verbonden!");
    return;
  }

  Serial.println("Versturen naar Home Assistant...");
  client.beginRequest();
  client.post(webhook);
  client.sendHeader("Content-Type", "application/json");
  client.sendHeader("Content-Length", json.length());

  client.beginBody();
  client.print(json);
  client.endRequest();

  // Antwoord ontvangen
  getStatus(client.responseStatusCode());
  client.stop();
}

void getStatus(int code) {
  if (code == 200) Serial.println("Verzonden naar Home Assistant!");
  if (code == 404) Serial.println("Niet gevonden na het verzenden naar Home Assistant");
  if (code == 500) Serial.println("Server fout");
  if (code == -3) Serial.println("Verbinding mislukt");
}

void checkDHTSensor(float temperatuur, float luchtvochtigheid) {
  if (isnan(temperatuur) || isnan(luchtvochtigheid)) {
    Serial.println("Fout bij uitlezen DHT-sensor!");
    return;
  }
}

int checkGroundSensor(int waarde) {
  if (waarde == 0) {
    Serial.println("Fout bij uitlezen van de grondvochigheidssensor!");
    delay(5000);
    return 0;
  } else {
    return waarde;
  }
}
