# Fotómetro portátil (ICBM)

Proyecto de integración de Electrónica Biomédica, Universidad del Desarrollo. Grupo 8.

**Equipo:** Ivette Avila, Isidora Hernández y Jacinta Vallejos.

## Descripción

Prototipo educativo de bajo costo que mide la transmitancia relativa de una muestra líquida, para uso en docencia. Un LED verde ilumina la muestra dentro de una cámara oscura y un módulo sensor de luz TEMT6000 mide la luz que la atraviesa. La ESP32-S3 promedia las lecturas y calcula la transmitancia:

T (%) = (I − I_oscuro) / (I₀ − I_oscuro) × 100

donde I₀ es la intensidad medida con el blanco (agua) e I_oscuro es la luz residual medida con el LED apagado.

El equipo se opera de forma autónoma. El computador solo entrega energía por USB-C; la medición, el cálculo y el resultado los hace el propio equipo.

- **SW1 (MEDIR):** la primera vez calibra el blanco y la segunda mide la muestra.
- **SW2 (DETENER):** detiene la medición.
- **Pantalla OLED 0,96" (I2C):** muestra los resultados y los mensajes de calibración y de error.

Se alimenta por USB-C (5 V). El regulador de la ESP32-S3 entrega 3,3 V al sensor y a la pantalla.

Uso exclusivamente formativo; no es un instrumento para análisis clínico.

## Estado y versión

- **Versión presentada:** v2.0 (commit`Version final`)
- **Funciona:** calibración de blanco con resta de luz residual, medición y cálculo de la transmitancia en pantalla, detención con el segundo botón y avisos de poca luz, saturación y recalibración.
- **Pendiente o limitaciones:** crear un software para mejor visualización de datos

Avance del proyecto:

- [x] Esquemático
- [x] Layout de PCB y archivos de fabricación
- [x] Fabricación de la placa
- [x] Firmware
- [x] Armado, caja impresa en 3D y validación funcional

## Qué cambió desde la Parte I y por qué

1. **Sensor:** se cambió el fotodiodo con amplificador por el módulo TEMT6000, que mantiene una salida analógica pero simplifica el circuito.
2. **Interfaz:** se reemplazó el monitor serial por una pantalla OLED y dos botones. El resultado se ve en el propio equipo y el computador solo alimenta.
3. **Microcontrolador y PCB:** la PCB se diseñó para un ESP32-C3, pero el módulo que recibimos fue un ESP32-S3 y además la huella había quedado espejada. Por eso el S3 se conecta con cables a la placa. Fue un aprendizaje importante sobre verificar la orientación de los módulos antes de fabricar.
4. **Firmware:** se agregó la medición de oscuro y la selección automática del rango del sensor, porque la luz del LED era débil.
5. **Mecánica:** se diseñó una caja negra que fija la alineación y aísla la luz ambiente.

## Arquitectura

```mermaid
flowchart LR
    USB[USB-C 5 V, solo energia] --> ESP[ESP32-S3 SuperMini, regulador 3,3 V]
    ESP -- GPIO y resistencia --> LED[LED verde]
    LED --> M[Cubeta en camara oscura]
    M --> S[Sensor TEMT6000]
    S -- voltaje analogico, ADC --> ESP
    ESP -- I2C --> OLED[Pantalla OLED 0,96]
    SW1[Pulsador MEDIR] --> ESP
    SW2[Pulsador DETENER] --> ESP
```

### Componentes principales

| Ref. | Componente | Función |
|---|---|---|
| J1, J2 | Zócalos hembra de 9 pines diseñados para el ESP32-C3 SuperMini. En el prototipo final se usa un ESP32-S3 SuperMini conectado con cables. | Microcontrolador |
| D1 + R1 | LED verde 5 mm + resistencia de 68 Ω | Fuente de luz |
| J3 | Módulo sensor de luz TEMT6000 | Mide la luz transmitida |
| J4 | Pantalla OLED 128×64 0,96" (GND, VCC, SCL, SDA) | Resultados y mensajes |
| R2, R3 | Pull-up I2C de 4,7 kΩ | SDA, SCL |
| SW1, SW2 | Pulsadores 6×6 mm THT (activos en BAJO) | MEDIR, DETENER |
| R4, R5 | Pull-up de los pulsadores de 10 kΩ | SW1, SW2 |
| C1 | Condensador cerámico de 100 nF | Desacoplo de 3,3 V |

### Conexiones entre el ESP32-S3 y la PCB

| Señal | Pin del ESP32-S3 | Conector de la PCB |
|---|---|---|
| LED verde | GPIO5 | J1 pin 4 |
| Sensor TEMT6000 (SIG, ADC1) | GPIO1 | J1 pin 6 |
| Pulsador MEDIR (SW1) | GPIO6 | J2 pin 1 |
| Pulsador DETENER (SW2) | GPIO7 | J2 pin 2 |
| OLED SDA | GPIO8 | J2 pin 4 |
| OLED SCL | GPIO9 | J2 pin 5 |

Archivos principales:

- Esquemático y PCB: [`electronica/kicad/`](electronica/kicad/)
- Archivos de fabricación: [`electronica/outputs/`](electronica/outputs/)
- Firmware: [`firmware/codigo_fotometro/codigo_fotometro.ino`](firmware/codigo_fotometro/codigo_fotometro.ino) (detalle en [`firmware/README.md`](firmware/README.md))
- Caja impresa en 3D: [`docs/caja-3d/`](docs/caja-3d/)

## Firmware

- **Placa:** ESP32-S3 SuperMini
- **Herramientas:** Arduino IDE `[versión]` con el paquete de placas ESP32 de Espressif `[versión]`
- **Dependencias:** librería **U8g2** (Gestor de bibliotecas). `Wire` viene incluida.
- **Configuración:** placa `[por ejemplo, ESP32S3 Dev Module con "USB CDC On Boot" habilitado]`. Pantalla OLED de 128×64 por I2C. Monitor serial a 115200 baudios (opcional).
- **Compilar y cargar:**
  1. Abrir `firmware/codigo_fotometro/codigo_fotometro.ino` en el Arduino IDE.
  2. Instalar la librería U8g2.
  3. Seleccionar la placa y el puerto.
  4. Compilar y cargar.

## Software

No aplica. El sistema funciona sin aplicación externa: toda la lógica corre en el microcontrolador.

## Comprobación inicial

1. Conecta el equipo por USB-C. La pantalla muestra el mensaje de inicio y pide poner el blanco.
2. Pon la cubeta con agua, cierra la caja y presiona **MEDIR**. El equipo calibra el blanco y avisa cuando está listo.
3. Reemplaza el agua por la muestra y presiona **MEDIR** otra vez. La pantalla muestra la transmitancia en porcentaje.
4. Presiona **DETENER** para terminar la medición.
5. Si el equipo avisa que llega poca luz, que el sensor está saturado o que hay que recalibrar, revisa la tapa y la cubeta y vuelve a calibrar.

## PCB

- Placa de 70 × 55 mm con 4 agujeros de montaje M3 (3,2 mm).
- Componentes THT; las pistas van en una sola capa (B.Cu) para fabricarla en la ruteadora CNC.
- Plano de tierra en la cara inferior.
- El DRC de KiCad no arroja errores ni conexiones pendientes.

## Pruebas y evidencia

Resultados de las pruebas de validación: [`docs/pruebas.md`](docs/pruebas.md). Fotos del prototipo y gráficas: [`docs/imagenes/`](docs/imagenes/).

## Condiciones de uso y limitaciones

- Uso educativo, con muestras inocuas (por ejemplo, colorantes). No es un equipo clínico ni de diagnóstico.
- Una sola longitud de onda (la del LED verde).
- Requiere la caja cerrada y una cubeta con blanco para calibrar antes de cada serie de mediciones.
- Se alimenta solo por USB-C (5 V), por lo que depende de esa conexión.

## Estructura del repositorio

```
├── README.md
├── LICENSE
├── docs/
│   ├── datasheets/      Hojas de datos de la OLED y del TEMT6000
│   ├── bitacora.md      Registro de avances del proyecto
│   ├── informes/        Informes de la parte I y la parte II
│   ├── imagenes/        Fotos del prototipo y gráficas
│   ├── pruebas.md       Pruebas de validación
│   └── caja-3d/         Archivos de la caja impresa en 3D
├── electronica/
│   ├── kicad/           Proyecto KiCad (.kicad_pro, .kicad_sch, .kicad_pcb)
│   ├── libraries/       Bibliotecas propias (no se usaron; solo bibliotecas oficiales de KiCad)
│   └── outputs/         PDF del esquemático, Gerber, taladrado, BOM, STEP e imágenes
├── firmware/            Código del ESP32-S3 (versión final)
└── software/            No se usa: el sistema funciona sin aplicación externa
```

## Cómo abrir el diseño

1. Instalar [KiCad](https://www.kicad.org/) (versión 10).
2. Abrir `electronica/kicad/fotometro_portatil_pcb.kicad_pro`.
3. Desde el gestor de proyecto se puede abrir el esquemático y el editor de PCB. Todos los símbolos y footprints son de las bibliotecas oficiales de KiCad, así que no se necesita instalar bibliotecas adicionales.

## Licencia

Distribuido bajo la licencia MIT. Ver [LICENSE](LICENSE).
