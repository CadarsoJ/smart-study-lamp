/*
 * File:   eeprom.h
 * Acceso de bajo nivel a la EEPROM de datos del PIC16F886 (256 bytes).
 * Escritura no bloqueante: se inicia y se consulta con eeprom_lista().
 * Decisiones DD-72, DD-73. Ver docs/persistencia-eeprom.md.
 */

#ifndef EEPROM_H
#define	EEPROM_H

// Lee un byte. Llamar solo con eeprom_lista() = 1
unsigned char eeprom_leer(unsigned char direccion);

// 1 si no hay ninguna escritura en curso (WR = 0)
unsigned char eeprom_lista(void);

// Inicia la escritura de un byte y regresa sin esperar (5-6 ms en hardware).
// Devuelve 1 si se inicio y 0 si habia otra escritura en curso
unsigned char eeprom_iniciar_escritura(unsigned char direccion, unsigned char dato);

#endif	/* EEPROM_H */
