# Kaon

**File metadata at a glance.**

Kaon is the metadata inspector of the [Atomo](../README.md) ecosystem. Give it a path and it prints what the filesystem knows about it. It is a single C file with no external dependencies.

## Usage

```bash
kaon <file or directory>
```

Example (the output is currently in Spanish):

```text
$ kaon notes.txt
Archivo regular
Tamaño: 1204 bytes
Permisos: 0644
Dueño: user (1000)
Grupo: user (1000)
Modificación: 2026-12-23 10:15:42
Inodo: 1835021
Enlaces: 1
```

## What it reports

| Field | Meaning |
|-------|---------|
| Type | `Archivo regular` (regular file) or `Directorio` (directory) |
| `Tamaño` | Size in bytes |
| `Permisos` | Read, write and execute bits, in octal |
| `Dueño` | Owner name and UID |
| `Grupo` | Group name and GID |
| `Modificación` | Last content modification, in local time |
| `Inodo` | Inode number |
| `Enlaces` | Number of hard links |

## Building

From the `ATOMO` root:

```bash
make kaon
./bin/kaon README.md
```

Or compile it on its own:

```bash
gcc -Wall -Wextra -O2 kaon/src/kaon.c -o kaon
```

## Current limitations

- Symbolic links are followed: Kaon reports the target's metadata, not the link's.
- Other file types (devices, FIFOs, sockets) get no type line.
- The setuid, setgid and sticky bits are not shown.
- It accepts one path per run.
- If the path cannot be read, it prints an error but still exits with status `0`.

## How it works

Kaon calls `stat()` and resolves user and group names with `getpwuid()` and `getgrgid()`. A name that cannot be resolved is shown as `?`.
