// SMA-LAMP: aplicacion principal (PIC16F886, Fosc = 20 MHz)
// UART, protocolo, base de tiempos, ADC, ruido, temperatura, humedad,
// I2C (VEML7700 e iAQ-Core), PWM del ventilador, LEDs SK9822 y persistencia.
// Decisiones: DD-35, DD-37, DD-41, DD-42, DD-46, DD-47, DD-53, DD-59, DD-65,
// DD-66, DD-71, DD-76, DD-77, DD-78. Ver docs/diseno-temporal.md.

#pragma config FOSC = HS
#pragma config WDTE = OFF
#pragma config PWRTE = ON
#pragma config MCLRE = ON
#pragma config CP = OFF
#pragma config CPD = OFF
#pragma config BOREN = OFF
#pragma config IESO = OFF
#pragma config FCMEN = OFF
#pragma config LVP = OFF

#pragma config BOR4V = BOR21V
#pragma config WRT = OFF

#define _XTAL_FREQ 20000000

#include <xc.h>
#include "uart.h"
#include "protocolo.h"
#include "timer.h"
#include "adc.h"
#include "ruido.h"
#include "temperatura.h"
#include "humedad.h"
#include "i2c_bus.h"
#include "veml7700.h"
#include "iaq_core.h"
#include "ventilador.h"
#include "leds.h"
#include "persistencia.h"

// Ventana de ruido de 1 s (MO-20)
unsigned char ruido_maximo;     // Categoria maxima de la ventana actual

// Ultimas medidas de 5 s (MO-30)
unsigned char temperatura;      // C enteros (PC-50)
unsigned int humedad;           // Decimas de % RH (0..1000)
unsigned int luminosidad;       // lx enteros (ultimo valor valido)
// CO2: iaq_co2 (ppm) e iaq_estado, en iaq_core.c

// ISR unica: solo flags, contadores y captura/envio de bytes (DD-37)
    void __interrupt() isr(void)
{
    if(PIR1bits.TMR1IF)
        timer1_isr();

    if(PIR1bits.RCIF)
        uart_isr_rx();

    if(PIE1bits.TXIE && PIR1bits.TXIF)
        uart_isr_tx();
}

void main(void)
{
    unsigned int valor_adc;
    unsigned int cuentas_als;
    unsigned char categoria;

    // Reloj del sistema fijado por FOSC = HS (cristal de 20 MHz).
    // No se escribe OSTS: es un bit de estado de solo lectura (DD-42)
    OSCCONbits.SCS = 0;

    init_uart();            // Cada init_...() limpia sus flags y contadores
    init_protocolo();
    init_timer1();
    init_adc();

    // Ultima configuracion (EEPROM valida) o primera puesta en marcha (ENC-30)
    persistencia_cargar();

    // Actuadores en su estado decidido antes de cualquier operacion I2C
    // que pueda bloquear en wait_MSSP() (DD-66, DD-71, DD-76)
    init_ventilador();      // PWM a 25 kHz en estado seguro (0 %)
    init_leds();            // Solo pines: todavia no envia color
    ventilador_set_porcentaje(pers_ventilador);
    leds_set(pers_rojo, pers_verde, pers_azul, pers_brillo);    // Unico envio

    ruido_maximo = RUIDO_BAJO;
    temperatura = 0;
    humedad = 0;
    luminosidad = 0;

    init_i2c();
    init_veml7700();        // Unica escritura de configuracion del VEML7700
    init_iaq_core();        // Sin transaccion: solo inicializa el estado
    
    INTCONbits.PEIE = 1;    // Todo preparado: se habilitan las interrupciones
    INTCONbits.GIE = 1;

    while(1)
    {
        while(uart_hay_dato())
        {
            protocolo_recibir_byte(uart_leer_byte());

            if(trama_recibida)
                protocolo_procesar_trama();
        }

        // Orden de ventilador recibida (0x04): el parser interpreta y aqui
        // se aplica (AC-29, DD-65)
        if(orden_ventilador)
        {
            orden_ventilador = 0;
            ventilador_set_porcentaje(ventilador_pct);
            persistencia_retardo = PERS_RETARDO_10MS;   // Guardar tras 1 s sin ordenes (DD-78)
        }

        // Orden de LEDs recibida (0x05): el parser interpreta y aqui se
        // aplica (AC-10, PC-40, DD-71)
        if(orden_leds)
        {
            orden_leds = 0;
            leds_set(led_rojo, led_verde, led_azul, led_brillo);
            persistencia_retardo = PERS_RETARDO_10MS;   // Guardar tras 1 s sin ordenes (DD-78)
        }

        // Guardado en EEPROM: como maximo una etapa por vuelta, sin esperar
        // a que termine la escritura (DD-77)
        persistencia_procesar();

        // Muestreo de ruido cada 10 ms (MO-10, MO-20)
        if(flag_10ms)
        {
            flag_10ms = 0;

                valor_adc = adc_leer(ADC_CANAL_RUIDO);
            categoria = ruido_clasificar(valor_adc);

            if(categoria > ruido_maximo)
                ruido_maximo = categoria;

            // Retardo de guardado en EEPROM: 100 x 10 ms sin ordenes (DD-78)
            if(persistencia_retardo > 0)
            {
                persistencia_retardo--;
                if(persistencia_retardo == 0)
                    persistencia_solicitar_guardado();
            }
        }

        // Cierre de la ventana de 1 s: se aplaza si queda una muestra de
        // 10 ms pendiente, para que la del final del segundo entre en la
        // ventana que se cierra (DD-46)
        if(flag_1s && !flag_10ms)
        {
            flag_1s = 0;

            categoria = ruido_maximo;
            ruido_maximo = RUIDO_BAJO;
            protocolo_enviar_trama(LONGITUD_PENDIENTE, CMD_RUIDO, &categoria, 1);
        }

        // Medidas de 5 s (MO-30, MO-40)
        if(flag_5s)
        {
            flag_5s = 0;

            valor_adc = adc_leer(ADC_CANAL_TEMPERATURA);
            temperatura = temperatura_convertir(valor_adc);

            valor_adc = adc_leer(ADC_CANAL_HUMEDAD);
            humedad = humedad_convertir(valor_adc, temperatura);

            // Solo si responde y esta configurado (DD-61); si no, se
            // conserva el ultimo valor valido
            if(veml7700_leer(&cuentas_als))
                luminosidad = veml7700_lux(cuentas_als);

            iaq_core_leer();        // Actualiza iaq_co2 solo con status OK

            protocolo_enviar_trama(LONGITUD_PENDIENTE, CMD_TEMPERATURA, &temperatura, 1);

            // Humedad (0x03), luminosidad (0x01) y CO2 (0x02), 2 bytes cada
            // uno: no se envian hasta resolver el orden de bytes del
            // protocolo (P-UART-02) y, para la humedad, su codificacion (P-UART-05)
        }
    }
}
