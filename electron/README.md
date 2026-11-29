# Electron 

Buscador de texto recursivo (clon de `grep`) en C puro para Linux.

Parte del ecosistema de herramientas de sistema con temática de física de partículas: **Quark**, **Neutron**, **Photon**, **Tachyon**, **Gluon**, **Electron**, **Átomo**.

## ¿Qué hace?

Electron busca una palabra o frase dentro de todos los archivos de un directorio y sus subdirectorios, y muestra los resultados de forma legible. No tiene dependencias externas (solo libc y POSIX).

### Diferencia con `grep`

La salida de Electron está diseñada para ser leída por nosotros los humanos, no por ls ni maquinas, no para scripts. Mientras que `grep` imprime `archivo:línea:texto` en una sola línea, Electron lo separa en tres líneas para mayor claridad:

### Compilacion
usa el makefile con make o compila manualmente

gcc -Wall -Wextra src/electron.c -o electron

```text
./src/electron.c
linea: 73 
int main(int argc, char * argv[])```



