/*
 * neutrontui.c - Grabador de ISOs en C para Linux
 * Copyright (C) 2026 Julio <jucemepe2312@gmail.com>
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
#include <ncurses.h>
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
    char ruta[512];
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
    if (geteuid() != 0)
    {
        endwin();
        printf("Este programa necesita permisos de root. Ejecútalo con sudo.\n");
        return 1;
    }
    char archivos[MAX_ARCHIVOS][MAX_CHARS];
    char modelos[MAX_ARCHIVOS][MAX_CHARS];
    double tamanos[MAX_ARCHIVOS];
    int num_archivos = 0;
    char ruta_iso[256];
    char dispositivo[256];

    initscr();
    start_color();
    init_pair(1, COLOR_BLACK, COLOR_WHITE);
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);

    int seleccion = 0;
    while (1)
    {
        clear();
        mvprintw(2, 2, "NEUTRON: Selecciona un dispositivo USB");
        listar_archivos(archivos, modelos, tamanos, &num_archivos);
        int num_opciones = num_archivos + 1;

        for (int i = 0; i < num_opciones; i++)
        {
            if (i == seleccion)
            {
                attron(COLOR_PAIR(1));
            }

            if (i < num_archivos)
            {
                mvprintw(4 + i, 4, "%s /dev/%s — %s (%.1f GB)",
                         i == seleccion ? ">" : " ", archivos[i], modelos[i], tamanos[i]);
            }
            else
            {
                mvprintw(4 + i, 4, "%s Salir", i == seleccion ? ">" : " ");
            }

            if (i == seleccion)
            {
                attroff(COLOR_PAIR(1));
            }
        }
        refresh();

        int tecla = getch();
        if (tecla == 'q' || tecla == 'Q' || tecla == 27)
        {
            endwin();
            return 0;
        }

        if (tecla == KEY_UP && seleccion > 0)
        {
            seleccion--;
        }

        if (tecla == KEY_DOWN && seleccion < num_opciones - 1)
        {
            seleccion++;
        }

        if (tecla == '\n')
        {
            if (seleccion == num_archivos)
            {
                endwin();
                return 0;
            }
            break;
        }
    }
    snprintf(dispositivo, sizeof(dispositivo), "/dev/%s", archivos[seleccion]);

    clear();
    mvprintw(2, 2, "NEUTRON: Ruta de la ISO");
    mvprintw(4,
             2,
             "Dispositivo seleccionado: /dev/%s (%s)",
             archivos[seleccion],
             modelos[seleccion]);
    mvprintw(6, 2, "Escribe la ruta completa de la ISO (sin comillas):");
    echo();
    curs_set(1);
    mvscanw(8, 4, "%255[^\n]", ruta_iso);
    flushinp();
    noecho();
    curs_set(0);

    if (ruta_iso[0] == '\'' || ruta_iso[0] == '"')
    {
        memmove(ruta_iso, ruta_iso + 1, strlen(ruta_iso));
        size_t len = strlen(ruta_iso);
        if (len > 0 && (ruta_iso[len - 1] == '\'' || ruta_iso[len - 1] == '"'))
        {
            ruta_iso[len - 1] = '\0';
        }
    }

    if (strlen(ruta_iso) == 0)
    {
        mvprintw(10, 4, "Ruta vacía. Saliendo...");
        refresh();
        getch();
        endwin();
        return 1;
    }
    noecho();
    curs_set(0);

    clear();
    mvprintw(2, 2, "NEUTRON: Confirmacion");
    mvprintw(4, 2, "Dispositivo: /dev/%s", archivos[seleccion]);
    mvprintw(5, 2, "Modelo: %s", modelos[seleccion]);
    mvprintw(6, 2, "Tamano: %.1f GB", tamanos[seleccion]);
    mvprintw(7, 2, "ISO: %s", ruta_iso);

    mvprintw(9, 2, "Se BORRARAN todos los datos de /dev/%s.", archivos[seleccion]);
    mvprintw(11, 2, "Escribe '%s' para confirmar (o 'n' para cancelar): ", archivos[seleccion]);
    echo();
    curs_set(1);
    char confirmacion[128];
    mvgetnstr(12, 4, confirmacion, sizeof(confirmacion) - 1);
    flushinp();
    noecho();
    curs_set(0);

    if (strcmp(confirmacion, archivos[seleccion]) == 0)
    {
        clear();
        mvprintw(2, 2, "Grabacion completada.");
        mvprintw(4, 2, "¿Verificar integridad? (s/n): ");
        refresh();

        echo();
        curs_set(1);
        char respuesta;
        scanw("%c", &respuesta); // Leer una tecla (con eco)
        noecho();
        curs_set(0);

        if (respuesta == 'n' || respuesta == 'N')
        {
            mvprintw(6, 2, "Verificacion omitida. Puedes retirar el dispositivo.");
            refresh();
            getch();
        }
        else
        {
            clear();
            mvprintw(2, 2, "Verificando... (esto puede tardar)");
            refresh();

            // Calcular hash de la ISO
            struct stat info_iso;
            if (stat(ruta_iso, &info_iso) != 0)
            {
                mvprintw(4, 2, "Error al obtener el tamaño de la ISO.");
                refresh();
                getch();
                endwin();
                return 1;
            }
            size_t tam_iso = info_iso.st_size;

            unsigned char hash_iso[32];
            if (sha256_file(ruta_iso, hash_iso) != 0)
            {
                mvprintw(4, 2, "Error al leer la ISO.");
                refresh();
                getch();
                endwin();
                return 1;
            }

            unsigned char hash_usb[32];
            if (sha256_file_limitado(dispositivo, hash_usb, tam_iso) != 0)
            {
                mvprintw(4, 2, "Error al leer el USB.");
                refresh();
                getch();
                endwin();
                return 1;
            }

            clear();
            if (memcmp(hash_iso, hash_usb, 32) == 0)
            {
                mvprintw(2, 2, "Verificacion exitosa. La grabacion es correcta.");
            }
            else
            {
                mvprintw(2, 2, "Error: la grabacion esta corrupta.");
            }
            refresh();
            getch();
        }
    }
    return 0;
}
