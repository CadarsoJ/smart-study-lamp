# Arquitectura Software de SMA-LAMP (LMDE)

Documento de referencia para el diseño software del componente **SMA-LAMP** (Sistema de Monitorización y Actuación en lámpara) del proyecto de Sistemas Empotrados (*LMDE-MA v-0.4*).

---

## 1. Contexto y restricciones técnicas

El sistema **SMA** se divide en dos subcomponentes:
* **`SMA-COMP`**: interfaz de usuario en PC (prototipo existente cuyo protocolo serie debe respetarse estrictamente).
* **`SMA-LAMP`**: sistema empotrado que lee sensores del circuito de acondicionamiento (`CA`), procesa los datos, envía tramas a `SMA-COMP` y ejecuta comandos sobre los actuadores (tira de LEDs SK9822 y ventilador PWM).

### Restricciones hardware y de herramientas
* **Microcontrolador**: **PIC16F886** (8 bits, gama media).
  * Memoria: **8K palabras Flash**, **368 bytes RAM** (banco paginado), **256 bytes EEPROM**.
  * **Pila hardware fija de 8 niveles**, no accesible por software.
  * **Un único módulo MSSP** compartido entre I2C y SPI: dado que el bus I2C (VEML7700 + iAQ-Core a `100 kHz`) y el bus SPI (LEDs SK9822) coexisten, uno debe implementarse por software (*bit-banging*, habitualmente el SPI de los SK9822 por ser unidireccional y tolerante en temporización).
  * **EUSART (UART)**: FIFO de recepción hardware de solo **2 bytes** (riesgo de *overrun* `OERR` si no se atiende por interrupción).
* **Compilador**: **XC8** (MPLAB X), que emplea pila compilada (*compiled stack* estática, funciones no reentrantes por defecto).

### Carga temporal y funcional
* **Periódica multi-tasa**:
  * Cada `10 ms`: muestreo ADC de nivel de ruido y actualización del máximo del segundo (`MO-10`, `MO-20`).
  * Cada `1 s`: envío de la categoría máxima de ruido alcanzada y reinicio del acumulador (`MO-20`, `PC-30`).
  * Cada `5 s`: lectura y envío de temperatura (`°C`), humedad relativa (`%`), iluminancia (`lx`) y concentración de CO2 (`PPM`) (`MO-30`, `MO-40`).
* **Asíncrona por eventos**:
  * Recepción de comandos desde `SMA-COMP` por UART para actuar sobre ventilador (`0x04`, `AC-29`) y LEDs (`0x05`, `AC-10`, `PC-40`).
* **Ciclo de vida y persistencia**:
  * Arranque restaurando última configuración desde EEPROM o valores por defecto si es el primer encendido (`ENC-30`).
  * Indicación de estado en sensores de arranque prolongado (`ENC-20`, calentamiento del iAQ-Core).
  * Funcionamiento autónomo y no bloqueante si `SMA-COMP` se apaga o desconecta (`AP-10`).

---

## 2. Evaluación de arquitecturas y elección adoptada

| Arquitectura | Viabilidad en PIC16F886 | Valoración |
| :--- | :---: | :--- |
| **Superloop puro (solo *polling*)** | No recomendada | Pierde bytes UART (FIFO de 2 bytes) durante lecturas I2C/SPI e introduce mucho *jitter* en el periodo de `10 ms`. |
| **RTOS apropiativo (FreeRTOS, etc.)** | Inviable | La pila hardware de 8 niveles no es manipulable por software y 368 B de RAM impiden mantener pilas por tarea. |
| **Micro-kernels cooperativos (OSA, Salvo, Protothreads)** | Viable con sobrecoste | Añaden complejidad con el *compiled stack* de XC8 y consumen RAM/Flash sin ventaja práctica frente a un planificador ligero propio. |
| ***Big Loop* con interrupciones simple** | Válida | Muy ligera, pero si no se estructura ni escalona, la coincidencia de tareas cada `5 s` puede desbordar el margen de `10 ms` y dificulta el mantenimiento. |
| **Híbrida *Time-Triggered* Cooperativa + Dirigida por Eventos (FSM) en Capas** | **Óptima (Elegida)** | Mínimo consumo de RAM y pila, 100% compatible con XC8, determinista, evita picos de CPU mediante escalonamiento y encaja directamente con SysML, diagramas de estado y de secuencia. |

### Arquitectura seleccionada
Se adopta una arquitectura definida en dos ejes complementarios:
1. **Eje estructural**: **Arquitectura por Capas** (HAL/Drivers → Servicios/Protocolo → Aplicación/Control).
2. **Eje de control y concurrencia**: **Planificador Cooperativo *Time-Triggered* (base `10 ms`) + Interrupciones mínimas con Buffers Circulares y Máquinas de Estado (FSM)**.

---

## 3. Arquitectura estructural (capas y bloques)

Esta descomposición sirve como base directa para el **diagrama de bloques SysML** de alto nivel:

```text
+-------------------------------------------------------------------+
|                   CAPA 3: APLICACIÓN Y CONTROL                    |
|  - Gestor de arranque y estado del sistema (INIT / RUNNING)       |
|  - Planificador cooperativo Time-Triggered (tick 10 ms + offsets) |
|  - Coordinador de monitorización, actuación y persistencia        |
+-------------------------------------------------------------------+
|           CAPA 2: SERVICIOS, DISPOSITIVOS Y PROTOCOLO             |
|  - Sensores: Ruido, LM35 (Temp), HIH4000 (Hum),                   |
|              VEML7700 (Luz), iAQ-Core (CO2 + estado warm-up)      |
|  - Actuadores: Control LEDs SK9822, Control Ventilador PWM        |
|  - Protocolo UART: FSM Parser RX (PC-10..PC-50) + Codec TX        |
|  - Persistencia: Gestor de configuración en EEPROM (ENC-30)       |
+-------------------------------------------------------------------+
|                 CAPA 1: HAL / DRIVERS HARDWARE                    |
|  - Timer (tick 10 ms)   - ADC (3 canales)   - PWM (módulo CCP)    |
|  - I2C Maestro (MSSP)   - SPI Bit-Banging   - EEPROM interna      |
|  - UART EUSART (ISR RX/TX + buffers circulares)                   |
+-------------------------------------------------------------------+
```

---

## 4. Arquitectura de control y concurrencia

El sistema separa estrictamente el trabajo en **dos planos de ejecución**:

### 4.1. Plano *Foreground* (Interrupciones — microsegundos)
Las rutinas de servicio de interrupción (ISR) nunca ejecutan lecturas I2C/ADC, cálculos pesados ni retardos. Solo capturan el evento hardware y delegan en memoria:

1. **ISR Timer (`10 ms`)**:
   * Limpia bandera del timer e incrementa `ticks_pendientes++`.
2. **ISR UART RX (`RCIF`)**:
   * Comprueba y limpia error de *overrun* (`OERR`) si ocurriera para evitar bloqueos del EUSART.
   * Lee `RCREG` y almacena el byte en un **buffer circular de recepción (`rx_buf`)**.
3. **ISR UART TX (`TXIF` con `TXIE == 1`)**:
   * Si hay bytes pendientes en el **buffer circular de transmisión (`tx_buf`)**, extrae el siguiente y lo escribe en `TXREG`.
   * Cuando el buffer se vacía, deshabilita `TXIE = 0`.

### 4.2. Plano *Background* (Bucle principal cooperativo)
El `main()` ejecuta un bucle sin bloqueos (`delay_ms()` prohibidos en régimen permanente) que atiende dos fuentes:
1. **Cola de bytes recibidos (`rx_buf`)**: extrae bytes disponibles y los pasa a la **FSM del parser de protocolo**.
2. **Planificador temporal (`ticks_pendientes > 0`)**: decrementa el contador de forma atómica y ejecuta las tareas programadas para el *tick* actual.

---

### 4.3. Secuencia de arranque (`INIT` → `RUNNING`)
Ejecutada una única vez antes de habilitar interrupciones globales (`GIE`):
1. **Inicialización de periféricos**: reloj, GPIO, ADC, PWM, I2C (`100 kHz`), pines SPI *bit-banging*, UART y Timer de `10 ms`.
2. **Restauración de configuración (`ENC-30`)**:
   * Lee un byte de validación (*marca mágica*, p. ej. `0x5A`) en EEPROM.
   * Si es válido: carga `(R, G, B, Brillo)` y `velocidad_ventilador`.
   * Si no es válido (primer encendido): establece valores por defecto (luz blanca a brillo intermedio y ventilador al `0%`) y los guarda en EEPROM.
3. **Aplicación inicial de actuadores**: actualiza la tira SK9822 y el *duty cycle* del PWM del ventilador.
4. **Inicialización de sensores (`ENC-20`)**:
   * Configura VEML7700 por I2C.
   * Comprueba el estado inicial del iAQ-Core (inicialmente en estado *warm-up* / `RUNIN` hasta estabilizarse).
   * Reinicia `max_ruido = 0` y los contadores del planificador.
5. **Paso a `RUNNING`**: habilita interrupciones (`PEIE = 1`, `GIE = 1`) y entra en el bucle principal.

---

### 4.4. Planificación temporal *Time-Triggered* y escalonamiento (*offsets*)

El planificador mantiene un índice cíclico `tick` en `[0, 499]` (donde `500 ticks × 10 ms = 5.00 s`).

* **¿Por qué escalonar?** Agrupar en un único *tick* las lecturas de los 4 sensores lentos y el envío simultáneo de 5 tramas concentraría la carga de CPU y saturaría los buffers de salida. Repartiendo cada sensor lento en un *tick* distinto (con un desfase fijo de `10 ms`), cada tarea mantiene exactamente su periodo de `5.00 s` (`MO-30`) mientras el tiempo de ejecución de cualquier *tick* queda muy por debajo del límite de `10 ms`.

| *Tick* (`10 ms` c/u) | Periodo efectivo | Tarea ejecutada | Requisitos |
| :--- | :---: | :--- | :---: |
| **Todos (`0..499`)** | `10 ms` | Leer ADC ruido, clasificar (`0`: `[0,400]`, `1`: `[401,900]`, `2`: `>900`), actualizar `max_ruido`. Gestionar temporizadores internos (timeout parser UART y guardado diferido EEPROM). | `MO-10`, `MO-20`, `AP-10`, `ENC-30` |
| `99, 199, 299, 399, 499` | `1 s` | Empaquetar y encolar en `tx_buf` trama `0x00` (Nivel de ruido) con `max_ruido`; reiniciar `max_ruido = 0`. | `MO-20`, `PC-20`, `PC-30` |
| `490` | `5 s` | Leer ADC LM35, convertir a `°C` (entero sin decimales), encolar trama `0x06`. | `MO-30`, `MO-40`, `PC-50` |
| `491` | `5 s` | Leer ADC HIH4000, convertir a `%`, encolar trama `0x03`. | `MO-30`, `MO-40`, `PC-20` |
| `492` | `5 s` | Leer I2C VEML7700, convertir a `lx`, encolar trama `0x01`. | `MO-30`, `MO-40`, `PC-20` |
| `493` | `5 s` | Leer I2C iAQ-Core, comprobar estado (`OK` vs *warm-up* `ENC-20`), encolar trama `0x02`. | `ENC-20`, `MO-30`, `MO-40`, `PC-20` |

> **Nota sobre XC8**: Para evitar el sobrecoste de punteros a función sobre la pila compilada del PIC16F886, el despacho del planificador se implementa mediante comprobaciones directas / `switch` sobre el contador `tick`.

---

### 4.5. Recepción asíncrona UART y Máquina de Estados (FSM) del protocolo

Las tramas entre `SMA-COMP` y `SMA-LAMP` siguen el formato (`PC-10`):
`[Cabecera: 0xAA (1B)] [Longitud (1B)] [Comando (1B)] [Datos (n B)] [CRC: 0x0000 (2B)]`

Los bytes extraídos de `rx_buf` avanzan la FSM sin bloquear nunca el bucle principal:

```text
                     byte != 0xAA (descartar)
                    +-------+
                    v       |
              +------------------+
              | ESPERA_CABECERA  |<----------------------------------+
              +------------------+                                   |
                       | byte == 0xAA                                |
                       v                                             |
              +------------------+   longitud inválida / timeout     |
              |  ESPERA_LONGITUD |---------------------------------->|
              +------------------+                                   |
                       | longitud válida                             |
                       v                                             |
              +------------------+   comando desconocido / timeout   |
              |  ESPERA_COMANDO  |---------------------------------->|
              +------------------+                                   |
                       | cmd válido (0x04 o 0x05)                    |
                       v                                             |
              +------------------+   timeout                         |
              | RECIBIENDO_DATOS |---------------------------------->|
              +------------------+                                   |
                       | n bytes recibidos                           |
                       v                                             |
              +------------------+   timeout                         |
              |   ESPERA_CRC_1   |---------------------------------->|
              +------------------+                                   |
                       |                                             |
                       v                                             |
              +------------------+   CRC inválido / timeout          |
              |   ESPERA_CRC_2   |---------------------------------->|
              +------------------+                                   |
                       | CRC == 0x0000                               |
                       v                                             |
              +------------------+                                   |
              | EJECUTAR_COMANDO |-----------------------------------+
              +------------------+
```

Al entrar en **`EJECUTAR_COMANDO`**:
* **`0x04` (Ventilador, 1B)**: valida rango `0..100`, actualiza el *duty cycle* del PWM (`AC-29`) y programa guardado diferido en EEPROM.
* **`0x05` (LEDs, 4B: `R, G, B, Brillo`)**: valida brillo `0..31`, actualiza la tira SK9822 por SPI *bit-banging* (`AC-10`, `PC-40`) y programa guardado diferido en EEPROM.

---

### 4.6. Transmisión UART no bloqueante
A diferencia de RX, la transmisión **no requiere FSM de protocolo**:
1. La tarea periódica construye la trama en un array temporal y copia los bytes en el **buffer circular `tx_buf`**.
2. Activa la interrupción `TXIE = 1`.
3. La ISR de TX vacía `tx_buf` automáticamente a la velocidad del bus serie en segundo plano, dejando libre la CPU del bucle principal.

---

### 4.7. Persistencia diferida en EEPROM (`ENC-30`)
La escritura en EEPROM del PIC16F886 tarda ~`4–5 ms` por byte y tiene ciclos limitados de escritura:
* Cuando llega un comando `0x04` o `0x05`, **no se escribe inmediatamente** en EEPROM; solo se marca `eeprom_pendiente = true` y se carga un temporizador de *debounce* (p. ej. `2 s` = `200 ticks`).
* Si el usuario realiza ajustes continuos (p. ej. arrastrando un deslizador), el temporizador se reinicia en cada comando.
* Al vencer los `2 s` sin cambios, el planificador escribe en EEPROM únicamente los bytes modificados (pudiendo escribirse 1 byte por *tick* de `10 ms` si se desea eliminar cualquier bloqueo).

---

### 4.8. Robustez y casos anómalos
* **Desconexión o apagado de `SMA-COMP` (`AP-10`)**:
  * La transmisión UART no espera asentimiento (ACK), por lo que nunca bloquea el sistema.
  * Un **timeout en la FSM RX** (p. ej. `200 ms` sin recibir el siguiente byte de una trama a medias) devuelve la FSM a `ESPERA_CABECERA`.
  * Los actuadores conservan indefinidamente su última configuración válida.
* **Calentamiento (*warm-up*) del sensor CO2 (`ENC-20`)**:
  * En cada ciclo de `5 s`, el driver del iAQ-Core lee tanto el valor de CO2 como su byte de estado (`0x00` OK, `0x10` *warm-up*, `0x01` ocupado, `0x80` error). Mientras está en *warm-up*, el resto de sensores operan con normalidad y el sistema reporta el estado conforme al protocolo.
* **Protección del bus I2C**:
  * Las esperas de finalización de operación I2C incorporan un contador máximo (*timeout*) para evitar que un fallo físico de un sensor congele el bucle principal.

---

## 5. Esquema de implementación (pseudocódigo C / XC8)

```c
volatile uint8_t ticks_pendientes = 0;

void __interrupt() isr(void) {
    if (TMR_IF && TMR_IE) {
        TMR_IF = 0;
        recargar_timer_10ms();
        ticks_pendientes++;
    }
    if (RCIF && RCIE) {
        uart_isr_rx(); // Gestiona OERR y mete RCREG en rx_buf
    }
    if (TXIF && TXIE) {
        uart_isr_tx(); // Saca siguiente byte de tx_buf o apaga TXIE
    }
}

void main(void) {
    sistema_init();       // HAL + EEPROM (ENC-30) + Actuadores + Sensores (ENC-20)
    PEIE = 1;
    GIE  = 1;

    while (1) {
        // 1. Eventos asíncronos (alta reactividad)
        while (uart_rx_disponible()) {
            protocolo_procesar_byte(uart_rx_leer()); // FSM RX -> 0x04 / 0x05
        }

        // 2. Planificador cooperativo Time-Triggered (10 ms)
        if (ticks_pendientes > 0) {
            GIE = 0;
            ticks_pendientes--;
            GIE = 1;

            planificador_tick_10ms(); // Ruido 10ms, Envío ruido 1s,
                                      // Sensores escalonados 5s,
                                      // Timeout FSM UART, EEPROM diferida
        }
    }
}
```

---

## 6. Traza preliminar de bloques contra requisitos

| Bloque SW | Requisitos cubiertos |
| :--- | :--- |
| Gestor de arranque y EEPROM | `ENC-10`, `ENC-20`, `ENC-30` |
| Planificador *Time-Triggered* (`10 ms`) | `MO-20`, `MO-30`, `AP-10` |
| Driver/Servicio Ruido (ADC) | `MO-10`, `MO-20`, `PC-20`, `PC-30` |
| Driver/Servicio Temp + Humedad (ADC) | `MO-30`, `MO-40`, `PC-20`, `PC-50` |
| Driver/Servicio Luminosidad + CO2 (I2C) | `ENC-20`, `MO-30`, `MO-40`, `PC-20` |
| Driver/Servicio LEDs SK9822 (SPI *bit-banging*) | `ENC-30`, `AC-10`, `PC-20`, `PC-40` |
| Driver/Servicio Ventilador (PWM) | `ENC-30`, `AC-29`, `PC-20` |
| Protocolo UART (Buffers + FSM RX + Codec TX) | `AP-10`, `PC-10`, `PC-20`, `PC-30`, `PC-40`, `PC-50` |

---

## 7. Detalles a confirmar antes de la codificación

Los siguientes parámetros dependen del prototipo `SMA-COMP` o del diseño físico en `lampara-hw` y deben cerrarse en el diseño detallado:
1. **Parámetros UART**: velocidad en baudios (p. ej. `9600` o `115200 bps`), formato (`8N1`).
2. **Campo `Longitud mensaje` (`PC-10`)**: confirmar si contabiliza únicamente los `n` bytes de datos, `Comando + Datos`, o la trama completa.
3. **Representación de campos de 2 bytes (`0x01`, `0x02`, `0x03`)**: *endianness* (big-endian vs. little-endian) y factor de escala (en particular humedad relativa `0x03`).
4. **Codificación del estado *warm-up* del iAQ-Core (`ENC-20`)**: valor centinela acordado en trama `0x02` o supresión temporal del envío.
5. **Valores por defecto exactos (`ENC-30`)**: definición numérica de "luz blanca intermedia" (p. ej. `R=255, G=255, B=255, Brillo=15`) y número total de LEDs en la tira SK9822.
6. **Asignación final de pines del PIC16F886**: coherente con el esquemático en `lampara-hw` (especialmente qué pines llevan I2C hardware y cuáles SPI *bit-banging*).
