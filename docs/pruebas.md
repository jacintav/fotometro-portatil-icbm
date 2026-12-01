# Pruebas de validación

Este documento reúne las dos pruebas con las que se verificaron los requerimientos R1 y R2 del prototipo final: el criterio de aceptación, el procedimiento, la referencia, el resultado obtenido y si el requerimiento se cumple.

## Resumen

| Requerimiento | Criterio de aceptación | Referencia | Resultado | ¿Cumple? |
|---|---|---|---|---|
| **R1.** El equipo calibra el blanco y mide de forma repetible | Agua contra agua: T = 100 ± 3 % en 3 mediciones seguidas | Por definición, el blanco es 100 % | 99,9 %, 99,6 % y 99,7 % | Sí |
| **R2.** La medición responde a la concentración según Beer-Lambert | T baja al subir la concentración y A vs C da R² ≥ 0,95 | Ley de Beer-Lambert (A = ε·l·c) | R² = 0,973 entre 0 y 6,25 % | Sí, en el rango útil |

R1 se comprueba en vivo durante la defensa. R2 se comprueba en vivo con dos muestras y se respalda con la curva completa medida antes.

## Procedimiento

1. Se calibró el blanco con agua pura (la misma agua de la muestra 0), con la caja cerrada.
2. En un frasco grande, del doble de tamaño del frasco de medición, se puso agua hasta unos 2,6 cm de altura y 1 gota de colorante rojo de alimentos. Esa es la **solución madre (100 %)**. Se vertió en el frasco de medición y se midió: es la muestra 1.
3. Para cada muestra siguiente, se devolvió el contenido del frasco de medición al frasco grande, se botó la mitad y se rellenó con agua. Así cada muestra tiene la mitad de la concentración de la anterior, hasta la muestra 10 (0,195 %).
4. Cada muestra se midió 3 veces seguidas (T1, T2, T3). T promedio es el promedio de las tres, y la absorbancia se calculó como A = −log10(T / 100).

## Prueba R1: repetibilidad del blanco

- **Criterio:** T = 100 ± 3 % en 3 mediciones seguidas de agua contra agua.
- **Procedimiento:** con el equipo calibrado con agua pura, se midió esa misma agua 3 veces seguidas.
- **Resultado:** 99,9 %, 99,6 % y 99,7 % (promedio 99,8 %, A = 0,001). Las tres lecturas quedan dentro del intervalo de 97 a 103 %.
- **¿Cumple?** Sí.

## Prueba R2: respuesta a la concentración

- **Criterio:** T baja al subir la concentración y el ajuste lineal de A contra C da R² ≥ 0,95.
- **Referencia:** ley de Beer-Lambert, A = ε·l·c.

### Datos

| Muestra | Conc. relativa | T1 (%) | T2 (%) | T3 (%) | T promedio (%) | A = −log(T/100) | Estado |
|---|---|---|---|---|---|---|---|
| 0 (agua) | 0 % | 99,9 | 99,6 | 99,7 | 99,8 | 0,001 | referencia |
| 1 (madre) | 100 % | 0,1 | 0,1 | 0,1 | 0,1 | no válida | sin señal |
| 2 | 50 % | 0,0 | 0,0 | 0,0 | 0,0 | no calculable | sin señal |
| 3 | 25 % | 0,1 | 0,1 | 0,1 | 0,1 | no válida | sin señal |
| 4 | 12,5 % | 4,2 | 4,2 | 4,0 | 4,1 | no válida | fuera de rango |
| 5 | 6,25 % | 48,1 | 47,6 | 48,1 | 47,9 | 0,319 | utilizable |
| 6 | 3,125 % | 73,6 | 72,1 | 71,1 | 72,3 | 0,141 | utilizable |
| 7 | 1,56 % | 95,2 | 94,7 | 92,3 | 94,1 | 0,027 | utilizable |
| 8 | 0,78 % | 94,3 | 93,5 | 92,7 | 93,5 | 0,029 | utilizable |
| 9 | 0,39 % | 95,3 | 95,1 | 94,2 | 94,8 | 0,023 | utilizable |
| 10 | 0,195 % | 102,0 | 100,9 | 99,7 | 100,9 | −0,004 | utilizable |

### Gráficos

![Transmitancia de las diluciones seriadas](imagenes/transmitancia_diluciones.png)

La transmitancia se mantiene cerca del blanco en las concentraciones bajas, cae de forma marcada entre 1,56 % y 12,5 %, y desde 12,5 % la señal queda fuera del rango útil (menos de 2 cuentas sobre el nivel oscuro).

![Absorbancia vs concentración](imagenes/absorbancia_vs_concentracion.png)

Ajuste lineal sobre los promedios de las muestras entre 0 y 6,25 %: **A = 0,0514·C − 0,0138, R² = 0,973**.

### Resultado

- En el rango de 0 a 6,25 %, la absorbancia crece de forma lineal con la concentración y el ajuste da R² = 0,973, mayor que el 0,95 exigido.
- La transmitancia baja al subir la concentración: de unos 100 % (agua) a 72,3 % (3,125 %) y 47,9 % (6,25 %).
- **¿Cumple?** Sí, dentro del rango útil del equipo (0 a 6,25 % de concentración relativa, con T entre aproximadamente 48 y 100 %).

## Observaciones y límites

- **Rango útil:** desde 12,5 % de concentración (T = 4,1 %) la muestra deja pasar tan poca luz que la señal queda por debajo de 2 cuentas del ADC, y el equipo no puede medir con confianza. En las muestras de 25 % a 100 % la lectura es prácticamente cero. Por eso sus absorbancias no se consideran válidas y no entran en el ajuste. Aquí "sin señal" significa que la muestra bloquea casi toda la luz; no es lo mismo que el aviso "saturado" del firmware, que indica exceso de luz en el sensor.
- **Resolución a baja concentración:** entre 0,39 % y 1,56 % la transmitancia (93,5 a 94,8 %) no sigue un orden y las diferencias son del orden de la dispersión entre repeticiones (hasta unos 3 puntos). El equipo no distingue entre esas muestras, y la de 0,195 % (100,9 %) es indistinguible del blanco.
- **Ruido:** la muestra 10 da más de 100 % (100,9 %), lo que indica una variación de aproximadamente ±1 % en las lecturas.
- **Diluciones manuales:** se prepararon botando "la mitad" sin pipeta, por lo que la concentración real de cada muestra es aproximada y el error se acumula en las diluciones siguientes.
- **Alcance:** las pruebas usan un solo colorante (rojo) y una sola longitud de onda (LED verde).
- **Sin comprobar:** [completar, por ejemplo la prueba de los mensajes de error o la repetibilidad en otro día].

## Archivos

- Gráficos: [`imagenes/`](imagenes/)
- Datos crudos: [completar, por ejemplo `datos/mediciones.csv` o el registro del monitor serial]
