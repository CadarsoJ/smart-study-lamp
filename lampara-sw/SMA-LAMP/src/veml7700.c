// Sensor de luminosidad VEML7700
// Requisitos: MO-30, MO-40, ENC-20. Decisiones: DD-55, DD-56, DD-61.

#include <xc.h>
#include "i2c-v2.h"
#include "i2c_bus.h"
#include "veml7700.h"

unsigned char veml7700_disponible;
unsigned char veml7700_configurado;

// Escritura de ALS_CONF_0: S, 0x20, 0x00, LSB, MSB, P (datasheet, Fig. 7)
void init_veml7700(void)
{
    unsigned char ack;

    veml7700_configurado = 0;
    veml7700_disponible = 0;

    i2c_start();
    ack = i2c_write(VEML7700_ESCRITURA);
    if(ack)
        ack = i2c_write(VEML7700_CMD_CONF);
    if(ack)
        ack = i2c_write(VEML7700_CONF_LSB);
    if(ack)
        ack = i2c_write(VEML7700_CONF_MSB);
    i2c_stop();

    // Solo con todos los ACK se garantiza gain x 1/4 e IT = 100 ms
    veml7700_configurado = ack;
    veml7700_disponible = ack;
    return;
}

// Lectura del registro ALS: S, 0x20, 0x04, Sr, 0x21, LSB (ACK), MSB (NACK), P
unsigned char veml7700_leer(unsigned int *cuentas)
{
    unsigned char ack;
    unsigned char lsb;
    unsigned char msb;

    i2c_start();
    ack = i2c_write(VEML7700_ESCRITURA);
    if(ack)
        ack = i2c_write(VEML7700_CMD_ALS);
    if(ack)
    {
        i2c_rstart();
        ack = i2c_write(VEML7700_LECTURA);
    }
    if(ack)
    {
        lsb = i2c_read(I2C_ACK);    // El VEML7700 envia primero el LSB
        msb = i2c_read(I2C_NACK);
    }
    i2c_stop();

    // Sin ACK: lectura abandonada; se reintenta una lectura normal en el
    // siguiente ciclo de 5 s, sin reescribir ALS_CONF (DD-55)
    veml7700_disponible = ack;
    if(!ack)
        return(0);

    // Responde, pero sin configuracion confirmada las cuentas no se
    // interpretan como lux (DD-61)
    if(!veml7700_configurado)
        return(0);

    *cuentas = ((unsigned int)msb << 8) | lsb;
    return(1);
}

// Gain x 1/4 e IT = 100 ms: 0,2304 lx/cuenta (nota de aplicacion, tabla de
// resolucion). lux = (cuentas * 2304 + 5000) / 10000, redondeado
unsigned int veml7700_lux(unsigned int cuentas)
{
    return((unsigned int)(((unsigned long)cuentas * 2304 + 5000) / 10000));
}
