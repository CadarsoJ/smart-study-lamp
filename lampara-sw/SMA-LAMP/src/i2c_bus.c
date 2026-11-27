// MSSP en modo I2C maestro a 100 kHz
// Requisitos: interfaz 2.3 (I2C maestro, 100 kHz). Decisiones: DD-08, DD-54.

#include <xc.h>
#include "i2c_bus.h"

void init_i2c(void)
{
    TRISCbits.TRISC3 = 1;   // SCL: entrada, el MSSP lo controla en drenador abierto
    TRISCbits.TRISC4 = 1;   // SDA: entrada, el MSSP lo controla en drenador abierto

    SSPADD = I2C_SSPADD_100KHZ;     // Fscl = Fosc / (4 * (SSPADD + 1)) = 100 kHz

    SSPSTATbits.SMP = 1;    // Slew rate desactivado (modo estandar de 100 kHz)
    SSPSTATbits.CKE = 0;    // Valor de reset

    SSPCON2 = 0x00;         // Sin Start, Stop, ni recepcion pendientes
    SSPCON = 0x28;          // SSPEN = 1, SSPM<3:0> = 1000: I2C maestro

    PIE1bits.SSPIE = 0;     // Sin interrupcion: i2c-v2 consulta SSPIF por sondeo
    PIR1bits.SSPIF = 0;
    return;
}
