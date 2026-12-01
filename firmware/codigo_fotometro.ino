// =====================================================================
//  FOTOMETRO PORTATIL - Grupo 8, Electronica Biomedica UDD
//  ESP32-S3 SuperMini + TEMT6000 + LED verde + OLED SH1106 (U8g2)
//  La S3 se conecta a la PCB con cables (ver tabla de conexiones)
//
//  Boton 1 (SW1) = CALIBRAR blanco (con agua clara)
//  Boton 2 (SW2) = PLAY / PAUSA: inicia las mediciones, las pausa
//                  mostrando el promedio total, y las reanuda
// =====================================================================
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "driver/gpio.h"

// ---------- 1. Pines de la ESP32-S3 ----------
const int PIN_LED      = 5;    // LED verde          -> J1 pin 4
const int PIN_SENSOR   = 1;    // SIG del TEMT6000   -> J1 pin 6 (ADC1)
const int PIN_BOTON1   = 6;    // SW1 - CALIBRAR     -> J2 pin 1
const int PIN_BOTON2   = 7;    // SW2 - PLAY/PAUSA   -> J2 pin 2
const int PIN_SDA      = 8;    // OLED SDA           -> J2 pin 4
const int PIN_SCL      = 9;    // OLED SCL           -> J2 pin 5

// ---------- 2. Pantalla OLED ----------
// Si la pantalla se ve de cabeza, cambiar U8G2_R0 por U8G2_R2.
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* clock=*/ PIN_SCL, /* data=*/ PIN_SDA);

// ---------- 3. Parametros de la medicion ----------
const int NUM_LECTURAS          = 300;    // lecturas que se promedian en la calibracion
const int TIEMPO_LED_MS         = 300;    // espera para que el LED se estabilice
const int MIN_DIFERENCIA        = 5;      // diferencia minima blanco - oscuro (si no, hay un problema)
const int LIMITE_SATURACION     = 3500;   // cerca de este valor el ADC ya no es lineal
const unsigned long INTERVALO_PROMEDIO_MS = 5000;   // duracion de cada medicion
const int MAX_GUARDADAS         = 30;     // mediciones que se listan por serial al pausar

// ---------- 4. Variables ----------
float lecturaOscuro = 0;    // LED apagado (luz residual de la caja)
float lecturaBlanco = 0;    // LED encendido con la cubeta de blanco (100 %)
float transmitancia = 0;    // promedio de la ultima medicion completa, en %

// Estados del equipo
const int ESPERANDO         = 0;   // sin calibrar: el boton 1 calibra el blanco
const int ESPERANDO_MUESTRA = 1;   // blanco listo: boton 2 = PLAY, boton 1 = recalibrar
const int MIDIENDO          = 2;   // midiendo: boton 2 = PAUSA
const int PAUSA             = 3;   // en pausa: boton 2 = PLAY, boton 1 = recalibrar
int estado = ESPERANDO;

// Ventana de promedio (modo MIDIENDO)
long          sumaVentana    = 0;      // suma de las lecturas de la ventana actual
long          cuentaVentana  = 0;      // cuantas lecturas lleva la ventana
unsigned long inicioVentana  = 0;      // cuando empezo la ventana actual
int           segMostrados   = -1;     // ultimo contador de segundos dibujado
int           pulsosBoton2   = 0;      // lecturas seguidas con el boton 2 apretado

// Registro de la muestra actual
int   numMuestra      = 0;             // muestras terminadas (se cuenta al pausar)
int   numMediciones   = 0;             // mediciones completas (de 5 s) de la muestra actual
float sumaPromedios   = 0;             // suma de los promedios (T en %) de cada medicion
float tMediciones[MAX_GUARDADAS];      // T de cada medicion (para listarlas por serial)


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

// Pantalla de medicion: muestra, numero de medicion, su promedio y segundos para la siguiente
void mostrarMedicion(int segRestantes) {
  char arriba[24];
  char numero[16];
  char abajo[24];

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);

  if (numMediciones > 0) {
    snprintf(arriba, sizeof(arriba), "Muestra %d  Med %d:", numMuestra + 1, numMediciones);
    u8g2.drawStr(0, 10, arriba);
    sprintf(numero, "%.1f %%", transmitancia);
    u8g2.setFont(u8g2_font_logisoso20_tf);
    u8g2.drawStr(0, 38, numero);
  } else {
    snprintf(arriba, sizeof(arriba), "Muestra %d  Med 1:", numMuestra + 1);
    u8g2.drawStr(0, 10, arriba);
    u8g2.drawStr(0, 32, "Promediando...");
  }

  u8g2.setFont(u8g2_font_6x10_tf);
  snprintf(abajo, sizeof(abajo), "Med %d en %ds", numMediciones + 1, segRestantes);
  u8g2.drawStr(0, 50, abajo);
  u8g2.drawStr(0, 62, "PAUSA = boton 2");
  u8g2.sendBuffer();
}

// Pausa: muestra el promedio total de la muestra (promedio de los promedios).
// El LED queda encendido para mantener el mismo estado termico al reanudar.
void pausarMedicion() {
  // espera a que se suelte el boton (maximo 1,5 s)
  unsigned long inicio = millis();
  while (digitalRead(PIN_BOTON2) == LOW && millis() - inicio < 1500) {
    delay(10);
  }

  Serial.println("------------------------------");

  if (numMediciones > 0) {
    numMuestra++;
    float promedioTotal = sumaPromedios / numMediciones;
    char arriba[24];
    char numero[16];
    char abajo[24];

    // lista las mediciones para rellenar la tabla (T1, T2, T3...)
    Serial.print("MUESTRA ");  Serial.print(numMuestra);
    Serial.print(" - PAUSA. Mediciones: ");
    int mostrar = numMediciones;
    if (mostrar > MAX_GUARDADAS) mostrar = MAX_GUARDADAS;
    for (int i = 0; i < mostrar; i++) {
      Serial.print("T");  Serial.print(i + 1);
      Serial.print("=");  Serial.print(tMediciones[i], 1);
      Serial.print("  ");
    }
    Serial.println();

    Serial.print("PROMEDIO TOTAL de ");  Serial.print(numMediciones);
    Serial.print(" mediciones: T = ");   Serial.print(promedioTotal, 1);
    Serial.print(" %");
    if (promedioTotal > 0) {
      Serial.print("  |  A = ");
      Serial.print(-log10(promedioTotal / 100.0), 3);
    }
    Serial.println();

    snprintf(arriba, sizeof(arriba), "PAUSA  Muestra %d", numMuestra);
    sprintf(numero, "%.1f %%", promedioTotal);
    snprintf(abajo, sizeof(abajo), "prom de %d medic.", numMediciones);

    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 10, arriba);
    u8g2.setFont(u8g2_font_logisoso20_tf);
    u8g2.drawStr(0, 38, numero);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 50, abajo);
    u8g2.drawStr(0, 62, "PLAY=btn2 CAL=btn1");
    u8g2.sendBuffer();
  } else {
    Serial.println("PAUSA: sin mediciones completas (menos de 5 s)");
    mostrarTexto("PAUSA", "Sin mediciones", "PLAY=btn2 CAL=btn1");
  }

  estado = PAUSA;
}


// =====================================================================
//  ETAPAS DEL PROCESO
// =====================================================================

// Paso A: calibracion de blanco (con agua clara en la cubeta y la caja cerrada)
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
    mostrarTexto("ERROR: entra luz", texto, "CAL = reintentar");
    estado = ESPERANDO;
    return;
  }
  if (senalLed < MIN_DIFERENCIA) {
    Serial.println("ERROR: llega muy poca luz del LED al sensor");
    snprintf(texto, sizeof(texto), "O:%d B:%d", (int)lecturaOscuro, (int)lecturaBlanco);
    mostrarTexto("ERROR: poca luz LED", texto, "CAL = reintentar");
    estado = ESPERANDO;
    return;
  }
  if (lecturaBlanco >= LIMITE_SATURACION) {
    Serial.println("AVISO: sensor saturado");
    snprintf(texto, sizeof(texto), "O:%d B:%d", (int)lecturaOscuro, (int)lecturaBlanco);
    mostrarTexto("AVISO: saturado", texto, "CAL = reintentar");
    estado = ESPERANDO;
    return;
  }

  // A4. Calibracion lista: la numeracion de muestras parte de cero
  numMuestra = 0;
  Serial.println("Calibracion lista");
  mostrarTexto("Blanco listo!", "Ponga la muestra", "y presione PLAY (btn2)");
  estado = ESPERANDO_MUESTRA;
}

// Paso B: inicia (o reanuda) las mediciones con una muestra nueva
void iniciarMedicion() {
  Serial.println("==============================");
  Serial.print("MIDIENDO MUESTRA ");
  Serial.print(numMuestra + 1);
  Serial.println(" (una medicion cada 5 s)");

  digitalWrite(PIN_LED, HIGH);     // el LED irradia la muestra
  delay(TIEMPO_LED_MS);

  sumaVentana    = 0;
  cuentaVentana  = 0;
  transmitancia  = 0;
  numMediciones  = 0;
  sumaPromedios  = 0;
  pulsosBoton2   = 0;
  segMostrados   = -1;
  inicioVentana  = millis();
  estado = MIDIENDO;
}

// Paso C: una pasada de medicion. Acumula lecturas, revisa el boton de pausa y,
// al cumplirse los 5 s, cierra la medicion y registra su promedio.
void medirMuestra() {
  // acumula una lectura
  sumaVentana += analogRead(PIN_SENSOR);
  cuentaVentana++;

  // PAUSA: pulsacion real si se mantiene ~16 ms seguidos
  if (digitalRead(PIN_BOTON2) == LOW) {
    pulsosBoton2++;
    if (pulsosBoton2 >= 8) {
      pausarMedicion();
      return;
    }
  } else {
    pulsosBoton2 = 0;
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

    if (numMediciones < MAX_GUARDADAS) {
      tMediciones[numMediciones] = transmitancia;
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

  mostrarTexto("FOTOMETRO PORTATIL", "Ponga agua (blanco)", "y presione CAL (btn1)");
  estado = ESPERANDO;
}


// =====================================================================
//  LOOP
// =====================================================================
void loop() {

  // 1. Sin calibrar: el boton 1 calibra el blanco
  if (estado == ESPERANDO) {
    if (botonPresionado(PIN_BOTON1)) {
      calibrarBlanco();
    }
  }

  // 2. Blanco listo o en pausa: boton 2 = PLAY, boton 1 = recalibrar
  else if (estado == ESPERANDO_MUESTRA || estado == PAUSA) {
    if (botonPresionado(PIN_BOTON2)) {
      iniciarMedicion();
    }
    else if (botonPresionado(PIN_BOTON1)) {
      calibrarBlanco();   // ojo: recalibrar con agua clara
    }
  }

  // 3. Midiendo: una medicion cada 5 s hasta que se apriete el boton 2 (pausa)
  else if (estado == MIDIENDO) {
    medirMuestra();
  }
}