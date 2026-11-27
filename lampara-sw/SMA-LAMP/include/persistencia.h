/*
 * File:   persistencia.h
 * Ultima configuracion de LEDs y ventilador en EEPROM (ENC-30).
 * Mapa: 0 MAGIC, 1 VERSION, 2 R, 3 G, 4 B, 5 BRILLO, 6 VENTILADOR, 7 CHECK.
 * Decisiones DD-74 a DD-78. Ver docs/persistencia-eeprom.md.
 */

#ifndef PERSISTENCIA_H
#define	PERSISTENCIA_H

#define PERS_DIR_MAGIC      0
#define PERS_DIR_VERSION    1
#define PERS_DIR_ROJO       2
#define PERS_DIR_VERDE      3
#define PERS_DIR_AZUL       4
#define PERS_DIR_BRILLO     5
#define PERS_DIR_VENTILADOR 6
#define PERS_DIR_CHECK      7
#define PERS_TAM            8

#define PERS_MAGIC          0xA5
#define PERS_MAGIC_INVALIDO 0x00
#define PERS_VERSION        0x01

// Primera puesta en marcha (ENC-30: "opcion intermedia de luz blanca y
// ventilador apagado"). Brillo 16/31: decision de diseno (DD-70)
#define PERS_DEF_ROJO       255
#define PERS_DEF_VERDE      255
#define PERS_DEF_AZUL       255
#define PERS_DEF_BRILLO     16
#define PERS_DEF_VENTILADOR 0

// Configuracion decidida al arrancar (restaurada o por defecto)
extern unsigned char pers_rojo;
extern unsigned char pers_verde;
extern unsigned char pers_azul;
extern unsigned char pers_brillo;
extern unsigned char pers_ventilador;
extern unsigned char pers_restaurada;   // 1 si vino de EEPROM valida
extern unsigned char pers_wrerr;        // WRERR al arrancar (solo diagnostico)

// Retardo de guardado (DD-78): cada orden aplicada lo pone a
// PERS_RETARDO_10MS; se descuenta con flag_10ms y al llegar a 0 se pide
// el guardado (unos 1 s sin ordenes nuevas)
#define PERS_RETARDO_10MS   100
extern unsigned char persistencia_retardo;

// Lee y valida la EEPROM y deja en pers_* la configuracion de arranque
void persistencia_cargar(void);

// Pide guardar la configuracion aplicada actualmente (no escribe nada)
void persistencia_solicitar_guardado(void);

// Llamar en cada vuelta del while(1): avanza como maximo una etapa
// cuando la EEPROM esta libre. No bloquea
void persistencia_procesar(void);

#endif	/* PERSISTENCIA_H */
