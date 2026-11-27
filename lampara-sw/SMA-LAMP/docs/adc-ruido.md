# SMA-LAMP — ADC y nivel de ruido

> Fuentes: `docs/requisitos-v-0-4.pdf` (MO-10, MO-20, PC-30) y `docs/datasheets/PIC16F88X.pdf` (DS41291F: cap. 9 ADC, Tabla 9-1, Ec. 9-1, parámetros AD130 a AD132, Reg. 3-3 ANSEL, Reg. 9-1 ADCON0 y Reg. 9-2 ADCON1).
> Decisiones: DD-12 a DD-14, DD-20, DD-43 a DD-47 en `decisiones-diseno.md`.
> Implementación: `include/adc.h`, `src/adc.c`, `include/ruido.h`, `src/ruido.c` y `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple |
|---|---|---|
| **MO-10** | Ruido como tensión; categorías por lectura del ADC: [0, 400] bajo, [401, 900] intermedio, > 900 alto. | `adc_leer(ADC_CANAL_RUIDO)` y `ruido_clasificar()` |
| **MO-20** | Monitorizar el ruido cada 10 ms; cada segundo, mostrar solo la categoría más alta de ese segundo. | Bloques `flag_10ms` y `flag_1s` de `main.c` |
| **PC-30** | Comando `0x00`, 1 byte: `0` bajo, `1` intermedio, `2` alto. | `protocolo_enviar_trama(..., CMD_RUIDO, &categoria, 1)` |

## 2. Configuración del ADC (DD-43)

> La configuración sale de la hoja técnica. El enunciado de la práctica de ADC de la asignatura confirma que a 20 MHz hay que respetar el TAD mínimo de 1,6 µs, así que queda alineada con la metodología de la asignatura (DD-48).

### 2.1 Pines

| Pin | Canal | Uso | TRIS | ANSEL |
|---|---|---|---|---|
| RA0 (2) | AN0 | Ruido (en uso) | `TRISA0 = 1` | `ANS0 = 1` |
| RA1 (3) | AN1 | Humedad (preparado, sin usar) | `TRISA1 = 1` | `ANS1 = 1` |
| RA2 (4) | AN2 | Temperatura (preparado, sin usar) | `TRISA2 = 1` | `ANS2 = 1` |
| RA3 (5) | AN3 | Libre | — | `ANS3 = 0` |
| RA5 (7) | AN4 | Entrada `spi_dat_in` de `spi-master-v1` (DD-16) | — | `ANS4 = 0` |
| RB0–RB5 | AN8–AN13 | Libres | — | `ANSELH = 0x00` |

Resultado: `ANSEL = 0x07` y `ANSELH = 0x00`. ANS5 a ANS7 no existen en el PIC16F886 (Reg. 3-3, nota 2).

Dejar AN1 y AN2 como analógicos desde ya no genera conflicto: ya están asignados a humedad y temperatura (DD-13, DD-14), y una entrada analógica desconecta el buffer digital (Reg. 3-3, nota 1).

### 2.2 Registros

Antes de configurar el ADC, `init_adc()` desactiva de forma explícita los módulos que comparten pines con AN0 a AN2 (DD-48): `CM1CON0bits.C1ON = 0`, `CM2CON0bits.C2ON = 0`, `VRCONbits.VREN = 0` y `VRCONbits.VROE = 0`.


| Registro / bit | Valor | Significado |
|---|---|---|
| `ADCON1bits.ADFM` | 1 | Resultado justificado a la derecha: `ADRESH<1:0>:ADRESL` = 10 bits |
| `ADCON1bits.VCFG1` | 0 | VREF- = VSS (DD-20) |
| `ADCON1bits.VCFG0` | 0 | VREF+ = VDD (DD-20) |
| `ADCON0bits.ADCS1:ADCS0` | 10 | Reloj FOSC/32 |
| `ADCON0bits.CHS3:CHS0` | 0000 | AN0 al iniciar; `adc_leer()` lo cambia en cada lectura |
| `ADCON0bits.ADON` | 1 | ADC encendido de forma permanente |
| ADIE | Sin usar | Sin interrupción del ADC: se espera el final por sondeo de GO/DONE |

### 2.3 Reloj del ADC

| ADCS<1:0> | Fuente | TAD a 20 MHz | ¿Válido? |
|---|---|---|---|
| 00 | FOSC/2 | 100 ns | No: viola el TAD mínimo (Tabla 9-1, nota 2) |
| 01 | FOSC/8 | 400 ns | No: viola el TAD mínimo (Tabla 9-1, nota 2) |
| **10** | **FOSC/32** | **1,6 µs** | **Sí: igual al mínimo AD130 (1,6 µs)** |
| 11 | FRC | 2–6 µs | Por encima de 1 MHz solo se recomienda para convertir en Sleep (Tabla 9-1, nota 4) |

FOSC/32 es la única opción basada en FOSC válida a 20 MHz (ya se anotó en `analisis-requisitos.md` §9.1).

## 3. Lectura: `adc_leer(canal)` (DD-44)

1. Selecciona el canal: `ADCON0 = (ADCON0 & 0xC3) | ((canal & 0x0F) << 2)` (bits CHS<3:0>).
2. Espera el tiempo de adquisición: `__delay_us(ADC_TACQ_US)`, con `ADC_TACQ_US = 20`.
3. Inicia la conversión: `GO_nDONE = 1`.
4. Espera el final: `while(GO_nDONE);`.
5. Devuelve `(ADRESH << 8) | ADRESL`, de 0 a 1023.

Tiempo de adquisición: la Ec. 9-1 da 4,67 µs con una fuente de 10 kΩ a 50 ºC, y el parámetro AD132 fija un mínimo de 11,5 µs. Se usan 20 µs para tener margen, porque no se conoce la impedancia de salida del circuito CA. Se espera en cada lectura aunque el canal no cambie; así `adc_leer()` sirve igual para AN1 y AN2.

`adc.c` define `_XTAL_FREQ 20000000` para `__delay_us()`, igual que hace `spi-master-v1.c`.

### 3.1 Tiempo de una lectura

| Fase | Tiempo |
|---|---|
| Adquisición (`__delay_us`) | 20 µs |
| Conversión: 11 TAD × 1,6 µs (Fig. 9-2, AD131) | 17,6 µs |
| Arranque y código (TGO, selección de canal, lectura del resultado, llamada) | Unos pocos µs |
| **Total aproximado** | **≈ 40 µs** |

Supone un 0,4 % del periodo de 10 ms. Es una estimación: no se ha medido sobre el hardware.

## 4. Clasificación (DD-45)

`ruido_clasificar(valor_adc)`, en `ruido.c`:

| Lectura ADC | Categoría | Constante (`protocolo.h`, PC-30) |
|---|---|---|
| 0 – 400 (`RUIDO_LIMITE_BAJO`) | Bajo | `RUIDO_BAJO = 0` |
| 401 – 900 (`RUIDO_LIMITE_INTERMEDIO`) | Intermedio | `RUIDO_INTERMEDIO = 1` |
| > 900 | Alto | `RUIDO_ALTO = 2` |

Las categorías de MO-10 y la codificación de PC-30 coinciden, así que el valor clasificado se envía directamente.

## 5. Ventana de 1 segundo (DD-46)

Variable global `ruido_maximo` en `main.c`. Se inicializa a `RUIDO_BAJO`.

Bloque `flag_10ms`:

1. `flag_10ms = 0`.
2. `valor_ruido = adc_leer(ADC_CANAL_RUIDO)`.
3. `categoria = ruido_clasificar(valor_ruido)`.
4. Si `categoria > ruido_maximo`, actualiza `ruido_maximo`.

Bloque `flag_1s`, que solo se ejecuta si **no** hay muestra de 10 ms pendiente:

1. `flag_1s = 0`.
2. Guarda el máximo: `categoria = ruido_maximo`.
3. Reinicia la ventana: `ruido_maximo = RUIDO_BAJO`.
4. Encola la trama `0x00` con 1 byte de datos (`protocolo_enviar_trama()`), sin bloquear (DD-38).

### 5.1 Coincidencia de `flag_10ms` y `flag_1s`

En la interrupción número 100, la ISR activa `flag_10ms` y `flag_1s` a la vez. **Criterio: la muestra de esa interrupción pertenece a la ventana que se cierra.**

Implementación: el cierre se condiciona a `flag_1s && !flag_10ms`, y el bloque de 10 ms va antes en el `while(1)`.

| Caso | Qué pasa |
|---|---|
| El `while(1)` ve las dos flags a la vez | En la misma vuelta procesa primero la muestra y después cierra la ventana. |
| La interrupción 100 llega mientras se procesa la muestra 99 (después de borrar `flag_10ms`) | Al llegar al cierre, `flag_10ms` vuelve a valer 1, así que se aplaza. En la vuelta siguiente se procesa la muestra 100 y después se cierra. |
| La interrupción 100 llega después del bloque de 10 ms y antes de comprobar el cierre | `flag_10ms = 1`, así que se aplaza igual que en el caso anterior. |

En todos los casos la ventana que se envía incluye exactamente las muestras de las interrupciones 1 a 100 de ese segundo. El resultado no depende de en qué punto del bucle llegue la interrupción.

Hipótesis: el `while(1)` atiende cada `flag_10ms` antes de que llegue la siguiente (vuelta del bucle < 10 ms). Si una vuelta tardase más de 10 ms, varias interrupciones se fundirían en una sola muestra (ya anotado en `diseno-temporal.md` §7).

### 5.2 Envío y LONGITUD (DD-47)

La trama de ruido necesita un valor en el campo LONGITUD, que sigue abierto (P-UART-01). Se usa el marcador `LONGITUD_PENDIENTE` (`0x00`, en `protocolo.h`).

**No es una hipótesis sobre el significado de LONGITUD**: solo permite encolar la trama y probar el resto de la cadena. SMA-COMP podría rechazar estas tramas hasta que se sustituya el marcador.

La trama completa ocupa 6 bytes: `0xAA, LONGITUD_PENDIENTE, 0x00, categoría, 0x00, 0x00`.

## 6. RAM añadida

| Variable | Bytes |
|---|---|
| `ruido_maximo` (global) | 1 |
| `valor_adc` (local de `main`, `unsigned int`; también lo usa el bloque `flag_5s`) | 2 |
| `categoria` (local de `main`) | 1 |
| Parámetros y temporales de `adc_leer()` y `ruido_clasificar()` (pila compilada de XC8) | Unos 3–4 |
| **Total** | **≈ 7–8 bytes** |

Consumo total del firmware integrado según XC8: 199 de 368 bytes. Se mantiene sin optimizar (DD-79).

## 7. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` VAL-01 a VAL-03 y VAL-07. Variante de firmware FW-S0.

| Ensayo | Caso | Resultado | Tipo |
|---|---|---|---|
| VAL-02 | ADC 400 / 401 / 900 / 901 | Categorías 0 / 1 / 1 / 2: SUPERADA (MO-10, DD-45) | Inyectado |
| VAL-03 | Máximo de la ventana y cierre con `flag_1s && !flag_10ms` (DD-46) | Lógica superada; el periodo de 1 s no se aisló | Observado |
| VAL-07 | Trama de ruido `AA 00 00 02 00 00` (PC-30) | SUPERADA en `tx_buffer` | Observado |

Sin ensayar: la adquisición analógica real de AN0 (en VAL-05 el estímulo analógico del simulador se comportó como digital), el tiempo real de `adc_leer()` y la respuesta del micrófono del CA.
