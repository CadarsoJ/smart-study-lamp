// Base de tiempos con Timer1: interrupcion cada 10 ms
// Requisitos: MO-20, MO-30. Decisiones: DD-36, DD-40.

#include <xc.h>
#include "timer.h"

volatile unsigned char flag_10ms;
volatile unsigned char flag_1s;
volatile unsigned char flag_5s;

unsigned char cont_10ms;    // Solo los usa la ISR
unsigned char cont_1s;

void init_timer1(void)
{
    flag_10ms = 0;
    flag_1s = 0;
    flag_5s = 0;
    cont_10ms = 0;
    cont_1s = 0;

    T1CONbits.TMR1CS = 0;   // Reloj interno Fosc/4
    T1CONbits.T1CKPS1 = 0;  // Prescaler 1:1
    T1CONbits.T1CKPS0 = 0;
    T1CONbits.T1OSCEN = 0;  // Oscilador de Timer1 no usado (DD-22)
    T1CONbits.TMR1GE = 0;   // Sin gate

    TMR1H = TMR1H_RECARGA;  // 50000 cuentas de 0,2 us = 10 ms
    TMR1L = TMR1L_RECARGA;

    PIR1bits.TMR1IF = 0;
    PIE1bits.TMR1IE = 1;    // PEIE y GIE se activan en main()
    T1CONbits.TMR1ON = 1;
    return;
}

void timer1_isr(void)
{
    TMR1H = TMR1H_RECARGA;  // Sin compensar la latencia (DD-40)
    TMR1L = TMR1L_RECARGA;
    PIR1bits.TMR1IF = 0;

    flag_10ms = 1;
    cont_10ms++;
    if(cont_10ms >= 100)
    {
        cont_10ms = 0;
        flag_1s = 1;
        cont_1s++;
        if(cont_1s >= 5)
        {
            cont_1s = 0;
            flag_5s = 1;
        }
    }
    return;
}
