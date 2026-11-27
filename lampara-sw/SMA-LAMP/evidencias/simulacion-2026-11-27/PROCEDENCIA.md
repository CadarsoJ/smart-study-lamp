# Evidencias: cierre de la fase de simulación (SMA-AUDIT-001-R1)

> Carpeta creada el 2026-11-27 durante la revisión SMA-AUDIT-001-R1.
> Los hashes SHA-256 sirven como referencia **desde esta fecha**. No prueban la integridad de nada anterior a ella, porque el proyecto no tenía control de versiones.
> Memoria asociada: `docs/validacion-simulacion.md` (VAL-27 y §15).

## 1. `build-final/`: artefactos de la compilación final (VAL-27)

Son copias de `dist/default/production/` hechas con `cp -p`, que conserva la fecha original. Los originales siguen en su sitio, sin cambios.

| Archivo | Origen | Fecha original | Bytes | SHA-256 |
|---|---|---|---:|---|
| `ProyectoFinal.production.hex` | `dist/default/production/` | 2026-11-27 10:26:03 | 16 010 | `7ce1979935e2b192ea85e5adfe06260db304e0740adbdfc3f8885575b4981731` |
| `ProyectoFinal.production.map` | `dist/default/production/` | 2026-11-27 10:26:03 | 49 214 | `c0b0601e9dc3d5aa1c6e63353024f33365c6bc68f490520cce14f9a23c1ae725` |
| `ProyectoFinal.production.mum` | `dist/default/production/` | 2026-11-27 10:26:03 | 398 | `ad172427e2a6deb80efad8a1d672dfff0662dea7760b5e8f8c4f8bf76adf556f` |

Compilación: MPLAB X IDE 6.35, XC8 3.10, `Clean and Build`, configuración `default`, `-O0` (`nbproject/configurations.xml`). Resumen de memoria (`.mum`): programa 2837 de 8192 palabras (34,6 %) y RAM 199 de 368 bytes (54,1 %).

Esta compilación se hizo **antes** de la limpieza cosmética de la §2: corresponde a los fuentes de `pre-limpieza-cosmetica/`.

## 2. `pre-limpieza-cosmetica/`: fuentes antes de la limpieza autorizada

Son copias de `src/` hechas con `cp -p` antes de aplicar las correcciones cosméticas autorizadas en SMA-AUDIT-001-R1 §1.

| Archivo | Fecha original | SHA-256 antes de la limpieza | SHA-256 después (`src/`) |
|---|---|---|---|
| `main.c` | 2026-11-27 10:21:21 | `5bc00da385e571c8d089f52e3956cc2f8251e20aff1e3ca64a06f14332ef77e8` | `499a75e01f5695987fecc03963678d12d6e179f73c82c54be6b016fba2877586` |
| `iaq_core.c` | 2026-11-27 10:15:03 | `3073f19d91e2eac3d4b497a27637b6302b840921ee374a4ffb4926377f6bbd0d` | `33b6b6e3641750e98f62f3eaa89b946eeceb671762b70ad61203098fada04210` |
| `ruido.c` | 2026-11-18 01:05:56 | `daef5f3687feec5f792d810e4d479b83681436ba0c8ea7d24b6bf8b08401d1a3` | `143fd35dfc0588d1722c2125831f51d95fc02ba98973c30c53c60c3c340bd7c8` |

Verificación de que los cambios son solo cosméticos: se eliminaron los comentarios `//...` y todos los espacios, tabuladores y saltos de línea de ambas versiones, y el SHA-256 del resultado coincide en los tres archivos. `diff -w` solo muestra la línea de comentario eliminada en `iaq_core.c`.

## 3. Estímulos UART del simulador (no se han movido)

Se quedan en su ubicación original, porque MPLAB X podría referenciarlos con rutas absolutas.

| Archivo | Contenido | SHA-256 | Ensayos relacionados |
|---|---|---|---|
| `uart_ventilador.txt` (raíz) | `AA 00 04 32 00 00` | `c97ea3fb0b34a46d672c246b4e62e0a64bb1bee79df3cc222107b6ae0abde5a6` | VAL-09 (nombrado en la memoria). Su orden del 50 % es la configuración que usan VAL-11 y VAL-14 a VAL-17 |
| `uart_leds.txt` (raíz) | `AA 00 05 12 34 56 1F 00 00` | `6dcd9d4a95fcd3e006f17cab6af5bff4cd175a2061da525d31a2e0bb74a15f84` | VAL-10. La memoria no nombra el archivo; la relación se **deduce por el contenido**, que coincide byte a byte con la entrada de VAL-10. También VAL-12 y VAL-14 a VAL-17 |
| `test/uart_rx_ventilador_50.txt` | `wait 100 ms`, `AA 00 04 32 00 00` | `c700873331977312ce7766906008a38e5bda5f3e611b317877784a0c0dcea1db` | Ninguno documentado. Es de antes (16/11); misma trama que VAL-09 |
| `test/uart_rx_ventilador_25.txt` | `wait 100 ms`, `AA 00 04 19 00 00` | `a1709d39958f68554e2419217a9c599dc5c089f88728178c123c8ec3a8e7eb31` | Ninguno documentado (orden del 25 %) |
| `test/uart_rx_leds.txt` | `wait 100 ms`, `AA 00 05 12 34 56 0F 00 00` | `06ac84794cbfdb4fe1d2f115b00433e81eed654da1491dcae1198a1a47fe66f1` | Ninguno documentado. Brillo `0F`, distinto del `1F` de VAL-10 |

En `nbproject/` no se ha encontrado ninguna referencia a estos archivos. No consta que se guardara el *stimulus workbook* de MPLAB X.

## 4. Bibliotecas de la asignatura (referencia)

| Archivo | Fecha | SHA-256 |
|---|---|---|
| `lib/i2c-v2.c` | 2026-11-03 18:26 | `ece0e38954848218974f3941ec06ebfc9188ae6b649804552adff341dfc9491b` |
| `lib/i2c-v2.h` | 2026-11-03 18:26 | `d2f4cafe0e3240e5d3d97be7e02c4ae066e6faf8c81fa6fa6bb2d4296b555cdc` |
| `lib/spi-master-v1.c` | 2026-11-03 18:26 | `79f4d1ff74245c3a502c7a2029dbd514a0e895e84320a17c058bab4faccbf5c9` |
| `lib/spi-master-v1.h` | 2026-11-03 18:26 | `9128084aeca8dcbf0d1ef9636b715947f57f7a602e564bbf6bc853594907abcf` |

Estos hashes no son una comparación con la distribución original del profesorado, que no está disponible en el proyecto.

## 5. Evidencias que no están disponibles

- Las capturas de MPLAB X (Variables, SFR, Stopwatch, Logic Analyzer, EE Data Memory) no están en el proyecto.
- El ensayo LED-07, que cita VAL-12, no tiene registro en el proyecto.
- No se ha conservado el registro completo de la consola de compilación (warnings).
