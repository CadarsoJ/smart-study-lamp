/*
 * File:   i2c_bus.h
 * Inicializacion del MSSP como maestro I2C a 100 kHz (RC3 = SCL, RC4 = SDA).
 * Las transacciones usan la libreria de la asignatura lib/i2c-v2.*.
 * Decisiones DD-08, DD-54. Ver docs/i2c-sensores.md.
 */

#ifndef I2C_BUS_H
#define	I2C_BUS_H

// SSPADD = Fosc / (4 * Fscl) - 1 = 20000000 / (4 * 100000) - 1 = 49
#define I2C_SSPADD_100KHZ   49

#define I2C_ACK     1       // Para i2c_read(): el maestro responde ACK
#define I2C_NACK    0       // Para i2c_read(): el maestro responde NACK (ultimo byte)

void init_i2c(void);

#endif	/* I2C_BUS_H */
