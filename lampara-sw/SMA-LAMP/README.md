# Proyecto Final — Sistemas Empotrados

Proyecto final de Sistemas Empotrados basado en el microcontrolador PIC16F886, desarrollado para MPLAB X y XC8.

SMA-LAMP: firmware de la lámpara. Mide ruido, temperatura, humedad, luminosidad (VEML7700) y CO2 equivalente (iAQ-Core), controla un ventilador por PWM y una tira de LEDs SK9822, guarda la configuración en EEPROM y se comunica por UART con SMA-COMP.

## Herramientas

| Elemento | Versión / valor |
|---|---|
| Microcontrolador | PIC16F886, cristal de 20 MHz (HS) |
| IDE | MPLAB X IDE 6.35 |
| Compilador | XC8 3.10, optimización desactivada (`-O0`) |
| Pack | PIC16Fxxx_DFP 1.8.167 |
| Bibliotecas de la asignatura | `lib/i2c-v2.*`, `lib/spi-master-v1.*` (sin modificar) |

## Estado del proyecto (2026-11-27)

Fase de **validación en simulación cerrada con limitaciones**. Siguiente fase prevista: validación en hardware, todavía no iniciada.

| Nivel | Estado |
|---|---|
| Implementación | Todos los módulos diseñados están implementados. El protocolo es provisional: LONGITUD = 0x00 y CRC fijo; los comandos 0x01, 0x02 y 0x03 no se envían. ENC-20 solo existe como estado interno |
| Compilación | BUILD SUCCESSFUL. Programa: 2837 de 8192 palabras (34,6 %). RAM: 199 de 368 bytes (54,1 %). Se mantiene sin optimizar (DD-79) |
| Simulación | Ensayos VAL-01 a VAL-27 hechos sobre variantes de prueba del firmware, en su mayoría con datos inyectados. El firmware integrado **no se ha ejecutado** |
| Hardware | **Pendiente.** Ningún requisito está validado en la placa ni con SMA-COMP |

Riesgo principal abierto: R-I2C-01. `wait_MSSP()` no tiene *timeout*, así que una operación I2C que no termine bloquea el arranque o el bucle principal. Antes de cualquier prueba I2C hay que validar la adaptación de niveles y los *pull-ups* del CA (P-I2C-02).

## Documentación

| Documento | Contenido |
|---|---|
| `docs/analisis-requisitos.md` | Requisitos, cuestiones abiertas y estado de validación (§10) |
| `docs/decisiones-diseno.md` | Decisiones DD-01 a DD-79, pendientes y riesgos |
| `docs/validacion-simulacion.md` | Memoria de validación en simulación y matriz de trazabilidad |
| `docs/mapa-pines.md`, `docs/diseno-temporal.md`, `docs/protocolo-uart.md` | Pines, temporización y protocolo |
| `docs/adc-ruido.md`, `docs/sensores-analogicos.md`, `docs/i2c-sensores.md` | Sensores |
| `docs/ventilador-pwm.md`, `docs/leds-sk9822.md`, `docs/persistencia-eeprom.md` | Actuadores y persistencia |
| `evidencias/simulacion-2026-11-27/` | Artefactos de la compilación final, fuentes de antes de la limpieza cosmética y SHA-256 |

## Control de versiones

El proyecto todavía no está bajo control de versiones. La creación del repositorio Git está propuesta y pendiente de aprobación.
