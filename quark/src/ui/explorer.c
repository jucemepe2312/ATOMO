/*
 * explorer.c - Explorador lateral de archivos y menú contextual.
 */
#include "explorer.h"

#include <string.h>

#define ATRIBUTOS_DIR \
    "standard::name,standard::display-name,standard::type,standard::symbolic-icon"

typedef enum
{
    NOMBRE_ARCHIVO,
    NOMBRE_CARPETA,
    NOMBRE_RENOMBRAR
} ModoNombre;

typedef struct
{
    GFile* origen;
    GFile* destino;
    QuarkExplorer* exp;
} CopiaDatos;

struct _QuarkExplorer
{
    GtkWindow* win;
    GtkListView* arbol;
    GtkLabel* lbl_carpeta;
    GFile* carpeta_actual;

    GtkWidget* menu_ctx;
    GMenuModel* menu_fila;
    GMenuModel* menu_vacio;

    GFile* ctx_archivo;
    gboolean ctx_es_carpeta;
    GtkTreeListRow* ctx_fila;
    GFile* portapapeles_archivo;

    GtkWindow* dlg_nombre;
    GtkLabel* dlg_nombre_lbl;
    GtkEntry* dlg_nombre_entrada;
    GtkLabel* dlg_nombre_error;
    GtkButton* dlg_nombre_aceptar;
    ModoNombre nombre_modo;
    GFile* nombre_base;
    GtkTreeListRow* nombre_fila;

    QuarkExplorerCallbacks cbs;
    gpointer user_data;
};

static gint comparar_info(gconstpointer a, gconstpointer b, gpointer user_data)
{
    (void) user_data;
    GFileInfo* ia = (GFileInfo*) a;
    GFileInfo* ib = (GFileInfo*) b;
    gboolean da = g_file_info_get_file_type(ia) == G_FILE_TYPE_DIRECTORY;
    gboolean db = g_file_info_get_file_type(ib) == G_FILE_TYPE_DIRECTORY;

    if (da != db)
    {
        return da ? -1 : 1;
    }

    return g_utf8_collate(g_file_info_get_display_name(ia), g_file_info_get_display_name(ib));
}

static gboolean filtro_visible(gpointer item, gpointer user_data)
{
    (void) user_data;
    const char* n = g_file_info_get_name(G_FILE_INFO(item));
    if (n == NULL || n[0] == '\0')
    {
        return FALSE;
    }

    return n[0] != '.' && !g_str_has_suffix(n, "~");
}

static GListModel* crear_modelo_dir(GFile* dir)
{
    GtkDirectoryList* dl = gtk_directory_list_new(ATRIBUTOS_DIR, dir);
    gtk_directory_list_set_monitored(dl, TRUE);

    GtkFilterListModel* fm = gtk_filter_list_model_new(
        G_LIST_MODEL(dl), GTK_FILTER(gtk_custom_filter_new(filtro_visible, NULL, NULL)));

    GtkSortListModel* sm = gtk_sort_list_model_new(
        G_LIST_MODEL(fm), GTK_SORTER(gtk_custom_sorter_new(comparar_info, NULL, NULL)));

    return G_LIST_MODEL(sm);
}

static GListModel* hijos_cb(gpointer item, gpointer user_data)
{
    (void) user_data;
    GFileInfo* info = G_FILE_INFO(item);
    if (g_file_info_get_file_type(info) != G_FILE_TYPE_DIRECTORY)
    {
        return NULL;
    }

    GObject* obj = g_file_info_get_attribute_object(info, "standard::file");
    if (obj == NULL)
    {
        return NULL;
    }

    return crear_modelo_dir(G_FILE(obj));
}

static void fila_setup(GtkListItemFactory* f, GtkListItem* item, gpointer user_data)
{
    (void) f;
    (void) user_data;
    GtkWidget* expander = gtk_tree_expander_new();
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* img = gtk_image_new();
    GtkWidget* lab = gtk_label_new(NULL);

    gtk_label_set_xalign(GTK_LABEL(lab), 0);
    gtk_label_set_ellipsize(GTK_LABEL(lab), PANGO_ELLIPSIZE_END);

    gtk_box_append(GTK_BOX(box), img);
    gtk_box_append(GTK_BOX(box), lab);
    gtk_tree_expander_set_child(GTK_TREE_EXPANDER(expander), box);
    gtk_list_item_set_child(item, expander);
}

static void fila_bind(GtkListItemFactory* f, GtkListItem* item, gpointer user_data)
{
    (void) f;
    (void) user_data;
    GtkTreeExpander* expander = GTK_TREE_EXPANDER(gtk_list_item_get_child(item));
    GtkTreeListRow* row = GTK_TREE_LIST_ROW(gtk_list_item_get_item(item));
    gtk_tree_expander_set_list_row(expander, row);

    GFileInfo* info = gtk_tree_list_row_get_item(row);
    GtkWidget* box = gtk_tree_expander_get_child(expander);
    GtkWidget* img = gtk_widget_get_first_child(box);
    GtkWidget* lab = gtk_widget_get_last_child(box);

    GIcon* icono = g_file_info_get_symbolic_icon(info);
    if (icono != NULL)
    {
        gtk_image_set_from_gicon(GTK_IMAGE(img), icono);
    }

    gtk_label_set_text(GTK_LABEL(lab), g_file_info_get_display_name(info));

    g_object_unref(info);
}

static void arbol_activado(GtkListView* lv, guint pos, gpointer user_data)
{
    QuarkExplorer* exp = user_data;
    GListModel* modelo = G_LIST_MODEL(gtk_list_view_get_model(lv));
    GtkTreeListRow* row = g_list_model_get_item(modelo, pos);
    if (row == NULL)
    {
        return;
    }

    GFileInfo* info = gtk_tree_list_row_get_item(row);
    if (g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY)
    {
        gtk_tree_list_row_set_expanded(row, !gtk_tree_list_row_get_expanded(row));
    }
    else
    {
        GObject* obj = g_file_info_get_attribute_object(info, "standard::file");
        if (obj != NULL && exp->cbs.open_file != NULL)
        {
            exp->cbs.open_file(G_FILE(obj), exp->user_data);
        }
    }

    g_object_unref(info);
    g_object_unref(row);
}

/* --- Operaciones GIO --- */

static gboolean nombre_valido(const char* nombre, const char**motivo)
{
    if (nombre[0] == '\0')
    {
        *motivo = "El nombre no puede estar vacío.";
        return FALSE;
    }

    if (strchr(nombre, '/') != NULL)
    {
        *motivo = "El nombre no puede contener «/».";
        return FALSE;
    }

    if (strcmp(nombre, ".") == 0 || strcmp(nombre, "..") == 0)
    {
        *motivo = "Ese nombre no es válido.";
        return FALSE;
    }

    return TRUE;
}

static GFile* destino_libre(GFile* dir, const char* nombre, gboolean es_carpeta)
{
    GFile* destino = g_file_get_child(dir, nombre);
    if (!g_file_query_exists(destino, NULL))
    {
        return destino;
    }

    const char* punto = es_carpeta ? NULL : strrchr(nombre, '.');
    if (punto == nombre)
    {
        punto = NULL;
    }

    char* raiz = punto != NULL ? g_strndup(nombre, (gsize)(punto - nombre)) : g_strdup(nombre);
    const char* ext = punto != NULL ? punto : "";

    for (int i = 1; i < 1000; i++)
    {
        char* candidato = (i == 1) ? g_strdup_printf("%s (copia)%s", raiz, ext)
        : g_strdup_printf("%s (copia %d)%s", raiz, i, ext);
        g_clear_object(&destino);
        destino = g_file_get_child(dir, candidato);
        g_free(candidato);
        if (!g_file_query_exists(destino, NULL))
        {
            break;
        }
    }

    g_free(raiz);
    return destino;
}

static gboolean copia_dentro_de_si(GFile* dir, GFile* origen)
{
    return g_file_equal(dir, origen) || g_file_has_prefix(dir, origen);
}

static gboolean copiar_recursivo(GFile* origen, GFile* destino, GError**err)
{
    GFileType tipo = g_file_query_file_type(origen, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL);
    if (tipo != G_FILE_TYPE_DIRECTORY)
    {
        return g_file_copy(origen, destino, G_FILE_COPY_NOFOLLOW_SYMLINKS, NULL, NULL, NULL, err);
    }

    if (!g_file_make_directory(destino, NULL, err))
    {
        return FALSE;
    }

    GFileEnumerator* en = g_file_enumerate_children(origen, "standard::name",
                                                    G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL, err);
    if (en == NULL)
    {
        return FALSE;
    }

    GError* interno = NULL;
    gboolean ok = TRUE;
    GFileInfo* info;
    while (ok && (info = g_file_enumerator_next_file(en, NULL, &interno)) != NULL)
    {
        const char* nombre = g_file_info_get_name(info);
        GFile* ho = g_file_get_child(origen, nombre);
        GFile* hd = g_file_get_child(destino, nombre);
        ok = copiar_recursivo(ho, hd, &interno);
        g_object_unref(ho);
        g_object_unref(hd);
        g_object_unref(info);
    }

    g_object_unref(en);

    if (interno != NULL)
    {
        g_propagate_error(err, interno);
        ok = FALSE;
    }

    if (ok)
    {
        g_file_copy_attributes(origen, destino, G_FILE_COPY_ALL_METADATA, NULL, NULL);
    }

    return ok;
}

static char* nombre_visible(GFile* f)
{
    char* base = g_file_get_basename(f);
    char* visible = g_filename_display_name(base != NULL ? base : "");
    g_free(base);
    return visible;
}

static void ctx_establecer(
    QuarkExplorer* exp,
    GFile* archivo,
    gboolean es_carpeta,
    GtkTreeListRow* fila)
{
    g_set_object(&exp->ctx_archivo, archivo);
    exp->ctx_es_carpeta = es_carpeta;
    g_set_object(&exp->ctx_fila, fila);
}

static GFile* ctx_directorio_destino(QuarkExplorer* exp)
{
    if (exp->ctx_archivo == NULL)
    {
        return exp->carpeta_actual != NULL ? g_object_ref(exp->carpeta_actual) : NULL;
    }

    if (exp->ctx_es_carpeta)
    {
        return g_object_ref(exp->ctx_archivo);
    }

    return g_file_get_parent(exp->ctx_archivo);
}

/* --- Diálogo de nombre --- */

static void nombre_cerrar(QuarkExplorer* exp)
{
    gtk_widget_set_visible(GTK_WIDGET(exp->dlg_nombre), FALSE);
    g_clear_object(&exp->nombre_base);
    g_clear_object(&exp->nombre_fila);
}

static void nombre_mostrar_error(QuarkExplorer* exp, const char* msg)
{
    gtk_label_set_text(exp->dlg_nombre_error, msg);
    gtk_widget_set_visible(GTK_WIDGET(exp->dlg_nombre_error), TRUE);
}

static void pedir_nombre(
    QuarkExplorer* exp,
    ModoNombre modo,
    GFile* base,
    GtkTreeListRow* fila,
    const char* inicial,
    gboolean sin_ext)
{
    const char* titulo = "Crear archivo";
    const char* etiqueta = "Nombre del archivo:";
    const char* boton = "Crear";

    if (modo == NOMBRE_CARPETA)
    {
        titulo = "Crear carpeta";
        etiqueta = "Nombre de la carpeta:";
    }
    else if (modo == NOMBRE_RENOMBRAR)
    {
        titulo = "Cambiar nombre";
        etiqueta = "Nuevo nombre:";
        boton = "Cambiar";
    }

    exp->nombre_modo = modo;
    g_set_object(&exp->nombre_base, base);
    g_set_object(&exp->nombre_fila, fila);

    gtk_window_set_title(exp->dlg_nombre, titulo);
    gtk_label_set_text(exp->dlg_nombre_lbl, etiqueta);
    gtk_button_set_label(exp->dlg_nombre_aceptar, boton);
    gtk_widget_set_visible(GTK_WIDGET(exp->dlg_nombre_error), FALSE);
    gtk_editable_set_text(GTK_EDITABLE(exp->dlg_nombre_entrada), inicial != NULL ? inicial : "");

    gtk_window_set_transient_for(exp->dlg_nombre, exp->win);
    gtk_window_present(exp->dlg_nombre);
    gtk_widget_grab_focus(GTK_WIDGET(exp->dlg_nombre_entrada));

    if (inicial != NULL)
    {
        const char* punto = strrchr(inicial, '.');
        int fin = -1;
        if (sin_ext && punto != NULL && punto != inicial)
        {
            fin = (int) g_utf8_pointer_to_offset(inicial, punto);
        }

        gtk_editable_select_region(GTK_EDITABLE(exp->dlg_nombre_entrada), 0, fin);
    }
}

static void archivo_creado(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkExplorer* exp = user_data;
    GError* err = NULL;
    GFileOutputStream* flujo = g_file_create_finish(G_FILE(src), res, &err);
    if (flujo == NULL)
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo crear el archivo", err ? err->message : NULL, exp->user_data);
        }

        g_clear_error(&err);
        return;
    }

    g_output_stream_close(G_OUTPUT_STREAM(flujo), NULL, NULL);
    g_object_unref(flujo);
    if (exp->cbs.open_file)
    {
        exp->cbs.open_file(G_FILE(src), exp->user_data);
    }
}

static void carpeta_creada(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkExplorer* exp = user_data;
    GError* err = NULL;
    if (!g_file_make_directory_finish(G_FILE(src), res, &err))
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo crear la carpeta", err ? err->message : NULL, exp->user_data);
        }

        g_clear_error(&err);
    }
}

static void nombre_cambiado(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkExplorer* exp = user_data;
    GError* err = NULL;
    GFile* nuevo = g_file_set_display_name_finish(G_FILE(src), res, &err);
    if (nuevo == NULL)
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo cambiar el nombre", err ? err->message : NULL, exp->user_data);
        }

        g_clear_error(&err);
        return;
    }

    if (exp->cbs.file_relocated)
    {
        exp->cbs.file_relocated(G_FILE(src), nuevo, exp->user_data);
    }

    g_object_unref(nuevo);
}

static void on_nombre_aceptar(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    QuarkExplorer* exp = user_data;
    if (exp->nombre_base == NULL)
    {
        nombre_cerrar(exp);
        return;
    }

    char* nombre = g_strstrip(g_strdup(gtk_editable_get_text(GTK_EDITABLE(exp->dlg_nombre_entrada))));
    const char* motivo = NULL;
    if (!nombre_valido(nombre, &motivo))
    {
        nombre_mostrar_error(exp, motivo);
        g_free(nombre);
        return;
    }

    GFile* padre = (exp->nombre_modo == NOMBRE_RENOMBRAR)
    ? g_file_get_parent(exp->nombre_base)
    : g_object_ref(exp->nombre_base);
    if (padre == NULL)
    {
        nombre_mostrar_error(exp, "No se puede cambiar el nombre de este elemento.");
        g_free(nombre);
        return;
    }

    GFile* destino = g_file_get_child(padre, nombre);
    g_object_unref(padre);

    if (exp->nombre_modo == NOMBRE_RENOMBRAR && g_file_equal(destino, exp->nombre_base))
    {
        nombre_cerrar(exp);
    }
    else if (g_file_query_exists(destino, NULL))
    {
        char* msg = g_strdup_printf("Ya existe «%s» en esta carpeta.", nombre);
        nombre_mostrar_error(exp, msg);
        g_free(msg);
    }
    else
    {
        if (exp->nombre_modo != NOMBRE_RENOMBRAR && exp->nombre_fila != NULL)
        {
            gtk_tree_list_row_set_expanded(exp->nombre_fila, TRUE);
        }

        if (exp->nombre_modo == NOMBRE_ARCHIVO)
        {
            g_file_create_async(destino, G_FILE_CREATE_NONE, G_PRIORITY_DEFAULT, NULL, archivo_creado, exp);
        }
        else if (exp->nombre_modo == NOMBRE_CARPETA)
        {
            g_file_make_directory_async(destino, G_PRIORITY_DEFAULT, NULL, carpeta_creada, exp);
        }
        else
        {
            g_file_set_display_name_async(exp->nombre_base, nombre, G_PRIORITY_DEFAULT, NULL, nombre_cambiado,
                exp);
        }

        nombre_cerrar(exp);
    }

    g_object_unref(destino);
    g_free(nombre);
}

static void on_nombre_cancelar(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    nombre_cerrar((QuarkExplorer*) user_data);
}

static gboolean on_nombre_tecla(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType estado,
    gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    (void) estado;
    if (keyval == GDK_KEY_Escape)
    {
        nombre_cerrar((QuarkExplorer*) user_data);
        return TRUE;
    }

    return FALSE;
}

/* --- Acciones del menú contextual --- */

static void act_arbol_crear_archivo(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    GFile* dir = ctx_directorio_destino(exp);
    if (dir == NULL)
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se puede crear el archivo aquí", "No se pudo determinar la carpeta.",
                exp->user_data);
        }

        return;
    }

    GtkTreeListRow* fila = (exp->ctx_archivo != NULL && exp->ctx_es_carpeta) ? exp->ctx_fila : NULL;
    pedir_nombre(exp, NOMBRE_ARCHIVO, dir, fila, "", FALSE);
    g_object_unref(dir);
}

static void act_arbol_crear_carpeta(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    GFile* dir = ctx_directorio_destino(exp);
    if (dir == NULL)
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se puede crear la carpeta aquí", "No se pudo determinar la carpeta.",
                exp->user_data);
        }

        return;
    }

    GtkTreeListRow* fila = (exp->ctx_archivo != NULL && exp->ctx_es_carpeta) ? exp->ctx_fila : NULL;
    pedir_nombre(exp, NOMBRE_CARPETA, dir, fila, "", FALSE);
    g_object_unref(dir);
}

static void act_arbol_renombrar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    if (exp->ctx_archivo == NULL)
    {
        return;
    }

    char* nombre = nombre_visible(exp->ctx_archivo);
    pedir_nombre(exp, NOMBRE_RENOMBRAR, exp->ctx_archivo, NULL, nombre, !exp->ctx_es_carpeta);
    g_free(nombre);
}

static void act_arbol_copiar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    if (exp->ctx_archivo == NULL)
    {
        return;
    }

    g_set_object(&exp->portapapeles_archivo, exp->ctx_archivo);

    char* nombre = nombre_visible(exp->ctx_archivo);
    char* msg = g_strdup_printf("Copiado «%s»", nombre);
    if (exp->cbs.status_message)
    {
        exp->cbs.status_message(msg, exp->user_data);
    }

    g_free(msg);
    g_free(nombre);
}

static void eliminado_listo(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkExplorer* exp = user_data;
    GError* err = NULL;
    if (!g_file_trash_finish(G_FILE(src), res, &err))
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo eliminar", err ? err->message : NULL, exp->user_data);
        }

        g_clear_error(&err);
        return;
    }

    if (exp->cbs.file_trashed)
    {
        exp->cbs.file_trashed(G_FILE(src), exp->user_data);
    }

    char* nombre = nombre_visible(G_FILE(src));
    char* msg = g_strdup_printf("«%s» se movió a la papelera", nombre);
    if (exp->cbs.status_message)
    {
        exp->cbs.status_message(msg, exp->user_data);
    }

    g_free(msg);
    g_free(nombre);
}

typedef struct
{
    QuarkExplorer* exp;
    GFile* file;
} TrashCtx;

static void eliminar_respuesta(GObject* src, GAsyncResult* res, gpointer user_data)
{
    TrashCtx* tc = user_data;
    int r = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(src), res, NULL);
    if (r == 1)
    {
        g_file_trash_async(tc->file, G_PRIORITY_DEFAULT, NULL, eliminado_listo, tc->exp);
    }

    g_object_unref(tc->file);
    g_free(tc);
}

static void act_arbol_eliminar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    if (exp->ctx_archivo == NULL)
    {
        return;
    }

    char* nombre = nombre_visible(exp->ctx_archivo);
    GtkAlertDialog* d = gtk_alert_dialog_new("¿Eliminar «%s»?", nombre);
    gtk_alert_dialog_set_detail(d, exp->ctx_es_carpeta
        ? "La carpeta y todo su contenido se moverán a la papelera."
        : "El archivo se moverá a la papelera.");
    const char * botones[] = {"Cancelar", "Eliminar", NULL};
    gtk_alert_dialog_set_buttons(d, botones);
    gtk_alert_dialog_set_cancel_button(d, 0);
    gtk_alert_dialog_set_default_button(d, 0);

    TrashCtx* tc = g_new0(TrashCtx, 1);
    tc->exp = exp;
    tc->file = g_object_ref(exp->ctx_archivo);
    gtk_alert_dialog_choose(d, exp->win, NULL, eliminar_respuesta, tc);

    g_object_unref(d);
    g_free(nombre);
}

static void copia_datos_liberar(gpointer p)
{
    CopiaDatos* c = p;
    g_object_unref(c->origen);
    g_object_unref(c->destino);
    g_free(c);
}

static void copia_hilo(GTask* tarea, gpointer fuente, gpointer datos, GCancellable* cancelable)
{
    (void) fuente;
    (void) cancelable;
    CopiaDatos* c = datos;
    GError* err = NULL;
    if (copiar_recursivo(c->origen, c->destino, &err))
    {
        g_task_return_boolean(tarea, TRUE);
    }
    else
    {
        g_task_return_error(tarea, err);
    }
}

static void copia_lista(GObject* src, GAsyncResult* res, gpointer user_data)
{
    (void) src;
    QuarkExplorer* exp = user_data;
    GError* err = NULL;
    if (!g_task_propagate_boolean(G_TASK(res), &err))
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo pegar", err ? err->message : NULL, exp->user_data);
        }

        g_clear_error(&err);
        return;
    }

    if (exp->cbs.status_message)
    {
        exp->cbs.status_message("Pegado correctamente", exp->user_data);
    }
}

static void act_arbol_pegar(GSimpleAction* a, GVariant* p, gpointer ud)
{
    (void) a;
    (void) p;
    QuarkExplorer* exp = ud;
    if (exp->portapapeles_archivo == NULL)
    {
        return;
    }

    GFile* dir_dest = ctx_directorio_destino(exp);
    if (dir_dest == NULL)
    {
        return;
    }

    if (!g_file_query_exists(exp->portapapeles_archivo, NULL))
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo pegar", "El elemento copiado ya no existe.", exp->user_data);
        }

        g_clear_object(&exp->portapapeles_archivo);
        g_object_unref(dir_dest);
        return;
    }

    gboolean es_carpeta = g_file_query_file_type(exp->portapapeles_archivo,
                                                 G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL) ==
        G_FILE_TYPE_DIRECTORY;
    if (es_carpeta && copia_dentro_de_si(dir_dest, exp->portapapeles_archivo))
    {
        if (exp->cbs.error_message)
        {
            exp->cbs.error_message("No se pudo pegar", "No se puede copiar una carpeta dentro de sí misma.",
                exp->user_data);
        }

        g_object_unref(dir_dest);
        return;
    }

    char* base = g_file_get_basename(exp->portapapeles_archivo);
    GFile* destino = destino_libre(dir_dest, base != NULL ? base : "copia", es_carpeta);
    g_free(base);
    g_object_unref(dir_dest);

    CopiaDatos* c = g_new0(CopiaDatos, 1);
    c->origen = g_object_ref(exp->portapapeles_archivo);
    c->destino = destino;
    c->exp = exp;

    GTask* tarea = g_task_new(NULL, NULL, copia_lista, exp);
    g_task_set_task_data(tarea, c, copia_datos_liberar);
    g_task_run_in_thread(tarea, copia_hilo);
    g_object_unref(tarea);

    if (exp->cbs.status_message)
    {
        exp->cbs.status_message("Pegando…", exp->user_data);
    }
}

static gboolean sync_ctx_from_selection(QuarkExplorer* exp)
{
    GtkSelectionModel* modelo = gtk_list_view_get_model(exp->arbol);
    if (!GTK_IS_SINGLE_SELECTION(modelo))
    {
        ctx_establecer(exp, NULL, FALSE, NULL);
        return FALSE;
    }

    GtkTreeListRow* row = GTK_TREE_LIST_ROW(gtk_single_selection_get_selected_item(GTK_SINGLE_SELECTION(modelo)));
    if (row == NULL)
    {
        ctx_establecer(exp, NULL, FALSE, NULL);
        return FALSE;
    }

    GFileInfo* info = gtk_tree_list_row_get_item(row);
    GObject* obj = info != NULL ? g_file_info_get_attribute_object(info, "standard::file") : NULL;
    gboolean ok = FALSE;
    if (obj != NULL)
    {
        ctx_establecer(exp, G_FILE(obj),
                       g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY,
            row);
        ok = TRUE;
    }
    else
    {
        ctx_establecer(exp, NULL, FALSE, NULL);
    }

    g_clear_object(&info);
    return ok;
}

static gboolean on_arbol_key(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    QuarkExplorer* exp = user_data;
    if (exp->carpeta_actual == NULL)
    {
        return FALSE;
    }

    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods& GDK_CONTROL_MASK) != 0;
    gboolean shift = (mods& GDK_SHIFT_MASK) != 0;

    if (keyval == GDK_KEY_F2 && mods == 0)
    {
        if (sync_ctx_from_selection(exp))
        {
            act_arbol_renombrar(NULL, NULL, exp);
            return TRUE;
        }
    }
    else if (keyval == GDK_KEY_Delete && mods == 0)
    {
        if (sync_ctx_from_selection(exp))
        {
            act_arbol_eliminar(NULL, NULL, exp);
            return TRUE;
        }
    }
    else if (ctrl && !shift && (keyval == GDK_KEY_c || keyval == GDK_KEY_C))
    {
        if (sync_ctx_from_selection(exp))
        {
            act_arbol_copiar(NULL, NULL, exp);
            return TRUE;
        }
    }
    else if (ctrl && !shift && (keyval == GDK_KEY_v || keyval == GDK_KEY_V))
    {
        sync_ctx_from_selection(exp);
        act_arbol_pegar(NULL, NULL, exp);
        return TRUE;
    }
    else if (keyval == GDK_KEY_Menu ||(shift && keyval == GDK_KEY_F10))
    {
        gboolean en_fila = sync_ctx_from_selection(exp);
        GAction* pegar = g_action_map_lookup_action(G_ACTION_MAP(exp->win), "arbol-pegar");
        if (pegar != NULL)
        {
            g_simple_action_set_enabled(G_SIMPLE_ACTION(pegar), exp->portapapeles_archivo != NULL);
        }

        gtk_popover_menu_set_menu_model(GTK_POPOVER_MENU(exp->menu_ctx),
            en_fila ? exp->menu_fila : exp->menu_vacio);
        GdkRectangle punto = {16, 16, 1, 1};
        gtk_popover_set_pointing_to(GTK_POPOVER(exp->menu_ctx), &punto);
        gtk_popover_popup(GTK_POPOVER(exp->menu_ctx));
        return TRUE;
    }

    return FALSE;
}

static void on_arbol_clic_derecho(
    GtkGestureClick* g,
    gint n_press,
    gdouble x,
    gdouble y,
    gpointer user_data)
{
    (void) n_press;
    QuarkExplorer* exp = user_data;
    GtkWidget* contenedor = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
    GtkSelectionModel* modelo = gtk_list_view_get_model(exp->arbol);

    if (exp->carpeta_actual == NULL || modelo == NULL)
    {
        if (exp->cbs.status_message)
        {
            exp->cbs.status_message("Abre una carpeta para usar el menú del panel lateral", exp->user_data);
        }

        return;
    }

    GtkTreeListRow* fila = NULL;
    GtkWidget* w = gtk_widget_pick(contenedor, x, y, GTK_PICK_DEFAULT);
    while (w != NULL && w != contenedor && fila == NULL)
    {
        GtkWidget* primero = gtk_widget_get_first_child(w);
        if (GTK_IS_TREE_EXPANDER(w))
        {
            fila = gtk_tree_expander_get_list_row(GTK_TREE_EXPANDER(w));
        }
        else if (primero != NULL && GTK_IS_TREE_EXPANDER(primero))
        {
            fila = gtk_tree_expander_get_list_row(GTK_TREE_EXPANDER(primero));
        }

        w = gtk_widget_get_parent(w);
    }

    gboolean en_fila = FALSE;
    if (fila != NULL)
    {
        GFileInfo* info = gtk_tree_list_row_get_item(fila);
        GObject* obj = info != NULL ? g_file_info_get_attribute_object(info, "standard::file") : NULL;
        if (obj != NULL)
        {
            ctx_establecer(exp, G_FILE(obj),
                           g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY,
                fila);
            gtk_selection_model_select_item(modelo, gtk_tree_list_row_get_position(fila), TRUE);
            en_fila = TRUE;
        }

        g_clear_object(&info);
    }

    if (!en_fila)
    {
        ctx_establecer(exp, NULL, FALSE, NULL);
        gtk_selection_model_unselect_all(modelo);
    }

    GAction* pegar = g_action_map_lookup_action(G_ACTION_MAP(exp->win), "arbol-pegar");
    if (pegar != NULL)
    {
        g_simple_action_set_enabled(G_SIMPLE_ACTION(pegar), exp->portapapeles_archivo != NULL);
    }

    gtk_popover_menu_set_menu_model(GTK_POPOVER_MENU(exp->menu_ctx),
        en_fila ? exp->menu_fila : exp->menu_vacio);

    GdkRectangle punto = {(int) x, (int) y, 1, 1};
    gtk_popover_set_pointing_to(GTK_POPOVER(exp->menu_ctx), &punto);
    gtk_popover_popup(GTK_POPOVER(exp->menu_ctx));
    gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
}

static void on_arbol_destruido(GtkWidget* w, gpointer user_data)
{
    (void) w;
    QuarkExplorer* exp = user_data;
    if (exp->menu_ctx != NULL)
    {
        gtk_widget_unparent(exp->menu_ctx);
        exp->menu_ctx = NULL;
    }
}

QuarkExplorer* quark_explorer_new(
    GtkWindow* win,
    GtkBuilder* b,
    const QuarkExplorerCallbacks* cbs,
    gpointer user_data)
{
    QuarkExplorer* exp = g_new0(QuarkExplorer, 1);
    exp->win = win;
    exp->arbol = GTK_LIST_VIEW(gtk_builder_get_object(b, "arbol"));
    exp->lbl_carpeta = GTK_LABEL(gtk_builder_get_object(b, "lbl_carpeta"));
    if (cbs != NULL)
    {
        exp->cbs = *cbs;
    }

    exp->user_data = user_data;

    GtkListItemFactory* fabrica = gtk_signal_list_item_factory_new();
    g_signal_connect(fabrica, "setup", G_CALLBACK(fila_setup), NULL);
    g_signal_connect(fabrica, "bind", G_CALLBACK(fila_bind), NULL);
    gtk_list_view_set_factory(exp->arbol, fabrica);
    g_object_unref(fabrica);
    g_signal_connect(exp->arbol, "activate", G_CALLBACK(arbol_activado), exp);

    static const GActionEntry acciones[] = {
        {
            .name = "arbol-crear-archivo",.activate = act_arbol_crear_archivo
        },
        {.name = "arbol-crear-carpeta",.activate = act_arbol_crear_carpeta},
        {.name = "arbol-renombrar",.activate = act_arbol_renombrar},
        {.name = "arbol-copiar",.activate = act_arbol_copiar},
        {.name = "arbol-eliminar",.activate = act_arbol_eliminar},
        {.name = "arbol-pegar",.activate = act_arbol_pegar},
    };
    g_action_map_add_action_entries(G_ACTION_MAP(win), acciones, G_N_ELEMENTS(acciones), exp);

    GtkWidget* contenedor = GTK_WIDGET(gtk_builder_get_object(b, "scr_arbol"));
    exp->menu_fila = g_object_ref(G_MENU_MODEL(gtk_builder_get_object(b, "menu_arbol_fila")));
    exp->menu_vacio = g_object_ref(G_MENU_MODEL(gtk_builder_get_object(b, "menu_arbol_vacio")));

    exp->menu_ctx = gtk_popover_menu_new_from_model(exp->menu_fila);
    gtk_popover_set_has_arrow(GTK_POPOVER(exp->menu_ctx), FALSE);
    gtk_widget_set_halign(exp->menu_ctx, GTK_ALIGN_START);
    gtk_widget_set_parent(exp->menu_ctx, contenedor);
    g_signal_connect(contenedor, "destroy", G_CALLBACK(on_arbol_destruido), exp);

    GtkGesture* clic = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(clic), GDK_BUTTON_SECONDARY);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(clic), GTK_PHASE_CAPTURE);
    g_signal_connect(clic, "pressed", G_CALLBACK(on_arbol_clic_derecho), exp);
    gtk_widget_add_controller(contenedor, GTK_EVENT_CONTROLLER(clic));

    GtkEventController* ktree = gtk_event_controller_key_new();
    g_signal_connect(ktree, "key-pressed", G_CALLBACK(on_arbol_key), exp);
    gtk_widget_add_controller(GTK_WIDGET(exp->arbol), ktree);

    exp->dlg_nombre = GTK_WINDOW(gtk_builder_get_object(b, "dlg_nombre"));
    exp->dlg_nombre_lbl = GTK_LABEL(gtk_builder_get_object(b, "dlg_nombre_lbl"));
    exp->dlg_nombre_entrada = GTK_ENTRY(gtk_builder_get_object(b, "dlg_nombre_entrada"));
    exp->dlg_nombre_error = GTK_LABEL(gtk_builder_get_object(b, "dlg_nombre_error"));
    exp->dlg_nombre_aceptar = GTK_BUTTON(gtk_builder_get_object(b, "dlg_nombre_aceptar"));
    GtkButton* cancelar = GTK_BUTTON(gtk_builder_get_object(b, "dlg_nombre_cancelar"));

    g_signal_connect(exp->dlg_nombre_aceptar, "clicked", G_CALLBACK(on_nombre_aceptar), exp);
    g_signal_connect(cancelar, "clicked", G_CALLBACK(on_nombre_cancelar), exp);
    gtk_window_set_default_widget(exp->dlg_nombre, GTK_WIDGET(exp->dlg_nombre_aceptar));

    GtkEventController* tecla = gtk_event_controller_key_new();
    g_signal_connect(tecla, "key-pressed", G_CALLBACK(on_nombre_tecla), exp);
    gtk_widget_add_controller(GTK_WIDGET(exp->dlg_nombre), tecla);

    return exp;
}

void quark_explorer_free(QuarkExplorer* exp)
{
    if (exp == NULL)
    {
        return;
    }

    g_clear_object(&exp->carpeta_actual);
    g_clear_object(&exp->ctx_archivo);
    g_clear_object(&exp->ctx_fila);
    g_clear_object(&exp->portapapeles_archivo);
    g_clear_object(&exp->nombre_base);
    g_clear_object(&exp->nombre_fila);
    g_clear_object(&exp->menu_fila);
    g_clear_object(&exp->menu_vacio);
    g_free(exp);
}

void quark_explorer_set_folder(QuarkExplorer* exp, GFile* dir)
{
    g_return_if_fail(exp != NULL && G_IS_FILE(dir));
    g_set_object(&exp->carpeta_actual, dir);

    GListModel* raiz = crear_modelo_dir(dir);
    GtkTreeListModel* arbol_modelo = gtk_tree_list_model_new(raiz, FALSE, FALSE, hijos_cb, NULL, NULL);
    GtkSingleSelection* sel = gtk_single_selection_new(G_LIST_MODEL(arbol_modelo));
    gtk_single_selection_set_autoselect(sel, FALSE);
    gtk_single_selection_set_can_unselect(sel, TRUE);
    gtk_list_view_set_model(exp->arbol, GTK_SELECTION_MODEL(sel));
    g_object_unref(sel);

    char* base = g_file_get_basename(dir);
    char* mayus = g_utf8_strup(base != NULL ? base : "", -1);
    gtk_label_set_text(exp->lbl_carpeta, mayus);

    char* ruta = g_file_get_parse_name(dir);
    gtk_widget_set_tooltip_text(GTK_WIDGET(exp->lbl_carpeta), ruta);
    g_free(ruta);
    g_free(mayus);
    g_free(base);

    if (exp->cbs.folder_changed != NULL)
    {
        exp->cbs.folder_changed(dir, exp->user_data);
    }
}

GFile* quark_explorer_get_folder(QuarkExplorer* exp)
{
    return exp != NULL ? exp->carpeta_actual : NULL;
}
