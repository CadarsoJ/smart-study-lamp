# SMA-LAMP — Persistencia de la configuración en EEPROM

> Fuentes:
> - `docs/datasheets/PIC16F88X.pdf` (DS41291F): cap. 10, §10.1.1 a §10.1.3, Reg. 10-1 EEDAT, Reg. 10-2 EEADR, Reg. 10-5 EECON1, Ej. 10-1 y 10-2, y parámetros D120 a D124.
> - `docs/requisitos-v-0-4.pdf`: ENC-30 (y AP-10).
>
> Decisiones: DD-70, DD-72 a DD-78 en `decisiones-diseno.md`.
> Implementación: `include/eeprom.h`, `src/eeprom.c`, `include/persistencia.h`, `src/persistencia.c` y `src/main.c`.

---

## 1. Trazabilidad

| Requisito | Qué pide | Dónde se cumple |
|---|---|---|
| **ENC-30** | "La lámpara debe arrancar respetando la última configuración utilizada en lo referente a leds y ventiladores. En el caso de ser la primera vez que se enciende se optará por una opción intermedia de luz blanca y ventilador apagado." | `persistencia_cargar()` al arrancar; guardado con unos 1 s de retardo tras la última orden 0x04 o 0x05 (DD-78) mediante `persistencia_procesar()` |

**ENC-30 queda implementado.** La EEPROM interna, candidata en `analisis-requisitos.md` (cuestión 8), es el medio elegido.

## 2. EEPROM de datos del PIC16F886

| Dato | Valor | Referencia |
|---|---|---|
| Tamaño | 256 bytes (0x00 a 0xFF) | §10.0 |
| Registros | EEADR (dirección), EEDAT (dato), EECON1 (control), EECON2 (secuencia de escritura, no es un registro físico) | §10.0, §10.1.1 |
| Escritura | De byte; "A byte write automatically erases the location and writes the new data" | §10.0 |
| Tiempo de escritura | TDEW = 5 ms típico, 6 ms máximo | D122 |
| Resistencia | 100 000 ciclos mínimo, 1 000 000 típico (−40 a +85 ºC) | D120 |
| Retención | 40 años | D123 |

### 2.1 EECON1 (Reg. 10-5)

| Bit | Uso |
|---|---|
| EEPGD | 0 = memoria de datos (se escribe a 0 en cada acceso) |
| WRERR | 1 = "A write operation is prematurely terminated (any MCLR Reset, any WDT Reset during normal operation or BOR Reset)" |
| WREN | 1 = permite escribir; "The user should keep the WREN bit clear at all times, except when updating EEPROM" |
| WR | Inicia la escritura; el hardware lo pone a 0 al terminar; no se puede borrar por software |
| RD | Inicia una lectura |

## 3. Bajo nivel: `eeprom.c` (DD-72, DD-73)

### 3.1 Lectura (Ej. 10-1)

```c
EEADR = direccion;
EECON1bits.EEPGD = 0;
EECON1bits.RD = 1;
return EEDAT;           // "The data is available at the very next cycle"
```

Solo se lee con la EEPROM libre (`eeprom_lista()`), para no tocar EEADR ni EEDAT durante una escritura.

### 3.2 Escritura de un byte, no bloqueante (Ej. 10-2)

`eeprom_iniciar_escritura(direccion, dato)`:

1. Si `WR = 1` (escritura en curso), devuelve 0 y no hace nada.
2. `EEADR = direccion`, `EEDAT = dato`.
3. `EEPGD = 0` (memoria de datos) y `WREN = 1`.
4. Guarda el estado previo de GIE y pone `GIE = 0`. Repite la puesta a 0 mientras GIE se lea a 1: es la comprobación del Ej. 10-2 ("BTFSC INTCON, GIE / GOTO $-2", AN576).
5. **Secuencia obligatoria**: `EECON2 = 0x55`, `EECON2 = 0xAA`, `EECON1bits.WR = 1`. "The write will not initiate if the above sequence is not followed exactly".
6. Restaura GIE **solo si estaba activo**.
7. `WREN = 0`: "After a write sequence has been initiated, clearing the WREN bit will not affect this write cycle".
8. Devuelve 1 **sin esperar** a que termine la escritura.

`eeprom_lista()` devuelve `!WR`. No se usa la interrupción de EEPROM (EEIE) ni se espera a EEIF: basta con consultar WR desde el `while(1)`.

## 4. Mapa y formato (DD-74)

| Dirección | Campo | Valor |
|---|---|---|
| 0 | MAGIC | `0xA5` = bloque válido; `0x00` = bloque invalidado |
| 1 | VERSION | `0x01` |
| 2 | R | 0–255 |
| 3 | G | 0–255 |
| 4 | B | 0–255 |
| 5 | BRILLO | 0–31 |
| 6 | VENTILADOR | 0–100 % |
| 7 | CHECK | VERSION ⊕ R ⊕ G ⊕ B ⊕ BRILLO ⊕ VENTILADOR |

El resto de la EEPROM (direcciones 8 a 255) no se usa.

## 5. Validación al arrancar: `persistencia_cargar()`

1. Guarda `WRERR` en `pers_wrerr` y lo borra. Es **solo diagnóstico**: no interviene en la validez.
2. Lee las direcciones 0 a 7.
3. La configuración es **válida** solo si se cumplen todas estas condiciones:
   - MAGIC == 0xA5;
   - VERSION == 0x01;
   - CHECK == XOR de los bytes 1 a 6;
   - BRILLO ≤ 31;
   - VENTILADOR ≤ 100.
4. Si es válida: `pers_*` toma los valores guardados y `pers_restaurada = 1`.
5. Si no: valores de **primera puesta en marcha**:

| Campo | Valor | Origen |
|---|---|---|
| R, G, B | 255, 255, 255 | ENC-30: "luz blanca" |
| BRILLO | 16 | ENC-30: "opción intermedia". **Decisión de diseño**: el requisito no da un número; 16/31 es la mitad de la corriente según el APA102 (DD-70) |
| VENTILADOR | 0 % | ENC-30: "ventilador apagado" |

**Primera puesta en marcha y EEPROM borrada**: una EEPROM borrada (normalmente 0xFF) tiene MAGIC = 0xFF ≠ 0xA5, así que nunca se interpreta como válida. Lo mismo pasa con cualquier bloque invalidado (MAGIC = 0x00) o corrupto.

Si la EEPROM no es válida, al arrancar **no se escriben** los valores por defecto. Solo se guarda cuando llega la primera orden 0x04 o 0x05.

## 6. Guardado incremental: `persistencia_procesar()` (DD-75, DD-77)

Se llama en **cada vuelta del `while(1)`** y hace como máximo **una etapa** por llamada. Si `eeprom_lista()` = 0 (escritura en curso), vuelve sin hacer nada.

| Etapa | Acción |
|---|---|
| 0 (reposo) | Si hay guardado pendiente: lo borra, copia en `pers_imagen[8]` los valores **aplicados** (`leds_rojo`, `leds_verde`, `leds_azul`, `leds_brillo`, `ventilador_porcentaje`) más MAGIC, VERSION y CHECK, y compara con la EEPROM. Si coincide, termina sin escribir nada. Si no, pasa a la etapa 1 |
| 1 | MAGIC = `0x00` (invalida el bloque) |
| 2 – 8 | Direcciones 1 a 7: VERSION, R, G, B, BRILLO, VENTILADOR y CHECK |
| 9 | MAGIC = `0xA5` (valida el bloque); vuelta a la etapa 0 |

En las etapas 1 a 9, el byte **solo se escribe si difiere** del que ya hay en la EEPROM. Si no difiere, la etapa avanza sin escribir.

Se copian los valores aplicados (ya limitados por `leds_set()` y `ventilador_set_porcentaje()`), así que el bloque guardado siempre cumple los rangos de la validación.

### 6.1 Frente a un corte de alimentación

Orden de escritura: invalidar MAGIC, después datos y CHECK, y validar MAGIC **al final**.

- Mientras dura un guardado, MAGIC vale 0x00, o la escritura de MAGIC = 0xA5 aún no ha terminado. Un corte en cualquier momento deja un bloque que **no pasa la validación**, y al arrancar se usan los valores de primera puesta en marcha. Nunca se acepta un bloque a medias.
- Se ha comprobado simulando 20 000 guardados aleatorios en el PC: ningún estado intermedio es válido, y el estado final siempre lo es.
- El CHECK por sí solo no basta: con varios bytes cambiados a medias, el XOR podría coincidir por casualidad (1/256). La invalidación de MAGIC lo garantiza.
- Si la escritura que se corta es la de un byte, el datasheet indica WRERR = 1 tras un MCLR, WDT o BOR. Aquí BOREN = OFF y WDTE = OFF (DD-35), así que solo aplica a MCLR. `pers_wrerr` lo guarda para diagnóstico. **No hace falta recuperación**: MAGIC más CHECK ya detectan el bloque incompleto.
- **Ojo**: el valor de WRERR tras un *power-on reset* es indefinido (EECON1: `x--- x000` en POR), así que `pers_wrerr` solo es fiable tras un MCLR.

**Contrapartida aceptada**: un corte en mitad de un guardado no recupera la configuración *anterior*, sino la de primera puesta en marcha. Para recuperar la anterior harían falta dos copias del bloque, y la secuencia dejaría de ser sencilla.

### 6.2 Retardo de guardado: 1 s sin órdenes (DD-78)

Una orden aplicada **no pide el guardado en el momento**: arranca un retardo de unos 1 s, medido con la base de tiempos de 10 ms.

```c
// Al aplicar una orden 0x04 o 0x05 (while(1)):
persistencia_retardo = PERS_RETARDO_10MS;        // 100

// En cada bloque flag_10ms (while(1)):
if(persistencia_retardo > 0)
{
    persistencia_retardo--;
    if(persistencia_retardo == 0)
        persistencia_solicitar_guardado();      // pers_guardado_pendiente = 1
}
```

- **Cada orden nueva vuelve a poner el contador a 100.** Una ráfaga de órdenes (por ejemplo, un deslizador) se resume en **un único guardado del último estado**, unos 1 s después de la última orden:

  ```
  orden, orden, orden, orden, [≈ 1 s sin órdenes] → guardar solo el último estado
  ```

- **¿Por qué 10 ms y no `flag_1s`?** Una orden que llegase justo antes del siguiente `flag_1s` tendría una espera real casi nula. Con 100 periodos de 10 ms la espera es de unos 1 s (entre 0,99 y 1,00 s) contada desde la última orden procesada.
- Si el `while(1)` se retrasa (por ejemplo, por el I2C) y varios periodos de 10 ms se funden en un solo `flag_10ms`, el guardado **se retrasa más, no menos**. Es aceptable.
- El contador está en `persistencia.c` (`persistencia_retardo`, 0 = sin retardo) y se pone a 0 en `persistencia_cargar()`.

### 6.3 Órdenes durante una escritura

- La orden nueva **se aplica en el momento** al actuador y el contador vuelve a 100.
- La escritura física que ya está en marcha **no se cancela**. El guardado en curso termina con la copia que tomó al empezar.
- Cuando pasa el nuevo periodo sin órdenes, se pide el guardado. `persistencia_procesar()` lo atiende al volver a la etapa 0: copia la configuración **más reciente** y la guarda si difiere de la EEPROM.
- No hay cola: solo se guarda el último estado.

### 6.4 Corte de alimentación durante el segundo de espera

**Si se corta la alimentación durante el segundo (aproximadamente) posterior a una modificación, la nueva configuración puede no haberse escrito todavía, y en el siguiente arranque se restaurará la configuración anterior.** Se acepta esta contrapartida para reducir mucho el desgaste de la EEPROM.

En cambio, si el corte ocurre **durante** el guardado (ya iniciado), se aplica §6.1: el bloque queda invalidado y se arranca con la primera puesta en marcha.

## 7. Desgaste

- Antes de cada escritura se lee el byte. Si ya tiene el valor nuevo, **no se escribe**.
- Si la configuración completa ya está guardada (por ejemplo, la misma orden repetida), **no se escribe nada**, ni siquiera MAGIC.
- Coste típico de un cambio de un solo campo: 4 escrituras (MAGIC a 0, el campo, CHECK y MAGIC a 0xA5), unos 20–24 ms en segundo plano. Un cambio de todos los campos son 9 escrituras, unos 45–54 ms.
- La dirección 0 (MAGIC) se escribe **dos veces por guardado**: es la que más se desgasta. Con 100 000 ciclos mínimos (D120), equivale a 50 000 guardados.
- **Retardo de 1 s sin órdenes** (DD-78): una ráfaga de órdenes produce un solo guardado. Como mucho hay un guardado por cada segundo sin órdenes, en lugar de uno por orden.
- No hay *wear leveling* ni doble copia: **no son necesarios para este proyecto** (P-EEP-01, cerrada como decisión de diseño).

Estrategia adoptada contra el desgaste:
1. escribir solo los bytes modificados;
2. no escribir nada si toda la imagen coincide;
3. esperar unos 1 s sin órdenes nuevas;
4. guardar solo el último estado.

## 8. Integración con el arranque (DD-76)

1. `OSCCONbits.SCS = 0`.
2. `init_uart()`, `init_protocolo()`, `init_timer1()`, `init_adc()`.
3. `persistencia_cargar()`: decide la configuración (restaurada o por defecto).
4. `init_ventilador()`, que deja el PWM en estado seguro (0 %), e `init_leds()`, que **solo configura los pines y no envía color**.
5. `ventilador_set_porcentaje(pers_ventilador)` y `leds_set(pers_rojo, pers_verde, pers_azul, pers_brillo)`: **un único envío** a los LEDs, sin pasar antes por el blanco por defecto.
6. Variables de medida, `init_i2c()`, `init_veml7700()`, `init_iaq_core()`.
7. PEIE y GIE.
8. `while(1)`.

Los actuadores quedan en su estado final **antes de cualquier operación I2C** potencialmente bloqueante (DD-66, DD-71). Lo que ocurre entre el Reset e `init_ventilador()` sigue dependiendo del CA (P-VEN-02).

## 9. Comportamiento no bloqueante y MO-20

- **GIE desactivado** solo en la secuencia `0x55` / `0xAA` / `WR = 1` y su comprobación: unas pocas instrucciones (del orden de 1–2 µs). Una interrupción de Timer1 o de la UART que llegue en ese hueco queda pendiente y se atiende al restaurar GIE. Como la FIFO de la UART tiene 2 caracteres y cada byte tarda unos 1,06 ms, no se pierde nada.
- El **ciclo físico de escritura (5–6 ms)** lo hace el hardware. Mientras tanto, el `while(1)` sigue atendiendo `flag_10ms`, la UART y el resto, y la ISR sigue funcionando.
- `persistencia_procesar()` en cada vuelta: con la EEPROM ocupada, una lectura de WR. En una etapa, 1 lectura de la EEPROM más, como mucho, el inicio de una escritura. En la etapa 0 con guardado pendiente, 8 lecturas y comparaciones. Siempre del orden de decenas de µs.
- **El muestreo de ruido no se ve afectado.** Nunca se espera a la EEPROM.

## 10. RAM añadida

| Elemento | Bytes |
|---|---|
| `pers_rojo`, `pers_verde`, `pers_azul`, `pers_brillo`, `pers_ventilador` | 5 |
| `pers_restaurada`, `pers_wrerr`, `pers_guardado_pendiente`, `pers_etapa`, `persistencia_retardo` | 5 |
| `pers_imagen[8]` | 8 |
| Locales y parámetros (pila compilada) | ≈ 5 |
| **Total** | **≈ 23 bytes** |

## 11. Pendientes y observaciones

| ID | Cuestión |
|---|---|
| ~~P-EEP-01~~ | **Cerrada como decisión de diseño** (DD-78): solo bytes modificados, nada si la imagen coincide, retardo de unos 1 s sin órdenes y guardado del último estado. Sin *wear leveling*. |
| **P-EEP-02** | Al reprogramar el PIC con MPLAB X / PICkit, la EEPROM de datos puede borrarse según la configuración del programador. En ese caso, el siguiente arranque usa los valores de primera puesta en marcha. Es el comportamiento esperado, pero conviene tenerlo en cuenta en las pruebas. |
| — | `pers_wrerr` es solo diagnóstico y solo es fiable tras un MCLR (WRERR es indefinido tras POR). La validez depende exclusivamente de MAGIC, VERSION, CHECK, brillo ≤ 31 y ventilador ≤ 100. |

## 12. Validación en simulación (2026-11-27)

Detalle en `validacion-simulacion.md` §8. Variante de firmware FW-S0 (sin transacciones I2C). Órdenes de prueba con los estímulos `uart_ventilador.txt` (50 %) y `uart_leds.txt` (12/34/56, brillo 1F).

| Ensayo | Caso | Resultado en simulación |
|---|---|---|
| VAL-13 | EEPROM borrada (0xFF) | SUPERADA: `pers_restaurada = 0` y se usan los valores por defecto de DD-70 |
| VAL-14 | Retardo de guardado (DD-78) | SUPERADA para la secuencia ensayada: unos 994,96 ms |
| VAL-15 | Imagen y CHECK | SUPERADA: `A5 01 12 34 56 1F 32 5C` |
| VAL-16 | Escritura por etapas (DD-75, DD-77) | SUPERADA para la secuencia ensayada; WR comprobado antes de verificar el bloque |
| VAL-17 | Restauración tras reset | SUPERADA (reset del simulador) |
| VAL-18 | CHECK alterado (0x5C → 0x5D) | SUPERADA: bloque rechazado y valores por defecto |

Sigue pendiente:

- Corte real de alimentación, tanto durante el guardado como durante el segundo de espera.
- Un segundo guardado idéntico sin escrituras. El código lo contempla, pero no hay evidencia independiente.
- Corrupciones múltiples que el XOR no detecta.
- P-EEP-02 en las pruebas en placa.

ENC-30 **no** queda validado en hardware.
