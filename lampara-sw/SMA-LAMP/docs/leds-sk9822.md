# SMA-LAMP — Tira de LEDs SK9822

> Fuentes:
> - `docs/datasheets/alt+sk9822+datasheet+P2350B.pdf` (SK9822, Normand, SPC/SK9822 Rev. 01): §(1) a §(5) de la descripción funcional y la tabla de tiempos.
> - `docs/datasheets/APA102.pdf` (estructura compatible): "Global bit", "VEN: self-detection".
> - `lib/spi-master-v1.c` y `lib/spi-master-v1.h` (librería de la asignatura, sin modificar).
> - `docs/requisitos-v-0-4.pdf`: interfaz SPI, AC-10, PC-20, PC-40 y ENC-30.
>
> Decisiones: DD-09, DD-16, DD-17, DD-67 a DD-71 en `decisiones-diseno.md`.
> Implementación: `include/leds.h`, `src/leds.c` y `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple | Estado |
|---|---|---|---|
| Interfaz SPI | "El bus SPI conecta una tira de leds (de adafruit), constituida por leds SK9822" | `leds_set()` con `spi-master-v1` | Implementado (número de LEDs: P-LED-01) |
| **AC-10** | Rojo, verde y azul de 0 a 255; nivel de iluminación de 0 a 31 | Parámetros de `leds_set()` | Implementado |
| **PC-40** (0x05) | Byte 1 rojo, 2 verde, 3 azul, 4 brillo | `protocolo_procesar_trama()` mantiene ese orden; `leds_set()` lo reordena para el SK9822 | Implementado |
| **ENC-30** | Primer arranque: "opción intermedia de luz blanca"; después, la última configuración | `leds_set(pers_*)` en `main()` con la configuración de persistencia | Implementado (DD-76) |

## 2. SPI por software (DD-67)

El MSSP está dedicado al I2C (DD-08), así que los LEDs usan `lib/spi-master-v1.*` **sin modificarla**.

| Macro de la librería | Pin | Configuración en `init_leds()` |
|---|---|---|
| `spi_clk` = `PORTCbits.RC5` | RC5 (pin 16) | `TRISC5 = 0` (salida); reposo a 0 |
| `spi_dat_out` = `PORTCbits.RC0` | RC0 (pin 11) | `TRISC0 = 0` (salida); reposo a 0 |
| `spi_dat_in` = `PORTAbits.RA5` | RA5/AN4 (pin 7) | `TRISA5 = 1` (entrada). El SK9822 no devuelve datos, pero la librería lee el pin |

- **RA5/AN4**: `init_adc()` ya deja `ANSEL = 0x07`, así que AN4 queda digital (DD-43). `init_leds()` **no toca ANSEL**. `init_leds()` se ejecuta después de `init_adc()`; aunque fuera antes, la lectura de RA5 solo daría 0 y no afectaría a los LEDs.
- **No se usa el MSSP** ni se cambia su configuración.

`spi_write_read(byte)`, tal como está en la librería (comportamiento confirmado por el desarrollador principal):
- envía 8 bits, **MSB primero**: recorre los bits de 7 a 0;
- en cada bit pone `spi_dat_out`, sube `spi_clk`, lee `spi_dat_in` y baja `spi_clk`;
- es decir, el dato cambia con el reloj a nivel bajo y es válido en el **flanco de subida**;
- el valor que devuelve no se usa.

Compatibilidad con los tiempos del SK9822: TCLKH > 30 ns, TCLKL > 30 ns y TSETUP > 10 ns. Con FOSC = 20 MHz, cada instrucción dura 200 ns, así que los cumple. Frecuencia máxima de entrada: 30 MHz.

## 3. Formato de trama (DD-68)

> **Verificado (P-LED-02 cerrada).** El desarrollador principal contrastó el formato directamente con la figura "(1) Series data structure" de la **página 4 del datasheet original del SK9822**. La figura confirma el *start frame*, el *LED frame* y un *end frame* de 32 bits **a 1**. La primera versión del código enviaba el *end frame* a 0 y se corrigió.

| Parte | Bits | Contenido enviado |
|---|---|---|
| Start frame | 32 | Todos a 0: `0x00 0x00 0x00 0x00` |
| LED frame, byte 1 | 8 | `111` + Global Brightness[4:0]: `0xE0 \| brillo` |
| LED frame, byte 2 | 8 | **Azul** |
| LED frame, byte 3 | 8 | **Verde** |
| LED frame, byte 4 | 8 | **Rojo** |
| End frame | 32 | Todos a 1: `0xFF 0xFF 0xFF 0xFF` |

La longitud total coincide con la fórmula de refresco del datasheet: frame rate = 1/(64 + 32·puntos)·CKI, es decir, 64 bits fijos (inicio + fin) y 32 por LED.

- Cada byte se envía MSB primero: datasheet "MSB……LSB" en las tablas de gris y brillo, y librería MSB primero.
- **El orden de colores en la tira es B, G, R, no R, G, B.** `leds_set()` recibe los parámetros en el orden de PC-40 (rojo, verde, azul, brillo) y los envía como brillo, azul, verde, rojo.
- Después de cada actualización `spi_dat_out` queda a 1, porque el último bit del *end frame* es 1, y `spi_clk` a 0.

### 3.1 Brillo y color

| Campo | Rango | Efecto (datasheet) |
|---|---|---|
| Brillo (5 bits) | 0 – 31 | Corriente de las tres salidas: 0/31 … 31/31 |
| R, G, B (8 bits) | 0 – 255 | PWM de cada color: 0/256 … 255/256 |

- **Brillo > 31**: `leds_set()` lo limita a 31 como **protección local**, para que nunca invada los bits `111` de la cabecera. **Esto no resuelve P-UART-04**: el protocolo sigue sin decidir si una trama 0x05 con brillo > 31 se rechaza, se limita o se ignora. El parser copia el byte tal cual.
- **RGB**: el tipo `unsigned char` ya limita el rango a 0–255. No hace falta ninguna comprobación.

## 4. Número de LEDs (P-LED-01)

El enunciado y los requisitos solo dicen "una tira de leds (de adafruit), constituida por leds SK9822". **No dan la cantidad.**

Por eso `LEDS_NUM = 1` (`leds.h`), que es el único número que se puede asegurar, y `leds_set()` envía el mismo *LED frame* `LEDS_NUM` veces: todos los LEDs muestran el mismo color, porque el protocolo solo tiene un color.

Cuando se conozca la tira real basta con cambiar `LEDS_NUM`. Con una tira de N > 1 LEDs y `LEDS_NUM = 1`, solo se encendería el primero.

## 5. Estado inicial (DD-70)

ENC-30, en el primer arranque: "una opción intermedia de luz blanca". Los requisitos **no concretan valores numéricos**. Decisión de diseño (DD-70), aplicada cuando la EEPROM no tiene una configuración válida:

| Campo | Valor | Motivo |
|---|---|---|
| Rojo, verde, azul | 255, 255, 255 | Blanco: los tres canales iguales y al máximo de PWM |
| Brillo | **16** | "Intermedio". El datasheet del APA102 lo describe así: "if set the global bit for the 10000 (16/31) is the output current is half" |

- `init_leds()` **solo configura los pines; no envía color** (DD-76).
- Después `main()` llama **una sola vez** a `leds_set(pers_rojo, pers_verde, pers_azul, pers_brillo)` con la configuración restaurada de la EEPROM o, si no es válida, con estos valores (`PERS_DEF_*` en `persistencia.h`).
- Así los LEDs no muestran primero el blanco por defecto para cambiar justo después.
- Cada orden 0x05 aplicada pide un guardado en EEPROM (DD-77).

## 6. Integración con el protocolo (DD-71)

| Paso | Dónde | Qué hace |
|---|---|---|
| Interpretar | `protocolo_procesar_trama()` | Trama 0x05: `led_rojo`, `led_verde`, `led_azul` y `led_brillo` en el orden de PC-40, y `orden_leds = 1` |
| Aplicar | `while(1)`, después de la orden del ventilador | `orden_leds = 0` y `leds_set(led_rojo, led_verde, led_azul, led_brillo)` |

El parser no toca los pines de los LEDs, y nada se ejecuta en la ISR.

`leds_rojo`, `leds_verde`, `leds_azul` y `leds_brillo` (en `leds.c`) guardan los **últimos valores aplicados**, con el brillo ya limitado, para la persistencia futura de ENC-30.

### 6.1 Orden de arranque

`init_ventilador()` e `init_leds()` se ejecutan **antes de `init_i2c()`** y de los sensores I2C. Así los dos actuadores alcanzan su estado inicial conocido (ventilador a 0 %, luz blanca intermedia) aunque una operación I2C se bloquee en `wait_MSSP()` (R-I2C-01, DD-66). `init_leds()` va después de `init_adc()`, que deja RA5/AN4 en digital.

## 7. Temporización

Una actualización con `LEDS_NUM = 1` envía 4 + 4 + 4 = **12 bytes = 96 bits**.

Estimación de `spi_write_read()` con XC8: en cada bit hay un desplazamiento variable `one_byte >> (x-1)`, la escritura del bit, la subida y bajada del reloj, la lectura de RA5, el `answer << 1` y el control del bucle. Son unos 30–45 TCY por bit, es decir, unos **50–75 µs por byte** con la llamada.

| `LEDS_NUM` | Bytes | Tiempo estimado |
|---|---|---|
| 1 | 12 | **≈ 0,6 – 0,9 ms** |
| N | 8 + 4·N | ≈ 0,45 + 0,28·N ms (cota superior) |

- Es una **estimación**: se puede medir con el *stopwatch* del simulador de MPLAB X.
- **No es una tarea periódica**: solo se ejecuta al arrancar y cuando llega una trama 0x05.
- Con 1 LED, una actualización (≤ 1 ms) más la peor vuelta del resto del bucle (≈ 2,1 ms sin *clock stretching*) queda muy por debajo de los 10 ms del ruido (MO-20).
- Por encima de unos 30 LEDs, una sola actualización se acercaría a los 10 ms. Habría que revisarlo si P-LED-01 da una tira larga.

## 8. RAM añadida

| Elemento | Bytes |
|---|---|
| `leds_rojo`, `leds_verde`, `leds_azul`, `leds_brillo` | 4 |
| Parámetros y `i` de `leds_set()` (pila compilada) | ≈ 5 |
| Locales de `spi_write_read()` (`answer`, `x`, parámetro) | ≈ 3 |
| **Total** | **≈ 12 bytes** |

`led_rojo` … `led_brillo` y `orden_leds` ya existían en `protocolo.c`.

## 9. Pendientes

| ID | Cuestión |
|---|---|
| **P-LED-01** | Número de LEDs de la tira Adafruit del CA. Provisional: `LEDS_NUM = 1`. |
| ~~**P-LED-02**~~ | **Cerrada.** Formato verificado con la figura de la página 4 del datasheet del SK9822. *End frame* corregido a 32 bits a 1 (DD-68). |
| **P-LED-04** | Verificar en hardware que la actividad del SPI por software, que escribe bits sobre `PORTCbits.RC5` y `PORTCbits.RC0` (posible *read-modify-write* de PORTC en esta familia PIC), no altera de forma observable RC2/CCP1, RC3/SCL, RC4/SDA, RC6/TX ni RC7/RX. La librería no se modifica y no se propone todavía ninguna alternativa. |
| **P-LED-03** | Alimentación y niveles de la tira: SK9822 a 5 V (VIH ≥ 0,7·VDD, APA102), y las salidas del PIC a 5 V. Verificar en el CA, junto con el consumo de la tira: el APA102 especifica 22,5–26,5 mA de corriente de salida (LOL) por canal R, G o B a brillo máximo. |
| **P-UART-04** | Qué hacer en el protocolo con un brillo > 31. El limitador local no lo resuelve. |
| ~~ENC-30~~ | Implementado: restauración desde la EEPROM (`persistencia-eeprom.md`). |

## 10. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` VAL-10, VAL-12, VAL-13 y VAL-17. Variante de firmware FW-S0, con `LEDS_NUM = 1`.

| Aspecto | Resultado | Tipo |
|---|---|---|
| Orden 0x05 (DD-71) | `AA 00 05 12 34 56 1F 00 00` (`uart_leds.txt`): `leds_rojo = 0x12`, `leds_verde = 0x34`, `leds_azul = 0x56` y `leds_brillo = 0x1F` tras `leds_set()` | Observado (estímulo) |
| Primera puesta en marcha (DD-70) | `leds_*` = FF/FF/FF y brillo 0x10 | Observado |
| Restauración desde la EEPROM | 12/34/56, brillo 1F | Observado |
| Actividad SPI | Pulsos en RC5 y RC0 en el Logic Analyzer durante el envío de arranque. La captura no permite decodificar toda la trama | Observado (parcial) |
| Trama completa | El ensayo previo LED-07 (12 bytes: 4 × `00` y 8 × `FF`, datos máximos) solo consta como referencia; **no hay registro disponible** y no se ha reconstruido | Sin evidencia |

Estado: **PARCIAL**. Queda pendiente: decodificar la trama de cada color, el orden B, G, R y el prefijo de brillo (por ejemplo `0xF0` con brillo 16), y en hardware P-LED-01, P-LED-03, P-LED-04 y la respuesta física (color y luminosidad).
