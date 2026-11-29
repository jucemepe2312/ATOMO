#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    printf("Bienvenido a Graviton\n");

    char modo;
    printf("¿Qué quieres hacer?\n");
    printf("  t - Compilar todo el ecosistema\n");
    printf("  u - Compilar un solo proyecto\n");
    printf("  s - Salir\n");
    printf("Elige una opción (t/u/s): ");
    scanf(" %c", &modo);

    if (modo == 's')
    {
        printf("Saliendo de Graviton...\n");
        return 0;
    }

    if (modo == 't')
    {
        printf("\nCompilando todo el ecosistema...\n");
        int salida = system("cd ~/ATOMO/ && make 2>&1");

        if (salida != 0)
        {
            printf("\nError en la compilación global.\n");
            return -1;
        }

        printf("\n¡Compilación global exitosa!\n");
    }
    else if (modo == 'u')
    {
        char proyecto[64];
        printf("\nEscribe el nombre del proyecto (ej. quark, neutron, muon): ");
        scanf("%63s", proyecto);

        char comando[128];
        snprintf(comando, sizeof(comando), "cd ~/ATOMO/ && make %s 2>&1", proyecto);

        printf("\nCompilando %s...\n", proyecto);
        int salida = system(comando);

        if (salida != 0)
        {
            printf("\nError al compilar %s.\n", proyecto);
            return -1;
        }

        printf("\n¡Recompilación de %s exitosa!\n", proyecto);
    }
    else
    {
        printf("Opción no válida. Saliendo...\n");
        return 1;
    }

    return 0;
}