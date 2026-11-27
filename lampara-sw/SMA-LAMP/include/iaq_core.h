/*
 * File:   iaq_core.h
 * Sensor de calidad de aire iAQ-Core por I2C (direccion de 7 bits 0x5A).
 * Solo lectura (0xB5): nunca se direcciona con el bit de escritura.
 * Se leen 3 bytes: prediccion de CO2 (byte0 = MSB, byte1 = LSB) y status.
 * Decisiones DD-57, DD-58. Ver docs/i2c-sensores.md.
 */

#ifndef IAQ_CORE_H
#define	IAQ_CORE_H

#define IAQ_LECTURA         0xB5    // 0x5A << 1 | 1

// Byte de status del iAQ-Core (datasheet, Interface Protocol)
#define IAQ_STATUS_OK       0x00
#define IAQ_STATUS_BUSY     0x01
#define IAQ_STATUS_RUNIN    0x10
#define IAQ_STATUS_ERROR    0x80

// Estado interno del sensor (ENC-20, P-UART-03)
#define IAQ_SIN_LEER        0   // Todavia no se ha leido
#define IAQ_DISPONIBLE      1   // Status OK: iaq_co2 actualizado
#define IAQ_CALENTANDO      2   // Status RUNIN: en calentamiento, no listo
#define IAQ_OCUPADO         3   // Status BUSY: lectura no valida
#define IAQ_ERROR           4   // Status ERROR o codigo no documentado
#define IAQ_NO_RESPONDE     5   // Sin ACK a la direccion

extern unsigned char iaq_estado;
extern unsigned char iaq_status;    // Ultimo byte de status recibido
extern unsigned int iaq_co2;        // Ultimo CO2 valido en ppm (solo con status OK)
extern unsigned char iaq_co2_valido;// 1 cuando iaq_co2 contiene al menos una lectura OK

void init_iaq_core(void);

// Lee los 3 primeros bytes y actualiza iaq_estado, iaq_status e iaq_co2
void iaq_core_leer(void);

#endif	/* IAQ_CORE_H */
