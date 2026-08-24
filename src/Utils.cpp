#include "Utils.h"

void drawMenu(const __FlashStringHelper* title, int value, const char* unit) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0,0);
  display.print(title);
  display.setTextSize(2);
  display.setCursor(0, 25);
  display.print(value);
  display.print(F(" "));
  display.print(unit);
  display.display();
}

void drawStatus(const __FlashStringHelper* phase) {
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 1000) { 
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(0,0);
    display.print(phase);
    display.setCursor(0, 20);
    display.print(F("Ist: ")); display.print(currentWeight, 0); display.print(F("g / ")); 
    display.print(targetWater); display.print(F("g"));
    display.setCursor(0, 40);
    display.print(F("Temp: ")); display.print(currentTemp, 1); display.print(F(" C"));
    display.display();
    lastUpdate = millis();
  }
}

void showError(const __FlashStringHelper* line1, const __FlashStringHelper* line2, const __FlashStringHelper* line3) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);  display.print(line1);
  display.setCursor(0, 20); display.print(line2);
  display.setCursor(0, 40); display.print(line3);
  display.display();
  while(true); 
}

void runMotors() {
  v60Stepper.runSpeed(); 
  static unsigned long lastServo = 0;
  if (millis() - lastServo > 20) {
    float currentSweep = sin(millis() / 400.0); 
    int angle = 90 + (servoAmplitude * currentSweep);
    waterSpout.write(angle);
    lastServo = millis();
  }
}

void stopMotorsAndPump() {
  analogWrite(PIN_PUMP, 0);
}

void handleHeater() {
  if (currentTemp < (targetTemp - 0.5)) {
    digitalWrite(PIN_RELAY, HIGH);
  } else if (currentTemp >= targetTemp) {
    digitalWrite(PIN_RELAY, LOW);
  }
}

void updateTemperature() {
  static unsigned long lastRead = 0;
  if (millis() - lastRead > 200) {
    int analogValue = analogRead(PIN_NTC);
    if (analogValue > 0) {
      float resistance = R_SERIES * ((1023.0 / analogValue) - 1.0); 
      float steinhart = resistance / R_NOMINAL;     
      steinhart = log(steinhart);                      
      steinhart /= B_COEF;                      
      steinhart += 1.0 / (T_NOMINAL + 273.15); 
      steinhart = 1.0 / steinhart;                     
      currentTemp = steinhart - 273.15;    
    }
    lastRead = millis();
  }
}