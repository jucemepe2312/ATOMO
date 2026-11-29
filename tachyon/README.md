# Tachyon

Monitor de red en C para Linux. Lee `/proc/net/dev`, `/proc/net/route` y `/proc/net/fib_trie` para mostrar IP, gateway y velocidad en tiempo real.

Parte del ecosistema de herramientas de sistema con temática de física de partículas: **Quark**, **Neutron**, **Photon**, **Tachyon**, **Gluon**, **Electron**, **Átomo**.

## ¿Qué muestra?

- **Interfaces de red:** nombre, IP asignada, estado.
- **Gateway:** ruta por defecto (leída de `/proc/net/route`).
- **Velocidad:** bytes recibidos/enviados por segundo, calculados por diferencia entre muestras.

## 🛠️ Requisitos

- **GCC** o **Clang**
- **Linux** (usa `/proc`, que es específico de Linux)

### Instalación de dependencias

**Arch Linux / Manjaro:**
```bash
sudo pacman -S base-devel