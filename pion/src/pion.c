#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
#include <fcntl.h>
#include <stdbool.h>

#include "pion.h"


void buscar_en_archivo_indiscriminado(const char* ruta, const char* aguja)
{
    int fd = open(ruta, O_RDONLY);
    if (fd < 0)
    {
        return;
    }

    char buffer[65536];
    char resto[64] = {0};
    ssize_t n;
    int num_linea = 1;
    size_t len_aguja = strlen(aguja);

    while ((n = read(fd, buffer, sizeof(buffer) - 1)) > 0)
    {
        size_t len_resto = strlen(resto);
        if (len_resto > 0 && n + len_resto < sizeof(buffer))
        {
            memmove(buffer + len_resto, buffer, n);
            memcpy(buffer, resto, len_resto);
            n += len_resto;
        }
        buffer[n] = '\0';

        char *pos = strcasestr(buffer, aguja);
        if (pos != NULL)
        {
            int lineas_hasta_pos = 0;
            for (char *p = buffer; p < pos; p++)
            {
                if (*p == '\n')
                {
                    lineas_hasta_pos++;
                }
            }
            char *inicio = pos;
            while (inicio > buffer && *(inicio - 1) != '\n')
            {
                inicio--;
            }
            char *fin = pos;
            while (*fin != '\0' && *fin != '\n')
            {
                fin++;
            }
            printf("%s\nlinea: %d \n%.*s\n", ruta, num_linea + lineas_hasta_pos,
                   (int) (fin - inicio), inicio);
        }

        // Contar líneas solo si hay algún '\n' en el bloque
        if (memchr(buffer, '\n', n) != NULL)
        {
            for (ssize_t i = 0; i < n; i++)
            {
                if (buffer[i] == '\n')
                {
                    num_linea++;
                }
            }
        }

        size_t max_resto = sizeof(resto) - 1;
        size_t copiar = (n < (ssize_t) (len_aguja - 1)) ? (size_t) n : (len_aguja - 1);
        if (copiar > max_resto)
        {
            copiar = max_resto;
        }
        memcpy(resto, buffer + n - copiar, copiar);
        resto[copiar] = '\0';
    }

    close(fd);
}

void buscar_en_archivo(const char* ruta, const char* aguja)
{
    int fd = open(ruta, O_RDONLY);
    if (fd < 0)
    {
        return;
    }

    char buffer[65536];
    char resto[64] = {0};
    ssize_t n;
    int num_linea = 1;
    size_t len_aguja = strlen(aguja);

    while ((n = read(fd, buffer, sizeof(buffer) - 1)) > 0)
    {
        size_t len_resto = strlen(resto);
        if (len_resto > 0 && n + len_resto < sizeof(buffer))
        {
            memmove(buffer + len_resto, buffer, n);
            memcpy(buffer, resto, len_resto);
            n += len_resto;
        }
        buffer[n] = '\0';

        char *pos = strstr(buffer, aguja);
        if (pos != NULL)
        {
            int lineas_hasta_pos = 0;
            for (char *p = buffer; p < pos; p++)
            {
                if (*p == '\n')
                {
                    lineas_hasta_pos++;
                }
            }
            char *inicio = pos;
            while (inicio > buffer && *(inicio - 1) != '\n')
            {
                inicio--;
            }
            char *fin = pos;
            while (*fin != '\0' && *fin != '\n')
            {
                fin++;
            }
            printf("%s\nlinea: %d \n%.*s\n", ruta, num_linea + lineas_hasta_pos,
                   (int) (fin - inicio), inicio);
        }

        if (memchr(buffer, '\n', n) != NULL)
        {
            for (ssize_t i = 0; i < n; i++)
            {
                if (buffer[i] == '\n')
                {
                    num_linea++;
                }
            }
        }

        size_t max_resto = sizeof(resto) - 1;
        size_t copiar = (n < (ssize_t) (len_aguja - 1)) ? (size_t) n : (len_aguja - 1);
        if (copiar > max_resto)
        {
            copiar = max_resto;
        }
        memcpy(resto, buffer + n - copiar, copiar);
        resto[copiar] = '\0';
    }

    close(fd);
}

void recorrer_directorio(const char* ruta_dir,
                         const char* aguja,
                         bool ignorar_mayusculas,
                         bool incluir_ocultos)
{
    DIR* dir = opendir(ruta_dir);
    if (dir == NULL)
    {
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        if (!incluir_ocultos && entry->d_name[0] == '.')
        {
            continue;
        }

        char ruta_completa[1024];
        snprintf(ruta_completa, sizeof(ruta_completa), "%s/%s", ruta_dir, entry->d_name);

        struct stat info;
        if (stat(ruta_completa, &info) == 0)
        {
            if (S_ISDIR(info.st_mode))
            {
                recorrer_directorio(ruta_completa, aguja, ignorar_mayusculas, incluir_ocultos);
            }
            else if (S_ISREG(info.st_mode))
            {
                if (ignorar_mayusculas)
                {
                    buscar_en_archivo_indiscriminado(ruta_completa, aguja);
                }
                else
                {
                    buscar_en_archivo(ruta_completa, aguja);
                }
            }
        }
    }

    closedir(dir);
}

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        printf("Uso: pion [directorio] [palabra]\n");
        printf("     pion -i [directorio] [palabra] (insensible a mayusculas)\n");
        printf("     pion -A [directorio] [palabra] (incluir directorios ocultos)\n");
        return 1;
    }

    bool ignorar_mayusculas = false;
    bool incluir_ocultos = false;
    int inicio_args = 1;
    while (inicio_args < argc && argv[inicio_args][0] == '-')
    {
        if (strcmp(argv[inicio_args], "-i") == 0)
        {
            ignorar_mayusculas = true;
        }
        else if (strcmp(argv[inicio_args], "-A") == 0)
        {
            incluir_ocultos = true;
        }
        else
        {
            printf("Opción desconocida: %s\n", argv[inicio_args]);
            return 1;
        }
        inicio_args++;
    }

    if (argc < inicio_args + 2)
    {
        printf("Faltan argumentos. Usa -h para ayuda.\n");
        return 1;
    }

    const char* directorio = argv[inicio_args];
    const char* palabra = argv[inicio_args + 1];

    recorrer_directorio(directorio, palabra, ignorar_mayusculas, incluir_ocultos);

    return 0;
}
