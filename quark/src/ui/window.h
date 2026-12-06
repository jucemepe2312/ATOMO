/*
 * window.h - Ventana principal de Quark.
 */
#ifndef QUARK_WINDOW_H
#define QUARK_WINDOW_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

typedef struct _QuarkWindowCtx QuarkWindowCtx;

/**
 * quark_window_create:
 * @app: #GtkApplication propietaria
 *
 * Construye la ventana principal de Quark, monta el explorador,
 * la terminal Fermion, las acciones y aplica la configuración inicial.
 *
 * Returns: (transfer full) (nullable): contexto de la ventana o %NULL si falla la UI.
 */
QuarkWindowCtx* quark_window_create(GtkApplication* app);

/**
 * quark_window_get_widget:
 * @w: #QuarkWindowCtx
 *
 * Returns: (transfer none) (nullable): #GtkWindow subyacente.
 */
GtkWindow* quark_window_get_widget(QuarkWindowCtx* w);

/**
 * quark_window_open_path:
 * @w: #QuarkWindowCtx
 * @file: archivo o carpeta a abrir en Quark
 */
void quark_window_open_path(QuarkWindowCtx* w, GFile* file);

/**
 * quark_window_free:
 * @w: #QuarkWindowCtx a liberar al cerrar la aplicación
 */
void quark_window_free(QuarkWindowCtx* w);

G_END_DECLS

#endif /* QUARK_WINDOW_H */
