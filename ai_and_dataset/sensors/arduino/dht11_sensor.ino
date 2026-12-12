/*
  ============================================================
  AgriSense DHT11 Sensor
  ============================================================

  Board:
      Arduino Nano

  Sensor:
      DHT11

  Connection:
      DHT11 VCC  -> Nano 5V
      DHT11 DATA -> Nano D2
      DHT11 GND  -> Nano GND

  Serial:
      9600 baud

  Output:
      JSON sensor data

  Example:
      {"status":"ok","temperature":30.40,"humidity":80.20}

  ============================================================
*/

#include <DHT.h>


// ============================================================
// CONFIGURATION
// ============================================================

#define DHT_PIN 2
#define DHT_TYPE DHT11


// ============================================================
// SENSOR OBJECT
// ============================================================

DHT dht(DHT_PIN, DHT_TYPE);


// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(9600);

  dht.begin();

  // Give DHT11 time to initialize
  delay(2000);

  Serial.println("AGRISENSE_SENSOR_READY");
}


// ============================================================
// LOOP
// ============================================================

void loop() {

  // ----------------------------------------------------------
  // Read humidity
  // ----------------------------------------------------------

  float humidity = dht.readHumidity();


  // ----------------------------------------------------------
  // Read temperature in Celsius
  // ----------------------------------------------------------

  float temperature = dht.readTemperature();


  // ----------------------------------------------------------
  // Check sensor
  // ----------------------------------------------------------

  if (isnan(humidity) || isnan(temperature)) {

    Serial.println(
      "{\"status\":\"error\",\"message\":\"DHT11_READ_ERROR\"}"
    );

  }

  else {

    // --------------------------------------------------------
    // Send JSON
    // --------------------------------------------------------

    Serial.print("{\"status\":\"ok\",\"temperature\":");

    Serial.print(
      temperature,
      2
    );

    Serial.print(",\"humidity\":");

    Serial.print(
      humidity,
      2
    );

    Serial.println("}");
  }


  // ----------------------------------------------------------
  // DHT11 should not be read too quickly
  // ----------------------------------------------------------

  delay(2000);
}