# SMA-LAMP — Mapa de pines del PIC16F886

> Fuente: `docs/datasheets/PIC16F88X.pdf` (DS41291F). Encapsulado de 28 pines PDIP/SOIC/SSOP: "Pin Diagrams", Tabla 1 y Tabla 1-1.
> Pines de `spi-master-v1`: `lib/spi-master-v1.h`.
> Decisiones relacionadas: DD-08, DD-09 y DD-12 a DD-22 en `decisiones-diseno.md`.

---

## 1. Tabla de asignaciones

Columna A/D: **A** = analógico (bit ANSEL/ANSELH a 1), **D** = digital (bit ANSEL/ANSELH a 0), **—** = pin sin función analógica.

| Pin | Puerto / nombre completo | Función asignada | Periférico | E/S | A/D | Requisito / componente | Notas |
|---|---|---|---|---|---|---|---|
| 1 | RE3/MCLR/VPP | MCLR / VPP | ICSP | E | — | Programación PICkit | Reservado (DD-18). |
| 2 | RA0/AN0/ULPWU/C12IN0- | Nivel de ruido | ADC (AN0) | E | A | MO-10, MO-20 · conector CA pin 1 | — |
| 3 | RA1/AN1/C12IN1- | Humedad relativa | ADC (AN1) | E | A | MO-30, MO-40 · HIH-4000 · conector CA pin 4 | — |
| 4 | RA2/AN2/VREF-/CVREF/C2IN+ | Temperatura | ADC (AN2) | E | A | MO-30, MO-40 · LM35 · conector CA pin 5 | Uso exclusivo para el LM35. VREF- = VSS (DD-20). La salida CVREF debe quedar deshabilitada. |
| 5 | RA3/AN3/VREF+/C1IN+ | **Libre** | — | — | — | — | No se usa como VREF+, porque VREF+ = VDD (DD-20). |
| 6 | RA4/T0CKI/C1OUT | **Libre** | — | — | — | — | Entrada TTL / salida CMOS. |
| 7 | RA5/AN4/SS/C2OUT | Entrada SPI (`spi_dat_in`) | SPI software | E | D | `spi-master-v1` | Reservado. El SK9822 no devuelve datos, pero la librería lee el pin. No usar AN4 para sensores (DD-16). |
| 8 | VSS | Masa | — | — | — | Alimentación | — |
| 9 | RA7/OSC1/CLKIN | OSC1 | Oscilador (HS) | E | — | Cristal de 20 MHz | Dedicado al cristal (DD-19). |
| 10 | RA6/OSC2/CLKOUT | OSC2 | Oscilador (HS) | S | — | Cristal de 20 MHz | Dedicado al cristal (DD-19). |
| 11 | RC0/T1OSO/T1CKI | Datos LEDs (`spi_dat_out`) | SPI software | S | — | AC-10 · SK9822 · conector CA pin 8 (SDO) | Oscilador de Timer1 no utilizado (DD-22). |
| 12 | RC1/T1OSI/CCP2 | **Libre** | — | — | — | — | Se mantiene libre (DD-15). |
| 13 | RC2/P1A/CCP1 | PWM ventilador | ECCP1 (PWM) | S | — | AC-29, ENC-30 · conector CA pin 6 | PWM de salida simple: solo P1A. |
| 14 | RC3/SCK/SCL | I2C SCL | MSSP (I2C) | E/S (drenador abierto) | — | VEML7700, iAQ-Core · conector CA pin 2 | TRISC3 = 1 (requisito del MSSP en I2C). |
| 15 | RC4/SDI/SDA | I2C SDA | MSSP (I2C) | E/S (drenador abierto) | — | VEML7700, iAQ-Core · conector CA pin 3 | TRISC4 = 1 (requisito del MSSP en I2C). |
| 16 | RC5/SDO | Reloj LEDs (`spi_clk`) | SPI software | S | — | AC-10 · SK9822 · conector CA pin 7 (SCK) | Pin GPIO: el MSSP está en modo I2C y no usa RC5. |
| 17 | RC6/TX/CK | UART TX | EUSART | S | — | PC-10 a PC-50 · TTL-232R-RPi | — |
| 18 | RC7/RX/DT | UART RX | EUSART | E | — | PC-10 a PC-50 · TTL-232R-RPi | — |
| 19 | VSS | Masa | — | — | — | Alimentación | — |
| 20 | VDD | Alimentación | — | — | — | Alimentación | — |
| 21 | RB0/AN12/INT | **Libre** | — | — | — | — | — |
| 22 | RB1/AN10/P1C/C12IN3- | **Libre** | — | — | — | — | P1C no se usa en PWM simple. |
| 23 | RB2/AN8/P1B | **Libre** | — | — | — | — | P1B no se usa en PWM simple. |
| 24 | RB3/AN9/PGM/C12IN2- | **Libre** | — | — | — | — | Disponible como GPIO porque LVP = OFF (DD-21). |
| 25 | RB4/AN11/P1D | **Libre** | — | — | — | — | P1D no se usa en PWM simple. |
| 26 | RB5/AN13/T1G | **Libre** | — | — | — | — | — |
| 27 | RB6/ICSPCLK | ICSPCLK | ICSP | E | — | Programación / depuración PICkit | Reservado (DD-18). |
| 28 | RB7/ICSPDAT | ICSPDAT | ICSP | E/S | — | Programación / depuración PICkit | Reservado (DD-18). |

---

## 2. Pines libres

| Pin | Puerto | Observaciones |
|---|---|---|
| 5 | RA3/AN3 | No hace falta como VREF+ (DD-20). |
| 6 | RA4/T0CKI | — |
| 12 | RC1/CCP2 | Se mantiene libre por decisión (DD-15). |
| 21 | RB0/AN12/INT | — |
| 22 | RB1/AN10 | — |
| 23 | RB2/AN8 | — |
| 24 | RB3/AN9/PGM | Disponible porque LVP = OFF (DD-21). |
| 25 | RB4/AN11 | — |
| 26 | RB5/AN13 | — |

Configuración aplicada en `init_adc()` (DD-43): `ANSEL = 0x07` (solo AN0, AN1 y AN2 analógicos) y `ANSELH = 0x00`. Así RA3, RA5/AN4 y RB0 a RB5 quedan digitales. `init_adc()` también desactiva de forma explícita los comparadores C1 y C2 y la referencia CVREF, incluida su salida por RA2 (DD-48).

Los pines con función analógica (RA3, RB0 a RB5) arrancan como analógicos tras un reset y se leen como `0` en modo digital (nota 4 del resumen de registros especiales, cap. 2). Si se usan como E/S digital, hay que poner su bit de ANSEL/ANSELH a 0.

---

## 3. Comprobaciones

### 3.1 I2C (RC3/SCL, RC4/SDA)

- El MSSP en modo I2C solo usa RC3 y RC4, que deben estar configurados como entrada (TRISC<4:3> = 1, §13.4).
- RC5/SDO y RA5/SS son funciones del MSSP en modo SPI y quedan libres en modo I2C. Por eso `spi-master-v1` puede usarlos como GPIO.
- Ninguna otra asignación usa RC3 ni RC4. **Sin conflicto.**
- **Aplicado** en `init_i2c()` (DD-54): `TRISC3 = TRISC4 = 1`, `SSPCON = 0x28` (SSPEN = 1, I2C maestro), `SSPADD = 49` (100 kHz) y `SMP = 1`.
- Niveles eléctricos: SCL y SDA son entradas Schmitt trigger en el PIC (Tabla 1-1, "SCL ST OD"), con VIH ≥ 0,8·VDD = 4,0 V a 5 V (D041). El VEML7700 (máximo 3,6 V en el bus) y el iAQ-Core son de 3,3 V. **No es válido conectar directamente el bus de 3,3 V a RC3/RC4.** El CA debe tener adaptación de nivel bidireccional y *pull-ups* adecuados. Es un pendiente crítico de hardware que no se compensa por firmware (P-I2C-02, `i2c-sensores.md` §10).

### 3.2 UART (RC6/TX, RC7/RX)

- La EUSART usa RC6 y RC7; el bit SPEN los configura como pines del puerto serie (Reg. RCSTA).
- Ninguna otra asignación usa RC6 ni RC7. **Sin conflicto.**

### 3.3 CCP1 para el ventilador (RC2)

- RC2/P1A/CCP1 es la salida PWM del módulo ECCP1, con el periodo fijado por PR2/Timer2 (§11.5).
- Con P1M<1:0> = 00 (salida simple) solo se usa P1A; P1B, P1C y P1D (RB2, RB1, RB4) quedan como E/S normal.
- RC2 no lo usa ningún otro periférico asignado. **Utilizable.**
- Dependencia: Timer2 queda dedicado a la base del PWM.
- **Aplicado** en `init_ventilador()` (DD-63): `CCP1CON = 0x0C` (salida simple en P1A, PWM activa a nivel alto), `PSTRCONbits.STRA = 1`, `PR2 = 199`, `T2CON = 0x04` (25 kHz). RC2 es entrada durante la configuración y pasa a salida tras el primer periodo de Timer2. Hasta entonces (Reset, PWRT e inicialización) RC2 está en alta impedancia (P-VEN-02).

### 3.4 Pines de `spi-master-v1`

Comparado con `lib/spi-master-v1.h`:

| Macro de la librería | Definición | Pin del mapa |
|---|---|---|
| `spi_clk` | `PORTCbits.RC5` | Pin 16, RC5 |
| `spi_dat_out` | `PORTCbits.RC0` | Pin 11, RC0 |
| `spi_dat_in` | `PORTAbits.RA5` | Pin 7, RA5 |

**Coinciden.**

**Aplicado** en `init_leds()` (DD-67): `TRISC5 = 0`, `TRISC0 = 0` (salidas, reposo a 0) y `TRISA5 = 1` (entrada). ANSEL no se toca: AN4/RA5 ya es digital desde `init_adc()` (`ANSEL = 0x07`).

Observación a validar en hardware (P-LED-04): `spi_clk` y `spi_dat_out` escriben bits de PORTC (RC5, RC0). En esta familia PIC eso puede implicar *read-modify-write* del puerto. Hay que comprobar que no altera de forma observable RC2/CCP1, RC3/SCL, RC4/SDA, RC6/TX ni RC7/RX.

- RC0 comparte pin con T1OSO/T1CKI: el oscilador de Timer1 no se utiliza (DD-22).
- RA5 comparte pin con AN4: si queda analógico, la librería leerá siempre `0`, lo que es inocuo pero no limpio. Lo coherente es configurarlo como entrada digital.

### 3.5 ICSP (MCLR, RB6, RB7)

- RE3/MCLR/VPP (pin 1), RB6/ICSPCLK (pin 27) y RB7/ICSPDAT (pin 28) no tienen ninguna otra asignación. **Disponibles para PICkit.**
- Configuración decidida (DD-21):
  - **MCLRE = ON**: el pin 1 mantiene la función MCLR.
  - **LVP = OFF**: programación convencional en alta tensión con PICkit. RB3/PGM queda libre como GPIO (§14).

### 3.6 RA2/AN2 para temperatura y VREF-

- RA2 comparte pin con VREF- (y con CVREF y C2IN+).
- Referencias decididas (DD-20): **VREF+ = VDD (VCFG0 = 0)** y **VREF- = VSS (VCFG1 = 0)** (§9.1.3, Reg. ADCON1). RA2 queda exclusivamente para el LM35 y RA3 no se usa como VREF+.
- La salida CVREF del módulo de referencia de comparadores debe quedar deshabilitada para no cargar la señal del LM35. **Aplicado** en `init_adc()`: `VRCONbits.VREN = 0` y `VRCONbits.VROE = 0`, además de `C1ON = 0` y `C2ON = 0` (DD-48).

### 3.7 Oscilador

Decidido (DD-19): cristal externo de 20 MHz en modo HS. Ocupa RA7/OSC1 (pin 9) y RA6/OSC2 (pin 10), que no tenían otra asignación. **Sin conflicto.**

---

## 4. Resumen por periférico

| Periférico | Pines | Estado |
|---|---|---|
| ADC | AN0 (RA0), AN1 (RA1), AN2 (RA2) | Asignado; referencias VDD/VSS |
| MSSP (I2C) | RC3, RC4 | Asignado |
| EUSART | RC6, RC7 | Asignado |
| ECCP1 (PWM) + Timer2 | RC2 | Asignado |
| SPI software (`spi-master-v1`) | RC5, RC0, RA5 | Asignado (fijado por la librería) |
| ICSP | RE3/MCLR, RB6, RB7 | Reservado |
| Oscilador HS 20 MHz | RA7, RA6 | Asignado |
| CCP2 | RC1 | Libre |
| Timer1 | — | Sin pines: oscilador T1OSO/T1OSI no utilizado (DD-22) |
