
# Graviton

Gestor interactivo en `ncurses` para compilar, actualizar y reinstalar los componentes del ecosistema [Átomo](../README.md).
<img width="1046" height="556" alt="Screenshot_2026-12-18-173511" src="https://github.com/user-attachments/assets/eb56963d-1898-41ff-a261-883570ceeb1c" />
## Propósito en Átomo

Ofrecer una interfaz TUI sencilla —accesible directamente o desde la opción 9 del lanzador `atomo`— para recompilar todo el monorepo, compilar un único subproyecto o sincronizar y reinstalar el repositorio desde `origin/main`.

## Requisitos

- Sistema GNU/Linux
- **GCC** o **Clang** y **GNU Make**
- **ncurses** (`libncurses-dev` / `ncurses`)
- **Git** y **sudo** (para la opción de reinstalación completa)
- El repositorio ubicado en `~/ATOMO`

## Compilación e instalación

El código fuente de Graviton reside en la raíz del monorepo (`../src/graviton.c`). Para compilarlo desde la raíz de [Átomo](../README.md):

```bash
make graviton
```

El ejecutable se genera en `bin/graviton`. Para instalar todo el ecosistema (incluido `graviton` una vez compilado) en `/usr/local/bin/`:

```bash
make all
make graviton
sudo make install
```

Compilación manual directa desde la raíz del repositorio:

```bash
gcc -Wall -Wextra -O2 src/graviton.c -o bin/graviton -lncurses
```

## Uso básico

```bash
./bin/graviton
```

O si está instalado en el `PATH` (o desde `atomo`):

```bash
graviton
```

Navega con las teclas de dirección `↑` / `↓` y confirma con `Enter` una de las cuatro opciones del menú:

1. **Compilar todo el ecosistema** — ejecuta `make` en `~/ATOMO/`.
2. **Compilar un solo proyecto** — solicita el nombre del objetivo (ej. `quark`, `neutron`, `muon`) y ejecuta `make <proyecto>` en `~/ATOMO/`.
3. **Reinstalar atomo por completo** — ejecuta `git fetch && git reset --hard origin/main` (o clona si no existe `~/ATOMO`), compila con `make` e instala con `sudo make install`.
4. **Salir** — cierra Graviton.

## Estructura de directorios

```text
ATOMO/
├── src/
│   └── graviton.c   # Código fuente TUI en ncurses de Graviton
└── graviton/
    └── README.md    # Este documento
```

## Licencia

Parte del monorepo [Átomo](../README.md). Consulta los archivos `LICENSE` del repositorio para conocer los términos de distribución bajo **GNU General Public License v3.0**.
