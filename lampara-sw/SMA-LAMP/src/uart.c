// EUSART asincrona: 9600 baudios, 8 bits, Fosc = 20 MHz
// Requisitos: PC-10 a PC-50. Decisiones: DD-23 a DD-25, DD-33, DD-38, DD-39.

#include <xc.h>
#include "uart.h"

// Buffer circular de recepcion. La ISR escribe en rx_cabeza y
// while(1) lee en rx_cola. Vacio: rx_cabeza == rx_cola.
volatile unsigned char rx_buffer[RX_TAM];
volatile unsigned char rx_cabeza;
volatile unsigned char rx_cola;      // volatile: lo lee la ISR

// Buffer circular de transmision. while(1) escribe en tx_cabeza y
// la ISR lee en tx_cola. Vacio: tx_cabeza == tx_cola.
volatile unsigned char tx_buffer[TX_TAM];
volatile unsigned char tx_cabeza;    // volatile: lo lee la ISR
volatile unsigned char tx_cola;

volatile unsigned char uart_err_rx_lleno;
volatile unsigned char uart_err_oerr;
unsigned char uart_err_tx_lleno;

void init_uart(void)
{
    rx_cabeza = 0;
    rx_cola = 0;
    tx_cabeza = 0;
    tx_cola = 0;
    uart_err_rx_lleno = 0;
    uart_err_oerr = 0;
    uart_err_tx_lleno = 0;

    // Baudios = Fosc / (64 * (SPBRG + 1)) = 9470 (error -1,36 %, Tabla 12-5)
    TXSTAbits.SYNC = 0;     // Asincrono
    TXSTAbits.BRGH = 0;
    BAUDCTLbits.BRG16 = 0;
    SPBRGH = 0;
    SPBRG = 32;

    TXSTAbits.TX9 = 0;      // 8 bits
    RCSTAbits.RX9 = 0;

    RCSTAbits.SPEN = 1;     // Habilita el puerto serie: RC6 = TX, RC7 = RX
    TXSTAbits.TXEN = 1;     // Habilita la transmision
    RCSTAbits.CREN = 1;     // Recepcion continua

    PIE1bits.RCIE = 1;      // Interrupcion de recepcion
    PIE1bits.TXIE = 0;      // TXIE solo se activa cuando hay datos que enviar
    return;                 // PEIE y GIE se activan en main()
}

void uart_isr_rx(void)
{
    unsigned char dato;
    unsigned char siguiente;

    dato = RCREG;           // Leer RCREG borra RCIF

    if(RCSTAbits.OERR)      // Overrun: se borra reiniciando CREN (12.1.2.5)
    {
        RCSTAbits.CREN = 0;
        RCSTAbits.CREN = 1;
        if(uart_err_oerr < 255)
            uart_err_oerr++;
    }

    siguiente = (rx_cabeza + 1) & RX_MASCARA;
    if(siguiente != rx_cola)
    {
        rx_buffer[rx_cabeza] = dato;
        rx_cabeza = siguiente;
    }
    else                    // Buffer lleno: se descarta el byte
    {
        if(uart_err_rx_lleno < 255)
            uart_err_rx_lleno++;
    }
    return;
}

void uart_isr_tx(void)
{
    if(tx_cola != tx_cabeza)
    {
        TXREG = tx_buffer[tx_cola];     // Escribir TXREG borra TXIF
        tx_cola = (tx_cola + 1) & TX_MASCARA;
    }

    if(tx_cola == tx_cabeza)    // Buffer vacio: no hay mas que enviar
        PIE1bits.TXIE = 0;
    return;
}

unsigned char uart_hay_dato(void)
{
    return(rx_cabeza != rx_cola);
}

unsigned char uart_leer_byte(void)
{
    unsigned char dato;

    dato = rx_buffer[rx_cola];
    rx_cola = (rx_cola + 1) & RX_MASCARA;
    return(dato);
}

unsigned char uart_tx_libre(void)
{
    return((TX_TAM - 1) - ((tx_cabeza - tx_cola) & TX_MASCARA));
}

void uart_enviar_byte(unsigned char dato)
{
    unsigned char siguiente;

    siguiente = (tx_cabeza + 1) & TX_MASCARA;
    if(siguiente == tx_cola)    // Buffer lleno: se descarta el byte
    {
        if(uart_err_tx_lleno < 255)
            uart_err_tx_lleno++;
        return;
    }

    tx_buffer[tx_cabeza] = dato;
    tx_cabeza = siguiente;
    PIE1bits.TXIE = 1;          // La ISR enviara el byte
    return;
}
