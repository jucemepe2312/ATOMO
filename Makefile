# Makefile Maestro del Ecosistema Átomo
CC      = gcc
CFLAGS  = -Wall -Wextra -O2
BINDIR  = bin

# Flags de dependencias externas
GTK4    = $(shell pkg-config --cflags --libs gtk4)
GSV     = $(shell pkg-config --cflags --libs gtksourceview-5)
NCURSES = -lncurses

all: $(BINDIR) atomo quark fermion neutron electron gluon muon photon tachyon neutrino

$(BINDIR):
	@mkdir -p $(BINDIR)

# --- Reglas específicas para cada proyecto ---

atomo: src/launcher.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/atomo

quark: quark/src/quarkgtk.c quarkgtk/src/quark_formato.c | $(BINDIR)
	$(CC) $(CFLAGS) $^ -o $(BINDIR)/quark $(GTK4) $(GSV)

neutron: neutron/src/neutrontui.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/neutron

electron: electron/src/electron.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/electron

gluon: gluon/src/gluon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/gluon $(shell pkg-config --cflags --libs openssl)

muon: muon/src/muon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/muon

photon: photon/src/photon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/photon

tachyon: tachyon/src/tachyon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/tachyon

neutrino: neutrino/src/neutrino.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/neutrino

# --- Limpieza ---
clean:
	rm -rf $(BINDIR)

# --- Ejecución directa ---
run: atomo
	./$(BINDIR)/atomo

.PHONY: all clean run atomo quark fermion neutron electron gluon muon photon tachyon neutrino