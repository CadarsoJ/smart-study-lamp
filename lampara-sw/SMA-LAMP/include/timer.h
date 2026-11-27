/*
 * File:   timer.h
 * Base de tiempos de 10 ms con Timer1 (Fosc = 20 MHz, prescaler 1:1).
 * Decisiones DD-36 y DD-40. Ver docs/diseno-temporal.md.
 */

#ifndef TIMER_H
#define	TIMER_H

#define TMR1H_RECARGA   0x3C    // 65536 - 50000 = 15536 = 0x3CB0
#define TMR1L_RECARGA   0xB0

// Flags temporales: las activa la ISR y las borra while(1)
extern volatile unsigned char flag_10ms;
extern volatile unsigned char flag_1s;
extern volatile unsigned char flag_5s;

void init_timer1(void);

// Llamar desde la ISR cuando TMR1IF = 1
void timer1_isr(void);

#endif	/* TIMER_H */
