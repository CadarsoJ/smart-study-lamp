/*
 * File:   humedad.h
 * Humedad relativa con HIH-4000 en AN1 (RA1).
 * VOUT = VSUPPLY * (0,0062 * RH + 0,16) y True RH = RH / (1,0546 - 0,00216 * T)
 * (datasheet HIH-4000). Decisiones DD-51, DD-52. Ver docs/sensores-analogicos.md.
 */

#ifndef HUMEDAD_H
#define	HUMEDAD_H

// Convierte la lectura del ADC (0..1023) a humedad relativa en DECIMAS
// de % (0..1000), compensada con la temperatura en C.
// Fuera de 0..100 % satura (P-SEN-03)
unsigned int humedad_convertir(unsigned int adc, unsigned char temperatura);

#endif	/* HUMEDAD_H */
