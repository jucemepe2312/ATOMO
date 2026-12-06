/*
 * quark_doc.h - Documento de código basado en GtkSourceView 5 para Quark.
 */
#ifndef QUARK_DOC_H
#define QUARK_DOC_H

#include <gtk/gtk.h>
#include <gtksourceview/gtksource.h>

G_BEGIN_DECLS

typedef struct
{
    GtkWidget* scr;
    GtkSourceView* view;
    GtkSourceBuffer* buffer;
    GtkSourceFile* sfile;
    GtkWidget* label;
    GtkSourceCompletionWords* words_provider;
} QuarkDoc;

/**
 * quark_doc_new:
 * @nb: #GtkNotebook donde añadir la pestaña del documento
 * @on_close_cb: callback al pulsar el botón cerrar o clic medio en la pestaña
 * @on_modified_cb: callback cuando cambia el estado modificado del buffer
 * @on_cursor_cb: callback cuando cambia la posición del cursor
 * @user_data: datos de usuario para los callbacks (típicamente la ventana)
 *
 * Crea un nuevo documento con configuración aplicada desde #QuarkConfig y
 * esquema desde #QuarkThemeManager.
 *
 * Returns: (transfer none): puntero al #QuarkDoc asociado a la página del notebook.
 */
QuarkDoc* quark_doc_new(GtkNotebook* nb,
                        GCallback on_close_cb,
                        GCallback on_modified_cb,
                        GCallback on_cursor_cb,
                        gpointer user_data);

/**
 * quark_doc_from_page:
 * @page: widget hijo del #GtkNotebook
 *
 * Returns: (transfer none) (nullable): #QuarkDoc asociado a @page.
 */
QuarkDoc* quark_doc_from_page(GtkWidget* page);

/**
 * quark_doc_apply_settings:
 * @doc: #QuarkDoc
 *
 * Reaplica en caliente las preferencias del editor (tabs, líneas, wrap,
 * autocompletado y esquema de color) desde #QuarkConfig y #QuarkThemeManager.
 */
void quark_doc_apply_settings(QuarkDoc* doc);

/**
 * quark_doc_is_modified:
 * @doc: #QuarkDoc
 *
 * Returns: %TRUE si el buffer tiene cambios sin guardar.
 */
gboolean quark_doc_is_modified(QuarkDoc* doc);

/**
 * quark_doc_is_pristine:
 * @doc: #QuarkDoc
 *
 * Returns: %TRUE si el documento está vacío, sin archivo asignado y sin modificar.
 */
gboolean quark_doc_is_pristine(QuarkDoc* doc);

/**
 * quark_doc_get_display_name:
 * @doc: #QuarkDoc
 *
 * Returns: (transfer full): nombre base del archivo o "Sin título".
 */
char* quark_doc_get_display_name(QuarkDoc* doc);

/**
 * quark_doc_update_tab_label:
 * @doc: #QuarkDoc
 *
 * Actualiza el texto y tooltip de la pestaña del documento.
 */
void quark_doc_update_tab_label(QuarkDoc* doc);

/**
 * quark_doc_detect_language:
 * @doc: #QuarkDoc
 *
 * Detecta y asigna el #GtkSourceLanguage según la ruta de `sfile`.
 */
void quark_doc_detect_language(QuarkDoc* doc);

/**
 * quark_doc_is_c_like:
 * @doc: #QuarkDoc
 *
 * Returns: %TRUE si el lenguaje actual del documento es C o C++.
 */
gboolean quark_doc_is_c_like(QuarkDoc* doc);

G_END_DECLS

#endif /* QUARK_DOC_H */
