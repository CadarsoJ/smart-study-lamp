/*
 * File:   protocolo.h
 * Protocolo de tramas SMA-LAMP <-> SMA-COMP.
 * Trama: [0xAA][LONGITUD][COMANDO][DATOS...][0x00][0x00]
 * Requisitos PC-10 a PC-50. Decisiones DD-26 a DD-34, DD-38. Ver docs/protocolo-uart.md.
 */

#ifndef PROTOCOLO_H
#define	PROTOCOLO_H

#define CABECERA        0xAA

// Comandos (PC-20)
#define CMD_RUIDO       0x00    // SMA-LAMP -> SMA-COMP, 1 byte
#define CMD_LUMINOSIDAD 0x01    // SMA-LAMP -> SMA-COMP, 2 bytes
#define CMD_CO2         0x02    // SMA-LAMP -> SMA-COMP, 2 bytes
#define CMD_HUMEDAD     0x03    // SMA-LAMP -> SMA-COMP, 2 bytes
#define CMD_VENTILADOR  0x04    // SMA-COMP -> SMA-LAMP, 1 byte
#define CMD_LEDS        0x05    // SMA-COMP -> SMA-LAMP, 4 bytes
#define CMD_TEMPERATURA 0x06    // SMA-LAMP -> SMA-COMP, 1 byte

// Codificacion del ruido (PC-30)
#define RUIDO_BAJO       0
#define RUIDO_INTERMEDIO 1
#define RUIDO_ALTO       2

#define MAX_DATOS       4       // Comando mas largo: CMD_LEDS

// P-UART-01 ABIERTA: no se conoce el valor de LONGITUD. Este marcador solo
// existe para poder encolar tramas; NO es una hipotesis sobre su significado
// y debe sustituirse cuando se resuelva P-UART-01 (DD-47)
#define LONGITUD_PENDIENTE  0x00

// Trama recibida (la escribe el parser desde while(1))
extern unsigned char trama_recibida;
extern unsigned char rx_longitud;   // Sin validar: P-UART-01 pendiente
extern unsigned char rx_comando;
extern unsigned char rx_datos[MAX_DATOS];

// Ordenes recibidas de SMA-COMP
extern unsigned char orden_ventilador;
extern unsigned char ventilador_pct;
extern unsigned char orden_leds;
extern unsigned char led_rojo, led_verde, led_azul, led_brillo;

void init_protocolo(void);

// Maquina de estados de recepcion (llamar desde while(1), nunca desde la ISR)
void protocolo_recibir_byte(unsigned char dato);

// Procesa la trama completa (llamar desde while(1) si trama_recibida)
void protocolo_procesar_trama(void);

// Encola una trama para enviarla por interrupcion (no bloquea).
// LONGITUD y el orden de los datos los da el llamador (P-UART-01 y P-UART-02 pendientes)
void protocolo_enviar_trama(unsigned char longitud, unsigned char comando,
                            unsigned char *datos, unsigned char n);

#endif	/* PROTOCOLO_H */
