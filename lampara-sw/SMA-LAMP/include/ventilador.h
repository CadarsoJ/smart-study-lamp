/*
 * File:   ventilador.h
 * PWM del ventilador con CCP1 (RC2/P1A, salida simple) y Timer2.
 * PR2 = 199, prescaler 1:1 -> 25 kHz, 800 niveles de duty.
 * Decisiones DD-15, DD-62 a DD-65. Ver docs/ventilador-pwm.md.
 */

#ifndef VENTILADOR_H
#define	VENTILADOR_H

#define VENTILADOR_PR2      199     // F_PWM = Fosc / (4 * (PR2 + 1)) = 25 kHz
#define VENTILADOR_MAX_PCT  100

extern unsigned char ventilador_porcentaje; // Porcentaje aplicado actualmente

// Configura CCP1 en PWM y Timer2, y arranca con el ventilador a 0 %
void init_ventilador(void);

// Aplica un porcentaje 0..100. Valores > 100 se limitan a 100 como
// proteccion local (no resuelve P-UART-04)
void ventilador_set_porcentaje(unsigned char porcentaje);

#endif	/* VENTILADOR_H */
