#include <stdio.h>
#include <stdlib.h>

int main()
{
    int opcion;

    while (1)
    {
        printf("\nBienvenido a Atom Launcher\n");
        printf("\n1. Editar texto con Quark");
        printf("\n2. Grabar una iso con Neutron");
        printf("\n3. Buscar texto en archivos con Electron");
        printf("\n4. Verificar integridad de archivos con Gluon");
        printf("\n5. Ver archivos originales desde un binario con Muon");
        printf("\n6. Escanear los paquetes que entran y salen de la red con Neutrino");
        printf("\n7. Medir la velocidad del CPU con Photon");
        printf("\n8. Medir la velocidad de red con Tachyon");
        printf("\n9. Recompilar todos los paquetes con Graviton");
        printf("\n10. Salir\n");
        printf("Elige una opción: ");

        scanf("%d", &opcion);

        if (opcion == 1)
        {
            system("quark");
        }
        else if (opcion == 2)
        {
            system("sudo neutron");
        }
        else if (opcion == 3)
        {
            char palabra[64];
            char ruta[128];
            printf("¿Qué palabra quieres buscar? ");
            scanf("%63s", palabra);
            printf("¿En qué directorio? (ej. ~/ATOMO) ");
            scanf("%127s", ruta);

            char comando[256];
            snprintf(comando, sizeof(comando), "electron %s %s", palabra, ruta);
            system(comando);
        }
        else if (opcion == 4)
        {
            char archivo[256];
            char hash[65];
            printf("Ruta del archivo a verificar: ");
            scanf("%255s", archivo);
            printf("Hash SHA-256 esperado: ");
            scanf("%64s", hash);

            char comando[512];
            snprintf(comando, sizeof(comando), "gluon %s %s", archivo, hash);
            system(comando);
        }
        else if (opcion == 5)
        {
            char archivo[256];
            printf("Ruta del archivo binario a desensamblar: ");
            scanf("%255s", archivo);

            char comando[512];
            snprintf(comando, sizeof(comando), "muon %s", archivo);
            system(comando);
        }
        else if (opcion == 6)
        {
            system("sudo neutrino");
        }
        else if (opcion == 7)
        {
            system("photon");
        }
        else if (opcion == 8)
        {
            system("tachyon");
        }
        else if (opcion == 9)
        {
            system("graviton");
        }
        else if (opcion == 10)
        {
            printf("Saliendo de Átomo...\n");
            return 0;
        }
        else
        {
            printf("\nOpción no válida. Intenta de nuevo.\n");
            break;
        }
    }

    return 0;
}