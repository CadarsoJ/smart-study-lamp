# Plan y Protocolo de Pruebas de SMA-LAMP (LMDE)

Documento de especificación del protocolo de pruebas hardware y software del componente **SMA-LAMP** (basado en **PIC16F886**, **C / XC8** y **MPLAB X IDE**), alineado con [enunciado-v-0-4.md](../enunciado/enunciado-v-0-4.md), [requisitos-v-0-4.md](../enunciado/requisitos-v-0-4.md) y [arquitectura-sw.md](./arquitectura-sw.md).

---

## 1. Estrategia general de verificación

Dado que la placa del microcontrolador es de fabricación propia y el sistema integra múltiples buses y periféricos, se sigue una estrategia de integración ascendente (**bottom-up**) en cuatro fases progresivas:

1. **Fase 0 — *Bring-Up* eléctrico de la PCB**: verificación física y de alimentación antes de ejecutar código de aplicación.
2. **Fase 1 — Pruebas unitarias de periféricos (HW + Drivers)**: validación aislada de cada periférico sobre los *drivers* reales.
3. **Fase 2 — Pruebas de integración SW**: validación del protocolo UART (FSM RX / TX), actuadores, EEPROM y presupuesto temporal del planificador (`< 10 ms`).
4. **Fase 3 — Pruebas globales / aceptación**: verificación de caja negra con el circuito de acondicionamiento (`CA`) y la aplicación `SMA-COMP` frente a todos los requisitos.

---

## 2. Implementación de pruebas en C con MPLAB X IDE + XC8

Para evitar duplicación de código y asegurar que se prueban exactamente los mismos *drivers* que irán en producción:

### 2.1. Configuraciones de compilación (*Build Configurations*)
En **MPLAB X** (*Project Properties → Manage Configurations*) se crean configuraciones específicas que definen una macro de preprocesador en XC8:
* `Production` (sin macro de test) → ejecuta `app_main()`
* `Test_Blink` (`-DTEST_BLINK`)
* `Test_Timer` (`-DTEST_TIMER`)
* `Test_UART` (`-DTEST_UART`)
* `Test_PWM` (`-DTEST_PWM`)
* `Test_SPI` (`-DTEST_SPI`)
* `Test_ADC` (`-DTEST_ADC`)
* `Test_I2C` (`-DTEST_I2C`)
* `Test_EEPROM` (`-DTEST_EEPROM`)
* `Test_Protocol` (`-DTEST_PROTOCOL`)

Esquema de entrada en `main.c`:

```c
void main(void) {
#if defined(TEST_BLINK)
    test_blink_run();
#elif defined(TEST_TIMER)
    test_timer_run();
#elif defined(TEST_UART)
    test_uart_run();
#elif defined(TEST_PWM)
    test_pwm_run();
#elif defined(TEST_SPI)
    test_spi_run();
#elif defined(TEST_ADC)
    test_adc_run();
#elif defined(TEST_I2C)
    test_i2c_run();
#elif defined(TEST_EEPROM)
    test_eeprom_run();
#elif defined(TEST_PROTOCOL)
    test_protocol_run();
#else
    app_main();
#endif
}
```

### 2.2. Herramientas de apoyo en MPLAB X
* **MPLAB X Simulator + Stopwatch + Stimulus**: permite validar la lógica pura antes de tener la PCB (periodo exacto del Timer de `10 ms`, transiciones de la FSM del parser UART, escalonamiento del planificador y conversiones de unidades).
* **PICkit 3 / PICkit 4 (*Debug Main Project*)**: depuración en placa con *breakpoints* y ventana *Watches* para inspeccionar registros ADC, lecturas I2C y estado interno sin alterar el flujo de comunicación.
* **Terminal serie en PC** (PuTTY, CuteCom, CoolTerm o script Python con `pyserial`): una vez validada la UART (`PU-02`), se utiliza como consola de diagnóstico para el resto de pruebas unitarias.

---

## 3. Fase 0: Inspección eléctrica y *Bring-Up* de la PCB

Debe completarse en orden antes de conectar el resto de módulos del prototipo.

| ID | Prueba | Instrumentación | Procedimiento | Criterio de éxito |
| :---: | :--- | :--- | :--- | :--- |
| **PB-01** | Inspección visual y continuidad (sin tensión) | Multímetro (modo continuidad) | Comprobar ausencia de cortos entre `VCC` y `GND` y entre pistas adyacentes (`SCL/SDA`, `SCK/SDO`, `ICSP`). Comprobar continuidad desde conectores (`CA`, `FTDI`, `ICSP`) hasta cada pin del zócalo del PIC16F886. Comprobar aislamiento de taladros M4. | Cero cortocircuitos; `100%` de correspondencia con el esquemático lógico; taladros aislados. |
| **PB-02** | Alimentación (con tensión, **sin PIC** si lleva zócalo) | Multímetro (DC) y fuente | Alimentar la placa y medir tensión en salida del regulador (`uA78xx`), en pines `VDD/VSS` del zócalo y en `MCLR`. Comprobar temperatura de componentes. | `5.0 V ± 5%` estables en `VDD` y `MCLR` en nivel alto; sin sobrecalentamiento ni consumo anómalo. |
| **PB-03** | Conexión y programación ICSP (**con PIC**) | PICkit 3/4 + MPLAB X | Insertar el `PIC16F886`, conectar sonda ICSP (verificando ausencia de colisión mecánica) y leer memoria / programar desde MPLAB X. | MPLAB X detecta el `Device ID` correcto del `PIC16F886` y programa sin errores de verificación. |
| **PB-04** | Signo de vida y reloj base (`Test_Blink`) | Osciloscopio / Multímetro | Cargar `Test_Blink` (conmutación de un pin GPIO cada `500 ms`). | Señal cuadrada de `1 Hz` (`500 ms` en alto, `500 ms` en bajo), confirmando *configuration bits* y frecuencia de reloj. |

---

## 4. Fase 1: Pruebas unitarias de periféricos (HW + Drivers)

Se ejecutan en el orden indicado para utilizar **Timer** y **UART** como base de diagnóstico del resto.

| ID | Periférico / Req. | Configuración / Estímulo | Procedimiento | Criterio de éxito |
| :---: | :--- | :--- | :--- | :--- |
| **PU-01** | **Timer `10 ms`** (`MO-20`, `MO-30`) | `Test_Timer` + Osciloscopio (y *Stopwatch* en Simulator) | La ISR del Timer invierte un pin libre en cada interrupción de `10 ms`. | Onda cuadrada de `50 Hz` (semiperiodo `10.0 ms ± 1%`) estable y sin derivas. |
| **PU-02** | **UART + FTDI** (`PC-10`, `AP-10`) | `Test_UART` + Cable `TTL-232R-RPi` + Terminal PC | **TX**: enviar trama conocida cada `1 s` mediante `tx_buf` + ISR TX. **RX**: activar *echo* desde `rx_buf` + ISR RX y enviar desde PC una ráfaga rápida de `16–32` bytes seguidos. | Recepción íntegra en PC sin errores de baudios; *echo* completo sin pérdida de bytes ni bloqueo por `OERR`. |
| **PU-03** | **PWM Ventilador** (`AC-29`) | `Test_PWM` + Osciloscopio + `CA` + Ventilador | Barrer ciclos de trabajo `0% → 25% → 50% → 75% → 100%` cada `3 s`. Medir primero en pin PWM y después con ventilador conectado. | Frecuencia PWM constante y *duty cycle* exacto en osciloscopio; ventilador detenido en `0%` y aceleración progresiva hasta `100%`. |
| **PU-04** | **SPI *bit-banging* + LEDs SK9822** (`AC-10`, `PC-40`) | `Test_SPI` + Tira SK9822 | Secuencia en bucle: Rojo `(255,0,0)`, Verde `(0,255,0)`, Azul `(0,0,255)`, Blanco brillo `5`, `15`, `31` y Apagado `(brillo=0)`. | Colores correctos (verificando mapeo físico `BGR` del SK9822 frente a `RGB` del protocolo), todos los LEDs responden y escala de brillo visible. |
| **PU-05** | **ADC: Ruido, LM35, HIH4000** (`MO-10`, `MO-40`, `PC-50`) | `Test_ADC` + Multímetro + Terminal PC + `CA` | Muestrear los 3 canales con conmutación adecuada (*acquisition time*) e imprimir por UART valor crudo (`0..1023`) y convertido cada `1 s`. Aplicar estímulos: silencio/palmada (ruido), dedo en LM35 (temp), soplar en HIH4000 (hum). | Lectura cruda coherente con voltaje medido (`ADC ≈ V·1023/Vref`); respuesta coherente a los 3 estímulos físicos y umbrales `400` / `900` de ruido verificados. |
| **PU-06** | **I2C `100 kHz`: VEML7700 e iAQ-Core** (`ENC-20`, `MO-30`, `MO-40`) | `Test_I2C` + Osciloscopio + Terminal PC + `CA` | 1º Escaneo de direcciones I2C y captura de `SCL/SDA`. 2º Lectura periódica de `lx`, `PPM` y estado del iAQ-Core. Estímulos: tapar/iluminar VEML7700; esperar fin de *warm-up* del iAQ-Core y exhalar cerca. | Reloj `SCL ≈ 100 kHz` con flancos limpios; `ACK` de ambos sensores; variación coherente de `lx`; iAQ-Core reporta estado *warm-up* (`0x10`) inicialmente y luego `OK` (`0x00`) con subida de `PPM` al exhalar. |
| **PU-07** | **EEPROM interna** (`ENC-30`) | `Test_EEPROM` + Corte de alimentación + Terminal PC | Escribir marca mágica + configuración `(R,G,B,Brillo,Vent)`, retirar alimentación completamente, volver a alimentar y leer por UART. | Los bytes leídos tras el reinicio en frío coinciden exactamente con los escritos. |

---

## 5. Fase 2: Pruebas de integración SW (sin `SMA-COMP`)

Validan la cooperación entre módulos del firmware antes de la prueba final con el software del PC.

| ID | Subsistema integrado | Procedimiento | Criterio de éxito |
| :---: | :--- | :--- | :--- |
| **PI-01** | **FSM Parser UART + Actuadores** (`PC-10..40`, `AC-10`, `AC-29`) | Enviar desde un script en PC tramas `0x04` y `0x05` válidas e inválidas: bytes basura antes de `0xAA`, longitud errónea, comando desconocido, CRC `!= 0x0000`, y trama incompleta seguida de pausa `> 200 ms` y nueva trama válida. | Las tramas válidas actualizan LEDs/ventilador al instante; las inválidas se descartan silenciosamente; el *timeout* recupera la FSM sin bloqueos. |
| **PI-02** | **Presupuesto temporal del planificador (WCET)** (`MO-20`, `MO-30`) | Activar un pin GPIO de depuración al entrar en `planificador_tick_10ms()` y apagarlo al salir. Ejecutar con todos los sensores activos y enviando comandos UART a la vez; medir con osciloscopio en modo persistencia. | El tiempo de ejecución en el peor *tick* (`490..493` y `499`) es estrictamente `< 10 ms` (objetivo `< 5 ms`), sin pérdida de *ticks* (`ticks_pendientes` nunca crece). |
| **PI-03** | **Persistencia diferida en EEPROM** (`ENC-30`) | Enviar 20 comandos `0x05` seguidos en `2 s` y monitorizar un indicador/log de escritura EEPROM. | La escritura física en EEPROM se dispara una sola vez tras vencer el temporizador de *debounce* (`2 s` tras el último cambio), sin perturbar el muestreo de `10 ms`. |

---

## 6. Fase 3: Pruebas del sistema global / aceptación (con `CA` + `SMA-COMP`)

Pruebas de caja negra del prototipo completo frente a los requisitos de [requisitos-v-0-4.md](../enunciado/requisitos-v-0-4.md).

| ID | Requisitos | Precondiciones | Procedimiento | Resultado esperado |
| :---: | :---: | :--- | :--- | :--- |
| **PG-01** | `ENC-30` | EEPROM borrada con PICkit (simula 1.er encendido). | Alimentar `SMA-LAMP` conectada a `CA`. | LEDs encienden con luz blanca de brillo intermedio y ventilador permanece apagado (`0%`). |
| **PG-02** | `ENC-10`, `ENC-20` | Sistema apagado. | Encender primero `SMA-LAMP` y después arrancar `SMA-COMP`. | `SMA-COMP` muestra inmediatamente los sensores disponibles e indica el estado del sensor de CO2 durante su arranque prolongado (*warm-up*) hasta que ofrece lecturas válidas. |
| **PG-03** | `ENC-30`, `AC-10`, `AC-29` | Sistema en marcha. | Desde `SMA-COMP` configurar color específico (ej. azul, brillo `20`) y ventilador al `60%`. Esperar `> 3 s`, apagar alimentación de `SMA-LAMP` y volver a encender. | `SMA-LAMP` arranca exactamente con el color azul, brillo `20` y ventilador al `60%`. |
| **PG-04** | `MO-10`, `MO-20`, `PC-20`, `PC-30` | Ambiente silencioso. | Observar nivel de ruido en `SMA-COMP`. Dar una palmada breve (`< 100 ms`) en medio de un segundo y volver a silencio. | Durante el silencio muestra ruido bajo (`0`); en el segundo de la palmada muestra la categoría máxima alcanzada (`1` o `2`) durante ese segundo; al siguiente vuelve a bajo (`0`). |
| **PG-05** | `MO-30`, `MO-40`, `PC-20`, `PC-50` | Sistema estabilizado (tras *warm-up* CO2). | Cronometrar refresco de CO2, humedad, temperatura e iluminancia en `SMA-COMP`, aplicando cambios controlados (tapar luz, calentar LM35, exhalar sobre iAQ-Core). | Las 4 magnitudes se actualizan cada `5 s` reflejando los cambios físicos en sus unidades correctas (`PPM`, `%`, `°C` sin decimales, `lx`). |
| **PG-06** | `AC-10`, `PC-20`, `PC-40` | Sistema en marcha. | Probar valores extremos en `SMA-COMP`: `R/G/B` en `0` y `255` individualmente y combinados; brillo en `0`, `15` y `31`. | La tira LED refleja fielmente color y brillo; con brillo `0` se apaga completamente sin comportamiento anómalo. |
| **PG-07** | `AC-29`, `PC-20` | Sistema en marcha. | Ajustar ventilador desde `SMA-COMP` en `0%`, `25%`, `50%`, `75%`, `100%` y realizar barrido rápido. | Velocidad coherente con el porcentaje; parada total en `0%`; sin bloqueos ante cambios rápidos. |
| **PG-08** | `AP-10` | Lámpara y ventilador activos con `SMA-COMP` conectado. | Cerrar `SMA-COMP` (y/o desconectar el cable USB-FTDI) durante `1 min` y después volver a conectar/abrir `SMA-COMP`. | `SMA-LAMP` mantiene luz y ventilador sin alteración durante la desconexión; al reconectar, `SMA-COMP` vuelve a recibir sensores y controlar actuadores normalmente. |
| **PG-09** | `AP-20` | Sistema en marcha con lecturas visibles en pantalla. | Desconectar alimentación de `SMA-LAMP` y modificar controles de LEDs y ventilador en `SMA-COMP`. | `SMA-COMP` mantiene en pantalla los últimos datos recibidos y los cambios sobre actuadores no tienen efecto ni provocan cierre inesperado. |
| **PG-10** | Robustez / Estrés | Sistema completo en marcha. | Mantener el sistema operando `15–30 min` continuos enviando ráfagas periódicas de cambios de LEDs y ventilador mientras se monitorizan sensores y ruido. | Cero reinicios o bloqueos del PIC, comunicación UART siempre sincronizada y cumplimiento sostenido de los periodos de `1 s` y `5 s`. |

---

## 7. Matriz de trazabilidad Requisitos → Pruebas

| Requisito | Pruebas asociadas |
| :--- | :--- |
| `ENC-10` | `PG-02` |
| `ENC-20` | `PU-06`, `PG-02` |
| `ENC-30` | `PU-07`, `PI-03`, `PG-01`, `PG-03` |
| `AP-10` | `PU-02`, `PI-01`, `PG-08` |
| `AP-20` | `PG-09` |
| `MO-10` | `PU-05`, `PG-04` |
| `MO-20` | `PU-01`, `PI-02`, `PG-04` |
| `MO-30` | `PU-01`, `PU-06`, `PI-02`, `PG-05` |
| `MO-40` | `PU-05`, `PU-06`, `PG-05` |
| `AC-10` | `PU-04`, `PI-01`, `PG-03`, `PG-06` |
| `AC-29` | `PU-03`, `PI-01`, `PG-03`, `PG-07` |
| `PC-10` | `PU-02`, `PI-01`, `PG-04`, `PG-05`, `PG-06`, `PG-07` |
| `PC-20` | `PI-01`, `PG-04`, `PG-05`, `PG-06`, `PG-07` |
| `PC-30` | `PG-04` |
| `PC-40` | `PU-04`, `PI-01`, `PG-06` |
| `PC-50` | `PU-05`, `PG-05` |

---

## 8. Plantilla de registro para el Informe de Pruebas (2.ª entrega)

Para documentar la ejecución real y cumplir el apartado *Construcción y pruebas* de [enunciado-v-0-4.md](../enunciado/enunciado-v-0-4.md), cada prueba ejecutada debe registrarse con la siguiente ficha:

```markdown
### [ID] Nombre de la prueba
* **Fecha / Responsable(s):** YYYY-MM-DD / Nombre(s)
* **Requisitos / Componente:** ...
* **Resultado inicial:** [PASA / FALLA]
* **Descripción del defecto (si falló):** ...
* **Alternativas de solución consideradas:**
  1. ...
  2. ...
* **Solución seleccionada y justificación:** ...
* **Resultado tras corrección:** [PASA]
```
