// Tira de LEDs SK9822 por SPI software (spi-master-v1)
// Requisitos: AC-10, PC-40, ENC-30. Decisiones: DD-67 a DD-71, DD-76.

#include <xc.h>
#include "spi-master-v1.h"
#include "leds.h"

unsigned char leds_rojo;
unsigned char leds_verde;
unsigned char leds_azul;
unsigned char leds_brillo;

void init_leds(void)
{
    TRISCbits.TRISC5 = 0;   // spi_clk: salida
    TRISCbits.TRISC0 = 0;   // spi_dat_out: salida
    TRISAbits.TRISA5 = 1;   // spi_dat_in: entrada (AN4 digital, ANSEL en init_adc)
    spi_clk = 0;            // Reloj en reposo a nivel bajo
    spi_dat_out = 0;
    return;
}

// Trama (DD-68, verificada con la figura "Series data structure", pag. 4
// del datasheet SK9822):
//   inicio: 32 bits a 0
//   por LED: 111 + brillo (5 bits), azul, verde, rojo (MSB primero)
//   fin: 32 bits a 1
void leds_set(unsigned char rojo, unsigned char verde,
              unsigned char azul, unsigned char brillo)
{
    unsigned char i;

    if(brillo > LEDS_MAX_BRILLO)    // Proteccion local (P-UART-04 sigue abierta)
        brillo = LEDS_MAX_BRILLO;

    for(i = 0; i < 4; i++)          // Start frame
        spi_write_read(0x00);

    for(i = 0; i < LEDS_NUM; i++)   // LED frame, igual para todos los LEDs
    {
        spi_write_read((char)(0xE0 | brillo));
        spi_write_read((char)azul);
        spi_write_read((char)verde);
        spi_write_read((char)rojo);
    }

    for(i = 0; i < 4; i++)          // End frame: 32 bits a 1
        spi_write_read((char)0xFF);

    leds_rojo = rojo;
    leds_verde = verde;
    leds_azul = azul;
    leds_brillo = brillo;
    return;
}
