#ifndef PION_H
#define PION_H

#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdbool.h>
#include <ctype.h>


void buscar_en_archivo_indiscriminado(const char* ruta, const char* aguja);
void buscar_en_archivo(const char* ruta, const char* aguja);
void recorrer_directorio(const char* ruta_dir, const char* aguja, bool ignorar_mayusculas, bool incluir_ocultos);
void buscar_en_stdin(const char* aguja);

#endif
