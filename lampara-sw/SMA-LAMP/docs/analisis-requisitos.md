# SMA-LAMP — Análisis de requisitos

> Fuentes: `docs/requisitos-v-0-4.pdf` (LMDE-MA v-0.4), `docs/enunciado-v-0-4.pdf` y hojas técnicas de `docs/datasheets/`.
> Para el microcontrolador (registros, periféricos, pinout, MSSP, ADC, EUSART, CCP/PWM, temporizadores, EEPROM e ICSP), la fuente principal es `docs/datasheets/PIC16F88X.pdf` (Microchip DS41291F).
> El documento de requisitos se declara "inestable" (puede sufrir pequeñas modificaciones), y el enunciado prevé aclararlo en una sesión con el profesorado.

---

## 1. Descripción del sistema

El proyecto desarrolla **SMA-LAMP**, el componente embebido del sistema de monitorización y actuación (SMA) de una lámpara de mesa para el estudio (LMDE). SMA-LAMP se comunica con **SMA-COMP**, el software del computador de sobremesa que ofrece el interfaz al usuario, mediante UART.

Funciones de SMA-LAMP:

1. Recibir información de los sensores.
2. Procesarla.
3. Enviarla a SMA-COMP mediante UART.
4. Recibir órdenes de SMA-COMP.
5. Controlar los LEDs y el ventilador.

| Aspecto | Valor |
|---|---|
| Microcontrolador (obligatorio) | PIC16F886 |
| Entorno | MPLAB X + XC8 |
| Lenguaje | C |

---

## 2. Interfaces hardware

### 2.1 Conector del componente CA

El circuito de acondicionamiento (CA) ya está construido. Ofrece un conector de pines (paso 2,54 mm). El sentido de cada señal se indica desde el punto de vista de SMA:

| Pin | Señal | Tipo |
|---|---|---|
| 1 | Nivel de ruido | Entrada analógica |
| 2 | SCL | I2C |
| 3 | SDA | I2C |
| 4 | Humedad relativa | Entrada analógica |
| 5 | Temperatura | Entrada analógica |
| 6 | PWM ventilador | Salida (el ciclo de trabajo fija la alimentación del motor DC) |
| 7 | SCK | Reloj SPI |
| 8 | SDO | Datos SPI (salida) |

### 2.2 Entradas analógicas (ADC)

| Magnitud | Sensor |
|---|---|
| Nivel de ruido | Sin hoja técnica (se interpreta según MO-10) |
| Humedad relativa | HIH-4000 |
| Temperatura | LM35 (LM35-LP) |

### 2.3 Bus I2C

- SMA-LAMP actúa como **maestro**.
- Velocidad estándar: **100 kHz**.

| Magnitud | Sensor |
|---|---|
| Luminosidad | VEML7700 |
| CO2 | iAQ-Core |

### 2.4 Actuadores

| Actuador | Interfaz |
|---|---|
| Ventilador | PWM |
| Tira de LEDs SK9822 (Adafruit) | Bus SPI: SCK + SDO |

### 2.5 Comunicación con el PC

- UART mediante el conversor **TTL-232R-RPi** (FTDI).

---

## 3. Requisitos funcionales

### 3.1 Encendido

| ID | Requisito |
|---|---|
| **ENC-10** | Primero arranca SMA-LAMP y posteriormente SMA-COMP. |
| **ENC-20** | Al arrancar se ofrece la información de los sensores disponibles y el estado de aquellos sensores cuyo arranque es más prolongado. |
| **ENC-30** | La lámpara recupera la última configuración utilizada de LEDs y ventilador. En el primer arranque: luz blanca a nivel intermedio y ventilador apagado. |

### 3.2 Apagado

| ID | Requisito |
|---|---|
| **AP-10** | Si SMA-COMP se apaga, SMA-LAMP continúa funcionando con la última configuración establecida. |
| **AP-20** | Si SMA-LAMP se apaga, SMA-COMP conserva la última información recibida; los cambios realizados mientras SMA-LAMP está apagado no producen efecto. |

### 3.3 Monitorización

| ID | Requisito |
|---|---|
| **MO-10** | El ruido es una señal en tensión. Categorías según la lectura del ADC: [0, 400] bajo, [401, 900] intermedio, >900 alto. |
| **MO-20** | Monitorizar el ruido cada 10 ms. Cada segundo se muestra únicamente la categoría más alta alcanzada en ese segundo. |
| **MO-30** | Muestrear CO2, humedad relativa, temperatura e iluminancia cada 5 s y actualizarlos con el mismo periodo. |
| **MO-40** | Unidades: CO2 en ppm, humedad en %, temperatura en ºC, iluminancia en lx. |

### 3.4 Actuadores

| ID | Requisito |
|---|---|
| **AC-10** | LEDs: rojo 0–255, verde 0–255, azul 0–255, brillo 0–31. |
| **AC-29** | Velocidad del ventilador: 0–100 %. |

---

## 4. Protocolo UART

### 4.1 Formato de trama (PC-10)

| Campo | Tamaño | Valor |
|---|---|---|
| Cabecera | 1 byte | Siempre `0xAA` |
| Longitud mensaje | 1 byte | — |
| Comando | 1 byte | Ver tabla 4.2 |
| Datos | n bytes | Según comando |
| CRC | 2 bytes | Siempre `0x0000` en esta versión |

```
+------+----------+---------+-------------+---------+
| 0xAA | Longitud | Comando | Datos (n B) | CRC (2) |
+------+----------+---------+-------------+---------+
```

### 4.2 Comandos (PC-20)

| Código | Significado | Datos |
|---|---|---|
| `0x00` | Nivel de ruido | 1 byte |
| `0x01` | Nivel de luminosidad | 2 bytes |
| `0x02` | Concentración de CO2 | 2 bytes |
| `0x03` | Humedad relativa | 2 bytes |
| `0x04` | Porcentaje de velocidad del ventilador | 1 byte |
| `0x05` | LEDs | 4 bytes |
| `0x06` | Temperatura | 1 byte |

### 4.3 Codificación de datos

| ID | Comando | Codificación |
|---|---|---|
| **PC-30** | Ruido (`0x00`) | `0` bajo, `1` intermedio, `2` alto |
| **PC-40** | LEDs (`0x05`) | Byte 1 rojo, byte 2 verde, byte 3 azul, byte 4 brillo |
| **PC-50** | Temperatura (`0x06`) | ºC sin decimales |

---

## 5. Información técnica de los componentes

| Componente | Interfaz | Datos relevantes |
|---|---|---|
| iAQ-Core | I2C | Dirección de 7 bits `0x5A`. Primera lectura funcional tras unos 5 min. Estados: OK, RUNIN, BUSY, ERROR. Requiere *clock stretching*. |
| VEML7700 | I2C | Dirección de 7 bits `0x10`. Resultado de luminosidad de 16 bits. |
| HIH-4000 | Analógica | — |
| LM35 | Analógica | Escala de 10 mV/ºC. |
| SK9822 | Síncrona (datos + reloj) | RGB de 8 bits por canal, brillo de 5 bits. |

### 5.1 Microcontrolador PIC16F886 (`PIC16F88X.pdf`)

Datos de la hoja técnica que afectan al diseño. Todavía no son decisiones de configuración.

| Recurso | Dato de la hoja técnica | Referencia en DS41291F |
|---|---|---|
| Pinout del encapsulado de 28 pines (resumen) | RC3/SCK/SCL (14), RC4/SDI/SDA (15), RC5/SDO (16), RC6/TX (17), RC7/RX (18), RC2/CCP1 (13), RC1/CCP2 (12), RC0 (11), RA5/AN4 (7), RA2/AN2/VREF- (4), RA3/AN3/VREF+ (5) | Pin Diagrams, Tabla 1 |
| ICSP | RE3/MCLR/VPP (1), RB6/ICSPCLK (27), RB7/ICSPDAT (28) | Pin Diagrams, cap. 14 |
| MSSP (I2C maestro) | En modo maestro implementa *clock arbitration*: si un esclavo mantiene SCL a nivel bajo, el BRG se detiene hasta que SCL se lee alto. | §13.4.12, Fig. 13-19 |
| ADC | Referencia positiva VDD o pin VREF+; negativa VSS o pin VREF- (bits VCFG1:VCFG0 de ADCON1). Reloj de conversión seleccionable con ADCS. | §9.1.3, §9.1.4, Reg. ADCON1 |
| Data EEPROM | 256 bytes de EEPROM de datos. | Cap. 10 |
| Oscilador | Interno HFINTOSC de 8 MHz (configurable de 125 kHz a 8 MHz) o externo LP/XT/HS hasta 20 MHz. | Cap. 4, Tabla 4-1 |
| PWM | Módulos CCP1/CCP2; el periodo lo fija PR2 de Timer2 (Ec. 11-1). | §11.5.1, §11.5.2, cap. 7 |
| UART | EUSART en RC6/TX y RC7/RX; velocidad generada con SPBRGH:SPBRG. | Cap. 12 |

Consecuencias para el diseño, sin decidir todavía la configuración:

- El *clock stretching* que exige el iAQ-Core lo soporta el MSSP en modo maestro (§13.4.12).
- Los pines del SPI por software de `spi-master-v1.h` (RC5, RC0, RA5) no coinciden con los del I2C (RC3, RC4) ni con los de la EUSART (RC6, RC7).
- RA5 es también AN4. Como `spi-master-v1` lo lee como entrada de datos SPI, AN4 no debería asignarse a ningún sensor analógico.
- El conector ICSP ocupa RB6, RB7 y MCLR, que deben reservarse para la programación.

---

## 6. Restricciones hardware

- PCB de tamaño máximo 6 cm × 6 cm.
- Cuatro tornillos de 4 mm cerca de las esquinas, con un margen de 5 mm de diámetro para alojar la cabeza.
- Respetar el espacio para insertar la sonda de programación PICkit (PICkit 3 o 4, según indique el profesorado) sin chocar con ningún componente.

---

# Arquitectura software de alto nivel propuesta

## 7. Bloques

| # | Bloque | Responsabilidad | Requisitos |
|---|---|---|---|
| 1 | Gestión temporal | Base de tiempos e ISR; activa flags periódicos de 10 ms, 1 s y 5 s. | MO-20, MO-30 |
| 2 | ADC y sensores analógicos | Lectura de ruido, HIH-4000 y LM35; categorización del ruido y conversión a % y ºC. | MO-10, MO-20, MO-30, MO-40 |
| 3 | I2C | Bus maestro a 100 kHz en el MSSP hardware, mediante `i2c-v2.*`. | Interfaz 2.3 |
| 4 | Sensor VEML7700 | Lectura de luminosidad y conversión a lx. | MO-30, MO-40 |
| 5 | Sensor iAQ-Core | Lectura de CO2 en ppm y de su estado (OK, RUNIN, BUSY, ERROR). | ENC-20, MO-30, MO-40 |
| 6 | UART y protocolo de comunicaciones | Envío de tramas de medidas y recepción de órdenes de SMA-COMP. | ENC-20, AP-10, AP-20, PC-10 a PC-50 |
| 7 | PWM del ventilador | Velocidad del ventilador 0–100 %. | AC-29, ENC-30 |
| 8 | Control de LEDs SK9822 | Envío de color RGB y brillo mediante `spi-master-v1.*` (SPI por software). | AC-10, ENC-30 |
| 9 | Gestión de configuración persistente | Guardar y recuperar la última configuración de LEDs y ventilador; valores por defecto en el primer arranque. | ENC-30 |
| 10 | Aplicación principal | `init_...()` de cada bloque y bucle `while(1)` que atiende los flags y coordina el resto. | Todos |

El I2C (bloque 3) usa el MSSP hardware, y el SPI de los LEDs (bloque 8) se hace por software sobre pines GPIO. Por tanto, no comparten ningún periférico.

## 8. Diagrama de relaciones

```
                     ┌──────────────────────────┐
                     │  1. Gestión temporal     │
                     │  ISR -> flags 10ms/1s/5s │
                     └────────────┬─────────────┘
                                  │ flags
                                  ▼
 ┌──────────────────────────────────────────────────────────────┐
 │                  10. Aplicación principal                    │
 │            init_...()  +  while(1) atendiendo flags          │
 └──┬───────────┬───────────┬───────────┬──────────┬─────────┬──┘
    │           │           │           │          │         │
    ▼           ▼           ▼           ▼          ▼         ▼
 ┌───────┐ ┌─────────┐ ┌──────────┐ ┌────────┐ ┌───────┐ ┌────────┐
 │2. ADC │ │4. VEML  │ │5. iAQ-   │ │6. UART │ │7. PWM │ │8. LEDs │
 │ruido  │ │  7700   │ │   Core   │ │protoc. │ │ventil.│ │ SK9822 │
 │HIH4000│ └────┬────┘ └────┬─────┘ └───┬────┘ └───┬───┘ └───┬────┘
 │LM35   │      └─────┬─────┘           │          │         │
 └───────┘            ▼                 │          │         ▼
                ┌───────────┐           │          │   spi-master-v1
                │  3. I2C   │           │          │   (software, GPIO)
                │  i2c-v2   │           ▼          │
                │  (MSSP)   │       SMA-COMP       │
                └───────────┘                      │
                 ┌──────────────────────────────┐  │
                 │ 9. Configuración persistente │◄─┴── (7 y 8: guardar /
                 │   LEDs + ventilador          │       recuperar config.)
                 └──────────────────────────────┘
```

Flujo principal:

- **Arranque**: `init_...()` → 9 recupera la configuración (o la por defecto) → se aplica en 7 y 8 → 6 informa de los sensores disponibles y del estado del iAQ-Core (ENC-20).
- **Cada 10 ms**: 2 muestrea el ruido y conserva la categoría máxima.
- **Cada 1 s**: 6 envía la categoría máxima de ruido y se reinicia (MO-20).
- **Cada 5 s**: 2, 4 y 5 leen sus sensores y 6 envía los valores (MO-30).
- **Al recibir una orden**: 6 decodifica la trama → se aplica en 7 u 8 → 9 guarda la nueva configuración.

## 9. Cuestiones abiertas

Quedan pendientes de resolver con el profesorado o con la documentación. No se proponen soluciones todavía. Cuando `PIC16F88X.pdf` acota las opciones, se indica entre paréntesis.

1. ~~**UART**: velocidad (baudios) y configuración exacta de la trama serie.~~ **Cerrada** (DD-23 a DD-25): 9600 baudios, asíncrono, 8 bits.
2. **Campo `Longitud`**: qué bytes cuenta exactamente. Sigue abierta: P-UART-01 en `decisiones-diseno.md`.
3. ~~**Comandos `0x04` y `0x05`**: sentido (SMA-COMP → SMA-LAMP, SMA-LAMP → SMA-COMP o ambos) y comportamiento esperado al recibirlos.~~ **Cerrada en cuanto al sentido** (DD-28): `0x04` y `0x05` van de SMA-COMP a SMA-LAMP. Sigue abierto qué hacer si llegan valores fuera de rango (AC-10, AC-29): P-UART-04.
4. **Campos de datos de 2 bytes** (luminosidad, CO2, humedad): formato y orden de bytes. Sigue abierta: P-UART-02.
5. **ENC-20**: cómo comunicar los sensores disponibles y el estado del iAQ-Core con el protocolo suministrado, que no tiene un comando para ello. Sigue abierta: P-UART-03.
6. ~~**PWM del ventilador**: frecuencia requerida.~~ **Cerrada como decisión de diseño** (DD-62): 25 kHz con PR2 = 199 y prescaler 1:1, igual que la práctica de PWM. No es un requisito explícito. Falta verificar con el CA la polaridad y que admite 25 kHz (P-VEN-01).
7. ~~**Configuración inicial "luz blanca intermedia"** (ENC-30): valores concretos de RGB y brillo.~~ **Cerrada como decisión de diseño** (DD-70): R = G = B = 255, brillo = 16 y ventilador = 0 %. Los requisitos no dan valores. Se usan cuando la EEPROM no tiene una configuración válida.
8. ~~**Configuración persistente**: medio concreto de almacenamiento.~~ **Cerrada** (DD-72 a DD-77): EEPROM interna del PIC16F886, con un bloque de 8 bytes protegido por MAGIC y CHECK, escritura no bloqueante (`persistencia-eeprom.md`).
9. **Conversión a unidades**: conversión exacta de las medidas analógicas (HIH-4000, LM35) y digitales (VEML7700, iAQ-Core) a ppm, %, ºC y lx. **Cerrada para las analógicas** (DD-49 a DD-52, `sensores-analogicos.md`), con las hipótesis H-01 a H-03 pendientes de verificar (P-SEN-01). **Cerrada también para VEML7700 e iAQ-Core** (DD-56, DD-57, `i2c-sensores.md`), con la limitación P-SEN-05 por encima de unos 1000 lx.
10. ~~**Resto de bits de la palabra de configuración**.~~ **Cerrada** (DD-35): configuración de las prácticas de la asignatura (WDTE = OFF, PWRTE = ON, CP = OFF, CPD = OFF, BOREN = OFF, BOR4V = BOR21V, IESO = OFF, FCMEN = OFF, WRT = OFF, además de FOSC = HS, MCLRE = ON y LVP = OFF).

Cerradas en la revisión del 2026-11-03: la referencia del ADC (DD-20) y la frecuencia y el modo de oscilador (DD-19). Cerradas en la revisión del 2026-11-14: la configuración de la UART (DD-23 a DD-25), el sentido de los comandos (DD-28), la palabra de configuración (DD-35) y la base de tiempos con Timer1 (DD-36, `diseno-temporal.md`). Nueva cuestión abierta: P-UART-04, comportamiento ante valores fuera de rango. Implementados en la misma fecha:

- MO-10, MO-20 y PC-30: ADC y ventana de ruido (DD-43 a DD-46, `adc-ruido.md`).
- MO-30 y MO-40 para temperatura y humedad, y PC-50: envío de la temperatura (DD-48 a DD-53, `sensores-analogicos.md`).

La trama de humedad de PC-20 queda bloqueada por P-UART-02 y por la nueva P-UART-05 (codificación de los 2 bytes). Nuevas cuestiones de sensores: P-SEN-01 a P-SEN-04.

- I2C a 100 kHz (interfaz 2.3), VEML7700 e iAQ-Core: MO-30 y MO-40 para CO2 e iluminancia (DD-54 a DD-60, `i2c-sensores.md`). Luminosidad y CO2 no se envían por P-UART-02.
- ENC-20: están implementados el estado interno del iAQ-Core (`iaq_estado`, con RUNIN = calentando) y dos estados distintos del VEML7700: `veml7700_disponible` (responde por I2C) y `veml7700_configurado` (configuración confirmada; sin ella no se da luminosidad, DD-61). Sigue abierto cómo transmitirlos (P-UART-03).
- AC-29 y PC-20 (comando 0x04): PWM del ventilador con CCP1/RC2 y Timer2 a 25 kHz; la orden recibida se aplica en el `while(1)` (DD-62 a DD-65, `ventilador-pwm.md`). ENC-30, de forma parcial: arranque a 0 % hasta que haya EEPROM. `init_ventilador()` se ejecuta antes de cualquier operación I2C potencialmente bloqueante (DD-66).
- AC-10 y PC-40 (comando 0x05): LEDs SK9822 por SPI software (`spi-master-v1`), orden B, G, R en la trama y brillo de 5 bits; la orden recibida se aplica en el `while(1)` (DD-67 a DD-71, `leds-sk9822.md`). ENC-30, de forma parcial: blanco intermedio fijo hasta que haya EEPROM. `init_leds()` también va antes del I2C.
- **ENC-30 implementado**: al arrancar se restaura la última configuración de LEDs y ventilador desde la EEPROM si es válida, o se usan los valores de primera puesta en marcha (blanco, brillo 16, ventilador 0 %). Cada orden 0x04 o 0x05 se guarda de forma incremental y no bloqueante, unos 1 s después de la última orden (DD-72 a DD-78, `persistencia-eeprom.md`).
- Nuevos riesgos y pendientes: R-I2C-01 (`wait_MSSP()` sin *timeout*), P-I2C-01 (duración del *clock stretching*), P-I2C-02 (pendiente crítico de hardware: el CA debe adaptar niveles de 5 V a 3,3 V de forma bidireccional y tener *pull-ups*; las pruebas I2C reales dependen de ello), P-SEN-05 y P-SEN-06; ventilador: P-VEN-01 y P-VEN-02; LEDs: P-LED-01 (número de LEDs), P-LED-03 y P-LED-04 (*read-modify-write* de PORTC); EEPROM: P-EEP-02 (P-EEP-01 cerrada como decisión de diseño con el retardo de 1 s, DD-78). P-LED-02 queda cerrada: trama verificada con la figura del datasheet, con el *end frame* a 1. El protocolo está detallado en `protocolo-uart.md`.

### 9.1 Consecuencias de DD-19 a DD-22 (según `PIC16F88X.pdf`)

Datos derivados para el diseño detallado. No son todavía decisiones de configuración.

- **I2C a 100 kHz**: en modo maestro, la frecuencia es FOSC / (4·(SSPADD+1)) (Reg. SSPCON). Con 20 MHz sale SSPADD = 49. Aplicado en `init_i2c()` (DD-54).
- **UART**: con 20 MHz la Tabla 12-5 da, por ejemplo:
  - 9600 baudios con BRGH = 1 y BRG16 = 0, SPBRG = 129 (error +0,16 %), o con BRG16 = 1, SPBRG = 520 (−0,03 %);
  - 115200 baudios con BRGH = 1 y BRG16 = 1, SPBRG = 42 (+0,94 %).

  Decidido (DD-24): 9600 baudios con BRGH = 0, BRG16 = 0 y SPBRG = 32, que según la Tabla 12-5 da 9470 baudios (error −1,36 %).
- **PWM (CCP1 + Timer2)**: el periodo es (PR2+1)·4·TOSC·prescaler, con prescaler 1, 4 o 16. Con 20 MHz el rango va de unos 1,22 kHz (PR2 = 255, prescaler 16) a unos 19,5 kHz manteniendo 10 bits de resolución. Por debajo de ~1,22 kHz no se puede generar con Timer2. Decidido: 25 kHz con PR2 = 199 y prescaler 1:1, con 800 niveles (DD-62).
- **Base de tiempos de 10 ms**: equivale a 50 000 ciclos de instrucción (FOSC/4 = 5 MHz).
  - Timer0 (8 bits, prescaler en potencias de 2) no puede dar 10 ms exactos.
  - Timer1 con reloj interno (no necesita el oscilador T1OSC, compatible con DD-22) sí puede: 50 000 cuentas con prescaler 1:1.
  - Timer2 queda dedicado al PWM.
- **ADC**: TAD mínimo de 1,6 µs (parámetro AD130). Con 20 MHz, la única opción basada en FOSC que lo cumple es FOSC/32 (1,6 µs); también está disponible FRC. Decidido: FOSC/32 (DD-43, `adc-ruido.md`). Con VREF+ = VDD, el valor del LSB es VDD/1024 y la exactitud absoluta del LM35 depende de la de VDD.
- **`spi-master-v1.c`**: su `_XTAL_FREQ 20000000` coincide con DD-19.

## 10. Estado de validación (revisión del 2026-11-27)

Cierre de la fase de simulación. Detalle de cada ensayo, de la variante de firmware y del tipo de evidencia en `validacion-simulacion.md` (§2.2, §2.3 y §16).

- **Implementado:** está en el código actual.
- **Compilado:** todo el firmware integrado compila (VAL-27; programa al 34,6 % y RAM al 54,1 %, DD-79).
- **Simulación:** resultado con MPLAB X Simulator, en su mayoría con datos inyectados y siempre con firmware sin transacciones I2C completas.
- **Hardware:** no se ha validado ningún requisito sobre la placa.

El firmware integrado **no se ha ejecutado**, ni en el simulador ni en hardware.

| Requisito | Implementado | Simulación | Hardware |
|---|---|---|---|
| ENC-10 | No aplica al firmware aislado | Sin ensayo | Pendiente (integración con SMA-COMP) |
| ENC-20 | Solo estado interno; transmisión abierta (P-UART-03) | iAQ-Core: estados después de una lectura OK (VAL-22 a VAL-26) | Pendiente |
| ENC-30 | Sí | Superada (VAL-13 a VAL-18, reset del simulador) | Pendiente (corte real) |
| AP-10 | Sí | Sin ensayo específico | Pendiente |
| AP-20 | Lo cumple SMA-COMP | Fuera de alcance | Integración |
| MO-10 | Sí | Superada (VAL-02, valores frontera) | Pendiente |
| MO-20 | Sí | Lógica superada; 10 ms medidos (VAL-01, VAL-03) | Pendiente |
| MO-30 | Parcial: solo se envía la temperatura | Activación y conversiones con datos inyectados; I2C sin completar (VAL-04 a VAL-06, VAL-20, VAL-21) | Pendiente |
| MO-40 | Sí | Superada para los puntos ensayados (VAL-05, VAL-06, VAL-21, VAL-23) | Pendiente |
| AC-10 | Sí | Lógica superada; SPI parcial (VAL-10, VAL-12) | Pendiente |
| AC-29 | Sí | Lógica superada; PWM parcial (VAL-09, VAL-11) | Pendiente |
| PC-10 | Provisional (P-UART-01, CRC fijo) | Formato provisional en buffer (VAL-07 a VAL-10) | Pendiente con SMA-COMP |
| PC-20 | 0x00, 0x04, 0x05 y 0x06; 0x01 a 0x03 no (P-UART-02, P-UART-05) | Comandos implementados ensayados | Pendiente |
| PC-30, PC-40, PC-50 | Sí | Superadas (VAL-02, VAL-05, VAL-07, VAL-08, VAL-10) | Pendiente |
| Interfaz 2.3 (I2C) | Sí | Registros superados; transacción parcial (VAL-19, VAL-20) | Pendiente (P-I2C-02) |

Cuestiones abiertas que mantiene esta revisión:

- **Protocolo:** P-UART-01 a P-UART-05.
- **Bus I2C:** R-I2C-01 (DD-60), P-I2C-01 y P-I2C-02.
- **Sensores:** P-SEN-01 a P-SEN-06.
- **Actuadores:** P-VEN-01, P-VEN-02, P-LED-01, P-LED-03 y P-LED-04.
- **Persistencia:** P-EEP-02.
