# SMA-LAMP — Diseño temporal

> Fuentes: `docs/datasheets/PIC16F88X.pdf` (DS41291F, cap. 6 Timer1 y Reg. 6-1 T1CON), `analisis-requisitos.md` (MO-20, MO-30) y `decisiones-diseno.md` (DD-19, DD-22, DD-33, DD-35 a DD-78).
> Estado: diseño cerrado. Implementado en `include/timer.h`, `src/timer.c` y `src/main.c`.

---

## 1. Reloj del sistema

| Magnitud | Valor |
|---|---|
| FOSC | 20 MHz (cristal HS, DD-19) |
| FCY = FOSC / 4 | 5 MHz |
| TCY | 0,2 µs |

## 2. Base de tiempos: Timer1 (DD-36)

Timer1 es la base de tiempos del sistema, con prescaler 1:1 y reloj interno FOSC/4.

Cálculo para 10 ms:

```
10 ms / 0,2 µs = 50000 cuentas
65536 - 50000 = 15536 = 0x3CB0
```

En cada recarga:

```c
TMR1H = 0x3C;
TMR1L = 0xB0;
```

Configuración derivada de la decisión, según el Reg. 6-1 (T1CON):

| Bit | Valor | Motivo |
|---|---|---|
| `TMR1CS` | 0 | Reloj interno FOSC/4 |
| `T1CKPS1:T1CKPS0` | 00 | Prescaler 1:1 |
| `T1OSCEN` | 0 | Oscilador de Timer1 no usado (DD-22: RC0 son los datos de los LEDs) |
| `TMR1GE` | 0 | Sin *gate*: Timer1 cuenta siempre que `TMR1ON = 1` |
| `TMR1ON` | 1 | Timer1 en marcha |
| `PIE1bits.TMR1IE` | 1 | Interrupción por desbordamiento |
| `INTCONbits.PEIE` | 1 | Interrupciones de periféricos |

## 3. Comportamiento de la ISR de Timer1

Cada interrupción de Timer1 (cada 10 ms):

1. Recargar Timer1 (`TMR1H = 0x3C`, `TMR1L = 0xB0`) y borrar `TMR1IF`.
2. Activar `flag_10ms`.
3. Incrementar el contador de 10 ms.

Cada 100 interrupciones (1 s):

- Activar `flag_1s` y reiniciar el contador de 10 ms.
- Incrementar el contador de segundos.

Cada 5 periodos de un segundo (5 s):

- Activar `flag_5s` y reiniciar el contador de segundos.

La ISR solo activa flags y cuenta. **Todo el trabajo asociado a las flags se hace fuera de la ISR, en el `while(1)`**, que borra cada flag al atenderla.

```
Timer1 desborda (10 ms)
   │
   ├─► flag_10ms = 1
   ├─► cont_10ms++ ── ¿= 100? ──► cont_10ms = 0, flag_1s = 1
   │                                   │
   │                                   └─► cont_1s++ ── ¿= 5? ──► cont_1s = 0, flag_5s = 1
   ▼
 salir de la ISR
```

## 4. Uso previsto de las flags en el `while(1)`

| Flag | Periodo | Trabajo | Requisitos |
|---|---|---|---|
| `flag_10ms` | 10 ms | **Implementado**: lectura del ruido (`adc_leer(0)`, ≈ 40 µs), clasificación y actualización de `ruido_maximo`. Además descuenta `persistencia_retardo` y, al llegar a 0, pide el guardado en EEPROM (DD-78). | MO-10, MO-20, ENC-30 |
| `flag_1s` | 1 s | **Implementado**: cierre de la ventana de ruido (solo si no hay `flag_10ms` pendiente, DD-46), reinicio de `ruido_maximo` y encolado del comando `0x00`. | MO-20, PC-30 |
| `flag_5s` | 5 s | **Implementado**, en este orden (DD-59): temperatura (AN2), humedad (AN1), luminosidad (VEML7700), CO2 (iAQ-Core) y encolado de la trama `0x06`. Luminosidad, CO2 y humedad no se envían (P-UART-02). Duración estimada ≈ 2 ms sin *clock stretching*; **sin cota garantizada** con *stretching* (P-I2C-01). | MO-30, MO-40 |

Temperatura y humedad: `sensores-analogicos.md`. I2C, VEML7700 e iAQ-Core: `i2c-sensores.md`. La ventana de ruido y el criterio ante la coincidencia de `flag_10ms` y `flag_1s` están en `adc-ruido.md` §5.

## 5. Asignación de temporizadores

| Temporizador | Uso |
|---|---|
| Timer0 | Libre |
| Timer1 | Base de tiempos de 10 ms (DD-36) |
| Timer2 | PWM del ventilador (CCP1, DD-15, DD-62): PR2 = 199, prescaler 1:1, 25 kHz, sin interrupción |

## 6. Frontera ISR / `while(1)` (DD-33, DD-37, DD-38)

El PIC16F886 tiene un único vector de interrupción, así que hay una sola ISR (`src/main.c`) que atiende a las tres fuentes. Cada rama es corta:

| Fuente | En la ISR | En el `while(1)` |
|---|---|---|
| Timer1 (`TMR1IF`) | `timer1_isr()`: recarga, flags y contadores | Trabajo de 10 ms, 1 s y 5 s |
| EUSART RX (`RCIF`) | `uart_isr_rx()`: lee RCREG, trata OERR y guarda el byte en el buffer RX | Parser `protocolo_recibir_byte()` y `protocolo_procesar_trama()` |
| EUSART TX (`TXIE` y `TXIF`) | `uart_isr_tx()`: escribe un byte del buffer TX en TXREG; desactiva TXIE si el buffer queda vacío | `protocolo_enviar_trama()` / `uart_enviar_byte()` encolan bytes y regresan |

```c
void __interrupt() isr(void)
{
    if(PIR1bits.TMR1IF)
        timer1_isr();

    if(PIR1bits.RCIF)
        uart_isr_rx();

    if(PIE1bits.TXIE && PIR1bits.TXIF)
        uart_isr_tx();
}
```

La rama TX comprueba también `TXIE` porque TXIF vale 1 siempre que TXREG está vacío, aunque no haya nada que enviar (§12.1.1.3).

**No se ejecuta en la ISR**: el parser del protocolo, el procesamiento de comandos, la lectura de sensores, las conversiones ni la actuación sobre LEDs o ventilador.

Las flags y los índices de buffer que comparten la ISR y el `while(1)` se declaran `volatile`.

Orden de arranque en `main()` (DD-41):

1. `OSCCONbits.SCS = 0`: el reloj del sistema es el fijado por FOSC (cristal HS de 20 MHz). No se escribe OSTS, que es de solo lectura (DD-42).
2. `init_uart()`, `init_protocolo()`, `init_timer1()` e `init_adc()`.
3. `persistencia_cargar()`: lee 8 bytes de la EEPROM y decide la configuración, restaurada o de primera puesta en marcha (DD-76).
   `init_ventilador()` (PWM a 0 % seguro, espera como máximo 40 µs) e `init_leds()` (solo pines). Después `ventilador_set_porcentaje(pers_ventilador)` y un único `leds_set(pers_*)` (≈ 0,6–0,9 ms). Todo **antes de cualquier operación I2C** para dejar los actuadores en su estado final aunque el bus se bloquee (DD-66, DD-71, DD-76).
4. Variables de medida: `ruido_maximo = RUIDO_BAJO`, `temperatura = 0`, `humedad = 0` y `luminosidad = 0`.
5. `init_i2c()`, `init_veml7700()` (única escritura I2C al arrancar, puede bloquear por R-I2C-01) e `init_iaq_core()` (sin transacción). Cada `init_...()` limpia sus flags, contadores e índices.
6. `INTCONbits.PEIE = 1` y `INTCONbits.GIE = 1`.
7. `while(1)`.

## 7. Limitaciones y observaciones

- **Desviación de Timer1 aceptada (DD-40)**: la recarga se hace dentro de la ISR, así que las cuentas que pasan entre el desbordamiento y la recarga (latencia de entrada en la ISR y salvado de contexto) se pierden. El periodo real es algo mayor de 10 ms, unos pocos TCY por periodo. Se acepta como limitación del proyecto y no se compensa.
- **Transmisión no bloqueante (DD-38)**: una trama tiene 3 + n + 2 bytes (6 para ruido y temperatura, 7 para luminosidad, CO2 y humedad). Cuando coinciden los envíos de 1 s y 5 s se encolan unos 33 bytes, que caben en el buffer TX de 64 bytes. El `while(1)` ya no espera a la UART, y la transmisión física (unos 35 ms) ocurre en segundo plano.
- **Peor vuelta actual del `while(1)`**: en el tic de 5 s coinciden los tres bloques. Son ≈ 0,04 ms (ruido) + encolado de ruido + ≈ 2 ms (temperatura, humedad e I2C), es decir **≈ 2,1 ms sin *clock stretching***, frente a los 10 ms disponibles (`i2c-sensores.md` §7).
- **El *clock stretching* del iAQ-Core no tiene máximo en el datasheet**, así que no se puede garantizar que el bloque de 5 s termine en menos de 10 ms. Si lo supera, se pierden muestras de ruido de la ventana que acaba de empezar (MO-20 degradado); la asignación a ventanas no se altera, porque el cierre ya se hizo en esa vuelta (`i2c-sensores.md` §8). Hay que medirlo: P-I2C-01.
- **EEPROM**: el guardado se pide unos 1 s después de la última orden 0x04 o 0x05 (100 periodos de `flag_10ms`, DD-78). Si el bucle se retrasa, la espera se alarga, nunca se acorta. `persistencia_procesar()` se llama en cada vuelta y nunca espera. El ciclo físico de 5–6 ms por byte lo hace el hardware. GIE solo está desactivado durante la secuencia 0x55/0xAA/WR (≈ 1–2 µs): Timer1 y la UART no pierden eventos y el ruido se sigue muestreando (`persistencia-eeprom.md` §9).
- **LEDs SK9822**: cada actualización (12 bytes por SPI software con 1 LED) dura ≈ 0,6–0,9 ms. No es periódica: solo al arrancar y al recibir 0x05. No compromete el muestreo de ruido. Con tiras largas habría que revisarlo (≈ 0,28 ms por LED, `leds-sk9822.md` §7).
- **PWM del ventilador**: lo genera el hardware (CCP1 + Timer2). No consume tiempo periódico del `while(1)`, no usa interrupciones y no afecta al muestreo de ruido. Aplicar una orden 0x04 son unas pocas instrucciones (`ventilador-pwm.md` §7).
- **`wait_MSSP()` sin *timeout* (R-I2C-01)**: si una operación del MSSP no termina, el `while(1)` se detiene indefinidamente. La ISR sigue funcionando, pero nadie atiende sus flags. Si ocurre en `init_veml7700()`, las interrupciones todavía no están habilitadas (`i2c-sensores.md` §9.6).
- **`flag_10ms` es una sola flag, no una cola**: si el `while(1)` tarda más de 10 ms en una vuelta, se pierden periodos de ruido. Los contadores de 1 s y 5 s siguen bien porque los lleva la ISR. Las lecturas I2C del bloque `flag_5s` (DD-59) tienen que caber en ese margen. No se ha medido con *clock stretching* real.

## 8. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md`. Todas las medidas se hicieron con firmware sin transacciones I2C (variante FW-S0) y con el simulador configurado a Fcy = 5 MHz.

| Ensayo | Magnitud | Resultado | Tipo |
|---|---|---|---|
| VAL-01 | Periodo de `flag_10ms` | 50 059 ciclos = 10,0118 ms, frente a 10 ms nominales. Incluye la sobrecarga de observación; no es una caracterización de *jitter* | Observado (Stopwatch) |
| VAL-03 | Cierre de la ventana de 1 s (DD-46) | Lógica superada. Una lectura de unos 980,6 ms con un punto de partida no aislado **no** se considera medida del periodo | Observado (lógica) |
| VAL-04 | Activación de `flag_5s` | Entrada en el bloque y consumo del flag superados. No se midieron los 5 s | Observado (lógica) |
| VAL-14 | Retardo de guardado (DD-78) | 4 974 779 ciclos = 994,96 ms. El primer tic puede llegar antes de 10 ms tras la orden, así que no queda acreditado un mínimo estricto de 1,000 s | Observado (Stopwatch) |

Pendiente en hardware: frecuencia real del cristal, periodos de 10 ms, 1 s y 5 s con el firmware integrado, y efecto del I2C real sobre MO-20 (P-I2C-01).
