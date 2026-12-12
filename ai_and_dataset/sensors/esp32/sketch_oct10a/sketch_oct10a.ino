
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// AgriSense Environmental Data Collector
// ESP32-WROOM-32

#define DHT_PIN       13
#define DHT_TYPE      DHT11
#define DS18B20_PIN   14
#define SOIL_PIN      34
#define MQ2_PIN       32
#define MQ135_PIN     33

DHT dht(DHT_PIN, DHT_TYPE);
OneWire oneWire(DS18B20_PIN);
DallasTemperature ds18b20(&oneWire);

const unsigned long SAMPLE_INTERVAL_MS = 5000;
unsigned long lastSample = 0;

void setup() {
  Serial.begin(115200);
  delay(1500);

  analogReadResolution(12);

  dht.begin();
  ds18b20.begin();
  ds18b20.setWaitForConversion(true);

  // Allow the DS18B20 to complete its first conversion.
  ds18b20.requestTemperatures();

  Serial.println(
    "elapsed_ms,temp_c,humidity_pct,ds18b20_c,"
    "soil_raw,mq2_raw,mq135_raw,dht_status,ds18_status"
  );
}

void loop() {
  unsigned long now = millis();

  if (now - lastSample < SAMPLE_INTERVAL_MS) {
    delay(10);
    return;
  }

  lastSample = now;

  float tempC = dht.readTemperature();
  float humidity = dht.readHumidity();
  float soilRaw = analogRead(SOIL_PIN);
  int mq2Raw = analogRead(MQ2_PIN);
  int mq135Raw = analogRead(MQ135_PIN);

  float dsTemp = ds18b20.getTempCByIndex(0);

  bool dhtOK = !isnan(tempC) && !isnan(humidity);
  bool dsOK = dsTemp != DEVICE_DISCONNECTED_C
              && dsTemp >= -55.0
              && dsTemp <= 125.0;

  // Machine-readable CSV only: no extra text in data rows.
  Serial.print(now);
  Serial.print(",");

  if (dhtOK) Serial.print(tempC, 2);
  else Serial.print("nan");
  Serial.print(",");

  if (dhtOK) Serial.print(humidity, 2);
  else Serial.print("nan");
  Serial.print(",");

  if (dsOK) Serial.print(dsTemp, 2);
  else Serial.print("nan");
  Serial.print(",");

  Serial.print((int)soilRaw);
  Serial.print(",");
  Serial.print(mq2Raw);
  Serial.print(",");
  Serial.print(mq135Raw);
  Serial.print(",");
  Serial.print(dhtOK ? "OK" : "ERROR");
  Serial.print(",");
  Serial.println(dsOK ? "OK" : "ERROR");
}
