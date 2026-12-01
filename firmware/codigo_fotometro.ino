// =====================================================================
//  FOTOMETRO PORTATIL - Grupo 8, Electronica Biomedica UDD
//  ESP32-S3 SuperMini + TEMT6000 + LED verde + OLED SH1106 (U8g2)
//  La S3 se conecta a la PCB con cables (ver tabla de conexiones)
// =====================================================================
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "driver/gpio.h"

// ---------- 1. Pines de la ESP32-S3 ----------
const int PIN_LED      = 5;    // LED verde          -> J1 pin 4
const int PIN_SENSOR   = 1;    // SIG del TEMT6000   -> J1 pin 6 (ADC1)
const int PIN_BOTON1   = 6;    // SW1 - MEDIR        -> J2 pin 1
const int PIN_BOTON2   = 7;    // SW2 - DETENER      -> J2 pin 2
const int PIN_SDA      = 8;    // OLED SDA           -> J2 pin 4
const int PIN_SCL      = 9;    // OLED SCL           -> J2 pin 5

// ---------- 2. Pantalla OLED ----------
// Si la pantalla se ve de cabeza, cambiar U8G2_R0 por U8G2_R2.
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* clock=*/ PIN_SCL, /* data=*/ PIN_SDA);

// ---------- 3. Parametros de la medicion ----------
const int NUM_LECTURAS          = 300;    // lecturas que se promedian en la calibracion
const int TIEMPO_LED_MS         = 300;    // espera para que el LED se estabilice
const int MIN_DIFERENCIA        = 5;      // diferencia minima blanco - oscuro (la senal actual es ~16 cuentas)
const int LIMITE_SATURACION     = 3500;   // cerca de este valor el ADC ya no es lineal
const int PANTALLA_OFF_MS       = 1500;   // tiempo con la pantalla apagada al detener
const int RESULTADO_MS          = 6000;   // tiempo que se muestra el promedio total al detener
const unsigned long INTERVALO_PROMEDIO_MS = 5000;   // duracion de cada medicion

// ---------- 4. Variables ----------
float lecturaOscuro = 0;    // LED apagado (luz residual de la caja)
float lecturaBlanco = 0;    // LED encendido con la cubeta de blanco (100 %)
float transmitancia = 0;    // promedio de la ultima medicion completa, en %

// Estados del equipo
const int ESPERANDO         = 0;   // espera que se presione el boton 1
const int ESPERANDO_MUESTRA = 1;   // blanco listo, espera que pongan la muestra
const int MIDIENDO          = 2;   // LED encendido, midiendo la muestra
int estado = ESPERANDO;

// Ventana de promedio (modo MIDIENDO)
long          sumaVentana    = 0;      // suma de las lecturas de la ventana actual
long          cuentaVentana  = 0;      // cuantas lecturas lleva la ventana
unsigned long inicioVentana  = 0;      // cuando empezo la ventana actual
int           segMostrados   = -1;     // ultimo contador de segundos dibujado
int           pulsosDetener  = 0;      // lecturas seguidas con DETENER apretado

// Registro de mediciones de la sesion
int   numMediciones   = 0;     // mediciones completas (de 5 s) hasta ahora
float sumaPromedios   = 0;     // suma de los promedios (T en %) de cada medicion


// =====================================================================
//  FUNCIONES DE APOYO
// =====================================================================

// Lee el sensor varias veces y entrega el promedio (se usa en la calibracion)
float leerSensorPromedio() {
  long suma = 0;
  for (int i = 0; i < NUM_LECTURAS; i++) {
    suma = suma + analogRead(PIN_SENSOR);
    delay(2);
  }
  return suma / (float)NUM_LECTURAS;
}

// Devuelve true si el boton se presiono (con antirrebote simple)
bool botonPresionado(int pin) {
  if (digitalRead(pin) == LOW) {          // los botones tienen pull-up: presionado = LOW
    delay(50);                            // antirrebote
    if (digitalRead(pin) == LOW) {
      unsigned long inicio = millis();
      while (digitalRead(pin) == LOW) {   // espera a que se suelte...
        if (millis() - inicio > 1500) break;   // ...pero no se queda pegado para siempre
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

// Pantalla de medicion: numero de medicion, su promedio y segundos para la siguiente
void mostrarMedicion(int segRestantes) {
  char arriba[24];
  char numero[16];
  char abajo[24];

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);

  if (numMediciones > 0) {
    snprintf(arriba, sizeof(arriba), "Medicion %d:", numMediciones);
    u8g2.drawStr(0, 10, arriba);
    sprintf(numero, "%.1f %%", transmitancia);
    u8g2.setFont(u8g2_font_logisoso20_tf);
    u8g2.drawStr(0, 38, numero);
  } else {
    u8g2.drawStr(0, 10, "Medicion 1:");
    u8g2.drawStr(0, 32, "Promediando...");
  }

  u8g2.setFont(u8g2_font_6x10_tf);
  snprintf(abajo, sizeof(abajo), "Medicion %d en %ds", numMediciones + 1, segRestantes);
  u8g2.drawStr(0, 50, abajo);
  u8g2.drawStr(0, 62, "DETENER = boton 2");
  u8g2.sendBuffer();
}

// Detiene la medicion: muestra el promedio total, apaga la pantalla y vuelve al inicio
void detenerMedicion() {
  digitalWrite(PIN_LED, LOW);

  // espera a que se suelte el boton (maximo 1,5 s)
  unsigned long inicio = millis();
  while (digitalRead(PIN_BOTON2) == LOW && millis() - inicio < 1500) {
    delay(10);
  }

  Serial.println("------------------------------");
  Serial.println("Medicion detenida (boton DETENER)");

  // promedio total = promedio de los promedios de cada medicion
  if (numMediciones > 0) {
    float promedioTotal = sumaPromedios / numMediciones;
    char numero[16];
    char abajo[24];

    Serial.print("PROMEDIO TOTAL de ");  Serial.print(numMediciones);
    Serial.print(" mediciones: T = ");   Serial.print(promedioTotal, 1);
    Serial.println(" %");

    sprintf(numero, "%.1f %%", promedioTotal);
    snprintf(abajo, sizeof(abajo), "de %d mediciones", numMediciones);

    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 10, "PROMEDIO TOTAL:");
    u8g2.setFont(u8g2_font_logisoso20_tf);
    u8g2.drawStr(0, 38, numero);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 56, abajo);
    u8g2.sendBuffer();
  } else {
    Serial.println("Sin mediciones completas (se detuvo antes de 5 s)");
    mostrarTexto("Sin mediciones", "completas", "(menos de 5 s)");
  }
  delay(RESULTADO_MS);

  // apaga la pantalla un momento
  u8g2.clearBuffer();
  u8g2.sendBuffer();
  u8g2.setPowerSave(1);
  delay(PANTALLA_OFF_MS);

  // la enciende y vuelve al mensaje inicial
  u8g2.setPowerSave(0);
  mostrarTexto("FOTOMETRO PORTATIL", "Ponga el blanco", "y presione MEDIR");
  estado = ESPERANDO;
}


// =====================================================================
//  ETAPAS DEL PROCESO
// =====================================================================

// Paso A: calibracion de blanco (con la cubeta de blanco puesta y la caja cerrada)
void calibrarBlanco() {
  char texto[24];

  Serial.println("==============================");
  Serial.println("CALIBRACION DE BLANCO");

  // A1. Lectura con el LED apagado (luz residual de la caja)
  mostrarTexto("Calibrando blanco...", "Midiendo oscuro", "No abrir la tapa");
  digitalWrite(PIN_LED, LOW);
  delay(TIEMPO_LED_MS);
  lecturaOscuro = leerSensorPromedio();

  // A2. Lectura con el LED encendido (100 % de transmitancia)
  mostrarTexto("Calibrando blanco...", "Midiendo blanco", "No abrir la tapa");
  digitalWrite(PIN_LED, HIGH);
  delay(TIEMPO_LED_MS);
  lecturaBlanco = leerSensorPromedio();
  digitalWrite(PIN_LED, LOW);

  float senalLed = lecturaBlanco - lecturaOscuro;   // luz que viene solo del LED

  Serial.print("Oscuro (LED apagado): ");   Serial.println(lecturaOscuro);
  Serial.print("Blanco (LED encendido): "); Serial.println(lecturaBlanco);
  Serial.print("Senal del LED (B-O): ");    Serial.println(senalLed);

  // A3. Revisar que la calibracion tenga sentido
  if (lecturaOscuro >= LIMITE_SATURACION) {
    Serial.println("ERROR: sensor saturado SIN el LED (entra luz ambiente)");
    snprintf(texto, sizeof(texto), "O:%d B:%d", (int)lecturaOscuro, (int)lecturaBlanco);
    mostrarTexto("ERROR: entra luz", texto, "MEDIR = reintentar");
    estado = ESPERANDO;
    return;
  }
  if (senalLed < MIN_DIFERENCIA) {
    Serial.println("ERROR: llega muy poca luz del LED al sensor");
    snprintf(texto, sizeof(texto), "O:%d B:%d", (int)lecturaOscuro, (int)lecturaBlanco);
    mostrarTexto("ERROR: poca luz LED", texto, "MEDIR = reintentar");
    estado = ESPERANDO;
    return;
  }
  if (lecturaBlanco >= LIMITE_SATURACION) {
    Serial.println("AVISO: sensor saturado");
    snprintf(texto, sizeof(texto), "O:%d B:%d", (int)lecturaOscuro, (int)lecturaBlanco);
    mostrarTexto("AVISO: saturado", texto, "MEDIR = reintentar");
    estado = ESPERANDO;
    return;
  }

  // A4. Calibracion lista
  Serial.println("Calibracion lista");
  mostrarTexto("Blanco listo!", "Ponga la muestra", "y presione MEDIR");
  estado = ESPERANDO_MUESTRA;
}

// Paso B: inicia la sesion de medicion (reinicia contadores y ventana)
void iniciarMedicion() {
  Serial.println("==============================");
  Serial.println("MIDIENDO MUESTRA (una medicion cada 5 s)");

  digitalWrite(PIN_LED, HIGH);     // el LED irradia la muestra
  delay(TIEMPO_LED_MS);

  sumaVentana    = 0;
  cuentaVentana  = 0;
  transmitancia  = 0;
  numMediciones  = 0;
  sumaPromedios  = 0;
  pulsosDetener  = 0;
  segMostrados   = -1;
  inicioVentana  = millis();
  estado = MIDIENDO;
}

// Paso C: una pasada de medicion. Acumula lecturas, revisa DETENER y,
// al cumplirse los 5 s, cierra la medicion y registra su promedio.
void medirMuestra() {
  // acumula una lectura
  sumaVentana += analogRead(PIN_SENSOR);
  cuentaVentana++;

  // DETENER: pulsacion real si se mantiene ~16 ms seguidos
  if (digitalRead(PIN_BOTON2) == LOW) {
    pulsosDetener++;
    if (pulsosDetener >= 8) {
      detenerMedicion();
      return;
    }
  } else {
    pulsosDetener = 0;
  }

  delay(2);

  unsigned long transcurrido = millis() - inicioVentana;

  // se cumplieron los 5 s: cierra la medicion
  if (transcurrido >= INTERVALO_PROMEDIO_MS) {
    float lecturaPromedio = sumaVentana / (float)cuentaVentana;

    // T = (I_muestra - I_oscuro) / (I_blanco - I_oscuro) x 100
    transmitancia = (lecturaPromedio - lecturaOscuro) / (lecturaBlanco - lecturaOscuro) * 100.0;
    if (transmitancia < 0) {
      transmitancia = 0;   // no puede ser negativa (ruido)
    }

    numMediciones++;
    sumaPromedios += transmitancia;

    Serial.print("Medicion ");        Serial.print(numMediciones);
    Serial.print(" (");               Serial.print(cuentaVentana);
    Serial.print(" lecturas): ");     Serial.print(lecturaPromedio, 2);
    Serial.print("  |  T = ");        Serial.print(transmitancia, 1);
    Serial.println(" %");

    // empieza una nueva ventana
    sumaVentana   = 0;
    cuentaVentana = 0;
    inicioVentana = millis();
    segMostrados  = -1;     // fuerza redibujar la pantalla
    transcurrido  = 0;
  }

  // actualiza la pantalla solo cuando cambia el contador de segundos
  int segRestantes = (int)((INTERVALO_PROMEDIO_MS - transcurrido + 999) / 1000);
  if (segRestantes != segMostrados) {
    segMostrados = segRestantes;
    mostrarMedicion(segRestantes);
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
  gpio_set_drive_capability((gpio_num_t)PIN_LED, GPIO_DRIVE_CAP_3);   // maxima corriente del pin del LED
  pinMode(PIN_BOTON1, INPUT_PULLUP);   // la PCB ya tiene pull-up de 10k, esto es un respaldo
  pinMode(PIN_BOTON2, INPUT_PULLUP);

  // 2. Configurar el ADC (12 bits: valores de 0 a 4095)
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SENSOR, ADC_0db);   // rango ~0 a 1,1 V: mas cuentas por mV con senal chica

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
  if (estado == ESPERANDO) {
    if (botonPresionado(PIN_BOTON1)) {
      calibrarBlanco();
    }
  }

  // 2. Blanco listo: el boton 1 empieza a medir la muestra
  else if (estado == ESPERANDO_MUESTRA) {
    if (botonPresionado(PIN_BOTON1)) {
      iniciarMedicion();
    }
    else if (botonPresionado(PIN_BOTON2)) {   // cancelar
      estado = ESPERANDO;
      mostrarTexto("Cancelado", "Ponga el blanco", "y presione MEDIR");
    }
  }

  // 3. Midiendo: una medicion cada 5 s hasta que se presione el boton 2
  else if (estado == MIDIENDO) {
    medirMuestra();
  }
}