// EEPROM de datos: lectura y escritura no bloqueante (capitulo 10 del datasheet)
// Requisitos: ENC-30. Decisiones: DD-72, DD-73.

#include <xc.h>
#include "eeprom.h"

// Ejemplo 10-1: EEADR, EEPGD = 0, RD = 1; el dato esta en EEDAT en el
// ciclo siguiente
unsigned char eeprom_leer(unsigned char direccion)
{
    EEADR = direccion;
    EECON1bits.EEPGD = 0;   // Memoria de datos
    EECON1bits.RD = 1;
    return(EEDAT);
}

unsigned char eeprom_lista(void)
{
    return(!EECON1bits.WR);
}

// Ejemplo 10-2. GIE solo se desactiva durante la secuencia 55h/AAh/WR;
// el ciclo fisico de escritura continua en hardware con GIE restaurado
unsigned char eeprom_iniciar_escritura(unsigned char direccion, unsigned char dato)
{
    unsigned char gie_previo;

    if(EECON1bits.WR)       // Ya hay una escritura en curso
        return(0);

    EEADR = direccion;
    EEDAT = dato;
    EECON1bits.EEPGD = 0;   // Memoria de datos
    EECON1bits.WREN = 1;    // Permite la escritura

    gie_previo = INTCONbits.GIE;
    INTCONbits.GIE = 0;
    while(INTCONbits.GIE)   // Comprobacion del ejemplo 10-2 (AN576)
        INTCONbits.GIE = 0;

    EECON2 = 0x55;          // Secuencia obligatoria
    EECON2 = 0xAA;
    EECON1bits.WR = 1;      // Inicia la escritura

    if(gie_previo)
        INTCONbits.GIE = 1;

    EECON1bits.WREN = 0;    // No afecta a la escritura ya iniciada
    return(1);
}
