// PWM del ventilador: CCP1 en RC2 con Timer2 (sin interrupcion)
// Requisitos: AC-29, ENC-30, PC-20 (0x04). Decisiones: DD-15, DD-62 a DD-65.

#include <xc.h>
#include "ventilador.h"

unsigned char ventilador_porcentaje;

// Procedimiento de 11.5.7 del datasheet, igual que en la practica de PWM
void init_ventilador(void)
{
    TRISCbits.TRISC2 = 1;       // 1. RC2 como entrada mientras se configura

    PR2 = VENTILADOR_PR2;       // 2. Periodo: (199 + 1) * 4 * Tosc * 1 = 40 us

    CCP1CON = 0x0C;             // 3. P1M = 00 (salida simple, P1A), DC1B = 00,
                                //    CCP1M = 1100 (PWM, P1A activa a nivel alto)
    PSTRCONbits.STRA = 1;       //    P1A recibe la PWM (valor de reset)

    CCPR1L = 0;                 // 4. Duty inicial 0 %: estado seguro; main() aplica
                                //    despues el valor de persistencia (DD-76)
    ventilador_porcentaje = 0;

    PIE1bits.TMR2IE = 0;        // 5. Timer2 sin interrupcion
    PIR1bits.TMR2IF = 0;
    T2CON = 0x04;               //    TOUTPS = 0000, TMR2ON = 1, T2CKPS = 00 (1:1)

    while(!PIR1bits.TMR2IF);    // 6. Espera a que empiece un periodo nuevo
    TRISCbits.TRISC2 = 0;       //    RC2 como salida PWM
    return;
}

// Duty de 10 bits = porcentaje * 800 / 100 = porcentaje * 8 (0..800).
// 800 = 4 * (PR2 + 1) es el periodo completo: salida siempre alta (100 %)
void ventilador_set_porcentaje(unsigned char porcentaje)
{
    unsigned int duty;

    if(porcentaje > VENTILADOR_MAX_PCT)     // Proteccion local (P-UART-04 sigue abierta)
        porcentaje = VENTILADOR_MAX_PCT;

    duty = (unsigned int)porcentaje * 8;

    CCPR1L = (unsigned char)(duty >> 2);    // 8 bits altos
    CCP1CONbits.DC1B = duty & 0x03;         // 2 bits bajos
    ventilador_porcentaje = porcentaje;
    return;
}
