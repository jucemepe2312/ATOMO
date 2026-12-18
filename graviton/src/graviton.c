#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ncurses.h>
#include <string.h>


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
    int tecla;
    initscr();
    start_color();
    init_pair(1, COLOR_BLACK, COLOR_WHITE);
    use_default_colors();
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);

    const char * opciones[] = {
        "1. Compilar todo el ecosistema",
        "2. Compilar un solo proyecto",
        "3. Reinstalar atomo por completo",
        "4. Salir"
    };
    int num_opciones = sizeof(opciones) / sizeof(opciones[0]);
    int seleccion = 0;

    while (1)
    {
        clear();

        mvprintw(2, 2, "BIENVENIDO A GRAVITON");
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
            case '\n':
                endwin();
                if (seleccion == 0)
                {
                    int salida = system("cd ~/ATOMO/ && make 2>&1");

                    if (salida != 0)
                    {

                        printf("error al compilar\n");
                    }
                    printf("\nPresiona Enter para continuar...");
                    getchar();
                }
                else if (seleccion == 1)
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

                    }

                    printf("\n¡Recompilación de %s exitosa!\n", proyecto);
                    printf("\nPresiona Enter para continuar...\n");

                    getchar();

                }
                else if (seleccion == 2)
                {
                    char ruta_repo[256];
                    snprintf(ruta_repo, sizeof(ruta_repo), "%s/ATOMO", getenv("HOME"));
                    if (access(ruta_repo, F_OK) == 0)
                    {
 
                        char comando[2048];
                        snprintf(comando, sizeof(comando),
                                 "git -C %s fetch && git -C %s reset --hard origin/main",
                                 ruta_repo, ruta_repo);
                        system(comando);
                        printf("\nPresiona Enter para continuar. ");
                        getchar();
                    }
                    else
                    {

                        system("git clone https://github.com/jucemepe2312/ATOMO.git ~/ATOMO");
                    }
                    system("make -C ~/ATOMO");
                    system("sudo make -C ~/ATOMO install");
                    printf("\nPresiona Enter para continuar...");
                    getchar();

                }
                else if (seleccion == 3)
                {
                    printf("saliendo de graviton\n");
                    return 0;
                }
                initscr();
                noecho();
                curs_set(0);
                keypad(stdscr, TRUE);
                start_color();
                init_pair(1, COLOR_BLACK, COLOR_WHITE);
                break;
        }
    }

    return 0;
}
