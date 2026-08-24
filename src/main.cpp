#include <Arduino.h>
#include "Utils.h"   // Binde deine neuen Funktionen ein
#include <Encoder.h>
#include "HX711.h"

// --- Restliche Pin-Definitionen ---
#define PIN_ENC_CLK   2
#define PIN_ENC_DT    3
#define PIN_ENC_SW    4
#define PIN_HX_DT     7
#define PIN_HX_SCK    10
#define PIN_IN1       8
#define PIN_IN2       9
#define PIN_IN3       12
#define PIN_IN4       13

// --- Instanzierungen ---
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Encoder myEnc(PIN_ENC_CLK, PIN_ENC_DT);
Servo waterSpout;
HX711 scale;
AccelStepper v60Stepper(AccelStepper::HALF4WIRE, PIN_IN1, PIN_IN3, PIN_IN2, PIN_IN4);



// --- Konstanten & Parameter (main.cpp) ---
const float SCALE_CALIBRATION_FACTOR = 400.0;
const int PUMP_SPEED_BLOOM = 180;
const int PUMP_SPEED_POUR = 150;

// --- Globale Variablen (Utils) ---
int targetWater = 250;
int targetTemp = 93;
int targetSweepCm = 3;
float servoAmplitude = 0;  
float currentWeight = 0.0;
float currentTemp = 0.0;
long oldEncPosition = 0;
unsigned long brewStartTime = 0;

// --- State Machine ---
enum State {
  MENU_WATER,
  MENU_TEMP,
  MENU_SWEEP,
  HEATING_INITIAL,
  PHASE_1_BLOOM,
  WAIT_BLOOM,
  PHASE_2_POUR1,
  WAIT_POUR1,
  PHASE_3_POUR2,
  DONE
};
State currentState = MENU_WATER;

void setup() {
  Serial.begin(9600);

  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_PUMP, OUTPUT);
  digitalWrite(PIN_RELAY, LOW);
  analogWrite(PIN_PUMP, 0);

  waterSpout.attach(PIN_SERVO);
  waterSpout.write(90);

  v60Stepper.setMaxSpeed(1000);
  v60Stepper.setSpeed(500);

  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED init failed. System halted."));
    while(true);
  }
  display.clearDisplay();
  display.setTextColor(WHITE);

  scale.begin(PIN_HX_DT, PIN_HX_SCK);

  for (int i = 5; i > 0; i--) {
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(10, 10);
    display.print(F("V60 BREWER"));

    display.setTextSize(1);
    display.setCursor(10, 40);
    display.print(F("Booting... "));
    display.print(i);
    display.display();
    delay(1000);
  }

  display.clearDisplay();
  display.setCursor(0, 20);
  display.print(F("Running self-test..."));
  display.display();
  delay(500);

  int tempRaw = analogRead(PIN_NTC);
  if (tempRaw < 10 || tempRaw > 1010) {
    showError(F("Error: NTC Sensor"), F("Check connection"), F("on Pin A0."));
  }

  if (!scale.is_ready()) {
    showError(F("Error: Scale"), F("Check HX711 wiring"), F("on Pins D7/D10."));
  }

  scale.read();
  delay(100);
  scale.set_scale(SCALE_CALIBRATION_FACTOR);
  scale.tare();

  drawMenu(F("Wassermenge"), targetWater, "g");
}

void loop() {
  updateTemperature();

  static unsigned long lastScaleRead = 0;
  if (millis() - lastScaleRead > 100) {
    if (scale.is_ready()) {
      float newMeasurement = scale.get_units(1);
      currentWeight = (currentWeight * 0.7) + (newMeasurement * 0.3);
      lastScaleRead = millis();
    }
  }

  if (currentState >= HEATING_INITIAL && currentState < DONE) {
    handleHeater();
  }

  long newPosition = myEnc.read() / 4;
  int encDiff = newPosition - oldEncPosition;
  if (encDiff != 0) oldEncPosition = newPosition;

  bool buttonPressed = false;
  static unsigned long lastButtonPress = 0;
  static bool lastButtonState = HIGH;
  bool currentButtonState = digitalRead(PIN_ENC_SW);

  if (currentButtonState == LOW && lastButtonState == HIGH && (millis() - lastButtonPress > 200)) {
    buttonPressed = true;
    lastButtonPress = millis();
  }
  lastButtonState = currentButtonState;

  switch (currentState) {
    case MENU_WATER:
      if (encDiff != 0) {
        targetWater += (encDiff * 5);
        if (targetWater < 50) targetWater = 50;
        drawMenu(F("Wassermenge"), targetWater, "g");
      }
      if (buttonPressed) {
        currentState = MENU_TEMP;
        drawMenu(F("Temperatur"), targetTemp, "C");
      }
      break;

    case MENU_TEMP:
      if (encDiff != 0) {
        targetTemp += encDiff;
        if (targetTemp < 60) targetTemp = 60;
        if (targetTemp > 100) targetTemp = 100;
        drawMenu(F("Temperatur"), targetTemp, "C");
      }
      if (buttonPressed) {
        currentState = MENU_SWEEP;
        drawMenu(F("Auslenkung"), targetSweepCm, "cm");
      }
      break;

    case MENU_SWEEP:
      if (encDiff != 0) {
        targetSweepCm += encDiff;
        if (targetSweepCm < 0) targetSweepCm = 0;
        if (targetSweepCm > 9) targetSweepCm = 9;
        drawMenu(F("Auslenkung"), targetSweepCm, "cm");
      }
      if (buttonPressed) {
        float rad = asin((float)targetSweepCm / 10.0);
        servoAmplitude = rad * (180.0 / PI);
        waterSpout.write(90);

        currentState = HEATING_INITIAL;
        scale.tare();
      }
      break;

    case HEATING_INITIAL:
      drawStatus(F("HEIZEN..."));
      if (currentTemp >= targetTemp) {
        scale.tare();
        currentState = PHASE_1_BLOOM;
        brewStartTime = millis();
      }
      break;

    case PHASE_1_BLOOM:
      drawStatus(F("BLOOMING"));
      runMotors();
      if (currentWeight < (targetWater * 0.20)) { analogWrite(PIN_PUMP, PUMP_SPEED_BLOOM); }
      else { stopMotorsAndPump(); currentState = WAIT_BLOOM; }
      break;

    case WAIT_BLOOM:
      drawStatus(F("BLOOM PAUSE"));
      if (millis() - brewStartTime >= 45000) { currentState = PHASE_2_POUR1; }
      break;

    case PHASE_2_POUR1:
      drawStatus(F("1. AUFGUSS"));
      runMotors();
      if (currentWeight < (targetWater * 0.60)) { analogWrite(PIN_PUMP, PUMP_SPEED_POUR); }
      else { stopMotorsAndPump(); currentState = WAIT_POUR1; }
      break;

    case WAIT_POUR1:
      drawStatus(F("PAUSE"));
      if (millis() - brewStartTime >= 100000) { currentState = PHASE_3_POUR2; }
      break;

    case PHASE_3_POUR2:
      drawStatus(F("2. AUFGUSS"));
      runMotors();
      if (currentWeight < targetWater) { analogWrite(PIN_PUMP, PUMP_SPEED_POUR); }
      else { stopMotorsAndPump(); currentState = DONE; }
      break;

    case DONE:
      digitalWrite(PIN_RELAY, LOW);
      waterSpout.write(90);

      display.clearDisplay();
      display.setCursor(0, 10);
      display.setTextSize(2);
      display.print(F("FERTIG!"));
      display.setCursor(0, 40);
      display.setTextSize(1);
      display.print(F("Kaffee geniessen"));
      display.display();
      break;
  }
}