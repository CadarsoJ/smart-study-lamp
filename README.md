# Smart Study Lamp

Sistema empotrado para una **lámpara de mesa para el estudio (LMDE)** que monitoriza el ambiente de trabajo y permite ajustar la iluminación y un ventilador. El microcontrolador es un **PIC16F886** y el usuario controla todo desde una aplicación en el PC.

> Proyecto de la asignatura de Sistemas Empotrados (ETSISI, UPM). Basado en el enunciado y los requisitos *LMDE-MA v-0.4*.

## Qué hace

**Monitorización**

| Variable | Sensor | Periodo | Unidad |
|---|---|---|---|
| Nivel de ruido | Señal analógica del circuito de acondicionamiento | 10 ms (se informa la categoría máxima cada 1 s) | Bajo / Intermedio / Alto |
| CO2 | iAQ-Core (I2C) | 5 s | ppm |
| Humedad relativa | HIH4000 (analógico) | 5 s | % |
| Temperatura | LM35 (analógico) | 5 s | °C |
| Luminosidad | VEML7700 (I2C) | 5 s | lx |

**Actuación**

- **Tira de LEDs SK9822** (SPI): color RGB (0–255 por canal) y brillo (0–31).
- **Ventilador DC** (PWM): velocidad del 0 % al 100 %.
- Al arrancar se restaura la **última configuración** guardada en EEPROM. En el primer encendido: luz blanca a brillo intermedio y ventilador apagado.
- Si se apaga el PC, la lámpara sigue funcionando con la última configuración.

## Arquitectura del sistema

El prototipo tiene tres componentes:

| Componente | Descripción | Estado |
|---|---|---|
| Estructura mecánica (EM) | Soportes para alojar el resto de componentes | Proporcionado |
| Circuito de acondicionamiento (CA) | Acondicionamiento de señal de sensores y actuadores | Proporcionado |
| Sistema de monitorización y actuación (SMA) | Placa con el PIC16F886 y su software | **En desarrollo** |

El SMA se divide en:

- **SMA-LAMP**: hardware y firmware en la lámpara (PIC16F886). Lee sensores, envía tramas al PC y ejecuta comandos sobre LEDs y ventilador.
- **SMA-COMP**: aplicación en el PC con la interfaz de usuario. Se conecta por UART mediante el conversor USB **FTDI TTL-232R-RPi**.

### Decisiones de diseño del firmware

Detalladas en [`lampara-sw/arquitectura-sw.md`](lampara-sw/arquitectura-sw.md):

- **Arquitectura por capas**: HAL/drivers → servicios y protocolo → aplicación.
- **Planificador cooperativo time-triggered** con tick de 10 ms y tareas lentas escalonadas para no superar el presupuesto de cada tick.
- **Interrupciones mínimas** (timer y UART) con buffers circulares, y una **máquina de estados** para el parser del protocolo.
- No se usa RTOS: la pila hardware de 8 niveles y los 368 B de RAM lo hacen inviable.
- Un único módulo MSSP: **I2C por hardware** (100 kHz) y **SPI por software** (bit-banging) para los LEDs.

## Protocolo de comunicación (SMA-COMP ↔ SMA-LAMP)

Formato de trama:

| Cabecera | Longitud | Comando | Datos | CRC |
|:---:|:---:|:---:|:---:|:---:|
| `0xAA` | 1 B | 1 B | n B | `0x0000` (2 B) |

| Comando | Descripción | Datos |
|:---:|---|:---:|
| `0x00` | Nivel de ruido (0 bajo, 1 intermedio, 2 alto) | 1 B |
| `0x01` | Luminosidad | 2 B |
| `0x02` | Concentración de CO2 | 2 B |
| `0x03` | Humedad relativa | 2 B |
| `0x04` | Velocidad del ventilador (%) | 1 B |
| `0x05` | LEDs (R, G, B, brillo) | 4 B |
| `0x06` | Temperatura (°C, sin decimales) | 1 B |

## Hardware

- Microcontrolador **PIC16F886**.
- Placa de máximo **6 × 6 cm**, con cuatro taladros de sujeción de 4 mm cerca de las esquinas.
- Diseño en **KiCad**, en [`lampara-hw/`](lampara-hw/).
- Programación con **PICkit 3** (hoja técnica incluida).

## Estructura del repositorio

```
smart-study-lamp/
├── enunciado/              # Enunciado y requisitos (v-0.4)
├── lampara-especificacion/ # Plan de trabajo, cronograma y presupuesto
├── lampara-design/         # Diseño SysML/UML (Eclipse + Papyrus)
├── lampara-hw/             # Proyecto KiCad (esquemático y PCB)
├── lampara-sw/             # Arquitectura software y plan de pruebas
├── hojas-tecnicas/         # Datasheets de sensores, LEDs, regulador, FTDI y PICkit
└── entregas/               # Material de las entregas
```

## Pruebas

El plan de pruebas está en [`lampara-sw/plan-pruebas.md`](lampara-sw/plan-pruebas.md). Sigue una estrategia ascendente en cuatro fases:

0. **Bring-up eléctrico** de la PCB.
1. **Pruebas unitarias de periféricos** (Timer, UART, PWM, SPI, ADC, I2C, EEPROM).
2. **Integración software** (protocolo, actuadores, presupuesto temporal < 10 ms).
3. **Aceptación** con el circuito CA y la aplicación SMA-COMP.

Los tests se compilan desde MPLAB X con configuraciones propias (`Test_UART`, `Test_ADC`, etc.) que activan una macro de preprocesador en `main.c`, de modo que se prueban los mismos drivers que irán en producción.

## Herramientas

- [KiCad](https://www.kicad.org/): diseño de esquemático y PCB.
- [MPLAB X IDE](https://www.microchip.com/mplab/mplab-x-ide): programación y simulación.
- [XC8](https://www.microchip.com/mplab/compilers): compilador de C para PIC de gama media.
- Eclipse + Papyrus: diagramas SysML/UML.

## Estado del proyecto

- [x] Especificación, plan de trabajo y presupuesto
- [x] Arquitectura software y plan de pruebas
- [x] Diseño lógico y físico del hardware (KiCad)
- [ ] Firmware del SMA-LAMP
- [ ] Construcción y verificación de la placa
- [ ] Pruebas y entrega final

## Autores

- [Nombre 1](https://github.com/CadarsoJ)
- [Nombre 2](https://github.com/usuario2)

## Licencia

Por definir. Ver [LICENSE](LICENSE) cuando se añada.
