/*
 * tachyon.c - Monitor de red en C para Linux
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
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ncurses.h>

void leer_gateway(char *gateway_out, size_t tam)
{
    FILE *f = fopen("/proc/net/route", "r");
    if (!f)
    {
        snprintf(gateway_out, tam, "Desconocido");
        return;
    }

    char linea[256];
    while (fgets(linea, sizeof(linea), f))
    {
        char interfaz[32], destino[16], gateway_hex[16];
        if (sscanf(linea, "%31s %15s %15s", interfaz, destino, gateway_hex) == 3)
        {
            if (strcmp(destino, "00000000") == 0)
            {
                unsigned int gateway_num;
                sscanf(gateway_hex, "%x", &gateway_num);
                struct in_addr addr;
                addr.s_addr = gateway_num;
                snprintf(gateway_out, tam, "%s", inet_ntoa(addr));
                fclose(f);
                return;
            }
        }
    }
    fclose(f);
    snprintf(gateway_out, tam, "Desconocido");
}

void leer_ip(char *ip_out, size_t tam)
{
    FILE *f = fopen("/proc/net/fib_trie", "r");
    if (!f)
    {
        snprintf(ip_out, tam, "Desconocida");
        return;
    }

    char linea[256];
    int ya_impresa = 0;
    while (fgets(linea, sizeof(linea), f))
    {
        int a, b, c, d;
        if (sscanf(linea, "%*[^0-9]%d.%d.%d.%d", &a, &b, &c, &d) == 4)
        {
            if (d == 255 || d == 0 || a == 0 || a == 127)
            {
                continue;
            }

            if (!ya_impresa)
            {
                snprintf(ip_out, tam, "%d.%d.%d.%d", a, b, c, d);
                ya_impresa = 1;
            }
        }
    }
    fclose(f);
    if (!ya_impresa)
    {
        snprintf(ip_out, tam, "Desconocida");
    }
}

void leer_red(const char *interfaz_deseada, unsigned long long *rx, unsigned long long *tx)
{
    FILE *f = fopen("/proc/net/dev", "r");
    if (!f)
    {
        return;
    }

    char linea[256];
    while (fgets(linea, sizeof(linea), f))
    {
        char interfaz[32];
        unsigned long long rx_bytes, tx_bytes;
        if (sscanf(linea, " %31[^:]: %llu %*u %*u %*u %*u %*u %*u %*u %llu",
                   interfaz, &rx_bytes, &tx_bytes) == 3)
        {
            if (strcmp(interfaz, interfaz_deseada) == 0)
            {
                *rx = rx_bytes;
                *tx = tx_bytes;
                break;
            }
        }
    }
    fclose(f);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Uso: %s <interfaz>\n", argv[0]);
        printf("Ejemplo: %s eth0\n", argv[0]);
        return 1;
    }

    const char *interfaz = argv[1];
    unsigned long long rx_viejo, tx_viejo, rx_nuevo, tx_nuevo;
    char gateway[64], ip[64];

    initscr();
    start_color();
    init_pair(1, COLOR_GREEN, COLOR_BLACK); // RX
    init_pair(2, COLOR_RED, COLOR_BLACK);   // TX
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);

    leer_gateway(gateway, sizeof(gateway));
    leer_ip(ip, sizeof(ip));
    leer_red(interfaz, &rx_viejo, &tx_viejo);

    while (1)
    {
        sleep(1);
        leer_red(interfaz, &rx_nuevo, &tx_nuevo);

        double rx_vel = (rx_nuevo - rx_viejo) / 1024.0;
        double tx_vel = (tx_nuevo - tx_viejo) / 1024.0;

        clear();
        mvprintw(2, 2, "TACHYON: Monitor de red (%s)", interfaz);
        mvprintw(4, 2, "Gateway: %s", gateway);
        mvprintw(5, 2, "IP: %s", ip);
        attron(COLOR_PAIR(1));
        mvprintw(7, 2, "RX: %.2f KB/s", rx_vel);
        attroff(COLOR_PAIR(1));
        attron(COLOR_PAIR(2));
        mvprintw(8, 2, "TX: %.2f KB/s", tx_vel);
        attroff(COLOR_PAIR(2));
        refresh();

        int ch = getch();
        if (ch == 'q' || ch == 'Q')
        {
            break;
        }

        rx_viejo = rx_nuevo;
        tx_viejo = tx_nuevo;
    }
    endwin();

    return 0;
}
