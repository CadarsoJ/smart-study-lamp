/*
 * File:   ruido.h
 * Clasificacion del nivel de ruido (MO-10). Las categorias RUIDO_BAJO,
 * RUIDO_INTERMEDIO y RUIDO_ALTO estan en protocolo.h (codificacion PC-30).
 * Decisiones DD-45, DD-46. Ver docs/adc-ruido.md.
 */

#ifndef RUIDO_H
#define	RUIDO_H

#define RUIDO_LIMITE_BAJO       400     // [0, 400]   -> bajo
#define RUIDO_LIMITE_INTERMEDIO 900     // [401, 900] -> intermedio; > 900 -> alto

unsigned char ruido_clasificar(unsigned int valor_adc);

#endif	/* RUIDO_H */
