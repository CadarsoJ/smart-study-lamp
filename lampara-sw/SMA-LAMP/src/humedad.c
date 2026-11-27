// Humedad relativa con HIH-4000 por AN1
// Requisitos: MO-30, MO-40. Decisiones: DD-51, DD-52.

#include <xc.h>
#include "humedad.h"

// Sensor ratiometrico: VOUT / VSUPPLY = adc / 1024 si el HIH-4000 se alimenta
// con el mismo VDD que la referencia del ADC (hipotesis H-02).
//   RH = (adc / 1024 - 0,16) / 0,0062
//   RH en decimas = (6250 * adc - 1024000) / 3968
// Compensacion de temperatura:
//   True RH = RH / (1,0546 - 0,00216 * T) = RH * 100000 / (105460 - 216 * T)
unsigned int humedad_convertir(unsigned int adc, unsigned char temperatura)
{
    unsigned long rh;

    if(adc <= 163)          // Por debajo de 0 % RH (0,16 * 1024 = 163,84)
        return(0);

    rh = ((unsigned long)adc * 6250 - 1024000) / 3968;
    rh = (rh * 100000) / (105460 - 216 * (unsigned long)temperatura);

    if(rh > 1000)           // Por encima de 100 % RH
        rh = 1000;
    return((unsigned int)rh);
}
