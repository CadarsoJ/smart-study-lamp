# SMA-LAMP — Bus I2C y sensores digitales (VEML7700, iAQ-Core)

> Fuentes:
> - `docs/datasheets/PIC16F88X.pdf` (DS41291F): cap. 13.4 MSSP en modo I2C, Reg. 13-1 SSPSTAT, Reg. 13-2 SSPCON, §13.4.5 BRG, §13.4.12 *clock arbitration*, Tabla 1-1 y DC Characteristics (D041).
> - `docs/datasheets/VEML7700.pdf` (doc. 84286): §2 I2C Interface, Fig. 7, Table 1 (Command Code #0) y Command Code #4.
> - `docs/datasheets/designingveml7700.pdf` (nota de aplicación 84323): arranque, *gain* e IT, tabla de resolución y linealidad.
> - `docs/datasheets/iAQ-Core.pdf` (ams v1-00): Fig. 5, Fig. 8, dirección, Interface Protocol y estructura de los bytes.
> - `lib/i2c-v2.c`, `lib/i2c-v2.h` (librería de la asignatura, sin modificar).
>
> Decisiones: DD-08, DD-17, DD-54 a DD-61 en `decisiones-diseno.md`.
> Implementación: `include/i2c_bus.h`, `src/i2c_bus.c`, `include/veml7700.h`, `src/veml7700.c`, `include/iaq_core.h`, `src/iaq_core.c` y `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple | Estado |
|---|---|---|---|
| Interfaz 2.3 | I2C maestro a 100 kHz | `init_i2c()` | Implementado |
| **MO-30** | Muestrear CO2 e iluminancia cada 5 s | Bloque `flag_5s` | Implementado |
| **MO-40** | CO2 en ppm, iluminancia en lx | `iaq_co2`, `veml7700_lux()` | Implementado |
| **ENC-20** | Estado de los sensores de arranque prolongado | `iaq_estado` (interno) | Estado interno listo; transmisión abierta (P-UART-03) |
| **PC-20** | Luminosidad (`0x01`) y CO2 (`0x02`), 2 bytes cada uno | Valores `uint16` preparados. **No se envían** | Bloqueado por P-UART-02 |

Validación en simulación (`validacion-simulacion.md`):

- **VAL-19:** configuración del MSSP superada en registros.
- **VAL-20:** PARCIAL. Se solicita START, pero la operación no termina (§9.1).
- **VAL-21:** conversión a lux superada con 1000 cuentas inyectadas.
- **VAL-22 a VAL-26:** estados OK, RUNIN, BUSY y ERROR del iAQ-Core superados con datos inyectados, después de una lectura OK.

Sin ensayar: transacciones reales, ACK y NACK, *clock stretching* y la rama `IAQ_NO_RESPONDE`. El firmware integrado solo se ha compilado (VAL-27). Las pruebas en hardware dependen de P-I2C-02.

## 2. MSSP en modo I2C maestro (DD-54)

### 2.1 Cálculo de SSPADD

SSPCON, SSPM<3:0> = 1000: "I2C Master mode, clock = FOSC / (4 · (SSPADD+1))" (Reg. 13-2).

```
SSPADD = FOSC / (4 · FSCL) − 1 = 20 000 000 / (4 · 100 000) − 1 = 50 − 1 = 49  (0x31)
```

Comprobación con el BRG (§13.4.5): el BRG se recarga con SSPADD<6:0> y decrementa dos veces por TCY. Por tanto, TBRG = 50 · 0,1 µs = 5 µs, es decir, medio periodo de SCL, y FSCL = 1 / 10 µs = 100 kHz. 49 cabe en los 7 bits del reload.

La frecuencia real puede ser algo menor: el BRG espera a leer SCL alto después de soltarlo (tiempo de subida del bus y *clock arbitration*).

### 2.2 Configuración

| Registro / bit | Valor | Motivo |
|---|---|---|
| `TRISC3`, `TRISC4` | 1 | "Selection of any I2C mode with the SSPEN bit set, forces the SCL and SDA pins to be open drain, provided these pins are programmed to be inputs" (§13.4) |
| `SSPADD` | 49 | 100 kHz (§2.1) |
| `SSPSTATbits.SMP` | 1 | "Slew rate control disabled for standard speed mode (100 kHz and 1 MHz)" (Reg. 13-1) |
| `SSPSTATbits.CKE` | 0 | Valor de reset; DS41291F solo describe CKE para SPI |
| `SSPCON2` | 0x00 | Sin Start, Stop, Repeated Start, recepción ni ACK pendientes |
| `SSPCON` | 0x28 | SSPEN = 1, SSPM<3:0> = 1000 (I2C maestro); WCOL = SSPOV = 0 |
| `PIE1bits.SSPIE` | 0 | `i2c-v2` consulta SSPIF por sondeo; la ISR del sistema no atiende al MSSP |
| `PIR1bits.SSPIF` | 0 | Limpio al iniciar |

Orden en `main()`: `init_i2c()`, después `init_veml7700()` e `init_iaq_core()`, todo antes de activar PEIE y GIE.

### 2.3 Librería `i2c-v2` (sin modificar)

| Función | Uso |
|---|---|
| `i2c_start()` | SEN = 1 y espera SSPIF |
| `i2c_rstart()` | RSEN = 1 y espera SSPIF |
| `i2c_stop()` | PEN = 1 y espera SSPIF |
| `i2c_write(dato)` | Escribe SSPBUF, espera SSPIF y devuelve 1 si el esclavo respondió ACK |
| `i2c_read(ack)` | RCEN = 1, espera, lee SSPBUF y envía ACK (1) o NACK (0) |

`I2C_ACK = 1` e `I2C_NACK = 0` están en `i2c_bus.h`, porque `i2c-v2.c` define sus macros solo dentro del `.c`.

Para compilar en MPLAB X hay que añadir `lib/i2c-v2.c` al proyecto, y `lib/` e `include/` a las rutas de *include*.

## 3. Clock stretching (DD-54)

- El iAQ-Core lo exige: "Bus master clock stretching support is required" (Fig. 8). El módulo puede mantener SCL a nivel bajo tras recibir y reconocer un byte hasta que está listo.
- El PIC16F886 lo soporta por hardware, en §13.4.12, *Clock Arbitration*: "When the SCL pin is allowed to float high, the Baud Rate Generator (BRG) is suspended from counting until the SCL pin is actually sampled high. When the SCL pin is sampled high, the Baud Rate Generator is reloaded… This ensures that the SCL high time will always be at least one BRG rollover count, in the event that the clock is held low by an external device." También lo describen §13.4.5 y las Fig. 13-12 y 13-19, y ocurre "during any receive, transmit or Repeated Start/Stop condition".
- **Consecuencia:** no hace falta *clock stretching* por software. Mientras el esclavo retiene SCL, el MSSP no completa la operación, SSPIF no se activa y `wait_MSSP()` sigue esperando.

## 4. VEML7700 (DD-55, DD-56)

### 4.1 Direcciones y transacciones

Dirección de 7 bits 0x10: escritura 0x20, lectura 0x21 (datasheet §2, Device Address).

**Configuración**, una vez en `init_veml7700()` (Fig. 7, "Send byte"):

```
S | 0x20 A | 0x00 (command code #0) A | 0x00 (LSB) A | 0x18 (MSB) A | P
```

**Lectura de ALS**, cada 5 s en `veml7700_leer()` (Fig. 7, "Receive byte"):

```
S | 0x20 A | 0x04 (command code #4) A | Sr | 0x21 A | LSB (ACK del maestro) | MSB (NACK del maestro) | P
```

El VEML7700 envía **primero el LSB**: cuentas = (MSB << 8) | LSB. Es el orden **interno del sensor** y no tiene nada que ver con el orden de bytes del protocolo SMA-COMP (P-UART-02).

Se comprueba el ACK de cada byte escrito. **Si falla un ACK**:

1. Se termina la transacción de forma limpia con STOP.
2. `veml7700_disponible = 0`.
3. `veml7700_leer()` devuelve 0 y `luminosidad` no se actualiza (conserva el último valor válido).
4. En el siguiente ciclo de 5 s se intenta una **lectura normal**.

### 4.1.1 Estados `veml7700_disponible` y `veml7700_configurado` (DD-61)

**"Disponible" y "configurado" son estados distintos.** Un sensor puede responder por I2C y aun así no valer para luminosidad, si no se ha confirmado que usa la configuración esperada.

| Flag | 1 significa | 0 significa | Lo modifica |
|---|---|---|---|
| `veml7700_disponible` | El sensor respondió con todos los ACK en la última operación I2C | Falló algún ACK en la última operación | `init_veml7700()` y cada `veml7700_leer()` |
| `veml7700_configurado` | La escritura de ALS_CONF = 0x1800 terminó con todos los ACK: se garantizan *gain* × 1/4 e IT = 100 ms | No se puede garantizar que el sensor use esa configuración | Solo `init_veml7700()` |

En `init_veml7700()`:
1. `veml7700_configurado = 0` y `veml7700_disponible = 0`.
2. Se intenta escribir ALS_CONF = 0x1800.
3. Si todos los ACK son correctos, los dos flags pasan a 1. Si no, se quedan a 0.

En `veml7700_leer()`, cada 5 s:

| `configurado` | Resultado de la lectura | `disponible` | `luminosidad` |
|---|---|---|---|
| 1 | Todos los ACK | 1 | Se actualiza con `veml7700_lux()` |
| 1 | Falla un ACK | 0 | Se conserva el último valor válido |
| 0 | Todos los ACK | 1 | **No se actualiza**: las cuentas no se interpretan con 0,2304 lx/cuenta |
| 0 | Falla un ACK | 0 | No se actualiza |

`veml7700_leer()` devuelve 1 solo en el primer caso; `main.c` solo llama a `veml7700_lux()` cuando devuelve 1.

Si `init_veml7700()` falla en el arranque, `veml7700_configurado` se queda a 0 hasta el siguiente Reset. **No hay reconfiguración automática cada 5 s.**

**Relación con ENC-20:** los dos flags, junto con `iaq_estado`, son la información interna de "sensores disponibles" que pide ENC-20. Un VEML7700 con `disponible = 1` y `configurado = 0` responde pero no da luminosidad válida. Cómo transmitir esto a SMA-COMP sigue abierto (P-UART-03); no se crea ningún comando nuevo.

### 4.1.2 Sin reconfiguración tras un fallo

**No se reescribe ALS_CONF tras un fallo.** ALS_CONF solo se escribe en `init_veml7700()`. Motivos:
- un NACK puede deberse al bus o al hardware, no a una pérdida de configuración;
- reconfigurar no garantiza resolverlo;
- después de reactivar o configurar el sensor hay que esperar (2,5 ms + ALS_IT) antes de tener una medida válida.

### 4.2 Configuración elegida: ALS_CONF_0 = 0x1800

| Campo | Bits | Valor | Significado |
|---|---|---|---|
| reserved | 15:13 | 000 | Obligatorio |
| ALS_SM (*gain*) | 12:11 | **11** | **ALS gain × 1/4** |
| reserved | 10 | 0 | Obligatorio |
| ALS_IT | 9:6 | **0000** | **100 ms** (tiempo estándar según la nota de aplicación) |
| ALS_PERS | 5:4 | 00 | Sin uso: no hay interrupción |
| reserved | 3:2 | 00 | Obligatorio |
| ALS_INT_EN | 1 | 0 | Interrupción desactivada |
| ALS_SD | 0 | 0 | Sensor encendido |

Por qué esta configuración:
- La nota de aplicación recomienda empezar con *gain* bajo (1/8 o 1/4) "to avoid possible saturation / overflow effects".
- Con *gain* 1/4 y 1/8 la salida es "strictly linear" de 0,0036 lx a unos 1000 lx.
- *Gain* 1/4 da el doble de resolución que 1/8 con un rango de hasta 15 099 lx, suficiente para una lámpara de mesa.

**Registro 0x03 (Power Saving Mode)**: no está reservado entero. Según el datasheet:

| Bits | Campo |
|---|---|
| 15:3 | Reservados (0) |
| 2:1 | PSM (modo de ahorro: refresco de 600 a 4800 ms según la tabla "Refresh time") |
| 0 | PSM_EN |

En esta versión **no se escribe**: se trabaja con PSM_EN = 0, el valor por defecto según la nota de aplicación, es decir, con medidas continuas. El sensor mide cada 100 ms y la lectura de cada 5 s devuelve la última medida.

Tras activar ALS_SD = 0 hay que esperar 2,5 ms antes de la primera medida, y los datos son válidos después de un ALS_IT (100 ms). Como la primera lectura se hace con el primer `flag_5s` (5 s después del arranque), no hace falta ninguna espera explícita en `init_veml7700()`.

### 4.3 Resolución y conversión a lux

Tabla "Resolution and maximum detection range" de la nota de aplicación, con *gain* 1/4 e IT = 100 ms: **0,2304 lx/cuenta**, máximo **15 099 lx**.

Ecuación (datasheet, nota de Table 1, y nota de aplicación):

```
lux = cuentas · resolución = cuentas · 0,2304
```

Ejemplo de la nota de aplicación: 1480 cuentas con *gain* 1/4 e IT = 100 ms dan 341 lx.

Implementación entera, sin `float`:

```c
lux = ((unsigned long)cuentas * 2304 + 5000) / 10000;    // redondeo al entero más cercano
```

- 65 535 · 2304 ≈ 1,5·10⁸ cabe en `unsigned long`.
- El resultado máximo, 15 099 lx, cabe en `unsigned int`.
- Formato interno: `unsigned int luminosidad` en **lx enteros**. La resolución del sensor (0,23 lx) es mejor que 1 lx, pero MO-40 pide lx y no hacen falta decimales.

### 4.4 Limitaciones

- **Por encima de unos 1000 lx** la salida deja de ser lineal. La nota de aplicación da una fórmula de corrección polinómica de 4º grado (y = 6,0135·10⁻¹³x⁴ − 9,3924·10⁻⁹x³ + 8,1488·10⁻⁵x² + 1,0023x). **No se aplica**: necesitaría `float` o aritmética de muchos bits, con mucho coste en el PIC16. Pendiente: P-SEN-05.
- Por encima de 15 099 lx el sensor satura en 65 535 cuentas.

## 5. iAQ-Core (DD-57, DD-58)

### 5.1 Dirección y transacción

- Dirección de 7 bits 0x5A. Lectura: **0xB5**.
- El datasheet pide: "Please avoid addressing the iAQ-Core with write bit. This could cause a loss of communication relevant information on modules side and the iAQ-Core is no longer contactable."
- **Nunca se envía 0xB4**: no hay transacción de inicialización; `init_iaq_core()` solo inicializa variables.

Lectura de 3 bytes, cada 5 s en `iaq_core_leer()`:

```
S | 0xB5 A | byte0 (ACK) | byte1 (ACK) | byte2 (NACK) | P
```

"If only the indoor air quality value and the status byte is required, the master should request three bytes". Tras el último byte pedido, el maestro envía NACK y STOP. No se leen la resistencia (bytes 3–6) ni el TVOC (bytes 7–8).

Si la dirección no recibe ACK, se envía STOP y `iaq_estado = IAQ_NO_RESPONDE`.

### 5.2 Interpretación de los bytes

| Byte | Contenido | Tratamiento |
|---|---|---|
| 0 | Predicción de CO2, **MSB** | `co2 = (byte0 << 8) \| byte1` |
| 1 | Predicción de CO2, **LSB** | |
| 2 | Status | Tabla 5.3 |

Orden de los bytes, según el datasheet: "The slave will answer by sending bytes with MSB first. Byte0 and byte1 contain the prediction value". La ecuación del TVOC del mismo datasheet (EQ3, "tvoc eq = byte7 · 2⁸ + byte8") sigue el mismo criterio.

Es el **orden interno del iAQ-Core** (MSB primero), al contrario que el VEML7700 (LSB primero), y no tiene relación con P-UART-02.

Valores típicos: 450 ppm; rango especificado de 450 a 2000 ppm CO2 equivalente, aunque "Values above the defined sensing range are provided as well".

### 5.3 Status y estado interno (ENC-20)

| Byte de status | Significado (datasheet) | `iaq_estado` | `iaq_co2` |
|---|---|---|---|
| 0x00 | OK (*data valid*) | `IAQ_DISPONIBLE` | **Se actualiza** |
| 0x10 | RUNIN (*warm up phase*) | `IAQ_CALENTANDO` | No se actualiza |
| 0x01 | BUSY ("re-read multi byte data!") | `IAQ_OCUPADO` | No se actualiza (el valor de 16 bits puede estar a medio actualizar) |
| 0x80 | ERROR ("if constant: replace sensor") | `IAQ_ERROR` | No se actualiza |
| Otro | No documentado | `IAQ_ERROR` (provisional, P-SEN-06) | No se actualiza |
| Sin ACK de la dirección | — | `IAQ_NO_RESPONDE` | No se actualiza |
| Todavía no leído | — | `IAQ_SIN_LEER` | 0, con `iaq_co2_valido = 0` |

- **Nunca se inventa un valor de CO2.** `iaq_co2` solo cambia con status OK, y `iaq_co2_valido` indica si ha habido al menos una lectura válida.
- `iaq_status` guarda el último byte de status recibido, para depuración.
- **BUSY**: no se repite la lectura en la misma pasada, para no alargar el bloque de 5 s. Se vuelve a intentar 5 s después.
- **RUNIN**: el datasheet indica "First functional reading after start up: 5 minutes". Durante ese tiempo se espera `IAQ_CALENTANDO`. Es justo la información de "sensores de arranque prolongado" de ENC-20.

## 6. Bloque `flag_5s` (DD-59)

Orden:

1. Temperatura (AN2): `adc_leer()` y `temperatura_convertir()`.
2. Humedad (AN1): `adc_leer()` y `humedad_convertir()`, que usa la temperatura.
3. Luminosidad: `veml7700_leer()` y, si es válida, `veml7700_lux()`.
4. CO2: `iaq_core_leer()`.
5. Encolar la trama de temperatura `0x06` (DD-47, DD-53).

Primero van las analógicas, que son rápidas y acotadas, y después el I2C, cuya duración depende de los esclavos. Así, si el I2C se retrasa, las medidas analógicas de esa pasada ya están tomadas.

Luminosidad, CO2 y humedad no se envían: P-UART-02 (y P-UART-05 para la humedad).

## 7. Tiempos estimados

Base a 100 kHz: TBRG = 5 µs, un bit = 10 µs, y un byte con su ACK = 9 bits = 90 µs. Start ≈ 2 TBRG, Repeated Start y Stop ≈ 3 TBRG.

| Transacción | Composición | Bus | Con código (≈ +10 %) |
|---|---|---|---|
| Configuración del VEML7700 (solo al arrancar) | S + 4 bytes + P | ≈ 385 µs | ≈ 0,4 ms |
| Lectura del VEML7700 | S + 2 bytes + Sr + 1 byte + 2 bytes + P | ≈ 490 µs | ≈ 0,55 ms |
| Lectura del iAQ-Core, sin *stretching* | S + 1 byte + 3 bytes + P | ≈ 385 µs | ≈ 0,45 ms |
| **I2C por pasada de 5 s, sin *stretching*** | | | **≈ 1 ms** |

Bloque `flag_5s` completo, sin *stretching*: unos 1 ms de analógicas y cálculos (`sensores-analogicos.md` §6) más 1 ms de I2C, es decir **≈ 2 ms**.

**Con *clock stretching*:**
- El datasheet del iAQ-Core no da una duración máxima. Solo dice que el módulo puede retener SCL "until the iAQ-Core module is ready".
- **No se puede garantizar** una cota superior del bloque de 5 s, ni que termine en menos de 10 ms.
- Habrá que medirlo en el hardware (P-I2C-01).

## 8. Interacción con MO-20 (ruido cada 10 ms)

El bloque de 5 s se ejecuta en la misma vuelta del `while(1)` en la que se toma la muestra de ruido del tic de 5 s y se cierra la ventana de 1 s, y lo hace después de ambas cosas. Por tanto:

- **Sin *stretching* (≈ 2 ms)**: la siguiente muestra de ruido se toma a tiempo. No hay interferencia.
- **Si el bloque supera unos 10 ms**: la ISR sigue contando y activa `flag_10ms`, pero varias interrupciones se funden en una sola muestra. **Se pierden muestras de ruido** de la ventana que acaba de empezar (MO-20 degradado). La asignación de muestras a ventanas no se altera, porque el cierre ya se hizo antes. Solo si el bloqueo superase 1 s se retrasaría el cierre siguiente.
- **Si el bus se bloquea** (§9), el `while(1)` se detiene indefinidamente.

Por ahora no se cambia la arquitectura. Primero hay que medir el *stretching* real del iAQ-Core (P-I2C-01). Se puede hacer con el *stopwatch* del simulador (sin el sensor real no es representativo), conmutando un pin libre (por ejemplo RB0) alrededor de `iaq_core_leer()`, o leyendo TMR1 antes y después.

## 9. Limitación: `wait_MSSP()` sin *timeout* (R-I2C-01)

`lib/i2c-v2.c`:

```c
void wait_MSSP(void)
{
    while(!PIR1bits.SSPIF);
    PIR1bits.SSPIF = 0;
}
```

La espera no tiene límite. **No se modifica en esta iteración.** Riesgo técnico pendiente de validación:

- **Avería del bus** (SDA o SCL en cortocircuito a masa, sin *pull-ups*).
- **Esclavo que no libera SCL** (*clock stretching* sin fin, esclavo colgado).
- **Desconexión problemática** del conector del CA.

En cualquiera de estos casos `wait_MSSP()` puede no volver nunca y **bloquear el `while(1)`**. Consecuencias: se detienen el ruido, los envíos y el procesado de tramas recibidas.

- La ISR sigue funcionando: Timer1 cuenta y la UART sigue recibiendo en el buffer, pero el `while(1)` no la consume.
- `init_veml7700()` se ejecuta antes de GIE, así que un bus bloqueado en el arranque impide llegar al `while(1)`.
- El *watchdog* está desactivado (WDTE = OFF, DD-35), así que no hay recuperación automática.

No se propone todavía un *timeout* alternativo.

Matización tras la fase de simulación (2026-11-27, `validacion-simulacion.md` §13.4). R-I2C-01 y DD-60 siguen abiertos.

### 9.1 Bloqueo observado en el simulador

En VAL-20 (variante FW-S2), tras `SSPCON2bits.SEN = 1` SSPIF no llegó a activarse y la ejecución se quedó en `while(!PIR1bits.SSPIF);`. No se sabe la causa: puede ser el soporte del MSSP en el simulador o el estado simulado de SCL y SDA. **No demuestra** que el hardware vaya a bloquearse. Por eso el firmware integrado no se ha ejecutado en el simulador.

### 9.2 Riesgo en hardware real

El bloqueo indefinido solo ocurre cuando una operación del MSSP (START, STOP, *repeated START*, escritura, lectura o ACK) **no termina** y SSPIF no se activa. Es entonces cuando `wait_MSSP()` no vuelve.

### 9.3 Ausencia de ACK

Que no haya esclavo **no implica bloqueo**. En un bus que funciona eléctricamente (con *pull-ups* y líneas libres), el MSSP termina la transmisión del byte, activa SSPIF y `i2c_write()` devuelve 0 (NACK). El firmware ya trata este caso (`veml7700_disponible = 0`, `IAQ_NO_RESPONDE`, §4.1.1 y §5.3). Esta rama **no se ha ensayado**.

### 9.4 Clock stretching

Mientras el iAQ-Core retiene SCL, el *clock arbitration* del MSSP no completa la operación (§3). Una retención larga alarga el bloque de 5 s (§8, P-I2C-01). Una retención sin fin, o un SCL que nunca llega a leerse alto, provoca el bloqueo.

### 9.5 Alimentación, pull-ups y adaptación de niveles

Sin *pull-ups*, con una línea a masa, con los sensores sin alimentar de forma que fuercen el bus, o sin adaptación de nivel (H-04, H-05, P-I2C-02), es posible que START, STOP o el reloj no se completen y se produzca el bloqueo. Se comprueba en hardware antes que cualquier prueba I2C.

### 9.6 Consecuencias según el momento del bloqueo

- **Durante el arranque** (`init_veml7700()`, antes de PEIE y GIE): las interrupciones **no** están habilitadas, así que la ISR no se ejecuta y la UART no guarda nada en el buffer. No se llega al `while(1)`. El ventilador y los LEDs ya tienen su estado inicial (DD-66, DD-71), pero no se mide, no se envía y no se atienden órdenes.
- **Durante el bucle principal** (bloque `flag_5s`): la ISR sigue funcionando (Timer1 y la recepción UART en el buffer, hasta llenarlo), pero nadie atiende los flags. Se detienen el ruido, las medidas de 5 s, los envíos, el procesado de órdenes y el avance del guardado en EEPROM. No hay *watchdog* (DD-35).

No se modifica `lib/i2c-v2.c` ni se implementa ningún mecanismo de recuperación sin aprobación.

## 10. Hipótesis de hardware

| ID | Hipótesis |
|---|---|
| **H-04** | El CA tiene *pull-ups* en SCL y SDA. El iAQ-Core los exige ("External pull-up resistor required") y la librería no activa ningún *pull-up* interno (RC3/RC4 no los tienen). |
| **H-05** | El CA **adapta los niveles** entre el PIC (VDD = 5 V) y los sensores, que son de 3,3 V (VEML7700: VDD de 2,5 a 3,6 V, "I2C H-level range = 1.3 V to 3.6 V"; iAQ-Core: 3,3 V). Las entradas SCL/SDA del PIC son Schmitt trigger (Tabla 1-1: "SCL ST OD") con **VIH mínima de 0,8·VDD = 4,0 V** (D041). Con *pull-ups* a 3,3 V el PIC no tendría garantizado leer un nivel alto, y el *clock arbitration* podría esperar indefinidamente a ver SCL alto (§9). Con *pull-ups* a 5 V se superarían los 3,6 V del VEML7700. |

**Confirmado (P-I2C-02, pendiente crítico de hardware):**

- RC3/SCL y RC4/SDA del PIC16F886 son entradas Schmitt trigger.
- Con VDD = 5 V, la VIH mínima garantizada es 0,8·VDD = 4,0 V.
- El VEML7700 admite como máximo 3,6 V en el bus.
- Por tanto, **no es válido conectar directamente el bus de 3,3 V de los sensores al PIC a 5 V.**
- El CA debe proporcionar **adaptación de nivel I2C bidireccional** (SDA y SCL, este último también por el *clock stretching* del iAQ-Core) y los ***pull-ups* adecuados en cada lado**.
- Es una responsabilidad del hardware (CA): **el firmware no lo compensa** ni debe intentarlo.

Consecuencia para las pruebas:
- **Las pruebas I2C reales (VEML7700 e iAQ-Core) dependen de validar antes esta parte del CA.**
- Sin la adaptación de nivel, un fallo del bus no indica un error del firmware. Además, el *clock arbitration* podría esperar indefinidamente a ver SCL alto y bloquear el `while(1)` (R-I2C-01).
- Hasta validarla, el firmware I2C solo puede revisarse en compilación y en simulación.

## 11. RAM añadida

| Elemento | Bytes |
|---|---|
| `veml7700_disponible`, `veml7700_configurado` | 2 |
| `iaq_estado`, `iaq_status`, `iaq_co2_valido` | 3 |
| `iaq_co2` | 2 |
| `luminosidad` (`main.c`) | 2 |
| `cuentas_als` (local de `main`) | 2 |
| Locales y parámetros de `veml7700_leer()`, `veml7700_lux()` e `iaq_core_leer()` (pila compilada, solapables) | ≈ 8 |
| **Total** | **≈ 19 bytes** |

## 12. Pendientes

| ID | Cuestión |
|---|---|
| **R-I2C-01** | `wait_MSSP()` sin *timeout*: si una operación del MSSP no termina (bus averiado, SCL retenida, sin *pull-ups* o adaptación de nivel), se bloquea el `while(1)` o el arranque. La ausencia de esclavo con un bus que funciona da NACK, no bloqueo. Bloqueo observado en el simulador (VAL-20). Riesgo aceptado temporalmente; sigue abierto (§9.1 a §9.6). |
| **P-I2C-01** | Duración real del *clock stretching* del iAQ-Core (sin máximo en el datasheet) y su efecto sobre MO-20. Hay que medirla. |
| **P-I2C-02** | **Pendiente crítico de hardware.** No es válido conectar directamente el bus de 3,3 V al PIC a 5 V (VIH ≥ 4,0 V en SCL/SDA; VEML7700 ≤ 3,6 V). El CA debe tener adaptación de nivel bidireccional y *pull-ups* adecuados (H-04, H-05). No se compensa por firmware. Las pruebas I2C reales dependen de validarlo. |
| **P-SEN-05** | VEML7700 por encima de unos 1000 lx: no se aplica la corrección polinómica de la nota de aplicación. Saturación por encima de 15 099 lx. |
| **P-SEN-06** | Códigos de status del iAQ-Core no documentados: se tratan como `IAQ_ERROR` de forma provisional. |
| **P-UART-02** | Orden de bytes del protocolo SMA-COMP para luminosidad, CO2 y humedad. Es distinto del orden interno de cada sensor. |
| **P-UART-03** | Cómo transmitir a SMA-COMP el estado del iAQ-Core (`iaq_estado`) y el estado del VEML7700 (`veml7700_disponible` y `veml7700_configurado`) para ENC-20. |
