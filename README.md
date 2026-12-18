
# Átomo
 
**Pequeñas partículas, grandes herramientas.**
 
Átomo es un ecosistema de herramientas de sistema para GNU/Linux, escrito principalmente en C e inspirado en la física de partículas. La idea es sencilla: utilidades ligeras, rápidas y honestas, que te den control real sobre tu sistema sin arrastrar frameworks pesados que nadie pidió.

 <img width="1906" height="1017" alt="Screenshot_2026-12-17-202243.png" src="https://github.com/user-attachments/assets/b149c81d-d4b9-4e27-85b2-670bea72dd1f" />
 
Cada herramienta vive por su cuenta, pero todas comparten una misma arquitectura, un Makefile maestro y un instalador global. Desde buscar texto en tus archivos o espiar el tráfico de tu red, hasta editar código o desensamblar instrucciones x86, aquí encontrarás piezas pequeñas que hacen bien una sola cosa.
 
---
 
## Tabla de contenidos
 
- [El ecosistema](#el-ecosistema)
- [Una herramienta, una partícula](#una-herramienta-una-partícula)
- [Estructura del proyecto](#estructura-del-proyecto)
- [Requisitos](#requisitos)
- [Compilación](#compilación)
- [Instalación](#instalación)
- [Filosofía de desarrollo](#filosofía-de-desarrollo)
- [Seguridad y permisos](#seguridad-y-permisos)
- [Contribuciones](#contribuciones)
- [Licencia](#licencia)
- [Autor](#autor)
---
 
## El ecosistema
 
Cada componente tiene personalidad propia y un trabajo bien definido. Conócelos:
 
| Herramienta | Categoría | ¿Qué hace? |
|-------------|-----------|------------|
| **Átomo** | Launcher | El centro de todo. Una interfaz TUI desde la que accedes y ejecutas el resto de las herramientas. |
| **Graviton** | Sistema | El ayudante discreto del launcher. Vive dentro de `src/` junto a Átomo. |
| **Electron** | Búsqueda | Buscador recursivo de texto, inspirado en `grep`. Encuentra lo que buscas en todo un árbol de carpetas. |
| **Gluon** | Seguridad | Verifica la integridad de tus archivos con hashes SHA-256. Para que nada cambie sin que lo sepas. |
| **Muon** | Desarrollo | Desensamblador x86 para analizar instrucciones de código máquina y ver qué hay debajo del capó. |
| **Neutrino** | Redes | Sniffer de red para capturar y analizar paquetes de forma básica. |
| **Neutron** | Almacenamiento | Graba imágenes ISO en dispositivos de almacenamiento extraíbles. |
| **Photon** | Rendimiento | Benchmark para medir la velocidad de tu procesador y de tu disco. |
| **Quark** | Desarrollo | Editor de texto ligero basado en GTK4, pensado para programar y editar archivos con comodidad. |
| **Tachyon** | Redes | Monitor de tráfico de red en tiempo real. |
 
---
 
## Una herramienta, una partícula
 
Los nombres no son casualidad. Cada herramienta representa una partícula distinta de un mismo universo: piezas independientes, pequeñas y con un propósito claro, que juntas forman algo más grande. Si conoces un poco de física, seguro que le encontrarás sentido a cada nombre; y si no, también funciona.
 
---
 
## Estructura del proyecto
 
Así se organiza el repositorio:
 
```text
ATOMO/
├── bin/                # Binarios compilados (ignorados por Git)
├── src/                # Código fuente de Átomo y Graviton
├── electron/           # Buscador recursivo de texto
├── gluon/              # Verificador de hashes SHA-256
├── muon/               # Desensamblador x86
├── neutrino/           # Sniffer de red
├── neutron/            # Grabador de imágenes ISO
├── photon/             # Benchmark de CPU y disco
├── quark/              # Editor de texto GTK4
├── tachyon/            # Monitor de tráfico de red
├── .gitignore          # Archivos y directorios ignorados
├── install.sh          # Instalador global
├── Makefile            # Sistema de compilación maestro
└── README.md           # Este documento
```
 
---
 
## Requisitos
 
Átomo está pensado para sistemas GNU/Linux modernos. Antes de compilar, asegúrate de tener a mano:
 
- Linux
- GCC o Clang
- GNU Make
- pkg-config
- GTK4 (para Quark)
- GtkSourceView 5 (para Quark, si está habilitado)
- OpenSSL (para Gluon)
- ncurses (para las herramientas con interfaz TUI)
### Instalar las dependencias
 
**Arch Linux / Manjaro**
 
```bash
sudo pacman -S base-devel gtk4 gtksourceview5 openssl ncurses pkgconf
```
 
**Debian / Ubuntu**
 
```bash
sudo apt update
 
sudo apt install \
    build-essential \
    make \
    pkg-config \
    libgtk-4-dev \
    libgtksourceview-5-dev \
    libssl-dev \
    libncurses-dev
```
 
---
 
## Compilación
 
Átomo usa un Makefile maestro en la raíz del repositorio. Con él puedes compilar todo de una sola vez o elegir solo las herramientas que te interesen.
 
### 1. Clona el repositorio
 
```bash
git clone https://github.com/jucemepe2312/ATOMO.git
cd ATOMO
```
 
### 2. Compila todo el ecosistema
 
```bash
make
```
 
Los ejecutables quedarán en el directorio `bin/`.
 
### 3. O compila solo lo que necesitas
 
No hace falta reconstruir todo si solo quieres una pieza:
 
```bash
make atomo
make electron
make gluon
make muon
make neutrino
make neutron
make photon
make quark
make tachyon
```
 
> **Nota:** los objetivos disponibles dependen de las reglas definidas en el Makefile.
 
### 4. Limpia cuando quieras empezar de cero
 
Para borrar los binarios y los archivos temporales de compilación:
 
```bash
make clean
```
 
---
 
## Instalación
 
Átomo incluye un instalador global que copia los ejecutables compilados a `/usr/local/bin/`, para que puedas usarlos desde cualquier terminal.
 
Primero compila el proyecto:
 
```bash
make
```
 
Después ejecuta el instalador:
 
```bash
chmod +x install.sh
sudo ./install.sh
```
 
Listo. Mientras `/usr/local/bin/` esté en tu variable `PATH`, podrás llamar a cada herramienta directamente por su nombre.
 
---
 
## Filosofía de desarrollo
 
Átomo se construye alrededor de cinco ideas que guían cada decisión técnica.
 
### 1. C como lenguaje principal
 
C da rendimiento, control total de la memoria y una conexión directa con el sistema operativo. Es el lenguaje con el que mejor se entiende lo que ocurre en la máquina, y por eso es el corazón del proyecto.
 
### 2. Bajo nivel, siempre que tenga sentido
 
Cuando es apropiado, se prefieren las interfaces nativas de Linux y los mecanismos POSIX:
 
- `read()` y `write()`
- `fork()` y `exec()`
- `pipe()` y descriptores de archivo
- `/proc` y `/sys`
- Interfaces POSIX y llamadas al sistema
### 3. Modularidad
 
Cada herramienta tiene una responsabilidad concreta. Se pueden compilar, ejecutar y mantener de forma independiente, sin enredos entre componentes.
 
### 4. Ligereza y eficiencia
 
Menos memoria, menos tiempo de ejecución y menos dependencias externas, sin renunciar a la funcionalidad. Si algo se puede hacer simple, se hace simple.
 
### 5. Privacidad
 
Aquí no hay cuentas, ni servicios en la nube, ni telemetría. Las herramientas funcionan de forma local, salvo aquellas que por su propia naturaleza necesitan hablar con la red.
 
---
 
## Seguridad y permisos
 
Algunas herramientas tocan recursos delicados del sistema y pueden necesitar permisos especiales:
 
| Herramienta | A tener en cuenta |
|-------------|-------------------|
| **Neutrino** | Puede requerir privilegios elevados o capacidades especiales para capturar paquetes de red. |
| **Neutron** | Necesita permisos de escritura sobre el dispositivo de almacenamiento de destino. |
| **Tachyon** | Consulta interfaces y estadísticas de red del sistema. |
 
> **Importante:** ejecuta cada herramienta únicamente con los permisos que necesita. Y antes de escribir en cualquier dispositivo, revisa dos veces que elegiste el correcto. Una ISO grabada en el disco equivocado no tiene vuelta atrás.
 
---
 
## Contribuciones
 
Las contribuciones son muy bienvenidas, sea para mejorar una herramienta, corregir un error o proponer un componente nuevo. Para colaborar:
 
1. Haz un **fork** del repositorio.
2. Crea una **rama** para tus cambios.
3. Implementa tus modificaciones y pruébalas.
4. Envía un **Pull Request** con una descripción clara de lo que hiciste y por qué.
Te pedimos que respetes el espíritu del proyecto: código eficiente, modular, legible y con dependencias bien justificadas.
 
---
 
## Licencia
 
Cada componente del ecosistema puede tener su propia licencia. Consulta los archivos `LICENSE` de cada subcarpeta para conocer las condiciones de uso, modificación y distribución.
 
---
 
## Autor
 
Hecho con cariño y mucho C por [jucemepe2312](https://github.com/jucemepe2312).
 
**Átomo: pequeñas partículas, grandes herramientas.**
