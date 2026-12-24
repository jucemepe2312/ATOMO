#include <stdio.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

void mostrar_metadata(const char *ruta)
{
    struct stat info;
    if (stat(ruta, &info) != 0)
    {
        perror("stat");
        return;
    }

    if (S_ISREG(info.st_mode))
    {
        printf("Archivo regular\n");
    }
    else if (S_ISDIR(info.st_mode))
    {
        printf("Directorio\n");
    }
    else if (S_ISLNK(info.st_mode))
    {
        printf("Enlace simbólico\n");
    }

    printf("Tamaño: %lld bytes\n", (long long) info.st_size);
    printf("Permisos: %04o\n", info.st_mode & 0777);

    struct passwd *pw = getpwuid(info.st_uid);
    printf("Dueño: %s (%d)\n", pw ? pw->pw_name : "?", info.st_uid);

    struct group *gr = getgrgid(info.st_gid);
    printf("Grupo: %s (%d)\n", gr ? gr->gr_name : "?", info.st_gid);

    char buf[64];
    struct tm *tm = localtime(&info.st_mtime);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
    printf("Modificación: %s\n", buf);

    printf("Inodo: %llu\n", (unsigned long long) info.st_ino);
    printf("Enlaces: %llu\n", (unsigned long long) info.st_nlink);

    if (S_ISLNK(info.st_mode))
    {
        char destino[256];
        ssize_t len = readlink(ruta, destino, sizeof(destino) - 1);
        if (len > 0)
        {
            destino[len] = '\0';
            printf("Apunta a: %s\n", destino);
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        printf("Uso: kaon <archivo o directorio>\n");
        return 1;
    }

    mostrar_metadata(argv[1]);
    return 0;
}
