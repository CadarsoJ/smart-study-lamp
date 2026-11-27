// Persistencia de la configuracion de LEDs y ventilador en EEPROM
// Requisitos: ENC-30, AP-10. Decisiones: DD-74 a DD-78.

#include <xc.h>
#include "eeprom.h"
#include "leds.h"
#include "ventilador.h"
#include "persistencia.h"

unsigned char pers_rojo;
unsigned char pers_verde;
unsigned char pers_azul;
unsigned char pers_brillo;
unsigned char pers_ventilador;
unsigned char pers_restaurada;
unsigned char pers_wrerr;
unsigned char persistencia_retardo;

unsigned char pers_guardado_pendiente;   // Hay una configuracion nueva por guardar
unsigned char pers_etapa;                // 0 = reposo; 1..9 = guardado en curso
unsigned char pers_imagen[PERS_TAM];     // Bloque que se esta guardando

unsigned char pers_checksum(unsigned char *b)
{
    return(b[PERS_DIR_VERSION] ^ b[PERS_DIR_ROJO] ^ b[PERS_DIR_VERDE] ^
           b[PERS_DIR_AZUL] ^ b[PERS_DIR_BRILLO] ^ b[PERS_DIR_VENTILADOR]);
}

void persistencia_cargar(void)
{
    unsigned char i;

    pers_guardado_pendiente = 0;
    pers_etapa = 0;
    persistencia_retardo = 0;

    pers_wrerr = EECON1bits.WRERR;  // Solo diagnostico: no decide la validez
    EECON1bits.WRERR = 0;

    for(i = 0; i < PERS_TAM; i++)
        pers_imagen[i] = eeprom_leer(i);

    pers_restaurada = (pers_imagen[PERS_DIR_MAGIC] == PERS_MAGIC) &&
                      (pers_imagen[PERS_DIR_VERSION] == PERS_VERSION) &&
                      (pers_imagen[PERS_DIR_CHECK] == pers_checksum(pers_imagen)) &&
                      (pers_imagen[PERS_DIR_BRILLO] <= LEDS_MAX_BRILLO) &&
                      (pers_imagen[PERS_DIR_VENTILADOR] <= VENTILADOR_MAX_PCT);

    if(pers_restaurada)
    {
        pers_rojo = pers_imagen[PERS_DIR_ROJO];
        pers_verde = pers_imagen[PERS_DIR_VERDE];
        pers_azul = pers_imagen[PERS_DIR_AZUL];
        pers_brillo = pers_imagen[PERS_DIR_BRILLO];
        pers_ventilador = pers_imagen[PERS_DIR_VENTILADOR];
    }
    else                            // EEPROM borrada, incompleta o corrupta
    {
        pers_rojo = PERS_DEF_ROJO;
        pers_verde = PERS_DEF_VERDE;
        pers_azul = PERS_DEF_AZUL;
        pers_brillo = PERS_DEF_BRILLO;
        pers_ventilador = PERS_DEF_VENTILADOR;
    }
    return;
}

void persistencia_solicitar_guardado(void)
{
    pers_guardado_pendiente = 1;
    return;
}

// Etapas de un guardado (una escritura como maximo por etapa):
//   1: MAGIC = 0x00 (invalida el bloque)
//   2..8: direcciones 1..7 (VERSION, R, G, B, BRILLO, VENTILADOR, CHECK)
//   9: MAGIC = 0xA5 (valida el bloque)
// Cada byte solo se escribe si difiere de lo que ya hay en EEPROM
void persistencia_procesar(void)
{
    unsigned char i;
    unsigned char direccion;
    unsigned char dato;

    if(!eeprom_lista())             // Escritura en curso: se vuelve al while(1)
        return;

    if(pers_etapa == 0)
    {
        if(!pers_guardado_pendiente)
            return;
        pers_guardado_pendiente = 0;

        // Copia de la ultima configuracion aplicada
        pers_imagen[PERS_DIR_MAGIC] = PERS_MAGIC;
        pers_imagen[PERS_DIR_VERSION] = PERS_VERSION;
        pers_imagen[PERS_DIR_ROJO] = leds_rojo;
        pers_imagen[PERS_DIR_VERDE] = leds_verde;
        pers_imagen[PERS_DIR_AZUL] = leds_azul;
        pers_imagen[PERS_DIR_BRILLO] = leds_brillo;
        pers_imagen[PERS_DIR_VENTILADOR] = ventilador_porcentaje;
        pers_imagen[PERS_DIR_CHECK] = pers_checksum(pers_imagen);

        for(i = 0; i < PERS_TAM; i++)   // Si ya esta guardada, no se escribe nada
        {
            if(eeprom_leer(i) != pers_imagen[i])
            {
                pers_etapa = 1;
                return;
            }
        }
        return;
    }

    if(pers_etapa == 1)
    {
        direccion = PERS_DIR_MAGIC;
        dato = PERS_MAGIC_INVALIDO;
    }
    else if(pers_etapa <= 8)
    {
        direccion = pers_etapa - 1;
        dato = pers_imagen[direccion];
    }
    else
    {
        direccion = PERS_DIR_MAGIC;
        dato = PERS_MAGIC;
    }

    if(eeprom_leer(direccion) != dato)  // Evita escrituras innecesarias
        eeprom_iniciar_escritura(direccion, dato);

    pers_etapa++;
    if(pers_etapa > 9)                   // Guardado terminado
        pers_etapa = 0;
    return;
}
