# Firmware del fotómetro portátil

Código del **ESP32-S3 SuperMini** para el fotómetro portátil (grupo 8). Toda la lógica corre en el microcontrolador: calibra el blanco, mide la muestra, calcula la transmitancia y la muestra en la pantalla OLED, sin necesidad de un computador ni de una aplicación externa. El computador solo entrega energía por USB.

Archivo principal: [`codigo_fotometro/codigo_fotometro.ino`](codigo_fotometro/codigo_fotometro.ino)

## Placa y conexiones

El ESP32-S3 SuperMini se conecta con cables a los headers de la PCB v1.1 (diseñada para un ESP32-C3 SuperMini). Cada pin del S3 va al pin de la PCB indicado:

| Señal | Pin del ESP32-S3 | Conector de la PCB |
|---|---|---|
| LED verde | GPIO5 | J1 pin 4 |
| Sensor TEMT6000 (SIG, ADC1) | GPIO1 | J1 pin 6 |
| Pulsador 1, CALIBRAR (SW1) | GPIO6 | J2 pin 1 |
| Pulsador 2, PLAY/PAUSA (SW2) | GPIO7 | J2 pin 2 |
| OLED SDA | GPIO8 | J2 pin 4 |
| OLED SCL | GPIO9 | J2 pin 5 |

> Nota: la serigrafía de la PCB v1.1 rotula los pulsadores como MEDIR (SW1) y CALIBRAR (SW2). El firmware final usa el pulsador 1 para calibrar y el 2 para play/pausa, como indica la tabla.

## Herramientas y dependencias

- Arduino IDE 2.3.10 con el paquete de placas ESP32 de Espressif
- Librería **U8g2** (Gestor de bibliotecas del IDE)
- `Wire` y `driver/gpio.h` vienen incluidos con el paquete de la placa

## Configuración

- Placa en el IDE: `[por ejemplo, ESP32S3 Dev Module, con "USB CDC On Boot" habilitado. Verificar]`
- Pantalla OLED de 128x64 por I2C, controlador SH1106. Si se ve de cabeza, cambiar `U8G2_R0` por `U8G2_R2`.
- ADC de 12 bits (0 a 4095) con atenuación de 0 dB (rango aproximado de 0 a 1,1 V), para obtener más cuentas por mV con una señal pequeña.
- El pin del LED usa la máxima capacidad de corriente del GPIO (`GPIO_DRIVE_CAP_3`).
- Los pulsadores usan `INPUT_PULLUP` como respaldo de las resistencias de 10 kΩ de la PCB. Están activos en BAJO.
- Monitor serial a 115200 baudios (opcional, solo para depuración y registro).

Parámetros ajustables al inicio del código:

| Constante | Valor | Función |
|---|---|---|
| `NUM_LECTURAS` | 300 | Lecturas que se promedian en la calibración |
| `TIEMPO_LED_MS` | 300 ms | Espera para que el LED se estabilice |
| `MIN_DIFERENCIA` | 5 | Señal mínima del LED (blanco menos oscuro) para aceptar la calibración |
| `LIMITE_SATURACION` | 3500 | Valor del ADC desde el que se considera saturado |
| `INTERVALO_PROMEDIO_MS` | 5000 ms | Duración de cada medición |
| `MAX_GUARDADAS` | 30 | Mediciones que se listan por serial al pausar |

## Compilar y cargar

1. Abrir `firmware/codigo_fotometro/codigo_fotometro.ino` en el Arduino IDE.
2. Instalar la librería U8g2.
3. Seleccionar la placa y el puerto.
4. Compilar y cargar.

## Funcionamiento

El programa es una máquina de cuatro estados:

| Estado | Qué ocurre | Pulsador 1 (CALIBRAR) | Pulsador 2 (PLAY/PAUSA) |
|---|---|---|---|
| `ESPERANDO` | Sin calibrar | Calibra el blanco | No hace nada |
| `ESPERANDO_MUESTRA` | Blanco listo | Recalibra | Inicia las mediciones |
| `MIDIENDO` | Una medición cada 5 s | No hace nada | Pausa y muestra el promedio total |
| `PAUSA` | Muestra el promedio de la muestra | Recalibra | Reanuda con una muestra nueva |

**Calibración de blanco** (`calibrarBlanco`), con agua clara en la cubeta y la caja cerrada: se promedian 300 lecturas con el LED apagado (luz residual, `lecturaOscuro`) y otras 300 con el LED encendido (`lecturaBlanco`, el 100 %). Al calibrar con éxito, la numeración de muestras vuelve a cero.

**Medición** (`medirMuestra`): con el LED encendido, se acumulan lecturas durante 5 s y al cumplirse la ventana se calcula la transmitancia de esa medición. Cada medición se muestra en pantalla y se imprime por serial. Al pausar, se muestra el **promedio total** de la muestra (el promedio de las mediciones). El LED queda encendido durante la pausa para mantener el mismo estado térmico al reanudar.

**Transmitancia:**

```
T (%) = (I_muestra - I_oscuro) / (I_blanco - I_oscuro) x 100
```

Si T resulta negativa por ruido, se fija en 0. Por serial, al pausar, también se informa la absorbancia `A = -log10(T / 100)`.

## Recorrido de la señal (del sensor a la pantalla)

1. **Adquisición:** `analogRead(PIN_SENSOR)` lee el sensor TEMT6000. En la calibración lo hace `leerSensorPromedio()`, y en la medición `medirMuestra()`.
2. **Procesamiento:** `calibrarBlanco()` guarda `lecturaOscuro` y `lecturaBlanco`. `medirMuestra()` acumula las lecturas de la ventana de 5 s (`sumaVentana`, `cuentaVentana`) y calcula T con la fórmula anterior.
3. **Salida:** `mostrarMedicion()` dibuja T en la pantalla, `pausarMedicion()` muestra el promedio total, y ambas imprimen por serial.

## Mensajes de pantalla y fallas

| Situación | Qué se ve en pantalla |
|---|---|
| Inicio | `FOTOMETRO PORTATIL`, `Ponga agua (blanco)`, `y presione CAL (btn1)` |
| Calibrando | `Calibrando blanco...`, `Midiendo oscuro` o `Midiendo blanco`, `No abrir la tapa` |
| Calibración lista | `Blanco listo!`, `Ponga la muestra`, `y presione PLAY (btn2)` |
| Midiendo | `Muestra N  Med M:` con T en %, `Med M+1 en Xs`, `PAUSA = boton 2` |
| Pausa | `PAUSA  Muestra N` con el promedio total, `prom de K medic.`, `PLAY=btn2 CAL=btn1` |
| Pausa antes de 5 s | `PAUSA`, `Sin mediciones` |
| Entra luz con el LED apagado (oscuro mayor o igual a 3500) | `ERROR: entra luz` |
| Llega muy poca luz del LED (blanco menos oscuro menor a 5) | `ERROR: poca luz LED` |
| Sensor saturado con el LED encendido (blanco mayor o igual a 3500) | `AVISO: saturado` |

En los tres errores la pantalla muestra los valores medidos (`O:` oscuro y `B:` blanco) y `CAL = reintentar`, y el equipo vuelve al estado `ESPERANDO`. Si el sensor está desconectado o no llega luz, lo normal es que la diferencia blanco menos oscuro sea menor a 5 y aparezca `ERROR: poca luz LED`.

## Salida por el monitor serial

A 115200 baudios se imprime el avance de cada etapa: los valores de oscuro, blanco y señal del LED al calibrar; cada medición con su número de lecturas, el promedio del ADC y T; y, al pausar, la lista de mediciones (T1, T2, ...), el promedio total y la absorbancia.
