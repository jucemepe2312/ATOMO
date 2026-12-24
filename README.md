# Atomo

**Small particles, big tools.**

Atomo is an ecosystem of system tools for GNU/Linux, written mainly in C and inspired by particle physics. The idea is simple: light, fast, honest utilities that give you real control over your system without dragging in heavy frameworks nobody asked for.

Each tool lives on its own, but they all share one architecture, a master Makefile and a global installer. From searching text in your files or spying on your network traffic to editing code or disassembling x86 instructions, you'll find small pieces here that do one thing well.

---

## Table of contents

- [The ecosystem](#the-ecosystem)
- [One tool, one particle](#one-tool-one-particle)
- [Screenshots](#screenshots)
- [Project structure](#project-structure)
- [Requirements](#requirements)
- [Building](#building)
- [Installation](#installation)
- [Usage](#usage)
- [Technical details](#technical-details)
- [Development philosophy](#development-philosophy)
- [Security and permissions](#security-and-permissions)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [License](#license)
- [Author](#author)

---

## The ecosystem

Each component has its own personality and a well-defined job. Meet them:

| Tool | Category | What it does |
|------|----------|--------------|
| **Atomo** | Launcher | The center of it all. A TUI from which you access and run the other tools. |
| **Graviton** | System | The launcher's quiet helper. Rebuilds and updates Atomo from a local clone. |
| **Pion** | Search | Recursive text search, inspired by `grep`. Finds what you're looking for across a whole directory tree. |
| **Gluon** | Security | Checks file integrity with SHA-256 hashes, so nothing changes without you knowing. |
| **Kaon** | System | Metadata inspector: type, size, permissions, ownership, modification time and inode. |
| **Muon** | Development | x86 disassembler for analyzing machine code and seeing what's under the hood. |
| **Neutrino** | Networking | Network sniffer for basic packet capture and analysis. |
| **Neutron** | Storage | Writes ISO images to removable storage devices. |
| **Photon** | Performance | Benchmark for CPU and disk speed. |
| **Quark** | Development | Lightweight GTK4 text editor, built for comfortable programming and file editing. |
| **Tachyon** | Networking | Real-time network traffic monitor. |

---

## One tool, one particle

The names are no accident. Each tool stands for a different particle of the same universe: independent, small pieces with a clear purpose that together form something bigger. If you know some physics, you'll see the logic behind each name. If you don't, it works anyway.

---

## Screenshots

<p align="center">
  <img src="https://github.com/user-attachments/assets/0594f5d8-8c97-4da7-813c-6343866fdefc" alt="Atomo main screenshot" width="100%">
</p>

Screenshots of other tools (Quark, Photon, Tachyon and others) can be added here.

---

## Project structure

This is how the repository is organized:

```text
ATOMO/
├── bin/                # Compiled binaries (ignored by Git)
├── src/                # Atomo launcher source
├── graviton/           # Rebuild and update helper
├── pion/               # Recursive text search
├── gluon/              # SHA-256 hash verifier
├── kaon/               # File metadata inspector
├── muon/               # x86 disassembler
├── neutrino/           # Network sniffer
├── neutron/            # ISO image writer
├── photon/             # CPU and disk benchmark
├── quark/              # GTK4 text editor
├── tachyon/            # Network traffic monitor
├── packaging/aur/      # PKGBUILD and .SRCINFO
├── docs/               # Project website
├── .gitignore          # Ignored files and directories
├── install.sh          # Global installer
├── Makefile            # Master build system
└── README.md           # This document
```

---

## Requirements

Atomo targets modern GNU/Linux systems. Before building, make sure you have:

- Linux
- GCC or Clang
- GNU Make
- pkg-config
- Git
- GTK4 (for Quark)
- GtkSourceView 5 (for Quark)
- VTE for GTK4 (for Quark's Fermion terminal)
- libadwaita (optional, used by Quark if present at build time)
- OpenSSL (for Gluon and Neutron)
- ncurses (for the TUI tools)

### Installing the dependencies

**Arch Linux / Manjaro**

```bash
sudo pacman -S base-devel git gtk4 gtksourceview5 vte4 libadwaita openssl ncurses pkgconf
```

**Debian / Ubuntu**

```bash
sudo apt update

sudo apt install \
    build-essential \
    git \
    pkg-config \
    libgtk-4-dev \
    libgtksourceview-5-dev \
    libvte-2.91-gtk4-dev \
    libadwaita-1-dev \
    libssl-dev \
    libncurses-dev
```

---

## Building

Atomo uses a master Makefile at the root of the repository. You can build everything at once or only the tools you want.

### 1. Clone the repository

```bash
git clone https://github.com/jucemepe2312/ATOMO.git
cd ATOMO
```

### 2. Build the whole ecosystem

```bash
make
```

Executables are placed in `bin/`.

### 3. Or build only what you need

```bash
make atomo
make pion
make gluon
make kaon
make muon
make neutrino
make neutron
make photon
make quark
make tachyon
make graviton
```

> **Note:** `make` does not build Graviton. Build it with `make graviton`.

### 4. Clean when you want to start over

```bash
make clean
```

---

## Installation

There are three ways to install Atomo.

### From source

```bash
make
sudo make install
```

This installs the binaries to `/usr/local/bin`, Quark's resources to `/usr/local/share/atomo`, its desktop entry to `/usr/local/share/applications`, and its GSettings schema to `/usr/share/glib-2.0/schemas`.

The repository also includes `install.sh` (`sudo ./install.sh`), which rebuilds and installs the binaries, Quark's resources and the schema.

### From the local PKGBUILD (Arch Linux)

The package files are in `packaging/aur/`. Run `makepkg` as a regular user:

```bash
git clone https://github.com/jucemepe2312/ATOMO.git
cd ATOMO/packaging/aur
makepkg -si
```

The package is named `atomo`. It installs binaries to `/usr/bin` and Quark's resources to `/usr/share/atomo`.

> **Note:** the `PKGBUILD` fetches the source from GitHub. Uncommitted or unpushed local changes are not included.

### From the AUR

AUR account registration is temporarily closed for security reasons, so `atomo` has not been published there yet. It will be once registration reopens. Until then, use the local `PKGBUILD` in `packaging/aur/`.

---

## Usage

Start the launcher:

```bash
atomo
```

Use the arrow keys and Enter to run the other tools. The launcher menu is currently in Spanish.

Each tool can also be run directly:

| Tool | Command | Notes |
|------|---------|-------|
| Atomo | `atomo` | Launcher |
| Quark | `quark file.c` | Opens a file in the editor |
| Neutron | `sudo neutron` | Requires root |
| Neutrino | `sudo neutrino` | Requires root or `CAP_NET_RAW` |
| Pion | `pion . word` | Directory first, then the word. Use `pion -i . word` to ignore case |
| Gluon | `gluon file` | Prints the SHA-256 hash |
| Gluon | `gluon file hash` | Verifies the file against a hash |
| Kaon | `kaon path` | Shows a file's or directory's metadata |
| Muon | `muon binary` | x86 disassembly |
| Photon | `photon` | CPU and disk benchmark |
| Tachyon | `tachyon interface` | For example, `tachyon eth0`. List interfaces with `ip link` |
| Graviton | `./bin/graviton` | Run from the repository after `make graviton` |

> **Warning:** Graviton works on `~/ATOMO`. Its update option runs `git reset --hard origin/main`, which discards uncommitted changes and local commits on the current branch.

---

## Technical details

- **Language:** plain C, with a preference for POSIX and native Linux interfaces.
- **System interfaces:** `read`/`write` for I/O, `stat` for file metadata (Kaon), `fork`/`exec` and `pipe` for processes and communication, `/proc` and `/sys` for system information. Tachyon reads from `/proc/net`; Neutron detects removable drives through `/sys/block`.
- **TUI:** built with ncurses (Atomo, Graviton, Neutron, Photon, Tachyon).
- **GUI:** GTK4 with GtkSourceView 5, used only by Quark. Fermion is built on VTE.
- **Cryptography:** OpenSSL for SHA-256 in Gluon and Neutron.
- **Networking:** Neutrino captures with an `AF_PACKET` raw socket and parses IPv4 TCP and UDP traffic.

---

## Development philosophy

Atomo is built around five ideas that guide every technical decision.

### 1. C as the main language

C gives performance, full control over memory and a direct connection to the operating system. It is the language that best shows what happens inside the machine, which is why it is the heart of the project.

### 2. Low level, whenever it makes sense

Where appropriate, native Linux interfaces and POSIX mechanisms are preferred:

- `read()` and `write()`
- `fork()` and `exec()`
- `pipe()` and file descriptors
- `/proc` and `/sys`
- POSIX interfaces and system calls

### 3. Modularity

Each tool has one concrete responsibility. They can be built, run and maintained independently, with no tangles between components.

### 4. Lightness and efficiency

Less memory, less runtime and fewer external dependencies, without giving up functionality. If something can be done simply, it is done simply.

### 5. Privacy

No accounts, no cloud services, no telemetry. The tools run locally, except those that by their nature need to talk to the network.

---

## Security and permissions

Some tools touch sensitive system resources and may need special permissions:

| Tool | Keep in mind |
|------|--------------|
| **Neutrino** | May require elevated privileges or special capabilities to capture network packets. |
| **Neutron** | Needs write access to the target storage device. |
| **Tachyon** | Reads network interfaces and statistics from the system. |

> **Important:** run each tool only with the permissions it needs. Before writing to any device, check twice that you picked the right one. An ISO written to the wrong disk cannot be undone.

---

## Roadmap

- **Neutrino:** BPF filters.

---

## Contributing

Contributions are very welcome, whether to improve a tool, fix a bug or propose a new component. To contribute:

1. **Fork** the repository.
2. Create a **branch** for your changes.
3. Implement and test your changes.
4. Send a **Pull Request** with a clear description of what you did and why.

Please respect the spirit of the project: efficient, modular, readable code with well-justified dependencies.

---

## License

Each component of the ecosystem may have its own license. Check the `LICENSE` file in each subfolder for the terms of use, modification and distribution.

---

## Author

Made with care and a lot of C by [jucemepe2312](https://github.com/jucemepe2312).

**Atomo: small particles, big tools.**
