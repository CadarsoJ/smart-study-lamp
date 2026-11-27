# SMA-LAMP — Ventilador: PWM con CCP1 y Timer2

> Fuentes:
> - `docs/datasheets/PIC16F88X.pdf` (DS41291F): §11.5.1 a §11.5.3 y §11.5.7, Ec. 11-1 a 11-4, Reg. 11-1 CCP1CON, Reg. 11-5 PSTRCON y Reg. 7-1 T2CON.
> - `docs/requisitos-v-0-4.pdf`: AC-29, ENC-30 y PC-20 (comando 0x04).
> - Práctica de PWM de la asignatura, código comprobado por el desarrollador principal: `PR2 = 199`, `CCP1CONbits.P1M = 0b00`, `CCP1CONbits.CCP1M = 0b1100`, `CCPR1L = 0`, `CCP1CONbits.DC1B = 0`, espera de TMR2IF antes de habilitar la salida. La implementación queda alineada con la metodología de la asignatura.
>
> **Aclaración**: en la práctica original, `CCPR1L = 0` correspondía a CCP1 y `CCPR2L = 200` correspondía a CCP2. Después ambos canales se modificaban de forma complementaria. En este proyecto solo se usa CCP1, así que el 100 % es `CCPR1L = 200` con `CCP1CONbits.DC1B = 0` (DD-64). `ventilador.c` no cambia.
>
> Decisiones: DD-15, DD-62 a DD-66 en `decisiones-diseno.md`.
> Implementación: `include/ventilador.h`, `src/ventilador.c` y `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple | Estado |
|---|---|---|---|
| **AC-29** | Velocidad del ventilador 0–100 % | `ventilador_set_porcentaje()` | Implementado |
| **PC-20 (0x04)** | Porcentaje de velocidad del ventilador, 1 byte, de SMA-COMP a SMA-LAMP | `protocolo_procesar_trama()` activa `orden_ventilador` y el `while(1)` lo aplica | Implementado |
| **ENC-30** | Primer arranque con el ventilador apagado; después, recuperar la última configuración | `init_ventilador()` (0 % seguro) y `ventilador_set_porcentaje(pers_ventilador)` | Implementado (DD-76) |

## 2. Frecuencia del PWM (DD-62)

**25 kHz es una decisión de diseño, no un requisito**: ni el enunciado ni los requisitos fijan una frecuencia para el ventilador. Se elige porque:

- coincide con la configuración de la práctica de PWM de la asignatura;
- queda por encima del rango audible habitual;
- no introduce una configuración distinta sin necesidad.

Ec. 11-1: periodo = (PR2 + 1) · 4 · TOSC · prescaler de TMR2.

```
F_PWM = FOSC / (4 · (PR2 + 1) · prescaler) = 20 MHz / (4 · 200 · 1) = 25 kHz     (periodo = 40 µs)
```

Resolución (Ec. 11-4): log₂(4·(PR2+1)) = log₂(800) ≈ 9,6 bits, es decir, **800 niveles de duty** (0 a 800).

## 3. Configuración de Timer2 y CCP1 (DD-63)

| Registro / bit | Valor | Significado |
|---|---|---|
| `TRISC2` | 1 durante la configuración, 0 al final | §11.5.7, pasos 1 y 6 |
| `PR2` | 199 | Periodo de 25 kHz |
| `CCP1CON` | 0x0C | P1M<1:0> = 00 (salida simple: solo P1A está modulada; P1B, P1C y P1D quedan como pines de puerto); DC1B<1:0> = 00; CCP1M<3:0> = 1100 (PWM, P1A activa a nivel alto) |
| `PSTRCONbits.STRA` | 1 | P1A recibe la PWM. Es el valor de reset (`---0 0001`); se escribe para no depender del estado previo |
| `CCPR1L` | 0 | Duty inicial 0 % |
| `PIE1bits.TMR2IE` | 0 | Sin interrupción de Timer2 |
| `PIR1bits.TMR2IF` | 0 y después se espera a que valga 1 | §11.5.7, pasos 5 y 6 |
| `T2CON` | 0x04 | TOUTPS<3:0> = 0000 (postscaler 1:1; no influye en la PWM), TMR2ON = 1, T2CKPS<1:0> = 00 (prescaler 1:1) |

Secuencia de `init_ventilador()`, igual que la §11.5.7 del datasheet y la práctica:

1. `TRISC2 = 1`: RC2 como entrada mientras se configura.
2. `PR2 = 199`.
3. `CCP1CON = 0x0C` y `PSTRCONbits.STRA = 1`.
4. `CCPR1L = 0` (y DC1B = 0): duty a 0 %.
5. `TMR2IF = 0` y `T2CON = 0x04`: arranca Timer2.
6. `while(!TMR2IF);` (espera el primer periodo, como máximo 40 µs) y luego `TRISC2 = 0`: RC2 pasa a ser la salida PWM.

No se usa CCP2 y RC1 no se toca (DD-15).

## 4. Conversión de porcentaje a duty (DD-64)

Duty de 10 bits (§11.5.2): CCPR1L contiene los 8 bits altos y DC1B<1:0> (CCP1CON<5:4>) los 2 bajos. Ec. 11-3: duty = (CCPR1L:DC1B) / (4·(PR2+1)) = valor / 800.

```
duty = porcentaje · 800 / 100 = porcentaje · 8          (0 … 800)
CCPR1L = duty >> 2
DC1B   = duty & 0x03
```

| % | duty | CCPR1L | DC1B | Salida |
|---|---|---|---|---|
| 0 | 0 | 0 | 00 | Siempre baja: "If the PWM duty cycle = 0%, the pin will not be set" (§11.5.1) |
| 1 | 8 | 2 | 00 | 1 µs alto cada 40 µs |
| 50 | 400 | 100 | 00 | 20 µs alto |
| 100 | 800 | 200 | 00 | Siempre alta |

- Como 800/100 = 8 es entero, la conversión es exacta y no hay redondeo. Además, `duty` siempre es múltiplo de 8, así que **DC1B siempre vale 00**. Se escribe igualmente para mantener el método de la práctica.
- **100 %**: duty = 800 = 4·(PR2+1), que es exactamente el periodo completo. La base de tiempo de 10 bits (TMR2 más 2 bits de reloj) cuenta de 0 a 799 y nunca llega a 800, así que el pin no se borra en ningún momento del periodo: queda **siempre a nivel alto**. Es coherente con la nota de §11.5.3: "If the pulse width value is greater than the period the assigned PWM pin(s) will remain unchanged". 800 cabe en los 10 bits (CCPR1L = 200).
- El cambio de duty se aplica sin *glitches*: CCPR1L:DC1B se copia a CCPR1H al final del periodo en curso (doble búfer, §11.5.2).

### 4.1 Valores fuera de rango

`ventilador_set_porcentaje()` **limita cualquier valor > 100 a 100** como protección local del hardware: así el duty nunca supera 800.

**Esto no resuelve P-UART-04.** El protocolo sigue sin decidir si una trama 0x04 con un valor > 100 se rechaza, se limita o se ignora. Ahora mismo el parser copia el byte tal cual a `ventilador_pct` y el limitador del módulo es la última barrera.

## 5. Integración con el protocolo (DD-65)

Separación de responsabilidades:

| Paso | Dónde | Qué hace |
|---|---|---|
| Interpretar | `protocolo_procesar_trama()` (en el `while(1)`) | Trama 0x04: `ventilador_pct = rx_datos[0]` y `orden_ventilador = 1` |
| Aplicar | Bloque del `while(1)`, justo después de vaciar el buffer RX | `orden_ventilador = 0` y `ventilador_set_porcentaje(ventilador_pct)` |

```c
if(orden_ventilador)
{
    orden_ventilador = 0;
    ventilador_set_porcentaje(ventilador_pct);
}
```

- El parser no toca CCP1, y nada de esto se ejecuta en la ISR.
- `ventilador_porcentaje` guarda el valor **aplicado** (ya limitado). Lo usará la persistencia de ENC-30.

## 6. Estado inicial (ENC-30)

**Orden de arranque (DD-66)**: `init_ventilador()` va justo después de `init_adc()` y **antes de `init_i2c()`, `init_veml7700()` e `init_iaq_core()`**. Así el ventilador queda en su estado seguro (0 %) aunque una operación I2C se bloquee en `wait_MSSP()` (R-I2C-01). Antes de `init_ventilador()` solo hay inicializaciones que no esperan a ningún dispositivo externo (reloj, UART, protocolo, Timer1, ADC).

- `init_ventilador()` deja siempre el PWM a 0 % como **estado seguro**.
- Justo después, `main()` aplica `ventilador_set_porcentaje(pers_ventilador)`: el último valor guardado si la EEPROM es válida, o 0 % (primera puesta en marcha) si no lo es (DD-76, `persistencia-eeprom.md`).
- Cada orden 0x04 aplicada pide un guardado en EEPROM (DD-77).

## 7. Temporización

- El PWM lo genera el hardware (CCP1 + Timer2). Una vez configurado, **no consume tiempo del `while(1)`, no usa interrupciones y no afecta al muestreo de ruido cada 10 ms** (MO-20).
- `ventilador_set_porcentaje()` son unas pocas instrucciones (una multiplicación por 8 y dos escrituras de registro), y solo se ejecuta al recibir una orden 0x04.
- `init_ventilador()` espera como máximo un periodo de 40 µs, una sola vez al arrancar.
- Timer2 queda dedicado al PWM. Timer1 sigue siendo la base de tiempos y Timer0 sigue libre.

## 8. RAM añadida

| Elemento | Bytes |
|---|---|
| `ventilador_porcentaje` | 1 |
| `duty` y parámetro de `ventilador_set_porcentaje()` (pila compilada) | ≈ 3 |
| **Total** | **≈ 4 bytes** |

`ventilador_pct` y `orden_ventilador` ya existían en `protocolo.c`.

## 9. Hipótesis y pendientes

| ID | Cuestión |
|---|---|
| **H-06** | La etapa de potencia del CA hace que **más duty = más alimentación del motor**, es decir, PWM activa a nivel alto, sin inversión (conector del CA, pin 6: "el ciclo de trabajo fija la alimentación del motor DC"). Si el CA invirtiera, 0 % pondría el ventilador al máximo. Pendiente de verificar: P-VEN-01. |
| **P-VEN-01** | Verificar con el CA la polaridad de la etapa del ventilador (H-06) y que acepta 25 kHz (velocidad de conmutación del transistor o MOSFET del CA). **El firmware no lo puede garantizar sin conocer el hardware.** |
| **P-VEN-02** | Estado del ventilador entre el Reset y `init_ventilador()`: RC2 queda como entrada (alta impedancia) durante el PWRT (unos 72 ms) y las primeras inicializaciones (reloj, UART, protocolo, Timer1, ADC, todas sin esperas externas; la I2C ya va después, DD-66). Que el ventilador esté parado en ese intervalo depende de que el CA fije un nivel de reposo (por ejemplo, con una resistencia de *pull-down*). **El firmware no lo puede garantizar sin conocer el hardware.** |
| **P-UART-04** | Qué hacer en el protocolo con un 0x04 > 100. El limitador local no lo resuelve. |
| ~~ENC-30~~ | Implementado: restauración desde la EEPROM (`persistencia-eeprom.md`). |

## 10. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` VAL-09, VAL-11, VAL-13 y VAL-17. Variante de firmware FW-S0.

| Aspecto | Resultado | Tipo |
|---|---|---|
| Frecuencia de 25 kHz (DD-62) | Coherente con los registros observados `PR2 = 0xC7` y `T2CON = 0x04`. La frecuencia **se calcula**, no se mide | Observado + calculado |
| Consigna del 50 % (DD-64) | `CCP1CON = 0x0C`, `CCPR1L = 0x64` y `ventilador_porcentaje = 0x32`, al aplicarla y al restaurarla desde la EEPROM | Observado |
| Arranque por defecto | Consigna del 0 % | Observado |
| Orden 0x04 (DD-65) | Recibida con `uart_ventilador.txt` y aplicada desde el `while(1)` | Observado (estímulo) |

Estado: **PARCIAL**. No se conserva una medida clara del periodo y del tiempo en alto en RC2, ni una tabla de registros al 100 % (`CCPR1L = 200`). Queda pendiente en hardware: medir RC2 al 0, 50 y 100 %, la respuesta del ventilador real, P-VEN-01 y P-VEN-02.
