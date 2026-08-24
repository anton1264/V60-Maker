#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Servo.h>
#include <AccelStepper.h>

// --- Genutzte Pins für die Funktionen ---
#define PIN_NTC       A0
#define PIN_RELAY     5   
#define PIN_SERVO     6   
#define PIN_PUMP      11  

// --- Konstanten ---
const float R_NOMINAL = 10000.0; 
const float T_NOMINAL = 25.0;
const float B_COEF = 3950.0;     
const float R_SERIES = 10000.0;  

// --- Externe Hardware-Objekte & Variablen ---
// "extern" bedeutet: Diese Variablen sind in der main.cpp definiert
extern Adafruit_SSD1306 display;
extern Servo waterSpout;
extern AccelStepper v60Stepper;
extern int targetWater;
extern int targetTemp;
extern float currentWeight;
extern float currentTemp;
extern float servoAmplitude;

// --- Funktions-Prototypen ---
void drawMenu(const __FlashStringHelper* title, int value, const char* unit);
void drawStatus(const __FlashStringHelper* phase);
void showError(const __FlashStringHelper* line1, const __FlashStringHelper* line2, const __FlashStringHelper* line3);
void runMotors();
void stopMotorsAndPump();
void handleHeater();
void updateTemperature();