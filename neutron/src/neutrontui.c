/*
 * neutrontui.c - Grabador de ISOs en C para Linux
 * Copyright (C) 2026 Julio <tu-correo@ejemplo.com>
 *
 * Este programa es software libre: puedes redistribuirlo y/o modificarlo
 * bajo los términos de la GNU General Public License publicada por la
 * Free Software Foundation, ya sea la versión 3 de la Licencia, o
 * (a tu elección) cualquier versión posterior.
 *
 * Este programa se distribuye con la esperanza de que sea útil,
 * pero SIN NINGUNA GARANTÍA; ni siquiera la garantía implícita de
 * COMERCIABILIDAD o IDONEIDAD PARA UN PROPÓSITO PARTICULAR. Véase la
 * GNU General Public License para más detalles.
 *
 * Deberías haber recibido una copia de la GNU General Public License
 * junto con este programa. Si no, consulta <https://www.gnu.org/licenses/>.
 */
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include "lector.h"
#include "gluon.h"

#define MAX_CHARS 256
#define MAX_ARCHIVOS 100
int sha256_file_limitado(const char* path, unsigned char out[32], size_t limite)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        perror("open");
        return -1;
    }

    EVP_MD_CTX* contexto = EVP_MD_CTX_new();
    if (!contexto)
    {
        close(fd);
        return -1;
    }

    if (EVP_DigestInit_ex(contexto, EVP_sha256(), NULL) != 1)
    {
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    unsigned char buffer[65536];
    ssize_t n;
    size_t leidos = 0;

    while (leidos < limite && (n = read(fd, buffer, sizeof(buffer))) > 0)
    {
        size_t a_procesar = (n < (ssize_t) (limite - leidos)) ? (size_t) n : (limite - leidos);
        if (EVP_DigestUpdate(contexto, buffer, a_procesar) != 1)
        {
            EVP_MD_CTX_free(contexto);
            close(fd);
            return -1;
        }
        leidos += a_procesar;
    }

    if (n < 0)
    {
        perror("read");
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    unsigned int len = 0;
    if (EVP_DigestFinal_ex(contexto, out, &len) != 1)
    {
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    EVP_MD_CTX_free(contexto);
    close(fd);
    return 0;
}

int grabar_iso(const char* ruta_iso, const char* dispositivo)
{
    char buffer[4096];
    ssize_t n;
    int fd_iso = open(ruta_iso, O_RDONLY);
    if (fd_iso == -1)
    {
        perror("open iso");
        return -1;
    }

    int fd_usb = open(dispositivo, O_WRONLY);
    if (fd_usb == -1)
    {
        perror("open usb");
        close(fd_iso);
        return -1;
    }

    while ((n = read(fd_iso, buffer, sizeof(buffer))) > 0)
    {
        if (write(fd_usb, buffer, n) != n)
        {
            perror("write");
            close(fd_iso);
            close(fd_usb);
            return -1;
        }
    }

    if (n == -1)
    {
        perror("read");
    }

    fsync(fd_usb);
    close(fd_iso);
    close(fd_usb);
    return 0;
}

void leer_modelo(const char* nombre, char* modelo, size_t tam)
{
    char ruta[256];
    snprintf(ruta, sizeof(ruta), "/sys/block/%s/device/model", nombre);
    FILE* f = fopen(ruta, "r");
    if (f == NULL)
    {
        snprintf(modelo, tam, "Desconocido");
        return;
    }

    if (fgets(modelo, tam, f) == NULL)
    {
        snprintf(modelo, tam, "Desconocido");
    }
    else
    {
        modelo[strcspn(modelo, "\n")] = '\0';
    }

    fclose(f);
}

double leer_tamano_gb(const char* nombre)
{
    char ruta[256];
    snprintf(ruta, sizeof(ruta), "/sys/block/%s/size", nombre);
    FILE* f = fopen(ruta, "r");
    if (f == NULL)
    {
        return 0.0;
    }

    unsigned long long sectores = 0;
    if (fscanf(f, "%llu", &sectores) != 1)
    {
        fclose(f);
        return 0.0;
    }

    fclose(f);
    return (sectores * 512.0) / (1024.0 * 1024.0 * 1024.0);
}

void listar_archivos(
    char archivos[][MAX_CHARS],
    char modelos[][MAX_CHARS],
    double tamanos[],
    int* num_archivos)
{
    char ruta[256];
    DIR* dir = opendir("/sys/block");
    if (dir == NULL)
    {
        *num_archivos = 0;
        return;
    }

    struct dirent* entry;
    int count = 0;
    while ((entry = readdir(dir)) != NULL && count < MAX_ARCHIVOS)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        snprintf(ruta, sizeof(ruta), "/sys/block/%s/removable", entry->d_name);
        FILE* f = fopen(ruta, "r");
        if (f == NULL)
        {
            continue;
        }

        int c = fgetc(f);
        fclose(f);

        if (c == '1')
        {
            strncpy(archivos[count], entry->d_name, MAX_CHARS - 1);
            archivos[count][MAX_CHARS - 1] = '\0';
            leer_modelo(entry->d_name, modelos[count], MAX_CHARS);
            tamanos[count] = leer_tamano_gb(entry->d_name);
            count++;
        }
    }

    *num_archivos = count;
    closedir(dir);
}

int main(void)
{
    char archivos[MAX_ARCHIVOS][MAX_CHARS];
    char modelos[MAX_ARCHIVOS][MAX_CHARS];
    double tamanos[MAX_ARCHIVOS];
    int num_archivos = 0;
    char ruta_iso[256];
    char dispositivo[256];

    printf("BIENVENIDO A NEUTRON TUI\n\n");
    listar_archivos(archivos, modelos, tamanos, &num_archivos);

    if (num_archivos == 0)
    {
        printf("No se encontraron dispositivos extraíbles.\n");
        return 1;
    }

    printf("Dispositivos disponibles:\n");
    for (int i = 0; i < num_archivos; i++)
    {
        printf("  %d) /dev/%s — %s (%.1f GB)\n",
               i + 1, archivos[i], modelos[i], tamanos[i]);
    }

    int eleccion;
    printf("\nElige el número del dispositivo: ");
    if (scanf("%d", &eleccion) != 1 || eleccion < 1 || eleccion > num_archivos)
    {
        printf("Elección inválida.\n");
        return 1;
    }

    int idx = eleccion - 1;
    snprintf(dispositivo, sizeof(dispositivo), "/dev/%s", archivos[idx]);
    printf("\nAnalizando tabla de particiones de %s...\n", dispositivo);
    if (leer_tabla(dispositivo) != 0)
    {
        printf("\nNo se pudo leer una tabla de particiones estándar.\n");
        printf("Este dispositivo podría tener un formato propietario.\n");
        printf("Si continúas, se borrarán TODOS los datos de todas formas.\n");
    }

    printf("\nRuta de la ISO: ");
    if (scanf("%255s", ruta_iso) != 1)
    {
        printf("Ruta inválida.\n");
        return 1;
    }

    printf("\n╔══════════════════════════════════════════════╗\n");
    printf("║  CONFIRMACIÓN                                ║\n");
    printf("╠══════════════════════════════════════════════╣\n");
    printf("║  Dispositivo: /dev/%-24s  ║\n", archivos[idx]);
    printf("║  Modelo:      %-30s ║\n", modelos[idx]);
    printf("║  Tamaño:    %-29.1f GB ║\n", tamanos[idx]);
    printf("║  ISO:         %-30s ║\n", ruta_iso);
    printf("╚══════════════════════════════════════════════╝\n\n");
    printf("Se BORRARÁN todos los datos de /dev/%s.\n", archivos[idx]);
    printf("Escribe '%s' para confirmar (o 'n' para cancelar): ", archivos[idx]);

    char confirmacion[MAX_CHARS];
    if (scanf("%255s", confirmacion) != 1)
    {
        printf("Cancelado.\n");
        return 1;
    }

    if (strcmp(confirmacion, archivos[idx]) != 0)
    {
        printf("Confirmación incorrecta. Cancelado.\n");
        return 0;
    }

    printf("\nGrabando %s en %s...\n", ruta_iso, dispositivo);
    if (grabar_iso(ruta_iso, dispositivo) == 0)
    {
        char respuesta;
        printf("quieres comprobar que se instalo correctamente? (s/n)\n");
        scanf(" %c", &respuesta);
        if (respuesta == 'n')
        {
            printf("ya puedes retirar el dispositivo\n");
        }
        else if (respuesta == 's')
        {
            struct stat info_iso;
            if (stat(ruta_iso, &info_iso) != 0)
            {
                printf("Error al obtener el tamaño de la ISO.\n");
                return 1;
            }
            size_t tam_iso = info_iso.st_size;
            printf("Tamaño de la ISO: %zu bytes\n", tam_iso);
            printf("Calculando hash de la ISO...\n");
            unsigned char hash_iso[32];
            if (sha256_file(ruta_iso, hash_iso) != 0)
            {
                printf("Error al leer la ISO.\n");
                return 1;
            }

            printf("Calculando hash del USB (esto puede tardar)...\n");
            unsigned char hash_usb[32];
            if (sha256_file_limitado(dispositivo, hash_usb, tam_iso) != 0)
            {
                printf("Error al leer el USB.\n");
                return 1;
            }

            if (memcmp(hash_iso, hash_usb, 32) == 0)
            {
                printf("Verificación exitosa! La grabación es correcta.\n");
            }
            else
            {
                printf("Error: la grabación está corrupta. Vuelve a intentarlo.\n");
            }
        }
    }
    else
    {
        printf(" Error al grabar.\n");
        return 1;
    }

    return 0;
}
