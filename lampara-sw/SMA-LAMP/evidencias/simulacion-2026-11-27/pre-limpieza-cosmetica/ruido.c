// Clasificacion del nivel de ruido
// Requisitos: MO-10, PC-30. Decisiones: DD-45.

#include <xc.h>
#include "protocolo.h"
#include "ruido.h"

unsigned char ruido_clasificar(unsigned int valor_adc)
{
        if(valor_adc <= RUIDO_LIMITE_BAJO)
        return(RUIDO_BAJO);
    else if(valor_adc <= RUIDO_LIMITE_INTERMEDIO)
        return(RUIDO_INTERMEDIO);
    else
        return(RUIDO_ALTO);
}
