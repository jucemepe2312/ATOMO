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


static double segundos(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

void medir_memoria()
{
    const size_t n = 1u << 24;
    int* a = malloc(n * sizeof(*a));
    if (!a)
    {
        return;
    }

    for (size_t i = 0; i < n; i++)
    {
        a[i] = (int) i;
    }

    volatile long long suma = 0;
    const int repeticiones = 5;

    for (int r = 0; r < repeticiones; r++)
    {
        double inicio = segundos();

        for (size_t i = 0; i < n; i++)
        {
            suma += a[i];
        } // Acceso secuencial

        double fin = segundos();
        printf("Tiempo por acceso: %.2f ns\n",
               (fin - inicio) * 1e9 / n);
    }

    printf("Suma: %lld\n", suma);
    free(a);

}

void medir_disco()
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

    double tiempo = (fin.tv_sec - inicio.tv_sec) +(fin.tv_nsec - inicio.tv_nsec) / 1e9;
    printf("Tiempo: %.4f segundos\n", tiempo);
    printf("Velocidad: %.2f MB/s\n", 500.0 / tiempo);
}

int medir_cpu(unsigned long long num_operaciones)
{
    struct timespec inicio, fin;
    clock_gettime(CLOCK_MONOTONIC, &inicio);

    volatile unsigned long long resultado = 1;
    for (int i = 0; i < num_operaciones; i++)
    {

        resultado = resultado * 3 + 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &fin);
    double tiempo = (fin.tv_sec - inicio.tv_sec) +(fin.tv_nsec - inicio.tv_nsec) / 1e9;
    printf("Tiempo: %.6f segundos\n", tiempo);
    printf("%llu\n", resultado);
    printf("operaciones por segundo: %.2f\n", num_operaciones / tiempo);
    return 0;
}

int main(void)
{
    unsigned long long num_operaciones;
    printf("Bienvenido a Photon Benchmark\n");
    printf("elige que quieres hacer\n 1. medir cpu\n 2. medir disco\n 3. medir velocidad de memoria\n");
    int opcion;
    scanf("%d", &opcion);
    if (opcion == 1)
    {

        printf("introduce el numero de operaciones que debera realizar el benchmark\n");
        scanf("%llu", &num_operaciones);
        if (num_operaciones > 0)
        {
            medir_cpu(num_operaciones);
        }
        else
        {
            printf("error \n");
        }

    }
    else if (opcion == 2)
    {
        medir_disco();
    }
    else if (opcion == 3)
    {
        medir_memoria();
    }
    else
    {
        printf("opcion incorrecta\n");
    }

    return 0;
}
