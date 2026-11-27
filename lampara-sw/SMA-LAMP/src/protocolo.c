// Protocolo de tramas SMA-LAMP <-> SMA-COMP
// Requisitos: PC-10 a PC-50. Decisiones: DD-26 a DD-34, DD-38, DD-39.

#include <xc.h>
#include "uart.h"
#include "protocolo.h"

// Estados de la maquina de recepcion
#define WAIT_HEADER     0
#define WAIT_LENGTH     1
#define WAIT_COMMAND    2
#define WAIT_DATA       3
#define WAIT_CRC1       4
#define WAIT_CRC2       5
#define PROCESS_FRAME   6

// Todo se usa desde while(1): no hace falta volatile
unsigned char estado_rx;
unsigned char rx_indice;
unsigned char rx_n_datos;

unsigned char trama_recibida;
unsigned char rx_longitud;
unsigned char rx_comando;
unsigned char rx_datos[MAX_DATOS];

unsigned char orden_ventilador;
unsigned char ventilador_pct;
unsigned char orden_leds;
unsigned char led_rojo, led_verde, led_azul, led_brillo;

void init_protocolo(void)
{
    estado_rx = WAIT_HEADER;
    trama_recibida = 0;
    orden_ventilador = 0;
    orden_leds = 0;
    return;
}

// Numero de bytes de datos de cada comando (PC-20). 0 = comando desconocido
// DD-30 provisional: se usa en lugar de LONGITUD mientras P-UART-01 siga abierta
unsigned char datos_comando(unsigned char comando)
{
    switch(comando)
    {
        case CMD_RUIDO:         return(1);
        case CMD_LUMINOSIDAD:   return(2);
        case CMD_CO2:           return(2);
        case CMD_HUMEDAD:       return(2);
        case CMD_VENTILADOR:    return(1);
        case CMD_LEDS:          return(4);
        case CMD_TEMPERATURA:   return(1);
        default:                return(0);
    }
}

// Llamar desde while(1) con cada byte sacado del buffer de la UART
void protocolo_recibir_byte(unsigned char dato)
{
    switch(estado_rx)
    {
        case WAIT_HEADER:
            if(dato == CABECERA)
                estado_rx = WAIT_LENGTH;
            break;

        case WAIT_LENGTH:
            rx_longitud = dato;     // DD-30 provisional: no se valida (P-UART-01)
            estado_rx = WAIT_COMMAND;
            break;

        case WAIT_COMMAND:
            rx_n_datos = datos_comando(dato);
            if(rx_n_datos == 0)
                estado_rx = WAIT_HEADER;
            else
            {
                rx_comando = dato;
                rx_indice = 0;
                estado_rx = WAIT_DATA;
            }
            break;

        case WAIT_DATA:
            rx_datos[rx_indice] = dato;     // Orden de llegada: P-UART-02 pendiente
            rx_indice++;
            if(rx_indice >= rx_n_datos)
                estado_rx = WAIT_CRC1;
            break;

        case WAIT_CRC1:
            if(dato == 0x00)
                estado_rx = WAIT_CRC2;
            else
                estado_rx = WAIT_HEADER;
            break;

        case WAIT_CRC2:
            if(dato == 0x00)
            {
                trama_recibida = 1;
                estado_rx = PROCESS_FRAME;
            }
            else
                estado_rx = WAIT_HEADER;
            break;

        case PROCESS_FRAME:
            // No deberia llegar aqui: la trama se procesa antes del siguiente byte
            break;

        default:
            estado_rx = WAIT_HEADER;
            break;
    }
    return;
}

// Valores fuera de rango (ventilador > 100, brillo > 31): sin decidir, no se validan
void protocolo_procesar_trama(void)
{
    switch(rx_comando)
    {
        case CMD_VENTILADOR:
            ventilador_pct = rx_datos[0];
            orden_ventilador = 1;
            break;

        case CMD_LEDS:
            led_rojo = rx_datos[0];
            led_verde = rx_datos[1];
            led_azul = rx_datos[2];
            led_brillo = rx_datos[3];
            orden_leds = 1;
            break;

        default:
            // Comandos SMA-LAMP -> SMA-COMP: ya consumidos, se descartan (DD-32)
            break;
    }

    trama_recibida = 0;
    estado_rx = WAIT_HEADER;
    return;
}

// Encola la trama en el buffer TX y regresa sin esperar (DD-38).
// Si no cabe entera, se descarta completa para no enviar tramas cortadas.
// DD-34 provisional: LONGITUD y orden de datos los da el llamador
void protocolo_enviar_trama(unsigned char longitud, unsigned char comando,
                            unsigned char *datos, unsigned char n)
{
    unsigned char i;

    if(uart_tx_libre() < (unsigned char)(n + 5))    // Cabecera, longitud, comando y CRC
    {
        if(uart_err_tx_lleno < 255)
            uart_err_tx_lleno++;
        return;
    }

    uart_enviar_byte(CABECERA);
    uart_enviar_byte(longitud);
    uart_enviar_byte(comando);
    for(i = 0; i < n; i++)
        uart_enviar_byte(datos[i]);
    uart_enviar_byte(0x00);     // CRC = 0x0000 en esta version
    uart_enviar_byte(0x00);
    return;
}
