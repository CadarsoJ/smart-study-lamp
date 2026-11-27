/*
 * File:   uart.h
 * EUSART asincrona a 9600 baudios (Fosc = 20 MHz), TX en RC6 y RX en RC7.
 * Recepcion y transmision por interrupcion con buffers circulares fijos.
 * Decisiones DD-23 a DD-25, DD-33, DD-38 y DD-39 (docs/decisiones-diseno.md).
 */

#ifndef UART_H
#define	UART_H

#define RX_TAM      16              // Tamano del buffer de recepcion (potencia de 2)
#define RX_MASCARA  (RX_TAM - 1)
#define TX_TAM      64              // Tamano del buffer de transmision (potencia de 2)
#define TX_MASCARA  (TX_TAM - 1)

// Diagnostico interno (solo depuracion). Contadores saturados en 255
extern volatile unsigned char uart_err_rx_lleno;   // Bytes RX perdidos por buffer lleno
extern volatile unsigned char uart_err_oerr;       // Overruns de la EUSART (OERR)
extern unsigned char uart_err_tx_lleno;            // Envios descartados por buffer TX lleno

void init_uart(void);

// Llamar desde la ISR
void uart_isr_rx(void);             // Con RCIF = 1: guarda el byte recibido
void uart_isr_tx(void);             // Con TXIE = 1 y TXIF = 1: envia un byte

// Llamar desde while(1)
unsigned char uart_hay_dato(void);  // 1 si hay bytes recibidos
unsigned char uart_leer_byte(void); // Saca un byte recibido
unsigned char uart_tx_libre(void);  // Bytes libres en el buffer TX
void uart_enviar_byte(unsigned char dato);  // Encola un byte y regresa

#endif	/* UART_H */
