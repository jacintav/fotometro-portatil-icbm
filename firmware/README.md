# Firmware del fotómetro portátil  

Código del ESP32-S3 SuperMini para el fotómetro portátil (grupo 8). Toda la lógica corre en el microcontrolador: calibra el blanco, mide la muestra, calcula la transmitancia y la muestra en la pantalla OLED, sin necesidad de un computador ni de una aplicación externa.

Archivo principal: codigo_fotometro/codigo_fotometro.ino

Placa y conexiones

El ESP32-S3 SuperMini se conecta con cables a los headers de la PCB v1.1 (diseñada para un ESP32-C3 SuperMini). Cada pin del S3 va al pin de la PCB indicado:

Señal	Pin del ESP32-S3	Conector de la PCB
LED verde	GPIO5	J1 pin 4
Sensor TEMT6000 (SIG, ADC1)	GPIO1	J1 pin 6
Pulsador MEDIR (SW1)	GPIO6	J2 pin 1
Pulsador DETENER (SW2)	GPIO7	J2 pin 2
OLED SDA	GPIO8	J2 pin 4
OLED SCL	GPIO9	J2 pin 5
Herramientas y dependencias
Arduino IDE con el paquete de placas ESP32 de Espressif
Librería U8g2 (Gestor de bibliotecas del IDE)
Wire y driver/gpio.h vienen incluidos con el paquete de la placa
Configuración
Placa en el IDE: ESP32S3 Dev Module
Pantalla OLED de 128x64 por I2C, controlador SH1106. Si se ve de cabeza, cambiar U8G2_R0 por U8G2_R2.
ADC de 12 bits (0 a 4095) con atenuación de 0 dB (rango aproximado de 0 a 1,1 V).
Monitor serial a 115200 baudios (opcional, solo para depuración).

Parámetros ajustables al inicio del código:

Constante	Valor	Función
NUM_LECTURAS	300	Lecturas que se promedian en la calibración
TIEMPO_LED_MS	300 ms	Espera para que el LED se estabilice
MIN_DIFERENCIA	5	Señal mínima del LED (blanco menos oscuro) para aceptar la calibración
LIMITE_SATURACION	3500	Valor del ADC desde el que se considera saturado
INTERVALO_PROMEDIO_MS	5000 ms	Duración de cada medición
Compilar y cargar
Abrir firmware/codigo_fotometro/codigo_fotometro.ino en el Arduino IDE.
Instalar la librería U8g2.
Seleccionar la placa y el puerto.
Compilar y cargar.
Funcionamiento

El programa es una máquina de tres estados:

ESPERANDO: la pantalla pide poner el blanco. Al presionar MEDIR se hace la calibración de blanco.
ESPERANDO_MUESTRA: el blanco quedó calibrado. Al presionar MEDIR empieza la medición. DETENER cancela.
MIDIENDO: cada 5 s se cierra una medición y se muestra su transmitancia. Al presionar DETENER se muestra el promedio total de la sesión y se vuelve al inicio.

Calibración de blanco (calibrarBlanco): se promedian 300 lecturas con el LED apagado (luz residual, lecturaOscuro) y otras 300 con el LED encendido sobre la cubeta de blanco (lecturaBlanco).

Transmitancia (medirMuestra):

T (%) = (I_muestra - I_oscuro) / (I_blanco - I_oscuro) x 100

Si T resulta negativa por ruido, se fija en 0.

Recorrido de la señal (del sensor a la pantalla)
leerSensorPromedio() y medirMuestra() leen el sensor con analogRead(PIN_SENSOR).
calibrarBlanco() guarda lecturaOscuro y lecturaBlanco.
medirMuestra() promedia las lecturas de la ventana de 5 s y calcula T con la fórmula anterior.
mostrarMedicion() dibuja T en la pantalla, y detenerMedicion() muestra el promedio total. En ambos casos se imprime lo mismo por el puerto serial.
Mensajes y fallas
Situación	Qué se ve en pantalla
Entra luz con el LED apagado (oscuro mayor o igual a 3500)	ERROR: entra luz
Llega muy poca luz del LED (blanco menos oscuro menor a 5)	ERROR: poca luz LED
Sensor saturado con el LED encendido	AVISO: saturado
DETENER antes de completar los primeros 5 s	Sin mediciones completas

En los tres primeros casos, el equipo vuelve al inicio y se reintenta presionando MEDIR. La pantalla muestra además los valores O (oscuro) y B (blanco) para diagnosticar.
