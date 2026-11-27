# SMA-LAMP — Memoria de validación del firmware en simulación

**Proyecto final de Sistemas Empotrados · PIC16F886**  
**Estado:** cierre de la fase actual de pruebas de simulación  
**Fecha de cierre:** 27/11/2026  
**Entorno:** MPLAB X IDE 6.35, XC8 3.10, Simulator 1.9.939, PIC16Fxxx_DFP 1.8.167  
**Revisión:** R1 (27/11/2026, SMA-AUDIT-001-R1). Se corrigen las observaciones O-1 a O-6 de la auditoría de cierre. Se incorpora además la comprobación posterior de recompilación e identidad del HEX de FW-F1 (VAL-27). No se añaden identificadores de ensayo ni cambia el estado de ninguno.

## 1. Objetivo y alcance

El objetivo es comprobar el funcionamiento de los módulos del firmware SMA-LAMP antes de la integración con la placa física y con SMA-COMP. Se han utilizado puntos de ruptura, ejecución paso a paso, inspección de variables y registros, Stopwatch, Logic Analyzer, estímulos UART y visualización de la EEPROM del simulador.

El firmware utiliza C con XC8, acceso directo a registros y las bibliotecas de la asignatura `i2c-v2` y `spi-master-v1`. La ISR gestiona el temporizador y UART; el bucle principal realiza las medidas, procesa las órdenes de actuadores y avanza el guardado en EEPROM.

**Criterio de aceptación:** se considera superado un caso cuando el resultado observado coincide con el esperado para el alcance concreto del ensayo. Una prueba de conversión mediante valores inyectados no equivale a una medida física del sensor; una prueba de buffer UART no acredita por sí sola la comunicación eléctrica con SMA-COMP. Las pruebas parciales y las pendientes se identifican explícitamente.

Los identificadores `VAL-*` de este documento se asignan para ordenar la memoria y no sustituyen a los requisitos o a las decisiones DD del proyecto. Los identificadores de requisitos que figuran a continuación proceden de los comentarios del código revisado. No se presupone el cumplimiento de todos los apartados de un requisito por haber superado un ensayo asociado.

## 2. Configuración y metodología

| Elemento | Configuración |
|---|---|
| MCU | PIC16F886 |
| Oscilador | HS, cristal de 20 MHz previsto |
| Frecuencia de instrucción | 5 MHz |
| Ciclo de instrucción | 0,2 µs |
| Timer1 | Base temporal de 10 ms, prescaler 1:1, precarga 0x3CB0 |
| Timer2 / CCP1 | PWM del ventilador, 25 kHz nominales |
| ADC | AN0 ruido, AN1 humedad, AN2 temperatura; referencia de 5 V asumida en las conversiones ensayadas |
| UART | RC6 TX, RC7 RX; SPBRG=32 con BRGH=0 y BRG16=0. Nominal: 9600 baudios. Efectiva: 20 MHz / (64 × 33) = 9470 baudios, desviación −1,36 % (Tabla 12-5, DD-24). Valor calculado; en simulación no se midió la velocidad |
| I2C MSSP | RC3 SCL, RC4 SDA, 100 kHz nominales |
| SPI software | RC5 reloj, RC0 datos; RA5 entrada reservada por la biblioteca |
| EEPROM | Direcciones 0x00–0x07 para la configuración persistente |
| Optimización XC8 | Desactivada en la compilación final observada |

Para pruebas de lógica se emplearon datos de entrada conocidos, puntos de ruptura antes de la instrucción relevante y observación tras ejecutarla. Cuando el depurador mostró valores aparentemente desactualizados, se verificaron tras retornar a `main.c`. Las pruebas con cambios temporales de código se realizaron exclusivamente para aislar la lógica de los sensores I2C y se retiraron antes de la compilación final.

### 2.1. Convenciones

- **SUPERADA:** coincide con el resultado esperado del caso ensayado.
- **PARCIAL:** existe evidencia positiva, pero falta comprobar parte del comportamiento.
- **PENDIENTE:** no existe validación suficiente del caso.
- **INCIDENCIA:** problema del procedimiento o del entorno que no debe confundirse automáticamente con un defecto de firmware.

### 2.2. Variantes de firmware utilizadas

Los ensayos **no** se hicieron todos con el firmware final. Las variantes se identifican aquí a partir de lo que registra cada ensayo. Lo que no consta se marca como **no documentado**, sin reconstruirlo. Las variantes FW-S0 a FW-S6 ya no existen: no se conservó ninguna copia de su código.

| Variante | Descripción según la evidencia disponible | Ensayos | No documentado |
|---|---|---|---|
| **FW-S0** | Firmware sin transacciones I2C de los sensores. VAL-19 dice que las operaciones con sensores se "mantienen comentadas", lo que indica que ya lo estaban antes. Además, con `init_veml7700()` activo la ejecución no pasa de `wait_MSSP()` antes de GIE (VAL-20), y eso impide los ensayos que dependen de la ISR | VAL-01 a VAL-18 | Líneas exactas desactivadas; si `init_i2c()` e `init_iaq_core()` estaban activos; si todos esos ensayos usaron exactamente la misma versión. Para VAL-12 sí consta `LEDS_NUM=1` |
| **FW-S1** | `init_i2c()` activo y operaciones con sensores comentadas | VAL-19 | Resto de diferencias con FW-S0 |
| **FW-S2** | FW-S1 con `init_veml7700()` activo | VAL-20 | Estado de `init_iaq_core()` y de las lecturas periódicas (no se llegó a ejecutarlas) |
| **FW-S3** | Lectura del VEML7700 sustituida en el bloque de 5 s por `cuentas_als=1000; luminosidad=veml7700_lux(cuentas_als);` | VAL-21 | Si `init_veml7700()` estaba activo (si lo hubiera estado, la ejecución se habría detenido como en VAL-20; es una deducción, no un registro) |
| **FW-S4** | `init_iaq_core()` habilitado (sin transacción I2C) | VAL-22 | Estado del resto de llamadas I2C |
| **FW-S5** | `iaq_core_leer()` con las llamadas I2C comentadas y `byte0=0x02`, `byte1=0x58` fijos; `flag_5s` forzado desde el depurador | VAL-23 (procedimiento inicial) | Resto del código de prueba |
| **FW-S6** | FW-S5 con `byte0`/`byte1` condicionados a `iaq_co2_valido` y cuatro llamadas temporales a `iaq_core_leer()` antes de habilitar interrupciones (líneas 94–97 de esa versión de `main.c`) | VAL-23 (repetición), VAL-24, VAL-25, VAL-26 | Resto del código de prueba |
| **FW-F** | Firmware integrado final: transacciones I2C originales y lecturas periódicas activas. HEX con SHA-256 `7ce19799…1731` (`evidencias/simulacion-2026-11-27/PROCEDENCIA.md`) | VAL-27 (**solo compilación**) | — |
| **FW-F1** | FW-F tras la limpieza cosmética de SMA-AUDIT-001-R1: dos sangrías en `main.c`, una en `ruido.c` y un comentario residual eliminado en `iaq_core.c`. No cambia ninguna instrucción | VAL-27 (recompilación e identidad del HEX, sin ejecución) | — |

**Consecuencia:** el firmware integrado (FW-F o FW-F1) **no se ha ejecutado**, ni en el simulador ni en hardware. Los resultados de VAL-01 a VAL-26 son válidos para la lógica de los módulos ensayados, que no se modificó al restaurar. No prueban el comportamiento conjunto con las transacciones I2C activas.

### 2.3. Tipos de evidencia

| Tipo | Significado | Ensayos |
|---|---|---|
| **Observado** | Valor de registro, variable o Stopwatch observado en el simulador mientras se ejecutaba el programa, con estímulos del simulador cuando se indica | VAL-01, VAL-03, VAL-04 (activación), VAL-07, VAL-09 y VAL-10 (Register Injection), VAL-11 (registros), VAL-12 (actividad SPI), VAL-13 a VAL-17, VAL-19, VAL-20, VAL-22 |
| **Inyectado** | Entrada forzada desde el depurador (resultado ADC, variable, flag o EEPROM) o mediante código temporal | VAL-02, VAL-05, VAL-06, VAL-08, VAL-18, VAL-21, VAL-23 a VAL-26 |
| **Calculado** | Valor obtenido por fórmula, sin medir | 25 kHz del PWM (VAL-11), 100 kHz del I2C (VAL-19), 9470 baudios (§2), lux y ppm esperados |
| **Compilación** | Resultado del compilador y el enlazador | VAL-27 |
| **Pendiente de hardware** | Necesita la placa, el CA o SMA-COMP | VAL-28 y las limitaciones de cada caso |

En VAL-03 no consta cómo se obtuvo la categoría alta (si por inyección o por otro medio).

## 3. Matriz resumida de validación

| ID | Módulo / ensayo | Estado |
|---|---|---|
| VAL-01 | Timer1: intervalo de 10 ms | SUPERADA, aproximación medida |
| VAL-02 | Ruido: umbrales ADC | SUPERADA |
| VAL-03 | Ruido: máximo y cierre de ventana | SUPERADA en lógica; medida exacta de 1 s no aislada |
| VAL-04 | Activación de bloque de 5 s | SUPERADA en lógica; duración exacta no aislada |
| VAL-05 | Conversión temperatura LM35 | SUPERADA con ADC inyectado |
| VAL-06 | Conversión humedad | SUPERADA con ADC inyectado |
| VAL-07 | UART TX: ruido | SUPERADA en buffer |
| VAL-08 | UART TX: temperatura | SUPERADA en buffer |
| VAL-09 | UART RX: ventilador | SUPERADA con Register Injection |
| VAL-10 | UART RX / aplicación: LEDs | SUPERADA para orden ensayada |
| VAL-11 | PWM ventilador | PARCIAL: registros y aplicación del 50 % acreditados |
| VAL-12 | SPI software y SK9822 | PARCIAL: actividad y trama de prueba en simulador |
| VAL-13 | EEPROM: primera puesta en marcha | SUPERADA |
| VAL-14 | EEPROM: retardo de guardado | SUPERADA para secuencia ensayada |
| VAL-15 | EEPROM: imagen y checksum | SUPERADA |
| VAL-16 | EEPROM: escritura por etapas | SUPERADA para secuencia ensayada |
| VAL-17 | EEPROM: restauración tras reset | SUPERADA |
| VAL-18 | EEPROM: checksum corrupto | SUPERADA |
| VAL-19 | MSSP: configuración I2C | SUPERADA en registros |
| VAL-20 | I2C: solicitud START y espera | PARCIAL; transacción no completada |
| VAL-21 | VEML7700: conversión a lux | SUPERADA con datos simulados |
| VAL-22 | iAQ-Core: inicialización | SUPERADA |
| VAL-23 | iAQ-Core: estado OK y CO₂ de 16 bits | SUPERADA con datos simulados |
| VAL-24 | iAQ-Core: RUNIN | SUPERADA con datos simulados |
| VAL-25 | iAQ-Core: BUSY | SUPERADA con datos simulados |
| VAL-26 | iAQ-Core: ERROR | SUPERADA con datos simulados |
| VAL-27 | Compilación de firmware integrado | SUPERADA |
| VAL-28 | Comunicación física I2C, UART, actuadores y sistema completo | PENDIENTE |

## 4. Base temporal, ADC y ruido

### VAL-01 — Timer1: periodo de 10 ms

**Referencia:** DD-46, diseño temporal; base utilizada por MO-10 y MO-20.

El PIC trabaja a Fosc=20 MHz. Timer1, con reloj interno y prescaler 1:1, recibe 5 MHz. Para 10 ms se requieren 50.000 incrementos; la precarga es 65.536 − 50.000 = 15.536 = `0x3CB0`.

**Procedimiento:** colocar un breakpoint en el bloque periódico de 10 ms, utilizar Stopwatch y medir entre activaciones sucesivas. Inicialmente se observaron intervalos próximos a 50 ms, incompatibles con el diseño. Se revisó `Project Properties > Conf: default > Simulator > Oscillator Options` y se corrigió Instruction Frequency (Fcy) de 1 MHz a 5 MHz.

**Resultado:** 50.059 ciclos, equivalentes a 10,0118 ms. Diferencia respecto a 10 ms: 11,8 µs. La medida incluye ejecución del código y puntos de observación; no es una caracterización exhaustiva de jitter.

**Conclusión:** SUPERADA. El intervalo observado es coherente con el diseño una vez corregida la configuración del simulador.

### VAL-02 — Clasificación de ruido y valores frontera

**Referencia:** MO-10; `ruido.c`, `ruido_clasificar()`.

**Procedimiento:** detener la ejecución antes de clasificar `valor_adc`, modificar el resultado ADC mediante el depurador y ejecutar la función. Se comprobaron los límites entre las tres categorías.

| ADC decimal | ADC hex | Categoría esperada | Categoría observada |
|---:|---|---|---|
| 400 | 0x0190 | Baja (0) | 0 |
| 401 | 0x0191 | Intermedia (1) | 1 |
| 900 | 0x0384 | Intermedia (1) | 1 |
| 901 | 0x0385 | Alta (2) | 2 |

**Conclusión:** SUPERADA. Se verifica el comportamiento en los cuatro valores frontera, no la respuesta física del micrófono.

### VAL-03 — Categoría máxima de ruido y cierre de ventana

**Referencia:** MO-20, DD-46; `main.c`.

**Procedimiento:** observar `categoria` y `ruido_maximo` después del muestreo. Con categoría alta (`2`), el máximo se actualizó a `2`. Posteriormente se alcanzó el bloque de cierre de ventana, donde se copia el máximo a `categoria` y se reinicia `ruido_maximo` a `RUIDO_BAJO`.

**Esperado y observado:** la categoría a transmitir fue `2` y el máximo quedó en `0` para la ventana siguiente. Se alcanzó el bloque condicionado por `flag_1s && !flag_10ms`.

**Observación temporal:** una lectura de Stopwatch próxima a 980,649 ms se obtuvo con un punto de partida no aislado. No se presenta como medición exacta del periodo de 1 s.

**Conclusión:** SUPERADA en lógica. La base de 10 ms está medida; queda pendiente una comprobación temporal completa de ventanas consecutivas si se exige precisión extremo a extremo.

### VAL-04 — Activación periódica de las medidas de 5 s

**Referencia:** MO-30, MO-40.

**Procedimiento:** situar el breakpoint directamente en `flag_5s = 0;`, dentro del `if(flag_5s)`, en vez de detenerse solo en la condición.

**Resultado:** antes de ejecutar la asignación, `flag_5s = 0x01`; después de F8, pasó a `0x00`. Se confirmó la entrada en el bloque de medidas y el consumo de la señal. En ensayos posteriores se forzó el flag manualmente para aislar las conversiones.

**Conclusión:** SUPERADA para activación y consumo del flag. No se registró una medición aislada de 5,000 s en este ensayo. Forzar el flag no constituye una validación temporal.

## 5. Temperatura y humedad

### VAL-05 — Conversión del LM35

**Referencia:** MO-30, MO-40 y PC-50; `temperatura_convertir()`.

Se intentó aplicar una tensión de 0,25 V a AN2 mediante Pin/Register Actions, pero el estímulo utilizado se comportó como digital, convirtiendo el valor introducido en 0. Se sustituyó este procedimiento por la inyección directa del resultado ADC antes de la conversión.

| Magnitud | Valor |
|---|---|
| ADC inyectado | 51 (0x0033) |
| Tensión aproximada con referencia de 5 V | 0,249 V |
| Sensibilidad LM35 | 10 mV/°C |
| Temperatura esperada | 25 °C |
| `temperatura` observada | 0x19 = 25 °C |

**Conclusión:** SUPERADA para el punto de conversión ensayado. No acredita la adquisición analógica física ni la exactitud de la referencia ADC en placa.

### VAL-06 — Conversión de humedad con compensación de temperatura

**Referencia:** MO-30, MO-40; `humedad_convertir()`.

**Procedimiento:** mantener `temperatura=25` e inyectar `valor_adc=482` (`0x01E2`) justo antes de llamar a la función. El código trabaja en décimas de %RH y aplica compensación en función de la temperatura; limita su salida a 0–1000.

| Magnitud | Esperado | Observado |
|---|---|---|
| ADC | 482 | 0x01E2 |
| Temperatura | 25 °C | 0x19 |
| Humedad | 500 décimas de %RH | 0x01F4 |
| Humedad interpretada | 50,0 %RH | 50,0 %RH |

**Conclusión:** SUPERADA para este punto. Los extremos, la exactitud del sensor y la compensación bajo otras temperaturas no se certifican mediante este único caso. La codificación UART final de humedad sigue pendiente.

## 6. Comunicación UART y protocolo

### 6.1. Formato provisional ensayado

Las tramas observadas siguen la estructura `[AA][LONGITUD][COMANDO][DATOS...][00][00]`. En esta versión `LONGITUD_PENDIENTE` vale 0 y los dos bytes finales son CRC provisional fijo. No se presupone que ese formato provisional sea el definitivo acordado con SMA-COMP.

### VAL-07 — Transmisión de ruido (0x00)

**Procedimiento:** provocar una categoría máxima alta (`2`), alcanzar el cierre de la ventana y observar `tx_buffer`, `tx_cabeza` y `tx_cola` alrededor de `protocolo_enviar_trama()`.

**Trama esperada y observada:** `AA 00 00 02 00 00`. Se identificaron los seis bytes consecutivos en las posiciones 6 a 11 del buffer circular en la ejecución registrada.

**Conclusión:** SUPERADA para construcción y encolado de la trama provisional. No equivale a decodificar la señal TX con un equipo externo.

### VAL-08 — Transmisión de temperatura (0x06)

**Referencia:** PC-50.

**Procedimiento:** detenerse antes del envío de temperatura. Como la nueva conversión ADC simulada había sobrescrito el valor previo, se introdujo `temperatura=0x19` para aislar la codificación UART. Antes del envío, cabeza y cola del buffer eran `0x02`; después, ambas alcanzaron `0x08` en la observación.

**Trama esperada y observada:** `AA 00 06 19 00 00`, almacenada en posiciones 2 a 7. Los seis bytes corresponden a cabecera, longitud provisional, comando, 25 °C y CRC provisional.

**Conclusión:** SUPERADA para la construcción y encolado de esta trama.

### VAL-09 — Recepción y aplicación de orden de ventilador (0x04)

**Referencia:** AC-29, DD-65.

**Entrada:** `AA 00 04 32 00 00`, equivalente a una orden del 50 %.

**Procedimiento inicial:** modificación directa de RCREG en Pin/Register Actions. El parser alcanzó la rama de ventilador con un dato previo `0x19`. Se descartó el ensayo por no constituir una recepción limpia de la trama.

**Procedimiento válido:** crear el archivo de estímulos `uart_ventilador.txt`, usar `Stimulus > Register Injection`, Reg/Var=`RCREG`, Trigger=`Message`, Width=2, Format=`Pkt`; aplicar los estímulos mediante el botón correspondiente. En las pruebas de persistencia se usó Wrap=No para evitar repetir la orden. El simulador indicó `Synchronous stimulus applied successfully` en la aplicación registrada.

**Resultado:** el parser alcanzó `ventilador_pct = rx_datos[0];` con `rx_datos[0]=0x32`. Después de ejecutar las asignaciones, `ventilador_pct=0x32` y `orden_ventilador=1`. En la aplicación posterior desde `main.c`, `ventilador_porcentaje=0x32` y se consumió la orden.

**Conclusión:** SUPERADA para la recepción, interpretación y aplicación lógica de la orden ensayada.

### VAL-10 — Recepción y aplicación de orden de LEDs (0x05)

**Referencia:** AC-10, PC-40, DD-71.

**Entrada de prueba:** `AA 00 05 12 34 56 1F 00 00` (longitud provisional; rojo, verde, azul y brillo).

**Procedimiento:** utilizar estímulo UART y observar las variables de orden y los valores efectivos del módulo LEDs una vez ejecutada `leds_set()`.

| Parámetro | Hex esperado | Variable efectiva observada | Decimal |
|---|---|---|---:|
| Rojo | 0x12 | `leds_rojo=0x12` | 18 |
| Verde | 0x34 | `leds_verde=0x34` | 52 |
| Azul | 0x56 | `leds_azul=0x56` | 86 |
| Brillo | 0x1F | `leds_brillo=0x1F` | 31 |

Se observaron también las variables `led_*` con los mismos valores y `orden_leds=0` después de procesar la orden. El retardo de persistencia volvió a `0x64` tras la aplicación.

**Conclusión:** SUPERADA para los datos probados. La interoperabilidad final, las tramas erróneas y los valores fuera de rango requieren validación específica; no se deduce su comportamiento de este caso.

## 7. Actuadores

### VAL-11 — PWM del ventilador

**Referencia:** AC-29, DD-65; `ventilador.c` y CCP1/Timer2.

**Diseño:** con PR2=199, prescaler Timer2 1:1 y Fosc=20 MHz:

`Fpwm = Fosc / [4 × (PR2 + 1) × prescaler] = 25.000 Hz`.

El periodo nominal es 40 µs. La consigna del 50 % requiere un valor de duty de 400 sobre 800 intervalos del periodo, que se representa como `CCPR1L=100 (0x64)` y `DC1B=00`.

**Evidencia conservada:** en los registros observados tras aplicar/restaurar la consigna del 50 %, `PR2=0xC7`, `T2CON=0x04`, `CCP1CON=0x0C`, `CCPR1L=0x64`. `ventilador_porcentaje=0x32` después de aplicar y después de restaurar desde EEPROM. En el arranque por defecto se observó consigna 0 %.

**Conclusión:** se confirma la configuración nominal de 25 kHz y la representación del 50 % mediante registros. Se ensayó la observación de señales en el simulador, pero no se conserva aquí una medida inequívoca del periodo y del tiempo alto en RC2 ni una tabla verificable de registros al 100 %. Por ello se clasifica como PARCIAL para la validación completa del PWM. Queda pendiente medir RC2 y comprobar el ventilador real, incluidos los extremos de consigna.

### VAL-12 — SPI software y LEDs SK9822

**Referencia:** AC-10, PC-40, DD-09 y DD-71; `leds.c`, `spi-master-v1`.

**Procedimiento:** analizar RC5 (reloj) y RC0 (datos) en Logic Analyzer durante una transmisión de arranque. En la prueba documentada anteriormente se utilizó `LEDS_NUM=1`; se examinó una secuencia de prueba con start frame de 32 bits y actividad posterior del reloj. La captura aportada muestra RC5 con pulsos y RC0 en nivel alto durante el tramo visible; no basta por sí sola para decodificar cada bit de toda la transmisión.

**Estructura esperada:** start frame de cuatro bytes cero, trama del LED con prefijo de brillo y bytes de color en el orden definido por el controlador, y end frame según la implementación. Una prueba anterior (LED-07) quedó registrada como 12 bytes / 96 bits con cuatro bytes cero seguidos de ocho bytes `FF`, correspondiente a datos de prueba máximos. Esa secuencia no debe confundirse con el brillo intermedio 16/31 de la configuración por defecto (cuyo prefijo sería `0xF0`, no `0xFF`).

**Resultado complementario:** se verificó la aplicación lógica de la orden RGB `12 34 56`, brillo `1F` y posteriormente su restauración desde EEPROM. Se observó actividad de reloj SPI. La trama LED-07 y los niveles lógicos se documentan como registro previo del ensayo, sin una decodificación independiente de toda la captura en esta memoria.

**Conclusión:** PARCIAL. La lógica de configuración y la actividad SPI han sido comprobadas; la secuencia exacta completa para cada color, el número final de LEDs y la respuesta física quedan por verificar. No se certifica el color emitido ni la luminosidad física mediante el simulador.

## 8. Persistencia de configuración en EEPROM

**Referencias generales:** ENC-30, AP-10, DD-72 a DD-78. Archivos: `eeprom.c`, `persistencia.c`, `persistencia.h`, `main.c`.

### VAL-13 — Arranque con EEPROM borrada

**Procedimiento:** detenerse en `persistencia_cargar()` después de leer el bloque y evaluar `pers_restaurada`. Los ocho bytes de `pers_imagen` se observaron en `0xFF`. Se ejecutó la rama de valores por defecto y después las llamadas que aplican la configuración inicial en `main.c`.

| Variable | Esperado y observado |
|---|---|
| `pers_restaurada` | 0 |
| `pers_rojo`, `pers_verde`, `pers_azul` | FF, FF, FF |
| `pers_brillo` | 0x10 (16 de 31) |
| `pers_ventilador` | 0 % |
| `leds_rojo`, `leds_verde`, `leds_azul` | FF, FF, FF |
| `leds_brillo` | 0x10 |
| `ventilador_porcentaje` | 0 |

**Conclusión:** SUPERADA. Se seleccionó la configuración inicial prevista (blanco, brillo intermedio y ventilador apagado). El brillo 16/31 corresponde a la decisión DD-70, no a una medición física de intensidad.

### VAL-14 — Reinicio del retardo de guardado y solicitud

**Referencia:** DD-78.

**Procedimiento:** aplicar la orden de ventilador al 50 %, inspeccionar la asignación de `persistencia_retardo`, dejar avanzar el contador y aplicar después la orden de LEDs. Se observó `0x63` antes de rearmar el retardo y `0x64` (100) después. Se limpió Stopwatch y se ejecutó hasta `persistencia_solicitar_guardado()` al agotarse la cuenta.

**Resultado:** 4.974.779 ciclos a 5 MHz = **994,9558 ms**. Después de la solicitud, `persistencia_retardo=0`, `pers_guardado_pendiente=1`, `pers_etapa=0`.

**Conclusión:** SUPERADA para esta secuencia; el retardo es aproximadamente 1 s. Como el decremento se sincroniza con los ticks ya existentes de 10 ms, el primer tick puede llegar antes de transcurrir 10 ms completos desde la última orden. La medición no acredita un mínimo estricto de 1,000 s ni el comportamiento de todas las combinaciones de órdenes.

### VAL-15 — Construcción del bloque persistente y checksum

**Procedimiento:** detenerse en `persistencia_procesar()` después de construir `pers_imagen` y antes de comparar con EEPROM. El bloque contiene la configuración efectiva, no las variables de arranque `pers_*` ni simplemente una orden pendiente.

| Dirección | Campo | Hex esperado y observado |
|---|---|---|
| 00 | MAGIC | A5 |
| 01 | VERSION | 01 |
| 02 | Rojo | 12 |
| 03 | Verde | 34 |
| 04 | Azul | 56 |
| 05 | Brillo | 1F |
| 06 | Ventilador | 32 |
| 07 | CHECK | 5C |

Checksum XOR: `01 ^ 12 ^ 34 ^ 56 ^ 1F ^ 32 = 5C` (operandos hexadecimales). No incluye MAGIC.

**Resultado adicional:** al encontrar una diferencia entre EEPROM y la imagen, se observó `pers_etapa=1` y `pers_guardado_pendiente=0`.

**Conclusión:** SUPERADA para la imagen de prueba.

### VAL-16 — Escritura por etapas e invalidación del bloque

**Referencia:** DD-72, DD-73, DD-74 a DD-77.

El algoritmo utiliza nueve etapas: primero invalida MAGIC escribiendo 00 en la dirección 0, luego escribe las direcciones 1 a 7, y finalmente devuelve MAGIC a A5. Comprueba si la EEPROM está libre mediante WR y evita escribir un byte cuando coincide con el valor ya almacenado. La biblioteca de escritura desactiva GIE durante la secuencia de desbloqueo y restaura su valor previo; la escritura continúa de forma asíncrona.

**Evidencia observada:**

- Etapa 1: `direccion=0`, `dato=0`; tras iniciar la escritura, EEADR=00, EEDATA=00, EECON1=02 (WR=1, WREN=0), INTCON=C0 (GIE y PEIE activos).
- Etapa 2: `direccion=1`, `dato=1`; al llegar a la siguiente escritura EECON1=00 (WR=0), evidencia de que se esperó a que la anterior dejara libre la EEPROM sin mantener bloqueado el bucle principal en una espera activa por WR.
- Etapa 9: última escritura de MAGIC, EEADR=00, EEDATA=A5, EECON1=02. Después se comprobó WR=0 y el contenido final en EE Data Memory.
- Contenido final, direcciones 00–07: `A5 01 12 34 56 1F 32 5C`. Las restantes direcciones mostradas permanecían en FF.

**Conclusión:** SUPERADA para el guardado de la configuración ensayada. La comprobación de escrituras innecesarias está presente en el código, pero no se dispone de evidencia independiente de un segundo guardado idéntico sin escrituras. Tampoco se ha provocado una pérdida de alimentación en cada etapa. `pers_etapa=0` por sí sola no garantiza que la última escritura física haya acabado; debe comprobarse también WR=0, como se hizo antes de verificar el bloque final.

### VAL-17 — Restauración de configuración válida tras reset

**Procedimiento:** reiniciar el MCU dentro de la sesión de simulación sin borrar la EEPROM, detenerse después de validar el bloque y finalmente después de `ventilador_set_porcentaje()` y `leds_set()` en el arranque de `main.c`.

**Resultado:** `pers_restaurada=1`, bloque leído `A5 01 12 34 56 1F 32 5C`. Tras aplicar los valores, se observaron RGB=12/34/56, brillo=1F y ventilador=32 hexadecimal (50 %). Las variables efectivas `leds_*` y `ventilador_porcentaje` coincidieron con la configuración recuperada. `ventilador_pct` y `led_*` de recepción UART podían seguir a cero: son variables de órdenes y no de configuración restaurada.

**Conclusión:** SUPERADA para reset del simulador. No sustituye a una prueba de corte real de alimentación.

### VAL-18 — Rechazo de configuración corrupta

**Procedimiento:** modificar manualmente el checksum en EE Data Memory (dirección 07), de `0x5C` a `0x5D`, sin cambiar MAGIC, versión ni valores de configuración. Reiniciar y observar la validación.

**Resultado:** el bloque leído conservó los datos y el checksum alterado `5D`, pero `pers_restaurada=0`. Después del arranque se volvieron a aplicar RGB=FF/FF/FF, brillo=10 y ventilador=0.

**Conclusión:** SUPERADA para corrupción del checksum. No se certifica detección de todas las corrupciones posibles: un XOR simple no detecta todas las alteraciones múltiples. La prueba tampoco acredita recuperación del último bloque válido si se interrumpe una escritura; el diseño usa un único bloque y, si queda inválido, recurre a valores por defecto.

## 9. Bus I2C y VEML7700

### VAL-19 — Inicialización del MSSP como maestro I2C

**Referencia:** interfaz 2.3, DD-08, DD-54; `i2c_bus.c`, `i2c_bus.h`.

**Procedimiento:** activar únicamente `init_i2c()` y mantener comentadas temporalmente las operaciones con sensores. Detener el programa en `main.c`, línea 94 de la versión utilizada, justo después de la inicialización, y revisar los registros SFR.

| Registro / campo | Esperado | Observado |
|---|---|---|
| SSPADD | 49 (0x31) | 0x31 |
| SSPCON | 0x28 | 0x28 |
| SSPCON2 | 0x00 | 0x00 |
| SSPSTAT | 0x80 (SMP=1, CKE=0) | 0x80 |
| TRISC3 / TRISC4 | 1 / 1 | 1 / 1 (TRISC=DA) |
| PIE1.SSPIE | 0 | 0 (PIE1=21) |
| PIR1.SSPIF | 0 | 0 (PIR1=12) |

Frecuencia nominal: `Fscl = 20 MHz / [4 × (49 + 1)] = 100 kHz`.

**Conclusión:** SUPERADA para la configuración de registros. La frecuencia de 100 kHz es calculada; no se midió una señal SCL válida de una transacción completa.

### VAL-20 — Solicitud de condición START y limitación de simulación

**Referencia:** DD-55, DD-66; `veml7700.c`, `i2c-v2.c`.

**Procedimiento:** activar `init_veml7700()` y detenerse en `i2c_start()`, línea 18 de la biblioteca, antes de `SSPCON2bits.SEN=1;`. Ejecutar esa asignación y entrar en `wait_MSSP()`.

**Evidencia:** SSPCON2 pasó de 00 a 01 (SEN=1). El flujo llegó a `while(!PIR1bits.SSPIF);`, línea 10. Al continuar no se alcanzó la instrucción posterior `PIR1bits.SSPIF=0;`. Al detener manualmente, el flujo seguía en la espera y SSPIF no estaba activo (PIR1=13 en la captura posterior).

**Resultado:** PARCIAL. Se comprobó que el firmware solicita START, pero no se obtuvo una finalización normal de la operación en el entorno ensayado. No se puede atribuir concluyentemente el bloqueo a la falta del sensor: deben revisarse también el soporte del simulador, el estado de SCL/SDA y las resistencias pull-up en el montaje. Un bus correctamente polarizado puede generar START sin un esclavo conectado.

La biblioteca de la asignatura espera SSPIF sin timeout. No se modificó esta biblioteca. Si el evento no llega también podría bloquear el firmware real; este riesgo debe verificarse y tratarse antes de dar por cerrada la integración. En el arranque, `init_veml7700()` se ejecuta antes de habilitar GIE y PEIE; un bloqueo en ese punto impediría entrar al bucle principal.

No se acreditaron mediante este ensayo: START/STOP físicos, ACK/NACK de un esclavo, repeated START, temporización eléctrica ni lectura real de registros.

### VAL-21 — Conversión de cuentas del VEML7700 a lux

**Referencia:** MO-30, MO-40, DD-55, DD-56, DD-61.

La configuración prevista en el código es `ALS_CONF_0=0x1800`, ganancia ×1/4, tiempo de integración 100 ms, con resolución utilizada por el firmware de 0,2304 lx/cuenta. La dirección I2C de 7 bits es 0x10 (0x20 escritura, 0x21 lectura). El controlador contempla una lectura del registro ALS 0x04, LSB primero y MSB después; la conversión usa la configuración confirmada.

**Procedimiento:** deshabilitar temporalmente la transacción real y sustituir la lectura por `cuentas_als=1000; luminosidad=veml7700_lux(cuentas_als);` dentro del bloque de medidas de 5 s. Se alcanzó el bloque periódico y se entró en la función de conversión. En Variables apareció `cuentas=0x03E8`. Se verificó el resultado de retorno en `main.c`.

| Magnitud | Valor |
|---|---|
| Entrada simulada | 1.000 cuentas (0x03E8) |
| Conversión de referencia | 1.000 × 0,2304 = 230,4 lx |
| Resultado entero esperado | 230 lx (0x00E6) |
| `luminosidad` observada | 0x00E6 (230 lx) |

**Conclusión:** SUPERADA para la conversión matemática. No demuestra que se haya escrito ALS_CONF_0 en el sensor ni que se hayan recibido cuentas por I2C. La reconstrucción de los bytes, la gestión de disponibilidad/configuración y el mantenimiento del último lux válido necesitan verificarse con una transacción representativa. Los valores fijos de prueba se retiraron de `main.c`.

## 10. iAQ-Core: procesamiento de CO₂ equivalente

**Referencia:** MO-30, MO-40, ENC-20, DD-57, DD-58; `iaq_core.c`, `iaq_core.h`.

El controlador está diseñado para leer tres bytes de un dispositivo con dirección de 7 bits 0x5A mediante el byte de dirección de lectura 0xB5. Los dos primeros bytes son MSB y LSB de CO₂ equivalente; el tercero es el estado. El código conserva la última medida válida y distingue si existe al menos una lectura OK. Las pruebas siguientes aíslan la lógica posterior a la comunicación, no el dispositivo ni el clock stretching.

### VAL-22 — Inicialización

**Procedimiento:** habilitar `init_iaq_core()` (no realiza transacción I2C) y detenerse después de su llamada en `main.c`.

**Resultado:** `iaq_estado=0` (IAQ_SIN_LEER), `iaq_status=0`, `iaq_co2=0x0000`, `iaq_co2_valido=0`.

**Conclusión:** SUPERADA. El status inicial 0 no implica lectura válida; debe interpretarse junto con `iaq_co2_valido` y `iaq_estado`. El alcance es limitado: solo se comprueba que las variables quedan inicializadas, sin comunicación con el sensor.

### VAL-23 — Lectura OK y reconstrucción de 16 bits

**Procedimiento inicial:** comentar temporalmente las llamadas I2C de `iaq_core_leer()` e introducir `byte0=0x02`, `byte1=0x58`, `iaq_status=0x00`. Para aislar la prueba del temporizador se forzó `flag_5s=1` mediante el depurador. Se alcanzó la rama OK y se observaron las variables tras ejecutar las asignaciones.

**Resultado inicial:** `iaq_co2=0x0258` (600 ppm), `iaq_co2_valido=1`, `iaq_estado=1` (IAQ_DISPONIBLE). `iaq_status=0`.

**Repetición controlada:** después de dificultades para detenerse entre medidas y una reinicialización de las variables de causa no confirmada, se introdujeron cuatro llamadas temporales consecutivas a `iaq_core_leer()` después de su inicialización y antes de habilitar interrupciones. La simulación de datos se configuró para devolver 600 ppm cuando no existía medida válida y 900 ppm en las llamadas posteriores; `iaq_status` se modificaría desde Variables.

```c
byte0 = iaq_co2_valido ? 0x03 : 0x02;
byte1 = iaq_co2_valido ? 0x84 : 0x58;
```

En una observación dentro de la función los valores todavía aparecían a cero al llegar visualmente al cierre del switch. Se verificaron nuevamente tras el retorno al llamador, en la línea 95 de la versión temporal de `main.c`. Allí se confirmó `iaq_co2=0x0258`, `iaq_co2_valido=1`, `iaq_estado=1` y `iaq_status=0`. No se determinó la causa exacta de la discrepancia de stepping; la comprobación después del retorno resolvió la incertidumbre del resultado.

**Conclusión:** SUPERADA para reconstrucción MSB/LSB y actualización de la medida OK.

### VAL-24 — Estado RUNIN (calentamiento)

**Procedimiento:** con la lectura válida anterior de 600 ppm, introducir `iaq_status=0x10` en Variables, detenerse antes de la segunda llamada temporal (línea 95) y continuar hasta la tercera (línea 96). La nueva entrada simulada era `03 84` (900 ppm).

**Resultado:** `iaq_status=10`, `iaq_estado=02` (IAQ_CALENTANDO), `iaq_co2=0258`, `iaq_co2_valido=01` (hexadecimal). La lectura anterior se conserva.

**Conclusión:** SUPERADA.

### VAL-25 — Estado BUSY (ocupado)

**Procedimiento:** antes de la tercera llamada (línea 96), introducir `iaq_status=0x01` y ejecutar hasta la cuarta (línea 97).

**Resultado:** `iaq_status=01`, `iaq_estado=03` (IAQ_OCUPADO), `iaq_co2=0258`, `iaq_co2_valido=01`. No se aceptaron los 900 ppm simulados.

**Conclusión:** SUPERADA.

### VAL-26 — Estado ERROR

**Procedimiento:** antes de la cuarta llamada (línea 97), introducir `iaq_status=0x80` y continuar hasta `INTCONbits.PEIE=1;` (línea 99 de la versión temporal).

**Resultado:** `iaq_status=80`, `iaq_estado=04` (IAQ_ERROR), `iaq_co2=0258`, `iaq_co2_valido=01`. La lectura previa permanece disponible como último valor histórico válido.

**Conclusión:** SUPERADA.

### 10.1. Resumen de estados observados

| Caso | Entrada CO₂ simulada | Status | Estado interno observado | CO₂ almacenado | Válido histórico |
|---|---:|---|---|---:|---|
| Inicialización | — | 00 | 0 SIN_LEER | 0 | 0 |
| OK | 600 ppm | 00 | 1 DISPONIBLE | 600 | 1 |
| RUNIN | 900 ppm | 10 | 2 CALENTANDO | 600 | 1 |
| BUSY | 900 ppm | 01 | 3 OCUPADO | 600 | 1 |
| ERROR | 900 ppm | 80 | 4 ERROR | 600 | 1 |

Los casos RUNIN, BUSY y ERROR se ensayaron **después** de una lectura OK. No se ensayaron expresamente esos estados antes de la primera lectura válida, la rama `IAQ_NO_RESPONDE` por falta de ACK, otros estados no documentados ni la transición de recuperación a OK. El código incluye lógica para esos escenarios, pero su presencia no acredita la ejecución de una prueba. Tampoco se ha validado el tiempo de calentamiento físico ni el clock stretching.

## 11. Restauración del firmware integrado y compilación

### VAL-27 — Clean and Build

**Procedimiento:** eliminar las cuatro llamadas temporales de arranque, retirar los datos fijos simulados y sus comentarios de prueba en `iaq_core.c`, recuperar las transacciones I2C originales, y activar las llamadas a ambos sensores desde `main.c`. Se revisó el `main.c` final aportado y se ejecutó `Clean and Build` en MPLAB X.

La inicialización recuperada es:

```c
init_i2c();
init_veml7700();
init_iaq_core();
```

Y dentro de las medidas de 5 s:

```c
if(veml7700_leer(&cuentas_als))
    luminosidad = veml7700_lux(cuentas_als);

iaq_core_leer();
```

**Resultado de consola:** `BUILD SUCCESSFUL (total time: 9s)`, seguido de carga completada de `dist/default/production/ProyectoFinal.production.hex`.

| Recurso | Usado | Total | Libre | Ocupación informada |
|---|---:|---:|---:|---:|
| Programa (palabras) | 2.837 | 8.192 | 5.355 | 34,6 % |
| Datos RAM (bytes) | 199 | 368 | 169 | 54,1 % |
| EEPROM inicializada en imagen (bytes) | 0 | 256 | — | 0,0 % |
| Bits de configuración (palabras) | 2 | 2 | 0 | 100 % |

El 0 % de EEPROM de la imagen de producción indica que no contiene datos EEPROM preinicializados; no contradice el guardado dinámico del bloque de ocho bytes comprobado anteriormente. La compilación final se realizó sin optimización XC8. No se observan warnings en el fragmento de consola disponible; el registro completo no se ha auditado y no debe afirmarse que no existan warnings.

**Conclusión:** SUPERADA para compilación y generación del HEX del firmware con módulos integrados. La compilación no es una ejecución de integración completa. No se inició una nueva sesión con las transacciones I2C reales habilitadas, dada la incidencia observada anteriormente.

**Revisión R1:** en la auditoría se confirmó lo siguiente:

- El resumen del enlazador coincide con `dist/default/production/ProyectoFinal.production.mum`.
- La optimización está desactivada (`nbproject/configurations.xml`: `disable-optimizations=true`, `-O0`).
- El preprocesado (`build/default/production/src/main.i`) contiene `init_i2c()`, `init_veml7700()`, `init_iaq_core()`, `veml7700_leer()` e `iaq_core_leer()`.
- El HEX (10:26) es posterior a la última modificación de `main.c` (10:21) y de `iaq_core.c` (10:15).

Hay copia del HEX, el `.map` y el `.mum` con sus SHA-256 en `evidencias/simulacion-2026-11-27/`. Después de esta compilación se hizo la limpieza cosmética FW-F1 (§2.2).

### 11.1. Recompilación e integridad de FW-F1 (continuación de VAL-27)

**Fecha:** 27/11/2026. Tras la intervención SMA-AUDIT-001-R1, se ejecutó nuevamente Clean and Build en MPLAB X y se calculó el SHA-256 del HEX de producción mediante PowerShell. La comparación se realizó con el hash de referencia comunicado en la auditoría, utilizando la salida de PowerShell aportada por el usuario.

| Parámetro | FW-F (referencia) | FW-F1 (recompilación) |
|---|---|---|
| Resultado | BUILD SUCCESSFUL | BUILD SUCCESSFUL |
| Tiempo de compilación | 9 s | 8 s |
| Programa | 2.837 palabras (34,6 %) | 2.837 palabras (34,6 %) |
| RAM | 199 bytes (54,1 %) | 199 bytes (54,1 %) |
| Checksum MPLAB | 0x8A8A | 0x8A8A |
| CRC32 MPLAB | 0x77931559 | 0x77931559 |
| SHA-256 del HEX | Coincide | Coincide |

**Comando ejecutado:**

```powershell
Get-FileHash -Algorithm SHA256 "D:\Universidad\1er Cuatri\SE\ProyectoFinal\dist\default\production\ProyectoFinal.production.hex"
```

SHA-256 de referencia y resultado observado (sin distinguir mayúsculas y minúsculas):

```text
7CE1979935E2B192EA85E5ADFE06260DB304E0740ADBDFC3F8885575B4981731
```

**Conclusión:** SUPERADA. La coincidencia del SHA-256 aporta evidencia de identidad byte a byte del HEX de producción antes y después de las correcciones cosméticas. No se ha recalculado aquí el hash de los binarios directamente: se compara el valor de referencia registrado con la captura del comando ejecutado en el equipo del usuario. No se requiere repetir las pruebas por estas correcciones; permanecen las limitaciones de la ejecución del firmware integrado. No se certifica identidad de otros artefactos ni ausencia de warnings en toda la consola.

### 11.2. Decisión DD-79 sobre consumo de RAM

La decisión DD-79 establece mantener los buffers UART (16 bytes RX y 64 bytes TX), la separación actual de variables y la compilación sin optimización (-O0). Se ha decidido mantener el firmware actual sin optimizaciones adicionales de RAM: quedan 169 bytes de datos según el resumen de XC8. Reducir buffers o compartir variables sin medir sus efectos podría comprometer las comunicaciones o la claridad del programa. La optimización del compilador se deja para una eventual auditoría posterior, no como modificación necesaria en esta fase.

El margen del resumen del enlazador no sustituye a la comprobación de asignación por bancos, fichero `.map`, profundidad de llamadas y utilización efectiva bajo la carga final. No se ha auditado el `.map` ni la pila de hardware; no se garantiza con esta cifra el margen para cualquier ampliación.

## 12. Incidencias y soluciones adoptadas

| Incidencia | Solución / tratamiento | Estado |
|---|---|---|
| Stopwatch indicaba unos 50 ms en vez de 10 ms | Configurar Fcy=5 MHz en Simulator | Resuelta |
| Estímulo AN2 no permitía introducir 0,25 V de la forma usada | Inyectar el valor ADC directamente antes de la conversión | Resuelta para prueba matemática; ADC físico pendiente |
| Inyección manual de RCREG entregaba datos previos | Sustituir por Register Injection con fichero de trama | Resuelta para ensayos de órdenes |
| Breakpoint en línea de retorno de `i2c_bus.c` no resolvía dirección de programa | Situar puntos de ruptura en instrucciones ejecutables y en el llamador | Resuelta para inspección de registros |
| Espera de I2C sin SSPIF | Aislar inicialización y procesamiento; no modificar biblioteca original | Limitación/riesgo pendiente |
| Variables locales no visibles, p. ej. `cuentas_als` o `byte0` | Inspeccionar parámetros accesibles y resultados después de retornar al llamador | Resuelta para casos de conversión |
| Breakpoints periódicos del iAQ-Core no alcanzados inicialmente | Forzar flag para ensayo aislado y, después, llamadas consecutivas de prueba | Resuelta para prueba lógica; causa de algunas detenciones no confirmada |
| Valores aparentemente desactualizados al avanzar por el switch | Verificar en `main.c` tras retorno de cada llamada | Resuelta para la verificación de resultados |
| Modificaciones temporales de sensores | Restaurar transacciones originales y eliminar entradas simuladas | Restauración revisada; compilación correcta |

Las dificultades del depurador no se atribuyen automáticamente a falta de memoria, sobrecarga del IDE o errores de la lógica del firmware. En los casos en que no se identificó una causa única, se documenta como no confirmada.

## 13. Pendientes antes de la entrega y validación final

### 13.1. Protocolo SMA-LAMP / SMA-COMP

No se debe declarar cerrada la interfaz mientras permanezcan los puntos abiertos de especificación. El código final observado mantiene `LONGITUD_PENDIENTE` y no transmite las medidas de humedad, luminosidad y CO₂ de dos bytes.

- Confirmar significado exacto del campo LONGITUD y su valor para cada trama.
- Confirmar orden de bytes de los datos de 16 bits (P-UART-02) y escala/codificación de humedad (P-UART-05).
- Confirmar comportamiento del mensaje de estado inicial asociado a ENC-20 (P-UART-03) y tratamiento de medidas no válidas/no disponibles.
- Confirmar la condición de CRC fijo 0000, el sentido de los comandos y la política ante valores fuera de rango y tramas malformadas con SMA-COMP. Los sentidos empleados en los ensayos son los de la implementación actual.
- Completar el envío de luminosidad (01), CO₂ (02) y humedad (03) después de cerrar las especificaciones; repetir pruebas de extremo a extremo.

### 13.2. VAL-28 — Validación sobre hardware

| Ensayo pendiente | Evidencia que debe obtenerse |
|---|---|
| Reloj y temporizadores | Frecuencia real y periodos de 10 ms, 1 s y 5 s con el firmware integrado |
| ADC y sensores analógicos | Valores reales de ruido, LM35 y humedad con referencia y conexiones confirmadas |
| UART | Velocidad y tramas bidireccionales con SMA-COMP; errores y ráfagas de órdenes |
| PWM ventilador | Frecuencia en RC2, duty al 0/50/100 %, respuesta real y estado de arranque |
| SPI SK9822 | Trama completa, orden de bytes y brillo; número final de LEDs y respuesta física |
| VEML7700 | Alimentación, pull-ups, ACK, escritura de configuración, repeated START, lectura ALS y lux |
| iAQ-Core | Alimentación, ACK/NACK, clock stretching, lectura real y estados del sensor |
| I2C ante fallo | Verificar bus no disponible/bloqueado; decidir con el equipo cómo gestionar la espera sin timeout respetando la biblioteca docente |
| EEPROM | Reinicio y corte real de alimentación; guardado interrumpido, guardado repetido idéntico y recuperación segura |
| Concurrencia e integración | Verificar que las operaciones I2C y SPI no impiden las medidas de ruido, atención UART ni persistencia bajo carga |

En particular, el uso de flags binarios permite perder activaciones si el bucle principal tarda en atenderlas (varios ticks pueden quedar representados por un solo flag). No se ha medido esta situación bajo clock stretching o bloqueo I2C real. Es un riesgo de integración que requiere ensayo, no un fallo ya demostrado en la placa.

### 13.3. Referencias cruzadas con riesgos y pendientes del proyecto

Identificadores de `decisiones-diseno.md` y de los documentos de cada módulo. Todos siguen **abiertos**: la simulación no cierra ninguno.

| ID | Cuestión (resumen) | Ensayos relacionados | Efecto de la simulación |
|---|---|---|---|
| R-I2C-01 / DD-60 | `wait_MSSP()` sin *timeout* | VAL-20 | Bloqueo observado en el simulador (§13.4). Sigue abierto |
| P-I2C-01 | Duración del *clock stretching* del iAQ-Core | VAL-23 a VAL-26 (no lo cubren) | Sin evidencia |
| P-I2C-02 | Adaptación de niveles y *pull-ups* en el CA | VAL-19, VAL-20, VAL-28 | Sin evidencia (necesita hardware) |
| P-UART-01 | Significado de LONGITUD | VAL-07 a VAL-10 (LONGITUD=00 provisional) | Solo se ensaya el marcador provisional |
| P-UART-02 | Orden de bytes de los datos de 2 bytes | — | 0x01, 0x02 y 0x03 no se envían |
| P-UART-03 | Transmisión de ENC-20 | VAL-22 a VAL-26 (estado interno) | Solo estado interno |
| P-UART-04 | Valores fuera de rango | — | No ensayado |
| P-UART-05 | Codificación de la humedad | VAL-06 | Solo el formato interno en décimas |
| P-SEN-01 | Hipótesis H-01 a H-03 (VDD, alimentación del HIH-4000, escalado) | VAL-05, VAL-06 | Se asumió la referencia de 5 V |
| P-SEN-02, P-SEN-03 | Temperatura y humedad fuera de rango | — | Extremos no ensayados |
| P-SEN-04 | Variante del LM35 | — | Sin evidencia |
| P-SEN-05 | VEML7700 por encima de unos 1000 lx | VAL-21 (230 lx) | Fuera del caso ensayado |
| P-SEN-06 | Status no documentados del iAQ-Core | VAL-26 (solo 0x80) | Otros códigos no ensayados |
| P-VEN-01, P-VEN-02 | Polaridad, 25 kHz y estado antes de `init_ventilador()` | VAL-11 | Necesita el CA |
| P-LED-01 | Número de LEDs | VAL-12 (`LEDS_NUM=1`) | Sin resolver |
| P-LED-03, P-LED-04 | Alimentación de la tira y *read-modify-write* de PORTC | — | Necesita hardware |
| P-EEP-02 | Borrado de la EEPROM al reprogramar | VAL-13, VAL-17 | Observación para las pruebas en placa |

### 13.4. Matización de R-I2C-01

Detalle en `i2c-sensores.md` §9.

- **Bloqueo observado en el simulador (VAL-20).** Tras `SEN=1`, SSPIF no se activó y la ejecución se quedó en `while(!PIR1bits.SSPIF);`. No se sabe la causa: puede ser el soporte del MSSP en el simulador o el estado simulado de SCL/SDA. No demuestra que el hardware vaya a bloquearse.
- **Riesgo en hardware real.** El bloqueo indefinido solo ocurre si una operación del MSSP no termina y SSPIF no se activa, porque `wait_MSSP()` no tiene *timeout*.
- **Sin ACK.** Que no haya esclavo no implica bloqueo: en un bus que funciona eléctricamente, la transmisión termina, SSPIF se activa y `i2c_write()` devuelve 0 (NACK). El firmware ya trata ese caso (`veml7700_disponible`, `IAQ_NO_RESPONDE`). Esa rama **no se ha ensayado**.
- **Clock stretching.** Mientras el iAQ-Core retiene SCL, la operación no termina. Si lo retiene sin límite, o si SCL no llega a verse alto, el resultado es un bloqueo (P-I2C-01).
- **Alimentación, pull-ups y niveles.** Sin *pull-ups*, con una línea a masa o sin adaptación de nivel (P-I2C-02), es posible que las condiciones START, STOP o de reloj no se completen.
- **Consecuencias.**
  - **En el arranque** (`init_veml7700()`, antes de PEIE y GIE): no se llega al `while(1)` ni se habilitan las interrupciones. Los actuadores ya están en su estado inicial (DD-66, DD-71), pero no se reciben órdenes, no se mide nada y no se envía nada.
  - **En el bucle principal** (bloque de 5 s): la ISR sigue funcionando, pero nadie atiende los flags. Se dejan de medir el ruido y los sensores, de enviar tramas, de procesar órdenes y de guardar en EEPROM. No hay *watchdog* (DD-35).

R-I2C-01 y DD-60 siguen abiertos. No se modifica la biblioteca ni se añade ningún mecanismo de recuperación sin aprobación.

## 14. Conclusión

Se ha cerrado la fase actual de simulación con evidencia favorable de la base temporal de 10 ms, clasificación y acumulación de ruido, conversiones analógicas ensayadas, tramas UART provisionales probadas, órdenes de actuadores, persistencia EEPROM, configuración MSSP y lógica de procesamiento de ambos sensores digitales. El iAQ-Core conserva correctamente la última medida válida al recibir estados RUNIN, BUSY y ERROR después de una lectura OK. La EEPROM guarda y recupera la configuración de prueba y rechaza el checksum alterado.

El firmware integrado compila correctamente y genera el archivo HEX, utilizando 34,6 % de programa y 54,1 % de RAM. La recompilación FW-F1 tras la auditoría conserva esas cifras y el SHA-256 de referencia del HEX. No se han introducido optimizaciones de memoria por el momento.

**Estado de cierre:** fase actual de pruebas de simulación completada con limitaciones identificadas. No equivale a aceptación final del firmware, del protocolo SMA-LAMP/SMA-COMP ni del hardware. Los casos sin evidencia completa se conservan como parciales o pendientes y deberán cerrarse mediante pruebas adicionales o mediante el montaje real.

## 15. Trazabilidad y mantenimiento de la memoria

Esta memoria se ha reconstruido a partir de las capturas, código y resultados registrados durante las sesiones de depuración. Las referencias a líneas corresponden a la versión visible en cada ensayo; pueden desplazarse en versiones posteriores. Las capturas originales no se adjuntan en este archivo y no se han revisado de forma independiente todas las evidencias previas de PWM y SPI. Se han preservado los valores confirmados y marcado los límites del registro disponible.

### 15.1. Evidencias disponibles y no disponibles

**Disponibles** (inventario y SHA-256 en `evidencias/simulacion-2026-11-27/PROCEDENCIA.md`):

- Copias del HEX, el `.map` y el `.mum` de la compilación final (VAL-27). Los originales siguen en `dist/default/production/`.
- Copias de `main.c`, `iaq_core.c` y `ruido.c` de antes de la limpieza cosmética FW-F1.
- Estímulos UART, que siguen en su ubicación original:
  - `uart_ventilador.txt` (`AA 00 04 32 00 00`): VAL-09, citado de forma expresa.
  - `uart_leds.txt` (`AA 00 05 12 34 56 1F 00 00`): VAL-10. La relación se deduce porque el contenido coincide; VAL-10 no nombra el archivo.
  - Los archivos de `test/` son anteriores y ningún ensayo de esta memoria los cita.

**No disponibles:**

- Las capturas históricas de Variables, SFR, Stopwatch, Logic Analyzer y EE Data Memory no están inventariadas en la carpeta de evidencias descrita. Las dos capturas posteriores de recompilación e integridad se aportaron en la conversación y se identifican en el anexo del PDF.
- Registro completo de la consola de compilación (warnings).
- El *stimulus workbook* de MPLAB X.
- El registro del ensayo **LED-07** que cita VAL-12. Su resultado (12 bytes / 96 bits) solo consta como referencia previa. **No se ha reconstruido** y no sirve como evidencia independiente; VAL-12 sigue siendo PARCIAL.
- El código de las variantes FW-S0 a FW-S6.

### 15.2. Control de versiones

El proyecto **no es un repositorio Git** (situación a 27/11/2026). Por eso no hay un *diff* que demuestre la restauración frente a la versión anterior a las pruebas, ni la integridad histórica de `lib/`. La restauración se ha comprobado revisando el código, el preprocesado y las fechas de los archivos (VAL-27, revisión R1). Los SHA-256 de `evidencias/` sirven de referencia desde esa fecha, no como prueba retrospectiva. Se ha acordado utilizar el repositorio compartido del grupo, en lugar de crear uno independiente. La incorporación del firmware y documentación está pendiente; no se ha verificado la estructura del remoto ni realizado ninguna operación Git en esta fase.

### 15.3. Mantenimiento

Mantener este documento junto a `docs/diseno-temporal.md`, `docs/i2c-sensores.md` y `docs/persistencia-eeprom.md`, actualizando cada caso con nuevas evidencias sin sustituir los resultados históricos por resultados esperados. Este documento no modifica el firmware.

## 16. Matriz de trazabilidad requisito → ensayo

Columnas: **Impl.** = implementado en el código actual; **Simulación** = estado según esta memoria; **Hardware** = validación física. Ningún requisito queda cerrado en hardware.

| Requisito | Impl. | Ensayos VAL | Simulación | Hardware |
|---|---|---|---|---|
| ENC-10 (orden de arranque SMA-LAMP / SMA-COMP) | No aplica al firmware aislado | — | Sin ensayo | Pendiente (integración) |
| ENC-20 (sensores disponibles y estado) | Solo estado interno (P-UART-03) | VAL-22 a VAL-26 | iAQ-Core: estados después de una lectura OK (con datos inyectados). VEML7700: sin ensayo de estados | Pendiente |
| ENC-30 (última configuración / primera puesta en marcha) | Sí | VAL-13 a VAL-18 | SUPERADA (reset del simulador) | Pendiente (corte real) |
| AP-10 (sigue funcionando sin SMA-COMP) | Sí (no depende de SMA-COMP) | — | Sin ensayo específico | Pendiente |
| AP-20 | Lo cumple SMA-COMP | — | Fuera de alcance | Integración |
| MO-10 (categorías de ruido) | Sí | VAL-02 | SUPERADA (valores frontera inyectados) | Pendiente |
| MO-20 (ruido cada 10 ms, máximo por segundo) | Sí | VAL-01, VAL-03, VAL-07 | Lógica superada; el periodo de 1 s no se aisló | Pendiente |
| MO-30 (medidas cada 5 s) | Parcial: medidas sí; solo se envía la temperatura | VAL-04 a VAL-06, VAL-21, VAL-23 a VAL-26 | Activación y conversiones con datos inyectados; I2C sin completar; 5 s no medidos | Pendiente |
| MO-40 (unidades) | Sí (conversiones) | VAL-05, VAL-06, VAL-21, VAL-23 | SUPERADA para los puntos ensayados | Pendiente |
| AC-10 (LEDs RGB 0–255, brillo 0–31) | Sí | VAL-10, VAL-12 | Lógica superada; SPI PARCIAL | Pendiente |
| AC-29 (ventilador 0–100 %) | Sí | VAL-09, VAL-11 | Lógica superada; PWM PARCIAL | Pendiente |
| PC-10 (formato de trama) | Provisional (P-UART-01, CRC fijo) | VAL-07 a VAL-10 | Formato provisional en buffer | Pendiente con SMA-COMP |
| PC-20 (comandos) | 0x00, 0x04, 0x05 y 0x06; 0x01 a 0x03 no | VAL-07 a VAL-10 | Comandos implementados ensayados | Pendiente |
| PC-30 (codificación del ruido) | Sí | VAL-02, VAL-07 | SUPERADA | Pendiente |
| PC-40 (orden de bytes de los LEDs) | Sí | VAL-10 | SUPERADA | Pendiente |
| PC-50 (temperatura en ºC) | Sí | VAL-05, VAL-08 | SUPERADA | Pendiente |
| Interfaz 2.3 (I2C maestro, 100 kHz) | Sí | VAL-19, VAL-20 | Registros superados; transacción PARCIAL | Pendiente (P-I2C-02) |
| Interfaz SPI (SK9822) | Sí | VAL-12 | PARCIAL | Pendiente |
| Interfaz UART (9600 baudios) | Sí | VAL-07 a VAL-10 | Buffers y parser; velocidad no medida | Pendiente |

## 17. Anexo — Evidencias de cierre FW-F1

Las dos capturas aportadas el 27/11/2026 acreditan la recompilación y la comparación de integridad descritas en VAL-27. Se reproducen en el PDF como recortes de las capturas originales para facilitar la lectura. Los archivos originales se identifican a continuación; no se presupone que estén ya incorporados a la carpeta de evidencias del proyecto.

- `image(20261127-102743).png`: Clean and Build, Dashboard y resumen de memoria.
- `image(20261127-103201).png`: salida de Get-FileHash en PowerShell.
