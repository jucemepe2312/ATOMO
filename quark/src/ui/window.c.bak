/*
 * window.c - Controlador principal de la ventana de Quark.
 */
#include "window.h"
#include "explorer.h"
#include "preferences_dialog.h"
#include "search_panel.h"
#include "../config/config.h"
#include "../core/quark_doc.h"
#include "../core/quark_formato.h"
#include "../core/quark_paths.h"
#include "../terminal/terminal_fermion.h"
#include "../themes/theme_manager.h"

#include <string.h>

typedef void(*ContinuarCb)(gboolean ok, gpointer data);

typedef struct
{
    QuarkWindowCtx* w;
    GtkWidget* scr;
    GFile* target;
    ContinuarCb cb;
    gpointer data;
} SaveCtx;

struct _QuarkWindowCtx
{
    GtkApplication* app;
    GtkWindow* ventana;
    GtkNotebook* nb;
    GtkWidget* panel_izq;
    GtkLabel* lbl_pos;
    GtkLabel* lbl_lang;

    GtkWidget* paned;
    GtkWidget* sb_header;
    GtkWidget* scr_arbol;
    QuarkSearchPanel* search;
    gboolean en_busqueda;
    int paned_pos_previa;

    GFile* ir_archivo;
    int ir_linea;
    int ir_col;

    GHashTable* accels_guardados;
    gboolean accels_en_terminal;

    GtkWidget* paned_term;
    QuarkFermionPanel* fermion;
    gboolean fermion_pos_inicial;

    QuarkExplorer* explorer;
    GtkWidget* prefs_win;
    GtkWidget* btn_tema;

    QuarkConfig* cfg;
    QuarkThemeManager* tm;

    guint aviso_estado_id;
    gboolean aviso_clang_mostrado;
};

static QuarkDoc* doc_actual(QuarkWindowCtx* w);

static void crear_documento(QuarkWindowCtx* w);

static void guardar_doc(
    QuarkWindowCtx* w,
    QuarkDoc* doc,
    gboolean como,
    ContinuarCb cb,
    gpointer data);

static void actualizar_estado(QuarkWindowCtx* w);

static void mostrar_error(QuarkWindowCtx* w, const char* titulo, const char* detalle)
{
    GtkAlertDialog* d = gtk_alert_dialog_new("%s", titulo);
    gtk_alert_dialog_set_detail(d, detalle != NULL ? detalle : "");
    gtk_alert_dialog_show(d, w->ventana);
    g_object_unref(d);
}

static gboolean aviso_estado_expira(gpointer data)
{
    QuarkWindowCtx* w = data;
    w->aviso_estado_id = 0;
    actualizar_estado(w);
    return G_SOURCE_REMOVE;
}

static void aviso_estado(QuarkWindowCtx* w, const char* texto)
{
    if (w->lbl_pos == NULL)
    {
        return;
    }

    gtk_label_set_text(w->lbl_pos, texto);
    if (w->aviso_estado_id != 0)
    {
        g_source_remove(w->aviso_estado_id);
    }

    w->aviso_estado_id = g_timeout_add_seconds(6, aviso_estado_expira, w);
}

static QuarkDoc* doc_actual(QuarkWindowCtx* w)
{
    int i = gtk_notebook_get_current_page(w->nb);
    if (i < 0)
    {
        return NULL;
    }

    return quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
}

static void refrescar_ventana(QuarkWindowCtx* w)
{
    if (w->ventana == NULL || w->nb == NULL)
    {
        return;
    }

    QuarkDoc* d = doc_actual(w);
    if (d == NULL)
    {
        gtk_window_set_title(w->ventana, "Quark");
        return;
    }

    char* nombre = quark_doc_get_display_name(d);
    char* titulo = g_strdup_printf("%s%s — Quark", quark_doc_is_modified(d) ? "● " : "", nombre);
    gtk_window_set_title(w->ventana, titulo);
    g_free(titulo);
    g_free(nombre);
}

static void actualizar_estado(QuarkWindowCtx* w)
{
    if (w->lbl_pos == NULL || w->lbl_lang == NULL || w->nb == NULL)
    {
        return;
    }

    QuarkDoc* d = doc_actual(w);
    if (d == NULL)
    {
        gtk_label_set_text(w->lbl_pos, "");
        gtk_label_set_text(w->lbl_lang, "");
        return;
    }

    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(tb, &it, gtk_text_buffer_get_insert(tb));

    int tab_w = quark_config_get_tab_width(w->cfg);
    gboolean spaces = quark_config_get_insert_spaces(w->cfg);
    char* pos = g_strdup_printf("Ln %d, Col %d · %s %d",
        gtk_text_iter_get_line(&it) + 1,
        gtk_source_view_get_visual_column(d->view, &it) + 1,
        spaces ? "Esp" : "Tab",
        tab_w);
    gtk_label_set_text(w->lbl_pos, pos);
    g_free(pos);

    GtkSourceLanguage* lang = gtk_source_buffer_get_language(d->buffer);
    gtk_label_set_text(w->lbl_lang, lang != NULL ? gtk_source_language_get_name(lang) : "Texto plano");
}

static SaveCtx* save_ctx_new(QuarkWindowCtx* w, QuarkDoc* doc, ContinuarCb cb, gpointer data)
{
    SaveCtx* c = g_new0(SaveCtx, 1);
    c->w = w;
    c->scr = g_object_ref(doc->scr);
    c->cb = cb;
    c->data = data;
    return c;
}

static void save_ctx_free(SaveCtx* c)
{
    g_clear_object(&c->target);
    g_object_unref(c->scr);
    g_free(c);
}

static void quitar_pagina(QuarkWindowCtx* w, GtkWidget* scr)
{
    int idx = gtk_notebook_page_num(w->nb, scr);
    if (idx >= 0)
    {
        gtk_notebook_remove_page(w->nb, idx);
    }

    if (gtk_notebook_get_n_pages(w->nb) == 0)
    {
        crear_documento(w);
    }
}

static void confirmacion_lista(GObject* src, GAsyncResult* res, gpointer user_data)
{
    SaveCtx* c = user_data;
    QuarkDoc* doc = quark_doc_from_page(c->scr);
    int r = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(src), res, NULL);

    if (r == 1)
    {
        gtk_text_buffer_set_modified(GTK_TEXT_BUFFER(doc->buffer), FALSE);
        c->cb(TRUE, c->data);
    }
    else if (r == 2)
    {
        guardar_doc(c->w, doc, FALSE, c->cb, c->data);
    }
    else
    {
        c->cb(FALSE, c->data);
    }

    save_ctx_free(c);
}

static void pedir_confirmacion(QuarkWindowCtx* w, QuarkDoc* doc, ContinuarCb cb, gpointer data)
{
    char* nombre = quark_doc_get_display_name(doc);
    GtkAlertDialog* d = gtk_alert_dialog_new("¿Guardar los cambios en «%s»?", nombre);
    gtk_alert_dialog_set_detail(d, "Si no los guardas, se perderán.");
    const char * botones[] = {"Cancelar", "Descartar", "Guardar", NULL};
    gtk_alert_dialog_set_buttons(d, botones);
    gtk_alert_dialog_set_cancel_button(d, 0);
    gtk_alert_dialog_set_default_button(d, 2);

    SaveCtx* c = save_ctx_new(w, doc, cb, data);
    gtk_alert_dialog_choose(d, w->ventana, NULL, confirmacion_lista, c);

    g_object_unref(d);
    g_free(nombre);
}

typedef struct
{
    QuarkWindowCtx* w;
    GtkWidget* scr;
} CloseTabCtx;

static void tras_confirmar_pestana(gboolean ok, gpointer data)
{
    CloseTabCtx* ct = data;
    if (ok)
    {
        quitar_pagina(ct->w, ct->scr);
    }

    g_free(ct);
}

static void cerrar_doc(QuarkWindowCtx* w, QuarkDoc* doc)
{
    if (!quark_doc_is_modified(doc))
    {
        quitar_pagina(w, doc->scr);
        return;
    }

    int idx = gtk_notebook_page_num(w->nb, doc->scr);
    if (idx >= 0)
    {
        gtk_notebook_set_current_page(w->nb, idx);
    }

    CloseTabCtx* ct = g_new0(CloseTabCtx, 1);
    ct->w = w;
    ct->scr = doc->scr;
    pedir_confirmacion(w, doc, tras_confirmar_pestana, ct);
}

static void on_doc_cerrar_clicked(GtkButton* btn, gpointer user_data)
{
    QuarkWindowCtx* w = user_data;
    GtkWidget* scr = g_object_get_data(G_OBJECT(btn), "doc-scr");
    QuarkDoc* d = quark_doc_from_page(scr);
    if (d != NULL)
    {
        cerrar_doc(w, d);
    }
}

static void on_doc_modificado(GtkTextBuffer* tb, gpointer user_data)
{
    (void) tb;
    QuarkDoc* d = user_data;
    quark_doc_update_tab_label(d);
    GtkWidget* toplevel = GTK_WIDGET(gtk_widget_get_root(d->scr));
    QuarkWindowCtx* w = toplevel != NULL ? g_object_get_data(G_OBJECT(toplevel), "quark-wctx") : NULL;
    if (w != NULL)
    {
        refrescar_ventana(w);
    }
}

static void on_doc_cursor(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    actualizar_estado((QuarkWindowCtx*) user_data);
}

static void crear_documento(QuarkWindowCtx* w)
{
    QuarkDoc* doc = quark_doc_new(w->nb,
                                  G_CALLBACK(on_doc_cerrar_clicked),
        G_CALLBACK(on_doc_modificado),
        G_CALLBACK(on_doc_cursor),
        w);
    (void) doc;
    refrescar_ventana(w);
    actualizar_estado(w);
}

static void escritura_lista(GObject* src, GAsyncResult* res, gpointer user_data)
{
    SaveCtx* c = user_data;
    QuarkDoc* doc = quark_doc_from_page(c->scr);
    GError* err = NULL;
    gboolean ok = gtk_source_file_saver_save_finish(GTK_SOURCE_FILE_SAVER(src), res, &err);

    if (!ok)
    {
        mostrar_error(c->w, "No se pudo guardar el archivo", err ? err->message : NULL);
        g_clear_error(&err);
    }
    else
    {
        quark_doc_detect_language(doc);
        quark_doc_update_tab_label(doc);
        refrescar_ventana(c->w);
        actualizar_estado(c->w);
    }

    if (c->cb != NULL)
    {
        c->cb(ok, c->data);
    }

    save_ctx_free(c);
}

static void escribir_doc(SaveCtx* c)
{
    QuarkDoc* doc = quark_doc_from_page(c->scr);
    GtkSourceFileSaver* saver = gtk_source_file_saver_new_with_target(doc->buffer, doc->sfile,
        c->target);
    gtk_source_file_saver_set_flags(saver, GTK_SOURCE_FILE_SAVER_FLAGS_IGNORE_MODIFICATION_TIME);
    gtk_source_file_saver_save_async(saver, G_PRIORITY_DEFAULT, NULL, NULL, NULL, NULL, escritura_lista,
        c);
    g_object_unref(saver);
}

static void dialogo_guardar_listo(GObject* src, GAsyncResult* res, gpointer user_data)
{
    SaveCtx* c = user_data;
    GError* err = NULL;
    GFile* file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, &err);
    g_clear_error(&err);

    if (file == NULL)
    {
        if (c->cb != NULL)
        {
            c->cb(FALSE, c->data);
        }

        save_ctx_free(c);
        return;
    }

    c->target = file;
    escribir_doc(c);
}

static void guardar_doc(
    QuarkWindowCtx* w,
    QuarkDoc* doc,
    gboolean como,
    ContinuarCb cb,
    gpointer data)
{
    SaveCtx* c = save_ctx_new(w, doc, cb, data);
    GFile* loc = gtk_source_file_get_location(doc->sfile);

    if (!como && loc != NULL)
    {
        c->target = g_object_ref(loc);
        escribir_doc(c);
        return;
    }

    GtkFileDialog* dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, como ? "Guardar como" : "Guardar archivo");
    if (loc != NULL)
    {
        gtk_file_dialog_set_initial_file(dlg, loc);
    }
    else
    {
        gtk_file_dialog_set_initial_name(dlg, "sin_titulo.txt");
        GFile* folder = quark_explorer_get_folder(w->explorer);
        if (folder != NULL)
        {
            gtk_file_dialog_set_initial_folder(dlg, folder);
        }
    }

    gtk_file_dialog_save(dlg, w->ventana, NULL, dialogo_guardar_listo, c);
    g_object_unref(dlg);
}

typedef struct
{
    QuarkWindowCtx* w;
    GtkWidget* scr;
} LoadCtx;

/* Coloca el cursor en línea/columna (base 1) y deja el editor con el foco */
static void ir_a_posicion(QuarkDoc* doc, int linea, int col)
{
    GtkTextBuffer* tb = GTK_TEXT_BUFFER(doc->buffer);
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_line(tb, &it, MAX(linea - 1, 0));
    int n = gtk_text_iter_get_chars_in_line(&it);
    gtk_text_iter_set_line_offset(&it, CLAMP(col - 1, 0, MAX(n - 1, 0)));
    gtk_text_buffer_place_cursor(tb, &it);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(doc->view), gtk_text_buffer_get_insert(tb),
                                 0.1, TRUE, 0.5, 0.3);
    gtk_widget_grab_focus(GTK_WIDGET(doc->view));
}

/* Si había un salto pendiente a este archivo (desde el buscador), lo aplica */
static void aplicar_salto_pendiente(QuarkWindowCtx* w, QuarkDoc* doc)
{
    GFile* loc = gtk_source_file_get_location(doc->sfile);
    if (w->ir_archivo != NULL && loc != NULL && g_file_equal(loc, w->ir_archivo))
    {
        ir_a_posicion(doc, w->ir_linea, w->ir_col);
        g_clear_object(&w->ir_archivo);
    }
}

static void carga_lista(GObject* src, GAsyncResult* res, gpointer user_data)
{
    LoadCtx* lc = user_data;
    QuarkWindowCtx* w = lc->w;
    GtkWidget* scr = lc->scr;
    QuarkDoc* doc = quark_doc_from_page(scr);
    GError* err = NULL;

    gboolean ok = gtk_source_file_loader_load_finish(GTK_SOURCE_FILE_LOADER(src), res, &err);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(doc->view), TRUE);

    if (!ok)
    {
        mostrar_error(w, "No se pudo abrir el archivo", err ? err->message : NULL);
        g_clear_error(&err);
        gtk_source_file_set_location(doc->sfile, NULL);
        if (quark_doc_is_pristine(doc) && gtk_notebook_get_n_pages(w->nb) > 1)
        {
            quitar_pagina(w, scr);
        }
        else
        {
            quark_doc_update_tab_label(doc);
            refrescar_ventana(w);
        }
    }
    else
    {
        GtkTextIter inicio;
        gtk_text_buffer_get_start_iter(GTK_TEXT_BUFFER(doc->buffer), &inicio);
        gtk_text_buffer_place_cursor(GTK_TEXT_BUFFER(doc->buffer), &inicio);
        quark_doc_detect_language(doc);
        quark_doc_update_tab_label(doc);
        refrescar_ventana(w);
        actualizar_estado(w);
        aplicar_salto_pendiente(w, doc);
    }

    g_object_unref(scr);
    g_free(lc);
}

static void abrir_archivo(QuarkWindowCtx* w, GFile* file)
{
    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        QuarkDoc* d = quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
        GFile* loc = gtk_source_file_get_location(d->sfile);
        if (loc != NULL && g_file_equal(loc, file))
        {
            gtk_notebook_set_current_page(w->nb, i);
            return;
        }
    }

    QuarkDoc* doc = doc_actual(w);
    if (!quark_doc_is_pristine(doc))
    {
        crear_documento(w);
        doc = doc_actual(w);
    }

    gtk_source_file_set_location(doc->sfile, file);
    GtkSourceFileLoader* loader = gtk_source_file_loader_new(doc->buffer, doc->sfile);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(doc->view), FALSE);
    quark_doc_update_tab_label(doc);

    LoadCtx* lc = g_new0(LoadCtx, 1);
    lc->w = w;
    lc->scr = g_object_ref(doc->scr);
    gtk_source_file_loader_load_async(loader, G_PRIORITY_DEFAULT, NULL, NULL, NULL, NULL, carga_lista,
        lc);
    g_object_unref(loader);

    if (quark_explorer_get_folder(w->explorer) == NULL)
    {
        GFile* padre = g_file_get_parent(file);
        if (padre != NULL)
        {
            quark_explorer_set_folder(w->explorer, padre);
            g_object_unref(padre);
        }
    }
}

void quark_window_open_path(QuarkWindowCtx* w, GFile* f)
{
    g_return_if_fail(w != NULL && G_IS_FILE(f));
    if (g_file_query_file_type(f, G_FILE_QUERY_INFO_NONE, NULL) == G_FILE_TYPE_DIRECTORY)
    {
        quark_explorer_set_folder(w->explorer, f);
    }
    else
    {
        abrir_archivo(w, f);
    }
}

/* ---------- Formateo ---------- */

static gboolean formatear_doc(QuarkWindowCtx* w, QuarkDoc* d)
{
    if (!quark_doc_is_c_like(d))
    {
        mostrar_error(w, "Formatear", "El formateador integrado de Quark soporta C/C++.");
        return FALSE;
    }

    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    GtkTextIter ini, fin;
    gtk_text_buffer_get_bounds(tb, &ini, &fin);
    char* original = gtk_text_buffer_get_text(tb, &ini, &fin, FALSE);

    const char* eng_str = quark_config_get_format_engine(w->cfg);
    char* lang_fmt = NULL;
    if (g_strcmp0(eng_str, "auto") == 0)
    {
        GtkSourceLanguage* lang = gtk_source_buffer_get_language(d->buffer);
        const char* lang_id = lang != NULL ? gtk_source_language_get_id(lang) : NULL;
        const char* key_lang = (g_strcmp0(lang_id, "cpp") == 0 || g_strcmp0(lang_id,
            "cpphdr") == 0) ? "cpp" : "c";
        lang_fmt = quark_config_get_formatter_for_lang(w->cfg, key_lang);
        if (lang_fmt != NULL && lang_fmt[0] != '\0')
        {
            eng_str = lang_fmt;
        }
    }

    QuarkFormatoMotor motor = QUARK_FORMATO_AUTO;
    if (g_strcmp0(eng_str, "internal") == 0)
    {
        motor = QUARK_FORMATO_INTERNO;
    }
    else if (g_strcmp0(eng_str, "clang-format") == 0)
    {
        motor = QUARK_FORMATO_CLANG;
    }

    QuarkFormatoOpciones opts = quark_formato_opciones_default();
    opts.ancho_sangria = quark_config_get_tab_width(w->cfg);
    opts.usar_espacios = quark_config_get_insert_spaces(w->cfg);

    GError* err = NULL;
    gboolean alternativa = FALSE;
    char* nuevo = quark_formatear_c_opciones(original, motor, &opts, &alternativa, &err);
    g_free(lang_fmt);

    if (nuevo == NULL)
    {
        mostrar_error(w, "No se pudo formatear", err ? err->message : NULL);
        g_clear_error(&err);
        g_free(original);
        return FALSE;
    }

    const char* aviso = NULL;
    if (alternativa && !w->aviso_clang_mostrado)
    {
        w->aviso_clang_mostrado = TRUE;
        aviso = "clang-format no disponible: se usó el formateador interno";
    }

    if (strcmp(original, nuevo) == 0)
    {
        gtk_widget_grab_focus(GTK_WIDGET(d->view));
        aviso_estado(w, aviso != NULL ? aviso : "El código ya está formateado");
        g_free(original);
        g_free(nuevo);
        return TRUE;
    }

    GtkTextIter it_ins, it_sel;
    gtk_text_buffer_get_iter_at_mark(tb, &it_ins, gtk_text_buffer_get_insert(tb));
    gtk_text_buffer_get_iter_at_mark(tb, &it_sel, gtk_text_buffer_get_selection_bound(tb));
    glong off_ins = quark_formato_mapear_posicion(original, nuevo, gtk_text_iter_get_offset(&it_ins));
    glong off_sel = quark_formato_mapear_posicion(original, nuevo, gtk_text_iter_get_offset(&it_sel));

    gtk_text_buffer_begin_user_action(tb);
    gtk_text_buffer_get_bounds(tb, &ini, &fin);
    gtk_text_buffer_delete(tb, &ini, &fin);
    gtk_text_buffer_insert(tb, &ini, nuevo, -1);
    gtk_text_buffer_end_user_action(tb);

    gint max_off = gtk_text_buffer_get_char_count(tb);
    GtkTextIter a, b;
    gtk_text_buffer_get_iter_at_offset(tb, &a, CLAMP((gint) off_ins, 0, max_off));
    gtk_text_buffer_get_iter_at_offset(tb, &b, CLAMP((gint) off_sel, 0, max_off));
    gtk_text_buffer_select_range(tb, &a, &b);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(d->view), gtk_text_buffer_get_insert(tb));
    gtk_widget_grab_focus(GTK_WIDGET(d->view));

    if (aviso != NULL)
    {
        aviso_estado(w, aviso);
    }

    g_free(original);
    g_free(nuevo);
    return TRUE;
}

/* ---------- Callbacks del explorador y Fermion ---------- */

static GFile* ruta_reubicada(GFile* loc, GFile* viejo, GFile* nuevo)
{
    if (g_file_equal(loc, viejo))
    {
        return g_object_ref(nuevo);
    }

    char* rel = g_file_get_relative_path(viejo, loc);
    if (rel == NULL)
    {
        return NULL;
    }

    GFile* res = g_file_resolve_relative_path(nuevo, rel);
    g_free(rel);
    return res;
}

static void on_exp_open_file(GFile* f, gpointer ud)
{
    abrir_archivo((QuarkWindowCtx*) ud, f);
}

static void on_exp_folder_changed(GFile* dir, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    if (w->search != NULL)
    {
        quark_search_panel_set_root_dir(w->search, dir);
    }

    if (w->fermion != NULL)
    {
        quark_fermion_panel_set_cwd(w->fermion, dir);
    }
}

static void on_exp_relocated(GFile* viejo, GFile* nuevo, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        QuarkDoc* d = quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
        GFile* loc = gtk_source_file_get_location(d->sfile);
        if (loc == NULL)
        {
            continue;
        }

        GFile* dest = ruta_reubicada(loc, viejo, nuevo);
        if (dest != NULL)
        {
            gtk_source_file_set_location(d->sfile, dest);
            g_object_unref(dest);
            quark_doc_detect_language(d);
            quark_doc_update_tab_label(d);
        }
    }

    refrescar_ventana(w);
    actualizar_estado(w);
}

static void on_exp_trashed(GFile* eliminado, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    GPtrArray* pags = g_ptr_array_new();
    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        GtkWidget* p = gtk_notebook_get_nth_page(w->nb, i);
        QuarkDoc* d = quark_doc_from_page(p);
        GFile* loc = gtk_source_file_get_location(d->sfile);
        if (loc != NULL && !quark_doc_is_modified(d)
            && (g_file_equal(loc, eliminado) || g_file_has_prefix(loc, eliminado)))
        {
            g_ptr_array_add(pags, p);
        }
    }

    for (guint i = 0; i < pags->len; i++)
    {
        quitar_pagina(w, g_ptr_array_index(pags, i));
    }

    g_ptr_array_unref(pags);
}

static void on_exp_status(const char* msg, gpointer ud)
{
    aviso_estado((QuarkWindowCtx*) ud, msg);
}

static void on_exp_error(const char* t, const char* d, gpointer ud)
{
    mostrar_error((QuarkWindowCtx*) ud, t, d);
}

static void on_fermion_hide(QuarkFermionPanel* f, gpointer ud)
{
    (void) f;
    QuarkWindowCtx* w = ud;
    gtk_widget_activate_action(GTK_WIDGET(w->ventana), "win.terminal", NULL);
}

static void on_fermion_editor_focus(QuarkFermionPanel* f, gpointer ud)
{
    (void) f;
    QuarkDoc* d = doc_actual((QuarkWindowCtx*) ud);
    if (d != NULL)
    {
        gtk_widget_grab_focus(GTK_WIDGET(d->view));
    }
}

/* ---------- Buscador de proyecto (Ctrl+H) ---------- */

static void busqueda_mostrar(QuarkWindowCtx* w, gboolean ver)
{
    if (w->search == NULL || w->en_busqueda == ver)
    {
        if (ver && w->search != NULL)
        {
            quark_search_panel_focus_entry(w->search);
        }

        return;
    }

    w->en_busqueda = ver;
    if (ver)
    {
        GAction* sb = g_action_map_lookup_action(G_ACTION_MAP(w->ventana), "sidebar");
        if (sb != NULL)
        {
            GVariant* st = g_action_get_state(sb);
            if (!g_variant_get_boolean(st))
            {
                g_action_change_state(sb, g_variant_new_boolean(TRUE));
            }

            g_variant_unref(st);
        }

        w->paned_pos_previa = gtk_paned_get_position(GTK_PANED(w->paned));
        if (w->paned_pos_previa < 320)
        {
            gtk_paned_set_position(GTK_PANED(w->paned), 320);
        }

        quark_search_panel_set_root_dir(w->search, quark_explorer_get_folder(w->explorer));
    }
    else if (w->paned_pos_previa > 0)
    {
        gtk_paned_set_position(GTK_PANED(w->paned), w->paned_pos_previa);
    }

    gtk_widget_set_visible(w->sb_header, !ver);
    gtk_widget_set_visible(w->scr_arbol, !ver);
    gtk_widget_set_visible(GTK_WIDGET(w->search), ver);

    if (ver)
    {
        quark_search_panel_focus_entry(w->search);
    }
    else
    {
        QuarkDoc* d = doc_actual(w);
        if (d != NULL)
        {
            gtk_widget_grab_focus(GTK_WIDGET(d->view));
        }
    }
}

static void on_busqueda_cerrar(QuarkSearchPanel* p, gpointer ud)
{
    (void) p;
    busqueda_mostrar((QuarkWindowCtx*) ud, FALSE);
}

static void on_busqueda_abrir(QuarkSearchPanel* p, GFile* f, int linea, int col, gpointer ud)
{
    (void) p;
    QuarkWindowCtx* w = ud;
    g_clear_object(&w->ir_archivo);

    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        QuarkDoc* d = quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
        GFile* loc = gtk_source_file_get_location(d->sfile);
        if (loc != NULL && g_file_equal(loc, f))
        {
            gtk_notebook_set_current_page(w->nb, i);
            ir_a_posicion(d, linea, col);
            return;
        }
    }

    w->ir_archivo = g_object_ref(f);
    w->ir_linea = linea;
    w->ir_col = col;
    abrir_archivo(w, f);
}

static void act_buscar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    busqueda_mostrar((QuarkWindowCtx*) ud, TRUE);
}

/* ---------- Atajos del editor suspendidos mientras Fermion tiene el foco ---------- */

static const char* const ACCELS_EDITOR[] = {
    "win.nuevo", "win.abrir", "win.abrir-carpeta", "win.guardar", "win.guardar-como",
    "win.formatear", "win.formatear-guardar", "win.cerrar-pestana", "win.search-project",
    "win.sidebar", "win.toggle-theme", "win.preferences", NULL
};

static void on_foco_cambiado(GObject* win, GParamSpec* pspec, gpointer ud)
{
    (void) win;
    (void) pspec;
    QuarkWindowCtx* w = ud;
    gboolean en_term = w->fermion != NULL && quark_fermion_panel_has_focus(w->fermion);
    if (en_term == w->accels_en_terminal)
    {
        return;
    }

    w->accels_en_terminal = en_term;
    for (int i = 0; ACCELS_EDITOR[i] != NULL; i++)
    {
        const char* act = ACCELS_EDITOR[i];
        if (en_term)
        {
            char** actuales = gtk_application_get_accels_for_action(w->app, act);
            g_hash_table_replace(w->accels_guardados, g_strdup(act), actuales);
            const char* sin[] = {NULL};
            const char* solo_f9[] = {"F9", NULL};
            gtk_application_set_accels_for_action(w->app, act,
                g_strcmp0(act, "win.sidebar") == 0 ? solo_f9 : sin);
        }
        else
        {
            char** guardados = g_hash_table_lookup(w->accels_guardados, act);
            if (guardados != NULL)
            {
                gtk_application_set_accels_for_action(w->app, act, (const char* const*) guardados);
            }
        }
    }
}

static void run_in_current_file_dir(QuarkWindowCtx* w)
{
    QuarkDoc* d = doc_actual(w);
    GFile* dir = NULL;
    if (d != NULL)
    {
        GFile* loc = gtk_source_file_get_location(d->sfile);
        if (loc != NULL)
        {
            dir = g_file_get_parent(loc);
        }
    }

    if (dir == NULL)
    {
        GFile* folder = quark_explorer_get_folder(w->explorer);
        if (folder != NULL)
        {
            dir = g_object_ref(folder);
        }
    }

    GAction* act = g_action_map_lookup_action(G_ACTION_MAP(w->ventana), "terminal");
    if (act != NULL)
    {
        GVariant* st = g_action_get_state(act);
        if (!g_variant_get_boolean(st))
        {
            g_action_change_state(act, g_variant_new_boolean(TRUE));
        }

        g_variant_unref(st);
    }

    if (dir != NULL)
    {
        quark_fermion_panel_run_in_dir(w->fermion, dir, NULL);
        g_object_unref(dir);
    }
    else
    {
        aviso_estado(w, "El archivo actual no está guardado en disco");
    }
}

static void on_fermion_run_file_dir(QuarkFermionPanel* f, gpointer ud)
{
    (void) f;
    run_in_current_file_dir((QuarkWindowCtx*) ud);
}

/* ---------- Acciones ---------- */

static void dialogo_abrir_listo(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkWindowCtx* w = user_data;
    GError* err = NULL;
    GListModel* lista = gtk_file_dialog_open_multiple_finish(GTK_FILE_DIALOG(src), res, &err);
    g_clear_error(&err);
    if (lista == NULL)
    {
        return;
    }

    guint n = g_list_model_get_n_items(lista);
    for (guint i = 0; i < n; i++)
    {
        GFile* f = g_list_model_get_item(lista, i);
        quark_window_open_path(w, f);
        g_object_unref(f);
    }

    g_object_unref(lista);
}

static void dialogo_carpeta_listo(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkWindowCtx* w = user_data;
    GError* err = NULL;
    GFile* dir = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(src), res, &err);
    g_clear_error(&err);
    if (dir != NULL)
    {
        quark_explorer_set_folder(w->explorer, dir);
        g_object_unref(dir);
    }
}

static void act_nuevo(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    crear_documento((QuarkWindowCtx*) ud);
}

static void act_abrir(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    GtkFileDialog* dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Abrir archivos");
    GFile* folder = quark_explorer_get_folder(w->explorer);
    if (folder != NULL)
    {
        gtk_file_dialog_set_initial_folder(dlg, folder);
    }

    gtk_file_dialog_open_multiple(dlg, w->ventana, NULL, dialogo_abrir_listo, w);
    g_object_unref(dlg);
}

static void act_abrir_carpeta(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    GtkFileDialog* dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Abrir carpeta");
    GFile* folder = quark_explorer_get_folder(w->explorer);
    if (folder != NULL)
    {
        gtk_file_dialog_set_initial_folder(dlg, folder);
    }

    gtk_file_dialog_select_folder(dlg, w->ventana, NULL, dialogo_carpeta_listo, w);
    g_object_unref(dlg);
}

static void act_guardar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    QuarkDoc* d = doc_actual(w);
    if (d != NULL)
    {
        guardar_doc(w, d, FALSE, NULL, NULL);
    }
}

static void act_guardar_como(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    QuarkDoc* d = doc_actual(w);
    if (d != NULL)
    {
        guardar_doc(w, d, TRUE, NULL, NULL);
    }
}

static void act_formatear(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    QuarkDoc* d = doc_actual(w);
    if (d != NULL)
    {
        formatear_doc(w, d);
    }
}

static void act_formatear_guardar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    QuarkDoc* d = doc_actual(w);
    if (d != NULL && formatear_doc(w, d))
    {
        guardar_doc(w, d, FALSE, NULL, NULL);
    }
}

static void act_cerrar_pestana(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    QuarkDoc* d = doc_actual(w);
    if (d != NULL)
    {
        cerrar_doc(w, d);
    }
}

static void act_sidebar_estado(GSimpleAction* a, GVariant* valor, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    gboolean vis = g_variant_get_boolean(valor);
    g_simple_action_set_state(a, valor);
    gtk_widget_set_visible(w->panel_izq, vis);
    quark_config_set_sidebar_visible(w->cfg, vis);
}

static void act_terminal_estado(GSimpleAction* a, GVariant* valor, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    g_simple_action_set_state(a, valor);
    gboolean ver = g_variant_get_boolean(valor);
    gtk_widget_set_visible(GTK_WIDGET(w->fermion), ver);

    if (ver)
    {
        if (!w->fermion_pos_inicial)
        {
            int alto = gtk_widget_get_height(w->paned_term);
            if (alto > 0)
            {
                gtk_paned_set_position(GTK_PANED(w->paned_term), alto > 420 ? alto - 250 : alto / 2);
                w->fermion_pos_inicial = TRUE;
            }
        }

        quark_fermion_panel_focus_input(w->fermion);
    }
    else
    {
        QuarkDoc* d = doc_actual(w);
        if (d != NULL)
        {
            gtk_widget_grab_focus(GTK_WIDGET(d->view));
        }
    }
}

static void act_terminal_file_dir(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    run_in_current_file_dir((QuarkWindowCtx*) ud);
}

static void act_tema_estado(GSimpleAction* a, GVariant* valor, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    gboolean dark = g_variant_get_boolean(valor);
    g_simple_action_set_state(a, valor);
    quark_config_set_theme_mode(w->cfg, dark ? QUARK_THEME_MODE_DARK : QUARK_THEME_MODE_LIGHT);
}

static void act_autocierre_estado(GSimpleAction* a, GVariant* valor, gpointer ud)
{
    QuarkWindowCtx* w = ud;
    g_simple_action_set_state(a, valor);
    quark_config_set_auto_close_pairs(w->cfg, g_variant_get_boolean(valor));
}

static void on_prefs_destroy(GtkWidget* dlg, gpointer user_data)
{
    (void) dlg;
    QuarkWindowCtx* w = user_data;
    w->prefs_win = NULL;
}

static void act_preferences(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkWindowCtx* w = ud;
    if (w->prefs_win == NULL)
    {
        w->prefs_win = quark_preferences_dialog_new(w->ventana);
        g_signal_connect(w->prefs_win, "destroy", G_CALLBACK(on_prefs_destroy), w);
    }

    gtk_window_present(GTK_WINDOW(w->prefs_win));
}

/* ---------- Aplicación de cambios en caliente ---------- */

static void apply_keybindings(QuarkWindowCtx* w)
{
    GHashTable* map = quark_config_get_keybindings_map(w->cfg);
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, map);
    while (g_hash_table_iter_next(&it, &k, &v))
    {
        const char* act = k;
        const char* acc = v;
        if (g_strcmp0(act, "win.sidebar") == 0)
        {
            const char * list[] = {acc, "F9", NULL};
            gtk_application_set_accels_for_action(w->app, act, list);
        }
        else if (g_strcmp0(act, "win.terminal") == 0)
        {
            const char * list[] = {acc, "F12", NULL};
            gtk_application_set_accels_for_action(w->app, act, list);
        }
        else
        {
            const char * list[] = {acc, NULL};
            gtk_application_set_accels_for_action(w->app, act, list);
        }
    }

    g_hash_table_unref(map);
}

static void apply_editor_settings_all_docs(QuarkWindowCtx* w)
{
    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        QuarkDoc* d = quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
        if (d != NULL)
        {
            quark_doc_apply_settings(d);
        }
    }
}

static void sync_theme_button_ui(QuarkWindowCtx* w, gboolean dark)
{
    if (w->btn_tema != NULL && GTK_IS_TOGGLE_BUTTON(w->btn_tema))
    {
        gtk_button_set_icon_name(GTK_BUTTON(w->btn_tema),
                                 dark ? "weather-clear-night-symbolic" : "weather-clear-symbolic");
    }
}

static void on_theme_changed(QuarkThemeManager* tm, gpointer user_data)
{
    QuarkWindowCtx* w = user_data;
    quark_theme_manager_apply_density_to_window(tm, GTK_WIDGET(w->ventana));
    apply_editor_settings_all_docs(w);

    gboolean dark = quark_theme_manager_is_effective_dark(tm);
    sync_theme_button_ui(w, dark);

    GAction* act = g_action_map_lookup_action(G_ACTION_MAP(w->ventana), "toggle-theme");
    if (act != NULL)
    {
        g_simple_action_set_state(G_SIMPLE_ACTION(act), g_variant_new_boolean(dark));
    }
}

static void on_config_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    QuarkWindowCtx* w = user_data;
    const char* name = pspec != NULL ? pspec->name : "";

    if (g_strcmp0(name, "auto-close-pairs") == 0)
    {
        GAction* act = g_action_map_lookup_action(G_ACTION_MAP(w->ventana), "autocierre");
        if (act != NULL)
        {
            g_simple_action_set_state(G_SIMPLE_ACTION(act),
                                      g_variant_new_boolean(quark_config_get_auto_close_pairs(w->cfg)));
        }
    }

    apply_editor_settings_all_docs(w);
    actualizar_estado(w);
}

static void on_keybindings_changed(QuarkConfig* cfg, gpointer user_data)
{
    (void) cfg;
    apply_keybindings((QuarkWindowCtx*) user_data);
}

static void on_pagina_cambiada(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkWindowCtx* w = user_data;
    refrescar_ventana(w);
    actualizar_estado(w);
    QuarkDoc* d = doc_actual(w);
    if (d != NULL)
    {
        gtk_widget_grab_focus(GTK_WIDGET(d->view));
    }
}

static void tras_confirmar_ventana(gboolean ok, gpointer data)
{
    QuarkWindowCtx* w = data;
    if (ok)
    {
        gtk_window_close(w->ventana);
    }
}

static gboolean on_close_request(GtkWindow* win, gpointer user_data)
{
    (void) win;
    QuarkWindowCtx* w = user_data;
    int n = gtk_notebook_get_n_pages(w->nb);
    for (int i = 0; i < n; i++)
    {
        QuarkDoc* d = quark_doc_from_page(gtk_notebook_get_nth_page(w->nb, i));
        if (quark_doc_is_modified(d))
        {
            gtk_notebook_set_current_page(w->nb, i);
            pedir_confirmacion(w, d, tras_confirmar_ventana, w);
            return TRUE;
        }
    }

    return FALSE;
}

static gboolean on_drop(GtkDropTarget* t, const GValue* v, gdouble x, gdouble y, gpointer ud)
{
    (void) t;
    (void) x;
    (void) y;
    QuarkWindowCtx* w = ud;
    GdkFileList* fl = g_value_get_boxed(v);
    if (fl == NULL)
    {
        return FALSE;
    }

    for (GSList * l = gdk_file_list_get_files(fl); l != NULL; l = l->next)
    {
        quark_window_open_path(w, G_FILE(l->data));
    }

    return TRUE;
}

QuarkWindowCtx* quark_window_create(GtkApplication* app)
{
    char* ruta_ui = quark_paths_find_resource("ui", "quarkgtk.ui");
    if (ruta_ui == NULL)
    {
        g_printerr("No se encontró quarkgtk.ui\n");
        return NULL;
    }

    GtkBuilder* build = gtk_builder_new();
    GError* err = NULL;
    if (!gtk_builder_add_from_file(build, ruta_ui, &err))
    {
        g_printerr("Error al cargar %s: %s\n", ruta_ui, err->message);
        g_clear_error(&err);
        g_free(ruta_ui);
        g_object_unref(build);
        return NULL;
    }

    g_free(ruta_ui);

    QuarkWindowCtx* w = g_new0(QuarkWindowCtx, 1);
    w->app = app;
    w->cfg = quark_config_get_default();
    w->tm = quark_theme_manager_get_default();

    w->ventana = GTK_WINDOW(gtk_builder_get_object(build, "win"));
    w->nb = GTK_NOTEBOOK(gtk_builder_get_object(build, "nb"));
    w->panel_izq = GTK_WIDGET(gtk_builder_get_object(build, "panel_izquierdo"));
    w->lbl_pos = GTK_LABEL(gtk_builder_get_object(build, "lbl_pos"));
    w->lbl_lang = GTK_LABEL(gtk_builder_get_object(build, "lbl_lang"));
    w->paned_term = GTK_WIDGET(gtk_builder_get_object(build, "paned_term"));
    w->paned = GTK_WIDGET(gtk_builder_get_object(build, "paned"));
    w->scr_arbol = GTK_WIDGET(gtk_builder_get_object(build, "scr_arbol"));
    w->sb_header = gtk_widget_get_first_child(w->panel_izq);
    w->accels_guardados = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
                                                (GDestroyNotify) g_strfreev);
    w->btn_tema = GTK_WIDGET(gtk_builder_get_object(build, "btn_tema"));

    g_object_set_data(G_OBJECT(w->ventana), "quark-wctx", w);
    gtk_window_set_application(w->ventana, app);

    /* Montar Fermion mejorado dentro de paned_term */
    w->fermion = QUARK_FERMION_PANEL(quark_fermion_panel_new());
    gtk_widget_set_visible(GTK_WIDGET(w->fermion), FALSE);
    gtk_paned_set_end_child(GTK_PANED(w->paned_term), GTK_WIDGET(w->fermion));
    g_signal_connect(w->fermion, "request-hide", G_CALLBACK(on_fermion_hide), w);
    g_signal_connect(w->fermion, "request-editor-focus", G_CALLBACK(on_fermion_editor_focus), w);
    g_signal_connect(w->fermion, "request-run-in-file-dir", G_CALLBACK(on_fermion_run_file_dir), w);

    g_object_add_weak_pointer(G_OBJECT(w->fermion), (gpointer*) &w->fermion);

    /* Montar buscador de proyecto (sustituye al explorador en la barra lateral al abrirse) */
    w->search = QUARK_SEARCH_PANEL(quark_search_panel_new());
    gtk_widget_set_size_request(GTK_WIDGET(w->search), 260, -1);
    gtk_widget_set_vexpand(GTK_WIDGET(w->search), TRUE);
    gtk_widget_set_visible(GTK_WIDGET(w->search), FALSE);
    gtk_box_append(GTK_BOX(w->panel_izq), GTK_WIDGET(w->search));
    g_object_add_weak_pointer(G_OBJECT(w->search), (gpointer*) &w->search);
    g_signal_connect(w->search, "open-match", G_CALLBACK(on_busqueda_abrir), w);
    g_signal_connect(w->search, "request-close", G_CALLBACK(on_busqueda_cerrar), w);

    /* Montar explorador */
    QuarkExplorerCallbacks ecbs = {
        .open_file = on_exp_open_file,
        .folder_changed = on_exp_folder_changed,
        .file_relocated = on_exp_relocated,
        .file_trashed = on_exp_trashed,
        .status_message = on_exp_status,
        .error_message = on_exp_error,
    };
    w->explorer = quark_explorer_new(w->ventana, build, &ecbs, w);

    static const GActionEntry acciones[] = {
        {
            .name = "nuevo",.activate = act_nuevo
        },
        {.name = "abrir",.activate = act_abrir},
        {.name = "abrir-carpeta",.activate = act_abrir_carpeta},
        {.name = "guardar",.activate = act_guardar},
        {.name = "guardar-como",.activate = act_guardar_como},
        {.name = "formatear",.activate = act_formatear},
        {.name = "formatear-guardar",.activate = act_formatear_guardar},
        {.name = "cerrar-pestana",.activate = act_cerrar_pestana},
        {.name = "sidebar",.state = "true",.change_state = act_sidebar_estado},
        {.name = "terminal",.state = "false",.change_state = act_terminal_estado},
        {.name = "terminal-file-dir",.activate = act_terminal_file_dir},
        {.name = "toggle-theme",.state = "true",.change_state = act_tema_estado},
        {.name = "autocierre",.state = "true",.change_state = act_autocierre_estado},
        {.name = "preferences",.activate = act_preferences},
        {.name = "search-project",.activate = act_buscar},
    };
    g_action_map_add_action_entries(G_ACTION_MAP(w->ventana), acciones, G_N_ELEMENTS(acciones), w);

    gboolean sb_vis = quark_config_get_sidebar_visible(w->cfg);
    gtk_widget_set_visible(w->panel_izq, sb_vis);
    g_simple_action_set_state(G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(w->ventana),
        "sidebar")),
        g_variant_new_boolean(sb_vis));
    gboolean dark_eff = quark_theme_manager_is_effective_dark(w->tm);
    sync_theme_button_ui(w, dark_eff);
    g_simple_action_set_state(G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(w->ventana),
        "toggle-theme")),
        g_variant_new_boolean(dark_eff));
    g_simple_action_set_state(G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(w->ventana),
        "autocierre")),
        g_variant_new_boolean(quark_config_get_auto_close_pairs(w->cfg)));

    apply_keybindings(w);
    {
        char** actual = gtk_application_get_accels_for_action(app, "win.search-project");
        if (actual == NULL || actual[0] == NULL)
        {
            const char* ctrl_h[] = {"<Control>h", NULL};
            gtk_application_set_accels_for_action(app, "win.search-project", ctrl_h);
        }

        g_strfreev(actual);
    }

    g_signal_connect(w->ventana, "notify::focus-widget", G_CALLBACK(on_foco_cambiado), w);
    quark_theme_manager_apply_density_to_window(w->tm, GTK_WIDGET(w->ventana));

    g_signal_connect(w->ventana, "close-request", G_CALLBACK(on_close_request), w);
    g_signal_connect(w->nb, "notify::page", G_CALLBACK(on_pagina_cambiada), w);
    g_signal_connect(w->tm, "theme-changed", G_CALLBACK(on_theme_changed), w);
    g_signal_connect(w->cfg, "notify", G_CALLBACK(on_config_changed), w);
    g_signal_connect(w->cfg, "keybindings-changed", G_CALLBACK(on_keybindings_changed), w);

    GtkDropTarget* drop = gtk_drop_target_new(GDK_TYPE_FILE_LIST, GDK_ACTION_COPY);
    g_signal_connect(drop, "drop", G_CALLBACK(on_drop), w);
    gtk_widget_add_controller(GTK_WIDGET(w->ventana), GTK_EVENT_CONTROLLER(drop));

    g_object_unref(build);
    crear_documento(w);
    return w;
}

GtkWindow* quark_window_get_widget(QuarkWindowCtx* w)
{
    return w != NULL ? w->ventana : NULL;
}

void quark_window_free(QuarkWindowCtx* w)
{
    if (w == NULL)
    {
        return;
    }

    if (w->aviso_estado_id != 0)
    {
        g_source_remove(w->aviso_estado_id);
        w->aviso_estado_id = 0;
    }

    if (w->prefs_win != NULL)
    {
        g_signal_handlers_disconnect_by_data(w->prefs_win, w);
        w->prefs_win = NULL;
    }

    if (w->tm != NULL)
    {
        g_signal_handlers_disconnect_by_data(w->tm, w);
    }

    if (w->cfg != NULL)
    {
        g_signal_handlers_disconnect_by_data(w->cfg, w);
    }

    if (w->fermion != NULL)
    {
        quark_fermion_panel_shutdown(w->fermion);
    }

    g_clear_object(&w->ir_archivo);
    g_clear_pointer(&w->accels_guardados, g_hash_table_unref);
    quark_explorer_free(w->explorer);
    g_free(w);
}

