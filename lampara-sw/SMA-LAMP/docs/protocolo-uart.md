# SMA-LAMP — Protocolo UART con SMA-COMP

> Fuentes: `docs/requisitos-v-0-4.pdf` (PC-10 a PC-50), `docs/datasheets/PIC16F88X.pdf` (DS41291F, cap. 12 EUSART) y decisiones DD-23 a DD-41 de `decisiones-diseno.md`.
> Diseño temporal y frontera ISR / `while(1)`: `diseno-temporal.md`.
> Implementación: `include/uart.h`, `src/uart.c`, `include/protocolo.h`, `src/protocolo.c` y `src/main.c` (ISR y `while(1)`).

---

## 1. Nivel físico: EUSART (DD-23 a DD-25)

| Parámetro | Valor | Registro / bit |
|---|---|---|
| Oscilador | FOSC = 20 MHz (DD-19) | — |
| Modo | Asíncrono | `TXSTAbits.SYNC = 0` |
| Datos | 8 bits | `TXSTAbits.TX9 = 0`, `RCSTAbits.RX9 = 0` |
| Velocidad nominal | 9600 baudios | — |
| Generador de baudios | BRGH = 0, BRG16 = 0 | `TXSTAbits.BRGH = 0`, `BAUDCTLbits.BRG16 = 0` |
| Divisor | SPBRGH = 0, SPBRG = 32 | `SPBRGH = 0`, `SPBRG = 32` |
| Puerto serie | Habilitado | `RCSTAbits.SPEN = 1` |
| Transmisión | Habilitada | `TXSTAbits.TXEN = 1` |
| Recepción | Continua | `RCSTAbits.CREN = 1` |
| Pines | RC6/TX (pin 17), RC7/RX (pin 18) | — |

Datos de la hoja técnica que respaldan la configuración:

- Fórmula con SYNC = 0, BRGH = 0, BRG16 = 0: baudios = FOSC / [64·(n+1)] (Tabla 12-3).
- Tabla 12-5, FOSC = 20 MHz, 9600 baudios: velocidad real **9470 baudios**, error **−1,36 %**, SPBRG = 32.
- Al poner SPEN = 1, TX/CK se configura como salida y RX/DT como entrada automáticamente (§12.1.1.1 y nota 1 de §12.1). RC6 y RC7 no tienen función analógica, así que no hay que tocar ANSEL.
- No hay paridad por hardware (§12.1): la trama serie es de 8 bits de datos, LSb primero.
- *Overrun*: la FIFO de recepción tiene 2 caracteres; si llega un tercero se activa OERR y no se reciben más hasta borrar CREN (§12.1.2.5).

## 2. Formato de trama (PC-10)

```
+------+----------+---------+-------------+------+------+
| 0xAA | LONGITUD | COMANDO | DATOS (n B) | 0x00 | 0x00 |
+------+----------+---------+-------------+------+------+
```

| Campo | Tamaño | Valor |
|---|---|---|
| Cabecera | 1 byte | `0xAA` |
| Longitud | 1 byte | **Pendiente** (P-UART-01) |
| Comando | 1 byte | Tabla 3 |
| Datos | n bytes | Según comando (tabla 3) |
| CRC | 2 bytes | `0x00 0x00` en esta versión |

## 3. Comandos (PC-20 a PC-50, DD-27, DD-28)

| Código | Significado | Bytes de datos | Sentido | Codificación |
|---|---|---|---|---|
| `0x00` | Nivel de ruido | 1 | SMA-LAMP → SMA-COMP | `0` bajo, `1` intermedio, `2` alto (PC-30) |
| `0x01` | Luminosidad | 2 | SMA-LAMP → SMA-COMP | Orden de bytes **pendiente** (P-UART-02) |
| `0x02` | CO2 | 2 | SMA-LAMP → SMA-COMP | Orden de bytes **pendiente** (P-UART-02) |
| `0x03` | Humedad relativa | 2 | SMA-LAMP → SMA-COMP | Orden de bytes **pendiente** (P-UART-02) |
| `0x04` | Porcentaje del ventilador | 1 | SMA-COMP → SMA-LAMP | Porcentaje (AC-29: 0–100 %) |
| `0x05` | LEDs | 4 | SMA-COMP → SMA-LAMP | Byte 1 rojo, byte 2 verde, byte 3 azul, byte 4 brillo (PC-40) |
| `0x06` | Temperatura | 1 | SMA-LAMP → SMA-COMP | ºC sin decimales (PC-50) |

## 4. Recepción

### 4.1 Captura en la ISR: buffer circular (DD-33)

La ISR **no ejecuta el parser**. Cuando RCIF = 1 llama a `uart_isr_rx()`, que solo:

1. Lee RCREG (esto borra RCIF).
2. Si OERR = 1, reinicia CREN (CREN = 0; CREN = 1) para recuperar la recepción (§12.1.2.5) e incrementa `uart_err_oerr`.
3. Guarda el byte en `rx_buffer[rx_cabeza]` y avanza `rx_cabeza`. Si el buffer está lleno, el byte se descarta y se incrementa `uart_err_rx_lleno`.

| Elemento | Valor | Quién lo modifica |
|---|---|---|
| `rx_buffer[RX_TAM]` | `RX_TAM = 16` bytes, `volatile` | ISR (escritura) |
| `rx_cabeza` | Índice de escritura, `volatile` | Solo la ISR |
| `rx_cola` | Índice de lectura, `volatile` (lo lee la ISR) | Solo el `while(1)` |
| Buffer vacío | `rx_cabeza == rx_cola` | — |
| Buffer lleno | `((rx_cabeza + 1) & RX_MASCARA) == rx_cola` (caben 15 bytes) | — |

Por qué funciona sin deshabilitar interrupciones: cada índice lo escribe un solo lado, y en el PIC16F886 un `unsigned char` se lee y escribe en una sola instrucción.

Dimensionado: un byte tarda unos 1,06 ms a 9470 baudios (10 bits por carácter). La trama más larga que puede llegar (`0x05`) tiene 9 bytes. Con 15 bytes útiles, el `while(1)` puede tardar unos 15 ms en vaciar el buffer sin perder datos. Ocupa 16 de los 368 bytes de RAM del PIC16F886. `RX_TAM` es potencia de 2 para poder usar una máscara en vez de una división.

Pérdida de bytes: un overrun (OERR) o un buffer lleno hacen perder bytes. Queda registrado en los contadores de diagnóstico (§5.3), pero el parser no lo detecta directamente: la trama afectada se suele descartar por comando o CRC, y el parser se vuelve a sincronizar en la siguiente cabecera `0xAA`.

### 4.2 Parser en el `while(1)`: máquina de estados (DD-29 a DD-32)

El `while(1)` saca los bytes del buffer (`uart_hay_dato()`, `uart_leer_byte()`) y se los pasa uno a uno a `protocolo_recibir_byte()`. Cuando una trama se completa, el parser activa `trama_recibida` y el mismo bucle llama a `protocolo_procesar_trama()` antes de sacar el siguiente byte.

| Estado | Byte esperado | Acción | Siguiente estado |
|---|---|---|---|
| `WAIT_HEADER` | Cabecera | Si es `0xAA` | `WAIT_LENGTH` (si no, sigue en `WAIT_HEADER`) |
| `WAIT_LENGTH` | Longitud | Se guarda en `rx_longitud`. **No se valida, de forma provisional** (DD-30, P-UART-01) | `WAIT_COMMAND` |
| `WAIT_COMMAND` | Comando | Si es `0x00`–`0x06`, se guarda y el número de datos se infiere de la tabla 3 (DD-30, provisional) | `WAIT_DATA` (comando desconocido: se descarta y `WAIT_HEADER`, DD-31) |
| `WAIT_DATA` | Datos | Se guardan en `rx_datos[]` en el orden de llegada, sin combinar bytes (P-UART-02) | `WAIT_CRC1` al completar los datos |
| `WAIT_CRC1` | CRC, byte 1 | Debe ser `0x00` (DD-31) | `WAIT_CRC2` (si no: trama inválida, `WAIT_HEADER`) |
| `WAIT_CRC2` | CRC, byte 2 | Debe ser `0x00` (DD-31); activa `trama_recibida` | `PROCESS_FRAME` (si no: trama inválida, `WAIT_HEADER`) |
| `PROCESS_FRAME` | — | `protocolo_procesar_trama()` interpreta la trama. Los bytes nuevos esperan en el buffer de la UART, así que no se pierden | `WAIT_HEADER` (lo pone `protocolo_procesar_trama()`) |

```
           0xAA            cualquiera          0x00..0x06           n datos
WAIT_HEADER ───► WAIT_LENGTH ─────► WAIT_COMMAND ─────► WAIT_DATA ─────► WAIT_CRC1
     ▲                                   │ otro                             │ 0x00
     │◄──────────────────────────────────┘                                  ▼
     │◄──────────────── CRC distinto de 0x00 ─────────────────────────── WAIT_CRC2
     │                                                                      │ 0x00
     └──────────── protocolo_procesar_trama() ◄──── PROCESS_FRAME ◄─────────┘
```

Procesado (`protocolo_procesar_trama()`, desde el `while(1)`):

- `0x04`: copia el byte a `ventilador_pct` y activa `orden_ventilador`.
- `0x05`: copia los 4 bytes a `led_rojo`, `led_verde`, `led_azul`, `led_brillo` y activa `orden_leds`.
- `0x00`–`0x03`, `0x06`: son de sentido SMA-LAMP → SMA-COMP. La trama se ha consumido entera para mantener la sincronización y se descarta (DD-32).
- No se validan rangos (ventilador > 100, brillo > 31): el comportamiento está pendiente (P-UART-04).

Consumidores de las órdenes:

- `orden_ventilador`: el `while(1)` llama a `ventilador_set_porcentaje(ventilador_pct)` (DD-65, `ventilador-pwm.md` §5). El parser no toca CCP1.
- `orden_leds`: el `while(1)` llama a `leds_set(led_rojo, led_verde, led_azul, led_brillo)` (DD-71, `leds-sk9822.md` §6). El parser mantiene el orden de PC-40 (R, G, B, brillo); `leds_set()` lo reordena a B, G, R para el SK9822.
- Configuración persistente: tras aplicar cada orden 0x04 o 0x05, el `while(1)` llama a `persistencia_solicitar_guardado()`, y `persistencia_procesar()` guarda la última configuración en EEPROM sin bloquear (DD-77, `persistencia-eeprom.md`). El parser no escribe en la EEPROM.

Buffer fijo de datos de trama: `rx_datos[4]` (el comando más largo, `0x05`, tiene 4 bytes). Sin memoria dinámica.

## 5. Transmisión

### 5.1 Buffer TX e interrupción TX (DD-38)

El envío **no bloquea** el `while(1)`: los bytes se encolan en un buffer circular y los envía la ISR.

| Elemento | Valor | Quién lo modifica |
|---|---|---|
| `tx_buffer[TX_TAM]` | `TX_TAM = 64` bytes, `volatile` | El `while(1)` (escritura) |
| `tx_cabeza` | Índice de escritura, 8 bits, `volatile` | Solo el `while(1)` |
| `tx_cola` | Índice de lectura, 8 bits, `volatile` | Solo la ISR |
| Buffer vacío | `tx_cabeza == tx_cola` | — |
| Buffer lleno | `((tx_cabeza + 1) & TX_MASCARA) == tx_cola` (caben 63 bytes) | — |

`uart_enviar_byte(dato)`, desde el `while(1)`:

1. Si el buffer está lleno, descarta el byte, incrementa `uart_err_tx_lleno` y regresa.
2. Guarda el byte en `tx_buffer[tx_cabeza]` y avanza `tx_cabeza`.
3. Activa TXIE y regresa sin esperar.

`uart_isr_tx()`, desde la ISR cuando TXIE = 1 y TXIF = 1:

1. Si hay datos pendientes, escribe **un único byte** en TXREG y avanza `tx_cola`.
2. Si el buffer queda vacío, desactiva TXIE.

TXIF vale 1 siempre que TXREG está vacío (§12.1.1.3). Por eso TXIE solo está activo mientras haya datos, y la ISR comprueba `PIE1bits.TXIE && PIR1bits.TXIF`. Si la ISR se dispara con el buffer ya vacío, el paso 2 desactiva TXIE igualmente.

Dimensionado: el peor caso previsto es la coincidencia de los envíos de 1 s y 5 s, unos 33 bytes. Caben en los 63 bytes útiles del buffer.

### 5.2 Envío de tramas (DD-34, provisional)

`protocolo_enviar_trama(longitud, comando, datos, n)` encola:

```
0xAA, longitud, comando, datos[0..n-1], 0x00, 0x00
```

- Antes de encolar comprueba con `uart_tx_libre()` que cabe la trama completa (n + 5 bytes). Si no cabe, **descarta la trama entera** e incrementa `uart_err_tx_lleno`, para no enviar tramas cortadas.
- La función **no calcula LONGITUD ni reordena bytes**: el llamador da el valor de LONGITUD y los datos ya en el orden de envío.
- Llamadores actuales, todos con el marcador `LONGITUD_PENDIENTE` (DD-47) mientras P-UART-01 siga abierta:
  - ruido cada segundo (comando `0x00`, 1 byte);
  - temperatura cada 5 s (comando `0x06`, 1 byte, ºC enteros redondeados, DD-50).
- **Humedad (`0x03`, 2 bytes): no se envía.** El valor se calcula en décimas de % RH (DD-52), pero faltan el orden de bytes (P-UART-02) y la codificación (P-UART-05).
- **Luminosidad (`0x01`, 2 bytes) y CO2 (`0x02`, 2 bytes): no se envían.** Se obtienen internamente como `unsigned int` en lx (DD-56) y ppm (DD-57), pero falta el orden de bytes del protocolo (P-UART-02).

> **El orden interno de cada sensor y el orden del protocolo son cuestiones distintas.** El VEML7700 entrega LSB y luego MSB; el iAQ-Core, MSB y luego LSB. El firmware lo resuelve al leer y obtiene valores `uint16` correctos. P-UART-02 trata solo del orden en que SMA-LAMP debe poner esos 16 bits en la trama hacia SMA-COMP, y sigue abierta.

> **Aviso sobre LONGITUD:** el valor 0x00 no implica que la longitud definida por el protocolo sea cero. Es exclusivamente un marcador temporal mientras P-UART-01 permanezca abierta. Las tramas no pueden considerarse validadas frente a SMA-COMP hasta resolver dicho pendiente.

### 5.3 Diagnóstico interno (DD-39)

Contadores de 8 bits saturados en 255, solo para depuración (por ejemplo, observándolos con el depurador de MPLAB X). **No se envían por el protocolo** y no hay ningún comando nuevo.

| Contador | Se incrementa cuando |
|---|---|
| `uart_err_rx_lleno` | Llega un byte con el buffer RX lleno (byte perdido). |
| `uart_err_oerr` | La EUSART indica overrun (OERR = 1). |
| `uart_err_tx_lleno` | Una trama o un byte no caben en el buffer TX (descartados). |

## 6. Integración en la aplicación principal

La ISR única y el `while(1)` están en `src/main.c` (DD-41). La frontera ISR / `while(1)` y el orden de arranque están en `diseno-temporal.md` §6.

- Los `init_...()` no activan PEIE ni GIE; los activa `main()` al final de la inicialización.
- En MPLAB X hay que añadir `include/` a las rutas de *include* del compilador.

## 7. Cuestiones pendientes

| ID | Cuestión | Efecto en el código actual |
|---|---|---|
| **P-UART-01** | Qué bytes cuenta exactamente el campo LONGITUD. | En recepción se guarda en `rx_longitud` sin validarlo; el número de datos se obtiene del comando (tabla 3). En transmisión se envía el marcador `LONGITUD_PENDIENTE = 0x00` (DD-47), que **no** significa longitud cero. |
| **P-UART-02** | Orden de bytes (*endian*) de luminosidad, CO2 y humedad (2 bytes) **en la trama del protocolo**; no tiene que ver con el orden interno de cada sensor. | En recepción los datos se guardan tal cual. En transmisión, luminosidad, CO2 y humedad se calculan como `uint16` pero no se envían. |
| **P-UART-03** | Cómo se implementa ENC-20 (sensores disponibles y estado del iAQ-Core al arrancar) con este protocolo, que no tiene comando para ello. | Existe el estado interno: `iaq_estado` (sin leer, disponible, calentando/RUNIN, ocupado/BUSY, error, no responde) y los estados del VEML7700 `veml7700_disponible` y `veml7700_configurado` (`i2c-sensores.md` §4.1.1 y §5.3). No se transmite: no se crea ningún comando nuevo. |
| **P-UART-04** | Comportamiento ante valores recibidos fuera de rango: ventilador > 100 (AC-29) y brillo > 31 (AC-10). | El parser no valida: copia los valores tal cual. `ventilador_set_porcentaje()` limita a 100 (DD-64) y `leds_set()` limita el brillo a 31 (DD-69) como protecciones locales; esto **no** decide el comportamiento del protocolo (rechazar, limitar o ignorar). |
| **P-UART-05** | Codificación de la humedad en sus 2 bytes (PC-20): % entero, décimas de % u otra escala. | La humedad se calcula en décimas de % (DD-52), pero la trama `0x03` no se envía. |

Otros puntos abiertos relacionados, que no bloquean el parser:

- Comportamiento ante error de trama (FERR). No se trata; una trama corrupta suele acabar descartada por cabecera, comando o CRC.
- La velocidad real es 9470 baudios (−1,36 %). Hay que comprobar con el TTL-232R-RPi que la comunicación es fiable.
- Si se pierden bytes por overrun o por buffer lleno, no se avisa a SMA-COMP: solo se cuenta en el diagnóstico interno (§5.3).

## 8. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` §6. Las tramas usan el formato provisional (`LONGITUD_PENDIENTE = 0x00`, CRC fijo `00 00`); el ensayo **no** valida el formato definitivo con SMA-COMP.

| Ensayo | Sentido | Trama | Estímulo | Resultado |
|---|---|---|---|---|
| VAL-07 | TX, ruido (0x00) | `AA 00 00 02 00 00` | — | SUPERADA en `tx_buffer` |
| VAL-08 | TX, temperatura (0x06) | `AA 00 06 19 00 00` | `temperatura = 0x19` inyectada | SUPERADA en `tx_buffer` |
| VAL-09 | RX, ventilador (0x04) | `AA 00 04 32 00 00` | `uart_ventilador.txt`, Register Injection sobre RCREG | SUPERADA: `ventilador_pct = 0x32` y orden aplicada |
| VAL-10 | RX, LEDs (0x05) | `AA 00 05 12 34 56 1F 00 00` | `uart_leds.txt` (relación deducida por el contenido) | SUPERADA: valores aplicados con `leds_set()` |

Velocidad: nominal de 9600 baudios y efectiva de 9470 baudios (−1,36 %), según el cálculo. No se ha medido.

Sin ensayar:

- Tramas malformadas y valores fuera de rango (P-UART-04).
- Ráfagas de órdenes, overrun y buffer lleno.
- Comandos 0x01, 0x02 y 0x03 (no implementados).
- Comunicación eléctrica con SMA-COMP (TTL-232R-RPi).

Los archivos `test/uart_rx_*.txt` son anteriores y ningún ensayo los cita. Se conservan sin mover (`evidencias/simulacion-2026-11-27/PROCEDENCIA.md`).
