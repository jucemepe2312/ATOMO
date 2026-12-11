#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int ejecutar(const char* comando)
{
    printf("Ejecutando: %s\n", comando);
    int ret = system(comando);
    if (ret != 0)
    {
        printf("Error al ejecutar: %s\n", comando);
        return -1;
    }
    return 0;
}

int main(void)
{
    printf("Bienvenido a Graviton!!\n");

    char modo;
    printf("¿Qué quieres hacer?\n");
    printf("  t - Compilar todo el ecosistema\n");
    printf("  u - Compilar un solo proyecto\n");
    printf("  r - reinstalar Atomo por completo\n");
    printf("  s - Salir\n");
    printf("Elige una opción (t/u/s/r): ");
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
    else if (modo == 'r')
    {
        if (access(ruta_repo, F_OK) == 0)
        {
            system("git -C ~/ATOMO fetch && git -C ~/ATOMO reset --hard origin/main");
        }
        else
        {
            system("git clone https://github.com/jucemepe2312/ATOMO.git ~/ATOMO");
        }
        ejecutar("make -C ~/ATOMO");
        ejecutar("sudo make -C ~/ATOMO install");
    }
    else
    {
        printf("Opción no válida. Saliendo...\n");
        return 1;
    }

    return 0;
}
