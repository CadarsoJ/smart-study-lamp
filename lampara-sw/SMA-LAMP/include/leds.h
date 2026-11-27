/*
 * File:   leds.h
 * Tira de LEDs SK9822 por SPI software (lib/spi-master-v1.*):
 * reloj RC5 (spi_clk), datos RC0 (spi_dat_out), RA5 (spi_dat_in, sin uso).
 * Decisiones DD-09, DD-17, DD-67 a DD-71, DD-76. Ver docs/leds-sk9822.md.
 */

#ifndef LEDS_H
#define	LEDS_H

#define LEDS_NUM            1       // LEDs en la tira (P-LED-01: cantidad sin confirmar)
#define LEDS_MAX_BRILLO     31      // 5 bits (AC-10)

// Ultimos valores aplicados (para la persistencia de ENC-30)
extern unsigned char leds_rojo;
extern unsigned char leds_verde;
extern unsigned char leds_azul;
extern unsigned char leds_brillo;

// Configura RC5, RC0 y RA5. No envia color: main() llama despues una sola
// vez a leds_set() con la configuracion de persistencia (DD-76)
void init_leds(void);

// Envia el color a todos los LEDs. Brillo > 31 se limita a 31 como
// proteccion local (no resuelve P-UART-04)
void leds_set(unsigned char rojo, unsigned char verde,
              unsigned char azul, unsigned char brillo);

#endif	/* LEDS_H */
