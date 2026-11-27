// ADC de 10 bits por sondeo (sin interrupcion)
// Requisitos: MO-10, MO-20, MO-30. Decisiones: DD-20, DD-43, DD-44, DD-48.

#define _XTAL_FREQ 20000000     // Necesario para __delay_us()

#include <xc.h>
#include "adc.h"

void init_adc(void)
{
    // Modulos que comparten pines con AN0..AN2: desactivados de forma
    // explicita, sin depender del estado tras Reset (DD-48)
    CM1CON0bits.C1ON = 0;   // Comparador C1
    CM2CON0bits.C2ON = 0;   // Comparador C2
    VRCONbits.VREN = 0;     // Referencia CVREF desactivada
    VRCONbits.VROE = 0;     // CVREF no sale por RA2

    // Pines: RA0, RA1 y RA2 como entradas analogicas
    TRISAbits.TRISA0 = 1;
    TRISAbits.TRISA1 = 1;
    TRISAbits.TRISA2 = 1;
    ANSEL = 0x07;           // AN0, AN1, AN2 analogicos; AN3 y AN4 (RA5) digitales
    ANSELH = 0x00;          // AN8..AN13 (RB0..RB5) digitales

    // ADCON1: justificado a la derecha, VREF+ = VDD, VREF- = VSS
    ADCON1bits.ADFM = 1;
    ADCON1bits.VCFG1 = 0;
    ADCON1bits.VCFG0 = 0;

    // ADCON0: Fosc/32 (TAD = 1,6 us a 20 MHz), canal AN0, ADC encendido
    ADCON0bits.ADCS1 = 1;
    ADCON0bits.ADCS0 = 0;
    ADCON0bits.CHS3 = 0;
    ADCON0bits.CHS2 = 0;
    ADCON0bits.CHS1 = 0;
    ADCON0bits.CHS0 = 0;
    ADCON0bits.ADON = 1;
    return;
}

unsigned int adc_leer(unsigned char canal)
{
    ADCON0 = (unsigned char)((ADCON0 & 0xC3) | ((canal & 0x0F) << 2));  // Selecciona CHS<3:0>

    __delay_us(ADC_TACQ_US);        // Tiempo de adquisicion

    ADCON0bits.GO_nDONE = 1;        // Inicia la conversion
    while(ADCON0bits.GO_nDONE);     // Espera el fin (11 TAD = 17,6 us)

    return(((unsigned int)ADRESH << 8) | ADRESL);
}
