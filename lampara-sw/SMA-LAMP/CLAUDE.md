# Normas de desarrollo — Proyecto Final Sistemas Empotrados (PIC16F886)

Estas normas son permanentes y deben respetarse en todo el desarrollo del proyecto.

## Plataforma y herramientas

- Microcontrolador objetivo: **PIC16F886**.
- El código debe ser compatible con **MPLAB X** y el compilador **XC8**.
- Lenguaje: **C**, usando `#include <xc.h>`.

## Dependencias prohibidas

- No usar Arduino.
- No usar HALs ni frameworks externos.
- No usar dependencias de Node.js en el firmware.

## Estilo de programación

- Estilo sencillo, directo y similar al de las prácticas universitarias:
  - Funciones de inicialización con el formato `init_...()`.
  - Acceso directo a los registros del PIC.
  - ISR corta y sencilla.
  - Flags globales cuando proceda.
  - Bucle principal `while(1)` legible.
- No crear arquitecturas complejas ni abstracciones innecesarias.

## Requisitos

- No inventar requisitos. Implementar solo lo que se pida explícitamente.

## Documentación y fuentes

- La documentación del proyecto (`docs/enunciado-v-0-4.pdf`, `docs/requisitos-v-0-4.pdf`) y las hojas técnicas (`docs/datasheets/`) son la fuente principal para requisitos y comportamiento hardware.
- No inventar valores de registros, protocolos, tiempos, direcciones o conversiones si pueden obtenerse de la documentación.

## Librerías de la asignatura

- Las librerías `lib/i2c-v2.*` y `lib/spi-master-v1.*` han sido proporcionadas por la asignatura y deben reutilizarse.
- No modificar estas librerías salvo que se solicite explícitamente.

## Trazabilidad

- Antes de implementar un módulo nuevo, identificar qué requisito o requisitos satisface.
- Mantener trazabilidad entre requisitos, diseño e implementación.

## Fase actual: cierre de la validación en simulación y preparación de la validación en hardware

Estado a 2026-11-27: firmware implementado y compilado; ensayos de simulación VAL-01 a VAL-27 documentados en `docs/validacion-simulacion.md`. El firmware integrado no se ha ejecutado y no se ha validado nada en hardware.

- Claude puede crear o modificar código C solo cuando el desarrollador principal lo pida expresamente para el bloque actual.
- No adelantarse a implementar módulos que todavía no estén diseñados o aprobados. No se autoriza ninguna fase nueva de desarrollo sin aprobación expresa.
- No modificar las librerías de `lib/`.
- No modificar los parámetros de compilación ni hacer optimizaciones de memoria o de compilador (DD-79: RAM de 199/368 bytes, `-O0`).
- No resolver unilateralmente las especificaciones pendientes (P-UART-01 a P-UART-05) ni implementar mecanismos de recuperación para R-I2C-01 sin aprobación.
- No dar por validado en ejecución el firmware integrado ni cerrar requisitos pendientes de validación física. Distinguir siempre entre implementación, compilación, simulación y hardware.
- No eliminar, mover ni sobrescribir evidencias experimentales (`evidencias/`, estímulos UART de la raíz y de `test/`, artefactos de `dist/`).
- Mantener actualizada la documentación de `docs/` (análisis, decisiones, protocolo, diseño temporal, mapa de pines y memoria de validación) con cada bloque.

Principios que se mantienen en esta fase:

- Estilo de las prácticas de la asignatura.
- XC8 y PIC16F886.
- Acceso directo a registros.
- Funciones de inicialización sencillas `init_xxx()`.
- ISR cortas: solo flags, contadores y captura de datos.
- Trabajo principal en el `while(1)`.
- Sin HAL, sin frameworks, sin memoria dinámica y sin abstracciones innecesarias.

## Estructura del proyecto

```
ProyectoFinal/
├── docs/
│   ├── adc-ruido.md
│   ├── analisis-requisitos.md
│   ├── decisiones-diseno.md
│   ├── diseno-temporal.md
│   ├── i2c-sensores.md
│   ├── leds-sk9822.md
│   ├── mapa-pines.md
│   ├── persistencia-eeprom.md
│   ├── protocolo-uart.md
│   ├── sensores-analogicos.md
│   ├── validacion-simulacion.md
│   ├── ventilador-pwm.md
│   ├── enunciado-v-0-4.pdf
│   ├── requisitos-v-0-4.pdf
│   └── datasheets/
├── evidencias/
│   └── simulacion-2026-11-27/   (HEX/.map/.mum finales, fuentes pre-limpieza, PROCEDENCIA.md)
├── include/
│   ├── adc.h
│   ├── eeprom.h
│   ├── humedad.h
│   ├── i2c_bus.h
│   ├── iaq_core.h
│   ├── leds.h
│   ├── persistencia.h
│   ├── protocolo.h
│   ├── ruido.h
│   ├── temperatura.h
│   ├── timer.h
│   ├── uart.h
│   ├── veml7700.h
│   └── ventilador.h
├── lib/
│   ├── i2c-v2.c
│   ├── i2c-v2.h
│   ├── spi-master-v1.c
│   └── spi-master-v1.h
└── src/
    ├── adc.c
    ├── eeprom.c
    ├── humedad.c
    ├── i2c_bus.c
    ├── iaq_core.c
    ├── leds.c
    ├── main.c
    ├── persistencia.c
    ├── protocolo.c
    ├── ruido.c
    ├── temperatura.c
    ├── timer.c
    ├── uart.c
    ├── veml7700.c
    └── ventilador.c
```

Otros archivos del proyecto: `test/uart_rx_*.txt` y `uart_leds.txt` / `uart_ventilador.txt` en la raíz (estímulos UART del simulador; no moverlos, MPLAB X puede referenciarlos), `nbproject/` y `Makefile` (proyecto MPLAB X), y `build/`, `dist/` y `debug/` (generados por la compilación).
