// Temperatura con LM35 (10 mV/C) por AN2
// Requisitos: MO-30, MO-40, PC-50. Decisiones: DD-49, DD-50.

#include <xc.h>
#include "temperatura.h"

// T = VOUT / 10 mV, con VOUT = adc * VDD / 1024 y VDD = 5 V (hipotesis H-01)
// T = adc * 500 / 1024. Se suma 512 para redondear al entero mas cercano
unsigned char temperatura_convertir(unsigned int adc)
{
    unsigned long t;

    t = ((unsigned long)adc * 500 + 512) / 1024;

    if(t > 255)             // Fuera del rango de 1 byte (P-SEN-02)
        t = 255;
    return((unsigned char)t);
}
