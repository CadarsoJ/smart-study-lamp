// Sensor de calidad de aire iAQ-Core (prediccion de CO2 equivalente)
// Requisitos: MO-30, MO-40, ENC-20. Decisiones: DD-57, DD-58.

#include <xc.h>
#include "i2c-v2.h"
#include "i2c_bus.h"
#include "iaq_core.h"

unsigned char iaq_estado;
unsigned char iaq_status;
unsigned int iaq_co2;
unsigned char iaq_co2_valido;

// No hay transaccion de inicializacion: el iAQ-Core no se configura y no
// debe direccionarse con el bit de escritura
void init_iaq_core(void)
{
    iaq_estado = IAQ_SIN_LEER;
    iaq_status = 0;
    iaq_co2 = 0;
    iaq_co2_valido = 0;
    return;
}

// Lectura: S, 0xB5, byte0 (ACK), byte1 (ACK), byte2 (NACK), P
// El iAQ-Core puede alargar SCL (clock stretching); el MSSP espera solo
void iaq_core_leer(void)
{
    unsigned char byte0;
    unsigned char byte1;
    
    i2c_start();
    if(!i2c_write(IAQ_LECTURA))
    {
        i2c_stop();
        iaq_estado = IAQ_NO_RESPONDE;
        return;
    }
    byte0 = i2c_read(I2C_ACK);          // CO2, MSB (el iAQ-Core envia MSB primero)
    byte1 = i2c_read(I2C_ACK);          // CO2, LSB
    iaq_status = i2c_read(I2C_NACK);    // Status, ultimo byte pedido
    i2c_stop();
    
    // iaq_status se introducira desde el depurador
    switch(iaq_status)
    {
        case IAQ_STATUS_OK:
            iaq_co2 = ((unsigned int)byte0 << 8) | byte1;
            iaq_co2_valido = 1; 
            iaq_estado = IAQ_DISPONIBLE;
            break;

        case IAQ_STATUS_RUNIN:          // Calentamiento: CO2 no se actualiza
            iaq_estado = IAQ_CALENTANDO;
            break;

        case IAQ_STATUS_BUSY:           // Datos de 16 bits no fiables: no se actualiza
            iaq_estado = IAQ_OCUPADO;
            break;

        default:                        // 0x80 ERROR u otro codigo no documentado
            iaq_estado = IAQ_ERROR;
            break;
    }
    return;
}
