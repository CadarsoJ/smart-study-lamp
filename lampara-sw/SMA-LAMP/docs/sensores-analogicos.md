# SMA-LAMP — Sensores analógicos: temperatura (LM35) y humedad (HIH-4000)

> Fuentes:
> - `docs/datasheets/LM35-texas-instruments.pdf` (SNIS159H): §7.3.1 función de transferencia, Fig. 14 y Tabla 1.
> - `docs/datasheets/HIH-4000-series.pdf`: tabla de especificaciones, Tabla 2 y Fig. 6.
> - `docs/datasheets/PIC16F88X.pdf`: cap. 9 ADC.
> - `docs/requisitos-v-0-4.pdf`: MO-30, MO-40, PC-20 y PC-50.
>
> Decisiones: DD-13, DD-14, DD-20, DD-43, DD-44, DD-48 a DD-53 en `decisiones-diseno.md`.
> Implementación: `include/temperatura.h`, `src/temperatura.c`, `include/humedad.h`, `src/humedad.c` y el bloque `flag_5s` de `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple | Estado |
|---|---|---|---|
| **MO-30** | Muestrear humedad y temperatura cada 5 s. | Bloque `flag_5s` de `main.c` | Implementado |
| **MO-40** | Temperatura en ºC y humedad en %. | `temperatura_convertir()` y `humedad_convertir()` | Implementado |
| **PC-50** | Temperatura (`0x06`): 1 byte, ºC sin decimales. | `protocolo_enviar_trama(..., CMD_TEMPERATURA, &temperatura, 1)` | Implementado (LONGITUD provisional, DD-47) |
| **PC-20** | Humedad (`0x03`): 2 bytes. | Valor preparado en `humedad`. **No se envía** | Bloqueado por P-UART-02 y P-UART-05 |

## 2. Hipótesis de hardware

| ID | Hipótesis | Afecta a |
|---|---|---|
| **H-01** | VDD = 5,00 V. El ADC usa VREF+ = VDD (DD-20), así que el LM35, que da una tensión absoluta, depende de la exactitud de VDD. | Temperatura |
| **H-02** | El HIH-4000 se alimenta con el mismo VDD que la referencia del ADC. Como el sensor es ratiométrico, VSUPPLY se cancela y no depende del valor exacto de VDD. | Humedad |
| **H-03** | El circuito de acondicionamiento (CA) entrega las salidas del LM35 y del HIH-4000 sin cambiar su escala (ganancia 1, sin desplazamiento). No hay esquema del CA en `docs/` para comprobarlo. | Las dos |

Todas quedan pendientes de verificar (P-SEN-01).

## 3. Temperatura: LM35 por AN2 (DD-49, DD-50)

### 3.1 Ecuación

Datasheet del LM35, §7.3.1, Ec. 1:

```
VOUT = 10 mV/ºC · T
```

Con el ADC (VREF+ = VDD = 5 V, 10 bits, LSB = VDD/1024):

```
VOUT = adc · 5 V / 1024
T [ºC] = VOUT / 10 mV = adc · 500 / 1024 ≈ adc · 0,488
```

### 3.2 Implementación entera y redondeo

```c
t = ((unsigned long)adc * 500 + 512) / 1024;   // redondeo al entero más cercano
if (t > 255) t = 255;                           // saturación (P-SEN-02)
```

- **Redondeo al entero más cercano**: se suma media unidad (512/1024) antes de dividir. Por ejemplo, 24,6 ºC da 25 y 24,4 ºC da 24.
- Resultado: `unsigned char` en ºC enteros. Es directamente el byte de PC-50.
- Aritmética de 32 bits (`unsigned long`): 1023 · 500 = 511 500 no cabe en 16 bits.

### 3.3 Resolución y rango

| Concepto | Valor |
|---|---|
| Resolución del ADC | 4,88 mV/LSB, es decir **0,488 ºC/LSB** |
| Exactitud del LM35 | ±0,5 ºC a 25 ºC, ±1 ºC de −55 a 150 ºC (Tabla 1). Depende de la variante. |
| Rango del circuito básico (Fig. 14, alimentación simple) | 2 ºC a 150 ºC |
| Rango que puede representar el ADC | 0 a 5 V, es decir 0 a 500 ºC teóricos |
| Rango del byte de protocolo | 0 a 255 ºC, sin signo |

### 3.4 Limitaciones

- **Temperaturas negativas**: no se pueden medir. El circuito básico no da tensión negativa y el ADC tiene VREF- = VSS. Por debajo de unos 2 ºC la lectura tiende a 0. El protocolo (1 byte) tampoco especifica signo. Pendiente: P-SEN-02.
- **Por encima de 255 ºC**: solo puede ocurrir por avería o por un fallo del CA (el LM35 llega como máximo a 150 ºC). Se satura en 255 de forma provisional. Pendiente: P-SEN-02.
- La exactitud absoluta depende de VDD (H-01). Por ejemplo, con VDD = 4,9 V el error es de −2 %, unos −0,5 ºC a 25 ºC.
- El nombre "LM35-LP" indica el encapsulado TO-92 (LP). En ese encapsulado hay varias variantes (LM35C, LM35CA, LM35D) con rangos distintos. Pendiente: P-SEN-04.

## 4. Humedad: HIH-4000 por AN1 (DD-51, DD-52)

### 4.1 Ecuaciones

Datasheet del HIH-4000, tabla de especificaciones:

```
VOUT = VSUPPLY · (0,0062 · RH_sensor + 0,16)          (ajuste de 1er orden, típico a 25 ºC)
RH_real = RH_sensor / (1,0546 − 0,00216 · T)          (compensación de temperatura, T en ºC)
```

"Sensor is ratiometric to supply voltage." Con H-02, VOUT / VSUPPLY = adc / 1024:

```
RH_sensor [%] = (adc / 1024 − 0,16) / 0,0062 = (adc − 163,84) / 6,3488
```

### 4.2 Implementación entera en décimas de %

```c
if (adc <= 163) return 0;                                     // < 0 % RH
rh = ((unsigned long)adc * 6250 - 1024000) / 3968;            // RH_sensor en décimas
rh = (rh * 100000) / (105460 - 216 * (unsigned long)T);       // compensación de temperatura
if (rh > 1000) rh = 1000;                                     // > 100 % RH
```

Origen de las constantes:
- `RH·10 = (10·adc − 1638,4) / 6,3488`. Multiplicando numerador y denominador por 10 000 y dividiendo por 16 sale `(6250·adc − 1 024 000) / 3968`.
- `1 / (1,0546 − 0,00216·T) = 100 000 / (105 460 − 216·T)`.

Comprobado en el PC contra la fórmula en coma flotante para todo el rango del ADC y T = 0, 25, 40 y 60 ºC: error máximo de unas 0,2 décimas de % (0,02 % RH), por truncamiento.

Valores máximos intermedios: 1353 · 100 000 ≈ 1,4·10⁸, que cabe en `unsigned long` (32 bits). El denominador mínimo, con T = 255, es 50 380 y siempre es positivo.

La compensación usa la temperatura entera del LM35 de la misma pasada de 5 s, por eso se lee la temperatura primero. Un error de ±0,5 ºC en T cambia el resultado menos de un 0,11 %.

### 4.3 Formato interno

`unsigned int humedad` en **décimas de % RH**, de 0 a 1000 (por ejemplo, 528 = 52,8 %).

- Se elige porque la resolución del ADC (0,16 % RH/LSB) es mejor que el % entero, y así no se pierde información antes de decidir la codificación de protocolo.
- **No es la codificación de protocolo.** PC-20 solo dice "2 bytes". No dice si el valor va en % entero, en décimas u otra escala (P-UART-05), ni en qué orden van los bytes (P-UART-02). Por eso **la trama `0x03` no se envía todavía**.

### 4.4 Resolución y limitaciones

| Concepto | Valor |
|---|---|
| Pendiente | 0,0062 · 5 V = 31 mV/% RH (datasheet, Tabla 2: 31,483 mV/% RH en un ejemplo calibrado) |
| Resolución del ADC | 4,88 mV/LSB, es decir **≈ 0,16 % RH/LSB** |
| Exactitud del sensor | ±3,5 % RH (Tabla 2, con la pendiente y el *offset* del ajuste) |
| Lectura a 0 % RH | 0,8 V, adc ≈ 164 |
| Lectura a 100 % RH | 3,9 V, adc ≈ 799 |

- Las lecturas por debajo de 0 % o por encima de 100 % se saturan a 0 y 1000 de forma provisional (P-SEN-03).
- La ecuación es el ajuste **típico** (1er orden). Las constantes calibradas de cada sensor solo están disponibles con los modelos -003/-004, que traen hoja de calibración. Se usan las típicas.
- El datasheet avisa de que la exposición prolongada a más del 90 % RH desplaza 3 % RH de forma reversible, y de que el sensor es sensible a la luz.
- La Fig. 6 exige una carga mínima de 80 kΩ. La entrada del ADC lo cumple, pero el datasheet no da la impedancia de salida del sensor, así que el margen del tiempo de adquisición (20 µs, DD-44) también cubre este punto.

## 5. Adquisición cada 5 s (DD-53)

```c
if(flag_5s)
{
    flag_5s = 0;

    valor_adc = adc_leer(ADC_CANAL_TEMPERATURA);        // AN2
    temperatura = temperatura_convertir(valor_adc);

    valor_adc = adc_leer(ADC_CANAL_HUMEDAD);            // AN1
    humedad = humedad_convertir(valor_adc, temperatura);

    protocolo_enviar_trama(LONGITUD_PENDIENTE, CMD_TEMPERATURA, &temperatura, 1);
    // Humedad (0x03): no se envía hasta resolver P-UART-02 y P-UART-05
}
```

`temperatura` y `humedad` son globales de `main.c` (últimas medidas), inicializadas a 0.

### 5.1 Cambio de canal

`adc_leer(canal)`, revisada:

1. Escribe CHS<3:0> con el canal nuevo.
2. Espera **siempre** `ADC_TACQ_US` = 20 µs, después del cambio.
3. Solo entonces pone GO/DONE a 1.
4. Espera el final y lee ADRESH:ADRESL.

No se reutiliza ninguna conversión anterior. La espera de 2 TAD del §9.2.3 solo se aplica cuando se aborta una conversión, lo que aquí no se hace.

Secuencia en el tic de 5 s (que coincide con los de 10 ms y 1 s): AN0 (ruido) → AN2 (temperatura) → AN1 (humedad). Cada cambio tiene su propia adquisición.

## 6. Tiempo e interacción con el ruido

| Operación | Tiempo estimado |
|---|---|
| `adc_leer(AN2)` | ≈ 40 µs (20 µs de adquisición + 17,6 µs de conversión + código) |
| `adc_leer(AN1)` | ≈ 40 µs |
| `temperatura_convertir()`: multiplicación y división de 32 bits | ≈ 0,1–0,2 ms |
| `humedad_convertir()`: 2 multiplicaciones y 2 divisiones de 32 bits | ≈ 0,2–0,5 ms |
| Encolar la trama de temperatura (6 bytes) | Decenas de µs |
| **Total del bloque `flag_5s`** | **≈ 0,4–0,8 ms** (cota superior razonable: 1 ms) |

Las divisiones de 32 bits se hacen por software en el PIC16 (XC8). Se estiman en unos cientos a unos 1000 TCY cada una (0,2 µs/TCY). **Es una estimación, no una medida.** Se puede medir con el *stopwatch* del simulador de MPLAB X o conmutando un pin libre.

En el peor caso, el tic de 5 s coincide con los de 10 ms y 1 s. Esa vuelta del `while(1)` dura unos 0,04 ms (ruido) + unas decenas de µs (encolar ruido) + ≤ 1 ms (5 s), es decir **≤ 1,1 ms, muy por debajo de los 10 ms**. No se pierde ninguna muestra de ruido, y el criterio de cierre de ventana (DD-46) no cambia.

## 7. Cuestiones pendientes

| ID | Cuestión |
|---|---|
| **P-SEN-01** | Verificar H-01 (VDD = 5,00 V), H-02 (HIH-4000 alimentado con VDD) y H-03 (el CA no escala las señales) con el esquema del CA o midiendo. |
| **P-SEN-02** | Comportamiento de la temperatura fuera de lo que representa el byte: temperaturas negativas, por debajo de 2 ºC, o lecturas por encima de 255 ºC (avería). Provisional: saturación en 255; no se pueden medir negativas. |
| **P-SEN-03** | Comportamiento de la humedad fuera de 0–100 %. Provisional: saturación a 0 y 1000 décimas. |
| **P-SEN-04** | Variante exacta del LM35 en TO-92 (LM35C, CA o D): fija el rango y la exactitud. |
| **P-UART-02** | Orden de bytes de la humedad (2 bytes). |
| **P-UART-05** | Codificación de la humedad en sus 2 bytes: % entero, décimas de % u otra escala. PC-20 no lo especifica. |

## 8. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` VAL-04 a VAL-06 y VAL-08. Variante de firmware FW-S0. El estímulo analógico del simulador sobre AN2 se comportó como digital, así que se **inyectó** el resultado del ADC.

| Ensayo | Entrada | Esperado | Observado | Tipo |
|---|---|---|---|---|
| VAL-05 | ADC = 51 (≈ 0,249 V con H-01) | 25 ºC | `temperatura = 0x19` | Inyectado |
| VAL-06 | ADC = 482, T = 25 ºC | 500 décimas de % | `humedad = 0x01F4` | Inyectado |
| VAL-08 | `temperatura = 0x19` | `AA 00 06 19 00 00` | En `tx_buffer` | Inyectado |

Cada caso es un único punto. Sin ensayar: extremos y saturación (P-SEN-02, P-SEN-03), otras temperaturas de compensación, H-01 a H-03 (P-SEN-01), P-SEN-04 y la adquisición física. La trama de humedad sigue sin enviarse (P-UART-02, P-UART-05).
