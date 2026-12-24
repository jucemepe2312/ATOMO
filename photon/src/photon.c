/*
 * photon.c - Benchmark de CPU y disco en C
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
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ncurses.h>

static double segundos(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

void medir_memoria(char *resultado, size_t tam)
{
    const size_t n = 1u << 24;
    int* a = malloc(n * sizeof(*a));
    if (!a)
    {
        snprintf(resultado, tam, "Error: malloc falló");
        return;
    }

    for (size_t i = 0; i < n; i++)
    {
        a[i] = (int) i;
    }

    volatile long long suma = 0;
    const int repeticiones = 5;
    double tiempo_por_acceso = 0;

    for (int r = 0; r < repeticiones; r++)
    {
        double inicio = segundos();
        for (size_t i = 0; i < n; i++)
        {
            suma += a[i];
        }
        double fin = segundos();
        tiempo_por_acceso = (fin - inicio) * 1e9 / n;
    }

    snprintf(resultado, tam,
             "Memoria Benchmark\n"
             "Tiempo por acceso: %.2f ns\n"
             "Suma: %lld\n",
             tiempo_por_acceso, suma);

    free(a);
}

void medir_disco(char *resultado, size_t tam)
{
    struct timespec inicio, fin;
    int fd = open("test.bin", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1)
    {
        perror("open");
        return;
    }

    char buffer[1024 * 1024];

    clock_gettime(CLOCK_MONOTONIC, &inicio);

    for (int i = 0; i < 500; i++)
    {
        if (write(fd, buffer, sizeof(buffer)) != sizeof(buffer))
        {
            perror("write");
            close(fd);
            return;
        }
    }

    fsync(fd);

    clock_gettime(CLOCK_MONOTONIC, &fin);
    close(fd);
    unlink("test.bin");

    double tiempo = (fin.tv_sec - inicio.tv_sec) + (fin.tv_nsec - inicio.tv_nsec) / 1e9;
    snprintf(resultado, tam,
             "Disco Benchmark\n"
             "Tiempo: %.4f segundos\n"
             "Velocidad: %.2f MB/s\n",
             tiempo, 500.0 / tiempo);
}

int medir_cpu(unsigned long long num_operaciones, char *resultado, size_t tam)
{
    struct timespec inicio, fin;
    clock_gettime(CLOCK_MONOTONIC, &inicio);

    volatile unsigned long long res = 1;
    for (int i = 0; i < num_operaciones; i++)
    {
        res = res * 3 + 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &fin);
    double tiempo = (fin.tv_sec - inicio.tv_sec) + (fin.tv_nsec - inicio.tv_nsec) / 1e9;
    snprintf(resultado, tam,
             "CPU Benchmark\n"
             "Tiempo: %.6f segundos\n"
             "Operaciones por segundo: %.2f\n",
             tiempo, num_operaciones / tiempo);
    return 0;
}

int main(void)
{

    initscr();
    start_color();
    init_pair(1, COLOR_BLACK, COLOR_WHITE);
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);
    unsigned long long num_operaciones;

    const char * opciones[] = {
        "1. Medir CPU",
        "2. Medir disco",
        "3. Medir memoria",
        "4. Salir"

    };
    int num_opciones = sizeof(opciones) / sizeof(opciones[0]);
    int seleccion = 0;

    while (1)
    {
        clear();

        mvprintw(2, 2, "Bienvenido a Photon Benchmark");
        for (int i = 0; i < num_opciones; i++)
        {
            if (i == seleccion)
            {
                attron(COLOR_PAIR(1));
                mvprintw(4 + i, 4, "> %s", opciones[i]);
                attroff(COLOR_PAIR(1));
            }
            else
            {
                mvprintw(4 + i, 4, "  %s", opciones[i]);
            }
        }

        refresh();

        int tecla = getch();

        switch (tecla)
        {
            case KEY_UP:
                if (seleccion > 0)
                {
                    seleccion--;
                }

                break;
            case KEY_DOWN:
                if (seleccion < num_opciones - 1)
                {
                    seleccion++;
                }

                break;
            case '\n':
                clear();
                mvprintw(2, 2, "Midiendo...");
                refresh();

                char resultado[256];

                if (seleccion == 0)
                {
                    echo();
                    curs_set(1);
                    mvprintw(4, 2, "Numero de operaciones: ");
                    mvscanw(4, 25, "%llu", &num_operaciones);
                    noecho();
                    curs_set(0);

                    if (num_operaciones > 0)
                    {
                        medir_cpu(num_operaciones, resultado, sizeof(resultado));
                    }
                    else
                    {
                        snprintf(resultado, sizeof(resultado), "Error: numero invalido");
                    }
                }
                else if (seleccion == 1)
                {
                    medir_disco(resultado, sizeof(resultado));
                }
                else if (seleccion == 2)
                {
                    medir_memoria(resultado, sizeof(resultado));
                }
                else if (seleccion == 3)
                {
                    endwin();
                    return 0;
                }

                clear();
                mvprintw(2, 2, "%s", resultado);
                mvprintw(10, 2, "Presiona una tecla para volver...");
                refresh();
                getch();
                break;
        }
    }

    return 0;
}
