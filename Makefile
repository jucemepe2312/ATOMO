# Makefile Maestro del Ecosistema Átomo
CC      = gcc
CFLAGS  = -Wall -Wextra -O2
BINDIR  = bin

# Prefijos de instalación
PREFIX  ?= /usr/local
BIN_INST = $(PREFIX)/bin
SHARE_INST = $(PREFIX)/share/atomo

# Flags de dependencias externas
GTK4    = $(shell pkg-config --cflags --libs gtk4)
GSV     = $(shell pkg-config --cflags --libs gtksourceview-5)
ADWAITA = $(shell pkg-config --exists libadwaita-1 && echo "-DHAVE_LIBADWAITA" && pkg-config --cflags --libs libadwaita-1)
VTE     = $(shell pkg-config --cflags --libs vte-2.91-gtk4)
NCURSES = -lncurses

QUARK_SRCS = \
	quark/src/main.c \
	quark/src/core/quark_app.c \
	quark/src/core/quark_doc.c \
	quark/src/core/quark_formato.c \
	quark/src/core/quark_paths.c \
	quark/src/core/quark_search.c \
	quark/src/config/config.c \
	quark/src/themes/palette_m3.c \
	quark/src/themes/theme_manager.c \
	quark/src/terminal/terminal_fermion.c \
	quark/src/ui/preferences_dialog.c \
	quark/src/ui/explorer.c \
	quark/src/ui/search_panel.c \
	quark/src/ui/window.c

# El target 'all' compila todo, pero no depende de 'atomo' y 'launcher' a la vez
all: $(BINDIR) atomo quark neutron pion gluon muon photon tachyon neutrino

$(BINDIR):
	@mkdir -p $(BINDIR)

# --- Reglas específicas ---
atomo: src/launcher.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/atomo -lncurses

quark: $(QUARK_SRCS) quark/data/schemas/gschemas.compiled | $(BINDIR)
	$(CC) $(CFLAGS) -Wno-unused-parameter -Iquark/src -DQUARK_DATADIR=\"/usr/local/share/atomo/quark/data\" $(QUARK_SRCS) -o $(BINDIR)/quark $(GTK4) $(GSV) $(ADWAITA) $(VTE) -lm
quark/data/schemas/gschemas.compiled: quark/data/schemas/julio.github.quark.gschema.xml
	@command -v glib-compile-schemas >/dev/null 2>&1 && glib-compile-schemas quark/data/schemas || true

neutron: neutron/src/neutrontui.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/neutron $(shell pkg-config --cflags --libs openssl) -lncurses

pion: pion/src/pion.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/pion

gluon: gluon/src/gluon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/gluon $(shell pkg-config --cflags --libs openssl)

muon: muon/src/muon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/muon

photon: photon/src/photon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/photon -lncurses

tachyon: tachyon/src/tachyon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/tachyon -lncurses

neutrino: neutrino/src/neutrino.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/neutrino

graviton: src/graviton.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/graviton
	
kaon: kaon/src/kaon.c | $(BINDIR)
	$(CC) $(CFLAGS) $< -o $(BINDIR)/kaon


# --- Instalación ---
install: all
	@echo "Instalando binarios en $(BIN_INST)..."
	install -d $(DESTDIR)$(BIN_INST)
	@for bin in $(BINDIR)/*; do \
		if [ -f "$$bin" ]; then \
			install -m 755 "$$bin" $(DESTDIR)$(BIN_INST)/$$(basename "$$bin"); \
			echo " -> Instalado: $$(basename "$$bin")"; \
		fi; \
	done

	@echo "Instalando recursos de Quark en $(SHARE_INST)..."
	rm -rf $(DESTDIR)$(SHARE_INST)/quark/data
	install -d $(DESTDIR)$(SHARE_INST)/quark/data
	cp -r quark/data/* $(DESTDIR)$(SHARE_INST)/quark/data/

	@echo "Instalando y compilando esquemas GSettings..."
	install -d $(DESTDIR)/usr/share/glib-2.0/schemas
	install -m 644 quark/data/schemas/julio.github.quark.gschema.xml $(DESTDIR)/usr/share/glib-2.0/schemas/
	glib-compile-schemas $(DESTDIR)/usr/share/glib-2.0/schemas/
	install -Dm644 quark/data/quark.desktop $(DESTDIR)$(PREFIX)/share/applications/julio.github.quark.desktop

	@echo "¡Instalación completa! Prueba con: atomo"
# --- Limpieza ---
clean:
	rm -rf $(BINDIR)

# --- Ejecución directa ---
run: atomo
	./$(BINDIR)/atomo

.PHONY: all clean run install atomo quark neutron pion gluon muon photon tachyon neutrino graviton kaon
