/*
 * File:   temperatura.h
 * Temperatura con LM35 en AN2 (RA2): VOUT = 10 mV/C * T (datasheet LM35, Ec. 1).
 * Decisiones DD-49, DD-50. Ver docs/sensores-analogicos.md.
 */

#ifndef TEMPERATURA_H
#define	TEMPERATURA_H

// Convierte la lectura del ADC (0..1023) a grados Celsius enteros,
// redondeando al entero mas cercano. Satura en 255 (P-SEN-02)
unsigned char temperatura_convertir(unsigned int adc);

#endif	/* TEMPERATURA_H */
