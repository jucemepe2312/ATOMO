#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>

void buscar_en_archivo_indiscriminado(const char* ruta, const char* aguja)
{

    FILE* f = fopen(ruta, "r");
    if (f == NULL)
    {
        return;
    }

    char linea[4096];
    int num_linea = 1;

    while (fgets(linea, sizeof(linea), f) != NULL)
    {

        if (strcasestr(linea, aguja) != NULL)
        {

            printf("%s\nlinea: %d \n%s\n", ruta, num_linea, linea);
        }

        num_linea++;
    }

    fclose(f);
}

void buscar_en_archivo(const char* ruta, const char* aguja)
{
    FILE* f = fopen(ruta, "r");
    if (f == NULL)
    {
        return;
    }

    char buffer[512];
    size_t leidos = fread(buffer, 1, sizeof(buffer), f);
    int no_imprimibles = 0;
    for (size_t i = 0; i < leidos; i++)
    {
        if (!isprint((unsigned char) buffer[i]) && !isspace((unsigned char) buffer[i]))
        {
            no_imprimibles++;
        }
    }

    if (leidos > 0 && (no_imprimibles * 100 / leidos) > 10)
    {
        fclose(f);
        return;
    }

    fseek(f, 0, SEEK_SET);

    char linea[4096];
    int num_linea = 1;
    while (fgets(linea, sizeof(linea), f) != NULL)
    {
        if (strstr(linea, aguja) != NULL)
        {
            printf("%s\nlinea: %d \n%s\n", ruta, num_linea, linea);
        }
        num_linea++;
    }

    fclose(f);
}

void recorrer_directorio(const char* ruta_dir, const char* aguja, bool ignorar_mayusculas)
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

        char ruta_completa[1024];
        snprintf(ruta_completa, sizeof(ruta_completa), "%s/%s", ruta_dir, entry->d_name);

        struct stat info;
        if (stat(ruta_completa, &info) == 0)
        {
            if (S_ISDIR(info.st_mode))
            {

                recorrer_directorio(ruta_completa, aguja, ignorar_mayusculas);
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

int main(int argc, char * argv[])
{
    if (argc < 3)
    {
        printf("Uso: pion [directorio] [palabra]\n");
        printf("     pion -i [directorio] [palabra] (insensible a mayúsculas)\n");
        return 1;
    }

    bool ignorar_mayusculas = false;
    int inicio_args = 1;

    if (strcmp(argv[1], "-i") == 0)
    {
        ignorar_mayusculas = true;
        inicio_args = 2;
    }

    if (argc < inicio_args + 2)
    {
        printf("Faltan argumentos. Usa -h para ayuda.\n");
        return 1;
    }

    const char* directorio = argv[inicio_args];
    const char* palabra = argv[inicio_args + 1];

    recorrer_directorio(directorio, palabra, ignorar_mayusculas);

    return 0;
}
