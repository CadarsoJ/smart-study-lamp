/*
 * File:   veml7700.h
 * Sensor de luminosidad VEML7700 por I2C (direccion de 7 bits 0x10).
 * Configuracion: ALS gain x 1/4, ALS_IT = 100 ms -> 0,2304 lx/cuenta.
 * Decisiones DD-55, DD-56. Ver docs/i2c-sensores.md.
 */

#ifndef VEML7700_H
#define	VEML7700_H

#define VEML7700_ESCRITURA  0x20    // 0x10 << 1 | 0
#define VEML7700_LECTURA    0x21    // 0x10 << 1 | 1

#define VEML7700_CMD_CONF   0x00    // Command code #0: ALS_CONF_0
#define VEML7700_CMD_ALS    0x04    // Command code #4: ALS (16 bits)

// ALS_CONF_0: ALS_SM = 11 (x 1/4), ALS_IT = 0000 (100 ms), ALS_PERS = 00,
// ALS_INT_EN = 0, ALS_SD = 0 (encendido) -> 0x1800
#define VEML7700_CONF_LSB   0x00
#define VEML7700_CONF_MSB   0x18

// Estados distintos (DD-61):
// - disponible: el sensor respondio con ACK en la ultima operacion I2C
// - configurado: ALS_CONF = 0x1800 se escribio con todos los ACK en init_veml7700()
extern unsigned char veml7700_disponible;
extern unsigned char veml7700_configurado;

void init_veml7700(void);

// Lee el registro ALS y actualiza veml7700_disponible. Devuelve 1 y deja en
// *cuentas el valor bruto de 16 bits solo si la transaccion tuvo todos los
// ACK y el sensor esta configurado (cuentas interpretables con 0,2304 lx/cuenta).
// No reconfigura el sensor: ALS_CONF solo se escribe en init_veml7700()
unsigned char veml7700_leer(unsigned int *cuentas);

// Convierte cuentas a lux enteros: lux = cuentas * 0,2304 (redondeado)
unsigned int veml7700_lux(unsigned int cuentas);

#endif	/* VEML7700_H */
