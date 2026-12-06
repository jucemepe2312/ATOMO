#!/usr/bin/env bash
set -e

VERDE="\033[1;32m"
ROJO="\033[1;31m"
AZUL="\033[1;34m"
RESET="\033[0m"

printf "${AZUL}=== Instalador del Ecosistema Átomo ===${RESET}\n"

if [ "$EUID" -ne 0 ]; then
  printf "${ROJO}[Error] Este script debe ejecutarse con privilegios de root (usa sudo).${RESET}\n"
  exit 1
fi

PREFIX="${PREFIX:-/usr/local}"
BIN_INST="$PREFIX/bin"
SHARE_INST="$PREFIX/share/atomo"
SCHEMA_SYS="/usr/share/glib-2.0/schemas"

printf "${AZUL}[1/4] Compilando el proyecto con make...${RESET}\n"
make clean
make all

printf "${AZUL}[2/4] Instalando binarios en $BIN_INST...${RESET}\n"
install -d "$BIN_INST"
install -m 755 bin/* "$BIN_INST/"

printf "${AZUL}[3/4] Instalando recursos en $SHARE_INST...${RESET}\n"
install -d "$SHARE_INST/quark/data"
cp -r quark/data/* "$SHARE_INST/quark/data/"

printf "${AZUL}[4/4] Configurando esquemas GSettings...${RESET}\n"
if [ -f "quark/data/schemas/julio.github.quark.gschema.xml" ]; then
    # GLib SOLO lee de /usr/share/glib-2.0/schemas
    install -d "$SCHEMA_SYS"
    cp quark/data/schemas/julio.github.quark.gschema.xml "$SCHEMA_SYS/"
    
    if command -v glib-compile-schemas >/dev/null 2>&1; then
        glib-compile-schemas "$SCHEMA_SYS"
        printf "${VERDE}Esquemas de GSettings compilados en $SCHEMA_SYS.${RESET}\n"
    else
        printf "${ROJO}[Aviso] glib-compile-schemas no encontrado.${RESET}\n"
    fi
fi

printf "\n${VERDE}¡Instalación del Ecosistema Átomo completada con éxito!${RESET}\n"
printf "Prueba ejecutando: ${AZUL}atomo${RESET}\n"