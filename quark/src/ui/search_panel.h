/*
 * search_panel.h - Panel de búsqueda recursiva estilo grep/VS Code para Quark.
 */
#ifndef QUARK_SEARCH_PANEL_H
#define QUARK_SEARCH_PANEL_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define QUARK_TYPE_SEARCH_PANEL (quark_search_panel_get_type())
G_DECLARE_FINAL_TYPE(QuarkSearchPanel, quark_search_panel, QUARK, SEARCH_PANEL, GtkBox)

/**
 * quark_search_panel_new:
 *
 * Crea el panel de búsqueda recursiva en proyecto (`Ctrl+H`).
 * Emite las señales `open-match(GFile* file, gint line, gint col)` y
 * `request-close()`.
 *
 * Returns: (transfer full): nuevo widget #QuarkSearchPanel.
 */
GtkWidget* quark_search_panel_new(void);

/**
 * quark_search_panel_set_root_dir:
 * @self: #QuarkSearchPanel
 * @dir: (nullable): carpeta raíz del proyecto donde buscar
 */
void quark_search_panel_set_root_dir(QuarkSearchPanel* self, GFile* dir);

/**
 * quark_search_panel_focus_entry:
 * @self: #QuarkSearchPanel
 *
 * Enfoca el campo de búsqueda y selecciona su texto actual.
 */
void quark_search_panel_focus_entry(QuarkSearchPanel* self);

G_END_DECLS

#endif /* QUARK_SEARCH_PANEL_H */
