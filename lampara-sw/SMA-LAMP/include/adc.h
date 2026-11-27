/*
 * File:   adc.h
 * ADC de 10 bits por sondeo. Referencias VDD / VSS, reloj Fosc/32.
 * AN0 = ruido (RA0), AN1 = humedad (RA1), AN2 = temperatura (RA2).
 * Decisiones DD-12 a DD-14, DD-20, DD-43, DD-44, DD-48. Ver docs/adc-ruido.md.
 */

#ifndef ADC_H
#define	ADC_H

#define ADC_CANAL_RUIDO         0   // AN0 / RA0
#define ADC_CANAL_HUMEDAD       1   // AN1 / RA1 (HIH-4000)
#define ADC_CANAL_TEMPERATURA   2   // AN2 / RA2 (LM35)

#define ADC_TACQ_US             20  // Tiempo de adquisicion (DD-44)

void init_adc(void);

// Lee el canal indicado (0..13) y devuelve el resultado de 10 bits (0..1023)
unsigned int adc_leer(unsigned char canal);

#endif	/* ADC_H */
