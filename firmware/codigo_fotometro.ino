// =====================================================================
//  FOTOMETRO PORTATIL - Grupo 8, Electronica Biomedica UDD
//  ESP32-S3 SuperMini + TEMT6000 + LED verde + OLED SH1106 (U8g2)
//  Version con sensibilidad automatica del sensor
// =====================================================================
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "driver/gpio.h"

// ---------- 1. Pines de la ESP32-S3 ----------
const int PIN_LED      = 5;    // LED verde (si su cable quedo en el 6.o pin de la fila TX, poner 4)
const int PIN_SENSOR   = 1;    // SIG del TEMT6000   -> J1 pin 6 (ADC1)
const int PIN_BOTON1   = 6;    // SW1 - MEDIR        -> J2 pin 1
const int PIN_BOTON2   = 7;    // SW2 - DETENER      -> J2 pin 2
const int PIN_SDA      = 8;    // OLED SDA           -> J2 pin 4
const int PIN_SCL      = 9;    // OLED SCL           -> J2 pin 5

// ---------- 2. Pantalla OLED ----------
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* clock=*/ PIN_SCL, /* data=*/ PIN_SDA);

// ---------- 3. Parametros de la medicion ----------
const int NUM_LECTURAS     = 100;   // lecturas que se promedian (mas = mas estable)
const int TIEMPO_LED_MS    = 300;   // espera para que el LED se estabilice
const int MIN_DIFERENCIA   = 15;    // diferencia minima blanco - oscuro
const int LIMITE_SATURADO  = 3900;  // sobre este valor el sensor esta saturado

// Rangos del sensor, del mas sensible al menos sensible
adc_attenuation_t rangos[4] = {ADC_0db, ADC_2_5db, ADC_6db, ADC_11db};
const char* nombreRango[4]  = {"0-1 V", "0-1,3 V", "0-1,8 V", "0-3,1 V"};
int rangoActual = 0;

// ---------- 4. Variables ----------
float lecturaOscuro = 0;    // LED apagado
float lecturaBlanco = 0;    // LED encendido con la cubeta de blanco (100 %)
float transmitancia = 0;    // ultimo resultado en %

// Estados del equipo
const int ESPERANDO         = 0;
const int ESPERANDO_MUESTRA = 1;
const int MIDIENDO          = 2;
const int DETENIDO          = 3;
int estado = ESPERANDO;


// =====================================================================
//  FUNCIONES DE APOYO
// =====================================================================

// Lee el sensor varias veces y entrega el promedio
float leerSensorPromedio() {
  long suma = 0;
  for (int i = 0; i < NUM_LECTURAS; i++) {
    suma = suma + analogRead(PIN_SENSOR);
    delay(2);
  }
  return suma / (float)NUM_LECTURAS;
}

// Cambia el rango (sensibilidad) del sensor
void usarRango(int r) {
  rangoActual = r;
  analogSetPinAttenuation(PIN_SENSOR, rangos[r]);
  delay(20);
  analogRead(PIN_SENSOR);   // primera lectura descartada
}

// Devuelve true si el boton se presiono (con antirrebote simple)
bool botonPresionado(int pin) {
  if (digitalRead(pin) == LOW) {
    delay(50);
    if (digitalRead(pin) == LOW) {
      while (digitalRead(pin) == LOW) {
        delay(10);
      }
      return true;
    }
  }
  return false;
}

// Muestra hasta 3 lineas de texto en la pantalla
void mostrarTexto(const char* linea1, const char* linea2, const char* linea3) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 12, linea1);
  u8g2.drawStr(0, 30, linea2);
  u8g2.drawStr(0, 48, linea3);
  u8g2.sendBuffer();
}

// Muestra la transmitancia en grande
void mostrarTransmitancia(float valor, const char* textoAbajo) {
  char numero[16];
  sprintf(numero, "%.1f %%", valor);

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 12, "Transmitancia:");
  u8g2.setFont(u8g2_font_logisoso20_tf);
  u8g2.drawStr(0, 42, numero);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 62, textoAbajo);
  u8g2.sendBuffer();
}


// =====================================================================
//  ETAPAS DEL PROCESO
// =====================================================================

// Paso A: calibracion de blanco (con la cubeta de blanco puesta)
void calibrarBlanco() {
  Serial.println("==============================");
  Serial.println("CALIBRACION DE BLANCO");
  mostrarTexto("Calibrando blanco...", "Buscando rango", "No abrir la tapa");

  // A1. Elegir el rango mas sensible que no se sature con el LED encendido
  digitalWrite(PIN_LED, HIGH);
  delay(TIEMPO_LED_MS);
  int rangoElegido = 3;
  for (int r = 0; r < 4; r++) {
    usarRango(r);
    float prueba = leerSensorPromedio();
    Serial.print("Rango ");  Serial.print(nombreRango[r]);
    Serial.print(" -> ");    Serial.println(prueba);
    if (prueba < LIMITE_SATURADO) {
      rangoElegido = r;
      break;
    }
  }
  usarRango(rangoElegido);
  Serial.print("Rango elegido: ");  Serial.println(nombreRango[rangoElegido]);

  // A2. Lectura con el LED encendido (100 %)
  mostrarTexto("Calibrando blanco...", "Midiendo blanco", "No abrir la tapa");
  lecturaBlanco = leerSensorPromedio();

  // A3. Lectura con el LED apagado (luz residual)
  mostrarTexto("Calibrando blanco...", "Midiendo oscuro", "No abrir la tapa");
  digitalWrite(PIN_LED, LOW);
  delay(TIEMPO_LED_MS);
  lecturaOscuro = leerSensorPromedio();

  float diferencia = lecturaBlanco - lecturaOscuro;
  Serial.print("Oscuro: ");      Serial.println(lecturaOscuro);
  Serial.print("Blanco: ");      Serial.println(lecturaBlanco);
  Serial.print("Diferencia: ");  Serial.println(diferencia);

  // A4. Revisar que la calibracion tenga sentido
  if (diferencia < MIN_DIFERENCIA) {
    Serial.println("ERROR: llega muy poca luz del LED al sensor");
    mostrarTexto("ERROR: poca luz", "Revise LED y sensor", "MEDIR = reintentar");
    estado = ESPERANDO;
    return;
  }
  if (lecturaBlanco >= LIMITE_SATURADO) {
    Serial.println("AVISO: sensor saturado incluso en el rango mayor");
    mostrarTexto("AVISO: saturado", "Demasiada luz", "MEDIR = reintentar");
    estado = ESPERANDO;
    return;
  }

  // A5. Calibracion lista
  Serial.println("Calibracion lista");
  mostrarTexto("Blanco listo!", "Ponga la muestra", "y presione MEDIR");
  estado = ESPERANDO_MUESTRA;
}

// Paso B: medir la muestra y calcular la transmitancia
void medirMuestra() {
  float lecturaMuestra = leerSensorPromedio();

  // T = (I_muestra - I_oscuro) / (I_blanco - I_oscuro) x 100
  transmitancia = (lecturaMuestra - lecturaOscuro) / (lecturaBlanco - lecturaOscuro) * 100.0;

  if (transmitancia < 0) {
    transmitancia = 0;
  }

  Serial.print("Muestra: ");      Serial.print(lecturaMuestra);
  Serial.print("  |  T = ");      Serial.print(transmitancia, 1);
  Serial.println(" %");

  if (transmitancia > 105) {
    Serial.println("AVISO: T mayor a 100% -> recalibrar el blanco");
    mostrarTransmitancia(transmitancia, "Recalibre (boton 1)");
  } else {
    mostrarTransmitancia(transmitancia, "DETENER = boton 2");
  }
}


// =====================================================================
//  SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("==============================");
  Serial.println("FOTOMETRO PORTATIL - inicio");

  // 1. Configurar pines
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  // LED mas fuerte (~20 mA). Si el LED esta directo a la S3 sin resistencia, no subir de CAP_2
  gpio_set_drive_capability((gpio_num_t)PIN_LED, GPIO_DRIVE_CAP_2);
  pinMode(PIN_BOTON1, INPUT_PULLUP);
  pinMode(PIN_BOTON2, INPUT_PULLUP);

  // 2. Configurar el ADC (12 bits: valores de 0 a 4095)
  analogReadResolution(12);
  usarRango(3);

  // 3. Iniciar la pantalla
  Wire.begin(PIN_SDA, PIN_SCL);
  u8g2.begin();

  mostrarTexto("FOTOMETRO PORTATIL", "Ponga el blanco", "y presione MEDIR");
  estado = ESPERANDO;
}


// =====================================================================
//  LOOP
// =====================================================================
void loop() {

  // 1. Esperando: el boton 1 inicia la calibracion de blanco
  if (estado == ESPERANDO || estado == DETENIDO) {
    if (botonPresionado(PIN_BOTON1)) {
      calibrarBlanco();
    }
  }

  // 2. Blanco listo: el boton 1 empieza a medir la muestra
  else if (estado == ESPERANDO_MUESTRA) {
    if (botonPresionado(PIN_BOTON1)) {
      Serial.println("==============================");
      Serial.println("MIDIENDO MUESTRA");
      digitalWrite(PIN_LED, HIGH);
      delay(TIEMPO_LED_MS);
      estado = MIDIENDO;
    }
    if (botonPresionado(PIN_BOTON2)) {
      estado = ESPERANDO;
      mostrarTexto("Cancelado", "Ponga el blanco", "y presione MEDIR");
    }
  }

  // 3. Midiendo: actualiza la transmitancia hasta que se presione el boton 2
  else if (estado == MIDIENDO) {
    medirMuestra();

    for (int i = 0; i < 50; i++) {
      if (botonPresionado(PIN_BOTON2)) {
        digitalWrite(PIN_LED, LOW);
        estado = DETENIDO;
        Serial.println("Medicion detenida");
        Serial.print("Resultado final: T = ");
        Serial.print(transmitancia, 1);
        Serial.println(" %");
        mostrarTransmitancia(transmitancia, "MEDIR = nueva muestra");
        break;
      }
      delay(10);
    }
  }
}