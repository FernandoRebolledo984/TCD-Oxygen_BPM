#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX30105.h"
#include "heartRate.h" // Asegúrate de tener este archivo incluido por la librería

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET     -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

MAX30105 particleSensor;

const byte RATE_SIZE = 5; 
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
int beatAvg = 0;

long irValue;
float ratio;
int spo2 = 0;

// VARIABLES DE CONTROL DE TIEMPO (Cruciales para evitar retrasos)
unsigned long ultimoTiempoPantalla = 0;
const unsigned long intervaloPantalla = 500; // Actualizar pantalla cada 500ms (2 veces por segundo)

void setup() {
  Serial.begin(115200);
  
  // Inicializar Pantalla
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while(1);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,10);
  display.println("Iniciando oximetro...");
  display.display();

  // Inicializar Sensor con ajuste de velocidad alta
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) { 
    display.clearDisplay();
    display.setCursor(0,10);
    display.println("Error: No hay sensor");
    display.display();
    while (1);
  }

  // Configuración optimizada para lectura rápida de pulsaciones
  byte ledBrightness = 0x1F; // Brillo moderado para evitar saturación
  byte sampleAverage = 1;    // Sin promedios intermedios para no perder velocidad
  byte ledMode = 2;          // Rojo e Infrarrojo
  int sampleRate = 400;      // Alta tasa de muestreo (400 muestras por segundo)
  int pulseWidth = 411;
  int adcRange = 4096;

  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);
}

void loop() {
  // 1. LEER EL SENSOR A MÁXIMA VELOCIDAD (Esto se ejecuta miles de veces por segundo)
  irValue = particleSensor.getIR();
  long redValue = particleSensor.getRed();

  // Si detecta un latido, calcula el BPM inmediatamente en segundo plano
  if (checkForBeat(irValue) == true) {
    long delta = millis() - lastBeat;
    lastBeat = millis();

    float beatsPerMinute = 60 / (delta / 1000.0);

    if (beatsPerMinute < 255 && beatsPerMinute > 40) {
      rates[rateSpot++] = (byte)beatsPerMinute;
      rateSpot %= RATE_SIZE;

      beatAvg = 0;
      for (byte x = 0 ; x < RATE_SIZE ; x++) {
        beatAvg += rates[x];
      }
      beatAvg /= RATE_SIZE;
    }
  }

  // 2. ACTUALIZACIÓN ASÍNCRONA DE LA PANTALLA (No bloquea el loop)
  if (millis() - ultimoTiempoPantalla >= intervaloPantalla) {
    ultimoTiempoPantalla = millis(); // Guardar el tiempo actual

    if (irValue < 50000) { 
      // Si quitaste el dedo, limpiar datos rápidamente
      display.clearDisplay();
      display.setTextSize(1);
      display.setCursor(10,12);
      display.println("Coloque su dedo...");
      display.display();
      beatAvg = 0;
      spo2 = 0;
    } else {
      // Calcular una estimación rápida de SpO2
      if (redValue > 0) {
        float r = (float)redValue / (float)irValue;
        spo2 = 104 - (17 * r);
        if(spo2 > 100) spo2 = 100;
        if(spo2 < 60) spo2 = 0;
      }

      // Dibujar en la pantalla OLED
      display.clearDisplay();
      
      // Sección de Pulsaciones
      display.setTextSize(1);
      display.setCursor(0,0);
      display.print("PULSO:");
      display.setCursor(0,12);
      display.setTextSize(2);
      if (beatAvg > 0) {
        display.print(beatAvg);
        display.setTextSize(1);
        display.print(" bpm");
      } else {
        display.print("--");
      }

      // Sección de Oxígeno
      display.setTextSize(1);
      display.setCursor(75,0);
      display.print("Oxigeno:");
      display.setCursor(75,12);
      display.setTextSize(2);
      if (spo2 > 0) {
        display.print(spo2);
        display.setTextSize(1);
        display.print(" %");
      } else {
        display.print("--");
      }

      display.display(); // Enviar todo a la pantalla de un solo golpe
    }
  }
}