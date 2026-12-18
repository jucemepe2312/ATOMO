# Neutron 


**Grabador de imágenes ISO en C puro para Linux.**

Neutron es una herramienta de terminal (TUI) escrita en C que permite grabar imágenes de disco (ISOs) en dispositivos USB de forma segura y sin depender de comandos externos como `dd`.
<img width="1146" height="620" alt="Screenshot_2026-12-18-173639" src="https://github.com/user-attachments/assets/04cd1dbb-6725-47bf-8c6a-f311e7688e5e" />
Parte del ecosistema de herramientas de sistema con temática de física de partículas: **Quark**, **Neutron**, **Photon**, **Tachyon**, **Gluon**, **Electron**, **Átomo**.

## ¿Qué hace diferente a Neutron?

- **Seguridad ante todo:** Filtra la lista de dispositivos leyendo `/sys/block/` para mostrar **solo memorias USB extraíbles** (verificando el archivo `removable`), evitando así que borres tu disco duro por accidente.
- **Lectura de MBR:** Antes de grabar, lee el sector de arranque (MBR) del USB para mostrar las particiones existentes y advertirte de lo que se va a borrar.
- **Bajo nivel:** Usa llamadas al sistema POSIX (`open`, `read`, `write`, `fsync`) para copiar los datos bloque por bloque, asegurando que la información llegue físicamente al dispositivo.
- **Sin dependencias externas:** Solo libc y POSIX. No necesita `dd`, `parted`, `lsblk` ni nada por el estilo.

## 🛠️ Requisitos

- **Linux** (funciona mejor en Arch/Manjaro).
- **GCC** o **Clang**.
- **Permisos de superusuario** (`sudo`) para escribir en `/dev/sdX`.

### Instalación de dependencias

**Arch Linux / Manjaro:**
```bash
sudo pacman -S base-devel
