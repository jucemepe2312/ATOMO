#include <ncurses.h>
#include <stdlib.h>

int main(void)
{
    initscr();
    use_default_colors();
    noecho();
    curs_set(0);          // Ocultar el cursor
    keypad(stdscr, TRUE); // Habilitar teclas especiales (flechas)


    const char *opciones[] = {
        "1. Editar texto con Quark",
        "2. Grabar una ISO con Neutron",
        "3. Buscar texto en archivos con Electron",
        "4. Verificar el estado de un archivo con gluon",
        "5. Ver archivos originales desde un binario ",
        "6. Escanear los paquetes que entran y salen con neutrino",
        "7. Medir la velocidad del pc con photon",
        "8. Medir la velocidad de red con tachyon",
        "9. Reinstalar Atomo con Graviton",
        "10. Salir de Atomo"
    };
    int num_opciones = sizeof(opciones) / sizeof(opciones[0]);
    int seleccion = 0;
    int tecla;

    while (1)
    {
        clear();

        // Título
        mvprintw(2, 2, "BIENVENIDO A ATOMO TUI");

        // Dibujar opciones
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

        // Leer tecla
        tecla = getch();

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
            case '\n': // Enter
                endwin();
                if (seleccion == 0)
                {
                    printf("lanzando quark...\n");
                    system("quark");
                    return 0;
                }
                else if (seleccion == 1)
                {
                    printf("lanzando neutron\n");
                    system("sudo neutron");

                }
                else if (seleccion == 2)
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
                else if (seleccion == 3)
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
                else if (seleccion == 4)
                {
                    char archivo[256];
                    printf("Ruta del archivo binario a desensamblar: ");
                    scanf("%255s", archivo);

                    char comando[512];
                    snprintf(comando, sizeof(comando), "muon %s", archivo);
                    system(comando);

                }
                else if (seleccion == 5)
                {
                    system("sudo neutrino");

                }
                else if (seleccion == 6)
                {
                    system("photon");

                }
                else if (seleccion == 7)
                {
                    system("tachyon");

                }
                else if (seleccion == 8)
                {
                    system("graviton");

                }
                else if (seleccion == 9)
                {
                    printf("salidendo de atomo...\n");
                    return 0;
                }
                initscr();
                noecho();
                curs_set(0);
                keypad(stdscr, TRUE);
                start_color();
                init_pair(1, COLOR_BLACK, COLOR_CYAN);
                break;
        }
    }
    return 0;
}
