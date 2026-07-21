// ============================================================
// Smart Helmet Worker Safety System
// Arduino Uno R4 WiFi Code
// Part 1: Libraries, WiFi, Firebase setup, Variables, Functions
// ============================================================


#include <Arduino.h>
#include <Wire.h>
#include <math.h>

#include <MPU6050.h>
#include "MAX30100_PulseOximeter.h"
#include <Adafruit_MLX90614.h>

#include <WiFi.h>
#include <WiFiSSLClient.h>
#include <ArduinoJson.h>


// ============================================================
// WiFi + Firebase Credentials
// Replace these only when running the actual helmet
// Do NOT upload real credentials to GitHub
// ============================================================

const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

const char* firebaseHost = "your-project-default-rtdb.firebaseio.com";
const char* firebaseAuth = "YOUR_FIREBASE_AUTH_TOKEN";


WiFiSSLClient client;


// ============================================================
// Sensor Objects
// ============================================================

MPU6050 mpu;

PulseOximeter pox;

Adafruit_MLX90614 mlx = Adafruit_MLX90614();


// ============================================================
// Pin Configuration
// ============================================================

const int MQ4_AO = A0;       // Methane sensor
const int MQ7_AO = A1;       // Carbon monoxide sensor
const int MQ135_AO = A2;     // Air quality sensor

const int ldrPin = A3;       // Light sensor

const int BUZZER = 7;

const int ledPin = 8;

const int CANCEL_BUTTON = 9;

const int SOS_BUTTON = 10;


// ============================================================
// Threshold Values
// ============================================================

const int LDR_THRESHOLD = 200;

const float feverThreshold = 39.5;


// ============================================================
// MQ Gas Sensor Calibration Values
// ============================================================

const float MQ4_R0 = 11.50;


const float MQ7_RL = 1.0;
const float MQ7_R0 = 8.0;

const float MQ7_A = 99.042;
const float MQ7_B = -1.518;


const float MQ135_R0 = 30.45;
const float MQ135_RL = 10.0;


// ============================================================
// Buzzer Settings
// ============================================================

const uint8_t BUZZER_ON = LOW;

const uint8_t BUZZER_OFF = HIGH;


unsigned long lastBuzzTime = 0;

bool buzzerState = false;


// ============================================================
// Fall Detection Variables
// ============================================================

const float fallThreshold = 10000.0;

const int sampleInterval = 10;


float prevAccX = 0.0;

float prevAccY = 0.0;

float prevAccZ = 0.0;


unsigned long startupTime;


bool fallTriggered = false;


// ============================================================
// Heart Rate Timing
// ============================================================

#define REPORTING_PERIOD_MS 2000

uint32_t tsLastReport = 0;


// ============================================================
// SOS Variable
// ============================================================

bool sosTriggered = false;



// ============================================================
// MQ-4 Methane Calculation
// ============================================================

float readMQ4(int pin)
{

    int v = analogRead(pin);

    if (v < 1)
        v = 1;


    float Rs = (5.0 * (1023.0 - (float)v) / (float)v);


    float ratio = Rs / MQ4_R0;


    return 1000 * pow(ratio, -2.7);

}



// ============================================================
// MQ-7 Carbon Monoxide Calculation
// ============================================================

float readMQ7(int pin)
{

    int v = analogRead(pin);

    if (v < 1)
        v = 1;


    float voltage = (v / 1023.0) * 5.0;


    float Rs = MQ7_RL * ((5.0 - voltage) / voltage);


    float ratio = Rs / MQ7_R0;


    return MQ7_A * pow(ratio, MQ7_B);

}



// ============================================================
// MQ-135 Air Quality Calculation
// ============================================================

float readMQ135(int pin)
{

    int v = analogRead(pin);


    if (v < 1)
        v = 1;


    float voltage = v * (5.0 / 1023.0);


    float Rs = (5.0 - voltage) / voltage * MQ135_RL;


    float ratio = Rs / MQ135_R0;


    return 100.0 * pow(ratio, -2.0);

}



// ============================================================
// MAX30100 Beat Detection
// ============================================================

void onBeatDetected()
{

    Serial.println("Beat detected!");

}
// ============================================================
// Firebase Data Upload Function
// ============================================================


void sendReading(const char* path, const String& value)
{

    StaticJsonDocument<256> doc;


    doc["value"] = value;


    String payload;


    serializeJson(doc, payload);



    if (!client.connect(firebaseHost, 443))
    {

        Serial.println("Firebase connection failed.");

        return;

    }



    client.println(String("POST ") + path + "?auth=" + firebaseAuth + " HTTP/1.1");

    client.println(String("Host: ") + firebaseHost);

    client.println("Content-Type: application/json");


    client.print("Content-Length: ");

    client.println(payload.length());


    client.println();


    client.println(payload);



    while (client.available())
    {

        String response = client.readStringUntil('\n');

        Serial.println(response);

    }



    client.stop();

}





// ============================================================
// Setup Function
// ============================================================


void setup()
{


    Serial.begin(115200);



    // -----------------------------
    // Pin Initialization
    // -----------------------------

    pinMode(BUZZER, OUTPUT);

    digitalWrite(BUZZER, BUZZER_OFF);



    pinMode(ledPin, OUTPUT);



    pinMode(CANCEL_BUTTON, INPUT_PULLUP);

    pinMode(SOS_BUTTON, INPUT_PULLUP);



    Wire.begin();





    // ========================================================
    // MPU6050 Initialization
    // ========================================================


    mpu.initialize();



    if (!mpu.testConnection())
    {

        Serial.println("MPU6050 connection failed");

        while (1);

    }



    int16_t axRaw, ayRaw, azRaw;



    mpu.getAcceleration(&axRaw, &ayRaw, &azRaw);



    prevAccX = axRaw / 16384.0;

    prevAccY = ayRaw / 16384.0;

    prevAccZ = azRaw / 16384.0;



    startupTime = millis();





    // ========================================================
    // MAX30100 Initialization
    // ========================================================


    if (!pox.begin())
    {

        Serial.println("MAX30100 FAILED");

        while (1);

    }



    pox.setIRLedCurrent(MAX30100_LED_CURR_7_6MA);



    pox.setOnBeatDetectedCallback(onBeatDetected);







    // ========================================================
    // MLX90614 Temperature Sensor
    // ========================================================


    if (!mlx.begin())
    {

        Serial.println("MLX90614 FAILED");

        while (1);

    }







    // ========================================================
    // WiFi Connection
    // ========================================================


    WiFi.begin(ssid, password);



    Serial.print("Connecting to WiFi");



    int attempts = 0;



    while (WiFi.status() != WL_CONNECTED)
    {

        delay(500);


        Serial.print(".");


        attempts++;



        if (attempts > 40)
        {

            Serial.println();

            Serial.println("WiFi connection failed");

            return;

        }

    }



    Serial.println();

    Serial.println("Connected to WiFi");


}

// ============================================================
// Main Loop
// ============================================================


void loop()
{

    unsigned long now = millis();



    // ========================================================
    // Read Gas Sensors
    // ========================================================


    float mq4PPM = readMQ4(MQ4_AO);

    float mq7PPM = readMQ7(MQ7_AO);

    float mq135PPM = readMQ135(MQ135_AO);





    // ========================================================
    // Gas Hazard Level
    // ========================================================


    int level = 0;



    // Methane

    if (mq4PPM >= 600 && mq4PPM < 1000)
    {

        level = max(level, 1);

    }

    else if (mq4PPM >= 1000)
    {

        level = max(level, 2);

    }





    // Carbon Monoxide

    if (mq7PPM >= 50 && mq7PPM < 150)
    {

        level = max(level, 1);

    }

    else if (mq7PPM >= 150)
    {

        level = max(level, 2);

    }





    // Air Quality

    if (mq135PPM >= 400 && mq135PPM < 1000)
    {

        level = max(level, 1);

    }

    else if (mq135PPM >= 1000)
    {

        level = max(level, 2);

    }







    // ========================================================
    // Fall Detection (MPU6050)
    // ========================================================


    int16_t axRaw, ayRaw, azRaw;



    mpu.getAcceleration(&axRaw, &ayRaw, &azRaw);



    float ax = axRaw / 16384.0;

    float ay = ayRaw / 16384.0;

    float az = azRaw / 16384.0;





    float jerk =

    pow(ax - prevAccX, 2) +

    pow(ay - prevAccY, 2) +

    pow(az - prevAccZ, 2);





    if (jerk > fallThreshold && !fallTriggered)
    {

        fallTriggered = true;


        Serial.println("FALL DETECTED");


        digitalWrite(BUZZER, BUZZER_ON);

    }



    prevAccX = ax;

    prevAccY = ay;

    prevAccZ = az;







    // ========================================================
    // Cancel Alert Button
    // ========================================================


    if (digitalRead(CANCEL_BUTTON) == LOW)
    {


        if (fallTriggered || sosTriggered)
        {


            fallTriggered = false;


            sosTriggered = false;



            digitalWrite(BUZZER, BUZZER_OFF);



            Serial.println("Alerts cancelled");


            delay(500);

        }


    }







    // ========================================================
    // SOS Emergency Button
    // ========================================================


    if (digitalRead(SOS_BUTTON) == LOW && !sosTriggered)
    {


        sosTriggered = true;


        Serial.println("SOS ALERT TRIGGERED");


    }







    // ========================================================
    // Location Placeholder
    // ========================================================


    String location = "Zone A";



    Serial.print("Location: ");

    Serial.println(location);







    // ========================================================
    // Heart Rate and SpO2
    // ========================================================


    pox.update();




    if (now - tsLastReport > REPORTING_PERIOD_MS)
    {


        Serial.print("Heart Rate: ");

        Serial.print(pox.getHeartRate());



        Serial.print(" BPM  SpO2: ");

        Serial.println(pox.getSpO2());



        tsLastReport = now;


    }







    // ========================================================
    // Temperature Reading
    // ========================================================


    float objectTemp = mlx.readObjectTempC();



    float ambientTemp = mlx.readAmbientTempC();




    Serial.print("Body Temperature: ");

    Serial.println(objectTemp);



    Serial.print("Ambient Temperature: ");

    Serial.println(ambientTemp);





    if (objectTemp >= feverThreshold)
    {

        Serial.println("FEVER DETECTED");

    }







    // ========================================================
    // Buzzer Alert Logic
    // ========================================================


    if (fallTriggered || sosTriggered)
    {

        digitalWrite(BUZZER, BUZZER_ON);

    }


    else if (level == 0)
    {

        digitalWrite(BUZZER, BUZZER_OFF);

    }



    else if (level == 1)
    {


        if (now - lastBuzzTime >= 500)
        {


            buzzerState = !buzzerState;



            digitalWrite(BUZZER,
            buzzerState ? BUZZER_ON : BUZZER_OFF);



            lastBuzzTime = now;


        }


    }



    else
    {

        digitalWrite(BUZZER, BUZZER_ON);

    }








    // ========================================================
    // Automatic Lighting
    // ========================================================


    int ldrValue = analogRead(ldrPin);



    if (ldrValue < LDR_THRESHOLD)
    {

        digitalWrite(ledPin, HIGH);

    }

    else
    {

        digitalWrite(ledPin, LOW);

    }







    // ========================================================
    // Serial Monitor Output
    // ========================================================


    Serial.println("----------------------");


    Serial.print("Methane: ");

    Serial.println(mq4PPM);



    Serial.print("CO: ");

    Serial.println(mq7PPM);



    Serial.print("Air Quality: ");

    Serial.println(mq135PPM);




    if (sosTriggered)
    {

        Serial.println("STATUS: SOS ALERT");

    }


    else if (fallTriggered)
    {

        Serial.println("STATUS: FALL DETECTED");

    }


    else if (level == 0)
    {

        Serial.println("STATUS: SAFE");

    }


    else if (level == 1)
    {

        Serial.println("STATUS: MODERATE");

    }


    else
    {

        Serial.println("STATUS: DANGEROUS");

    }







    // ========================================================
    // Send Data to Firebase
    // ========================================================


    sendReading("/sensor/methane.json", String(mq4PPM));


    sendReading("/sensor/co.json", String(mq7PPM));


    sendReading("/sensor/air_quality.json", String(mq135PPM));


    sendReading("/sensor/object_temp.json", String(objectTemp));


    sendReading("/sensor/ambient_temp.json", String(ambientTemp));


    sendReading("/sensor/location.json", location);



    delay(sampleInterval);


}