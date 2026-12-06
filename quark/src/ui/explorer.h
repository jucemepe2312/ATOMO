/*
 * explorer.h - Explorador de archivos lateral con menú contextual y operaciones GIO.
 */
#ifndef QUARK_EXPLORER_H
#define QUARK_EXPLORER_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

typedef struct _QuarkExplorer QuarkExplorer;

typedef struct
{
    void (*open_file)(GFile* file, gpointer user_data);
    void (*folder_changed)(GFile* dir, gpointer user_data);
    void (*file_relocated)(GFile* old_file, GFile* new_file, gpointer user_data);
    void (*file_trashed)(GFile* file, gpointer user_data);
    void (*status_message)(const char* msg, gpointer user_data);
    void (*error_message)(const char* title, const char* detail, gpointer user_data);
} QuarkExplorerCallbacks;

/**
 * quark_explorer_new:
 * @win: ventana principal donde registrar acciones `win.arbol-*`
 * @builder: #GtkBuilder con los widgets del explorador y `dlg_nombre`
 * @cbs: callbacks hacia la ventana/editor
 * @user_data: datos de usuario para @cbs
 *
 * Returns: (transfer full): instancia del controlador del explorador.
 */
QuarkExplorer* quark_explorer_new(GtkWindow* win,
                                  GtkBuilder* builder,
                                  const QuarkExplorerCallbacks* cbs,
                                  gpointer user_data);

/**
 * quark_explorer_free:
 * @exp: instancia a liberar
 */
void quark_explorer_free(QuarkExplorer* exp);

/**
 * quark_explorer_set_folder:
 * @exp: #QuarkExplorer
 * @dir: carpeta raíz a mostrar
 */
void quark_explorer_set_folder(QuarkExplorer* exp, GFile* dir);

/**
 * quark_explorer_get_folder:
 * @exp: #QuarkExplorer
 *
 * Returns: (transfer none) (nullable): carpeta actual abierta.
 */
GFile* quark_explorer_get_folder(QuarkExplorer* exp);

G_END_DECLS

#endif /* QUARK_EXPLORER_H */
