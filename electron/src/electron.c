#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

void buscar_en_archivo(const char *ruta, const char *aguja)
{

    FILE *f = fopen(ruta, "r");
    if (f == NULL)
    {
        return;
    }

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

void recorrer_directorio(const char *ruta_dir, const char *aguja)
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

                recorrer_directorio(ruta_completa, aguja);
            }
            else if (S_ISREG(info.st_mode))
            {

                buscar_en_archivo(ruta_completa, aguja);
            }
        }
    }

    closedir(dir);
}
int main(int argc, char * argv[])
{
    if (argc < 2)
    {
        printf("Uso: electron [directorio] [palabra]\n");
        printf("Uso: buscar texto en archivos\n");
        return 1;
    }

    if (argc == 3)
    {
        recorrer_directorio(argv[1], argv[2]);
    }
    return 0;
}
