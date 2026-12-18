/*
 * search_panel.c - Interfaz del buscador recursivo asíncrono de Quark.
 */
#include "search_panel.h"
#include "../core/quark_search.h"

#include <string.h>

enum
{
    SIG_OPEN_MATCH,
    SIG_REQUEST_CLOSE,
    N_SIGNALS
};

static guint signals[N_SIGNALS] = {0};

struct _QuarkSearchPanel
{
    GtkBox parent_instance;

    GFile* root_dir;
    GtkLabel* lbl_root;
    GtkSearchEntry* entry;
    GtkToggleButton* btn_case;
    GtkToggleButton* btn_regex;
    GtkWidget* btn_cancel;
    GtkSpinner* spinner;
    GtkLabel* lbl_status;
    GtkListBox* results_list;

    guint debounce_id;
    guint progress_timer_id;
    GCancellable* active_cancellable;
    QuarkSearchParams* active_params;
    guint64 active_gen;
    gboolean disposing;
};

G_DEFINE_FINAL_TYPE(
    QuarkSearchPanel,
    quark_search_panel,
    GTK_TYPE_BOX)

typedef struct
{
    GWeakRef panel_ref;
    QuarkSearchParams* params;
    guint64 gen;
} SearchJobCtx;

static void start_search(QuarkSearchPanel* self);

static void clear_results(QuarkSearchPanel* self)
{
    GtkWidget* child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(self->results_list))) != NULL)
    {
        gtk_list_box_remove(self->results_list, child);
    }
}

static void set_searching_ui(QuarkSearchPanel* self, gboolean searching)
{
    gtk_widget_set_visible(GTK_WIDGET(self->spinner), searching);
    if (searching)
    {
        gtk_spinner_start(self->spinner);
    }
    else
    {
        gtk_spinner_stop(self->spinner);
    }

    gtk_widget_set_visible(self->btn_cancel, searching);
}

static void cancel_active_search(QuarkSearchPanel* self)
{
    if (self->progress_timer_id != 0)
    {
        g_source_remove(self->progress_timer_id);
        self->progress_timer_id = 0;
    }

    if (self->active_cancellable != NULL)
    {
        g_cancellable_cancel(self->active_cancellable);
        g_clear_object(&self->active_cancellable);
    }

    self->active_params = NULL;
    set_searching_ui(self, FALSE);
}

static char* build_highlighted_markup(
    const char* snippet,
    int hl_start_char,
    int hl_end_char)
{
    if (snippet == NULL)
    {
        return g_strdup("");
    }

    glong total = g_utf8_strlen(snippet, -1);
    hl_start_char = CLAMP(hl_start_char, 0, (int) total);
    hl_end_char = CLAMP(hl_end_char, hl_start_char, (int) total);

    const char* p0 = snippet;
    const char* p1 = g_utf8_offset_to_pointer(snippet, hl_start_char);
    const char* p2 = g_utf8_offset_to_pointer(snippet, hl_end_char);
    const char* p3 = snippet + strlen(snippet);

    char* pre = g_markup_escape_text(p0, (gssize) (p1 - p0));
    char* mid = g_markup_escape_text(p1, (gssize) (p2 - p1));
    char* post = g_markup_escape_text(p2, (gssize) (p3 - p2));

    char* markup = g_strdup_printf(
        "%s<span weight=\"bold\" underline=\"single\">%s</span>%s",
        pre, mid, post);

    g_free(pre);
    g_free(mid);
    g_free(post);
    return markup;
}

static void populate_results(QuarkSearchPanel* self, QuarkSearchResults* res)
{
    clear_results(self);
    gtk_widget_remove_css_class(GTK_WIDGET(self->lbl_status), "quark-error");

    if (res == NULL || res->files->len == 0)
    {
        gtk_label_set_text(self->lbl_status, "Sin coincidencias");
        return;
    }

    char* status = g_strdup_printf("%u coincidencia%s en %u archivo%s%s",
                                   res->total_matches,
                                   res->total_matches == 1 ? "" : "s",
                                   res->files->len,
                                   res->files->len == 1 ? "" : "s",
                                   res->truncated ? " (límite alcanzado)" : "");
    gtk_label_set_text(self->lbl_status, status);
    g_free(status);

    for (guint i = 0; i < res->files->len; i++)
    {
        QuarkSearchFileResult* fr = g_ptr_array_index(res->files, i);

        GtkWidget* hdr_row = gtk_list_box_row_new();
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(hdr_row), FALSE);
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(hdr_row), FALSE);
        gtk_widget_add_css_class(hdr_row, "quark-search-file-row");

        GtkWidget* hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        GtkWidget* ico = gtk_image_new_from_icon_name("text-x-generic-symbolic");
        gtk_image_set_pixel_size(GTK_IMAGE(ico), 14);
        GtkWidget* path_lbl = gtk_label_new(fr->rel_path);
        gtk_label_set_ellipsize(GTK_LABEL(path_lbl), PANGO_ELLIPSIZE_START);
        gtk_label_set_xalign(GTK_LABEL(path_lbl), 0.0f);
        gtk_widget_set_hexpand(path_lbl, TRUE);
        gtk_widget_add_css_class(path_lbl, "m3-label-large");
        gtk_widget_set_tooltip_text(hbox, fr->full_path);

        char* cnt_txt = g_strdup_printf("%u", fr->matches->len);
        GtkWidget* cnt_lbl = gtk_label_new(cnt_txt);
        gtk_widget_add_css_class(cnt_lbl, "quark-search-count-chip");
        g_free(cnt_txt);

        gtk_box_append(GTK_BOX(hbox), ico);
        gtk_box_append(GTK_BOX(hbox), path_lbl);
        gtk_box_append(GTK_BOX(hbox), cnt_lbl);
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(hdr_row), hbox);
        gtk_list_box_append(self->results_list, hdr_row);

        for (guint j = 0; j < fr->matches->len; j++)
        {
            QuarkSearchMatch* m = g_ptr_array_index(fr->matches, j);

            GtkWidget* mrow = gtk_list_box_row_new();
            gtk_widget_add_css_class(mrow, "quark-search-match-row");
            g_object_set_data_full(G_OBJECT(mrow), "match-path", g_strdup(fr->full_path), g_free);
            g_object_set_data(G_OBJECT(mrow), "match-line", GINT_TO_POINTER(m->line_number));
            g_object_set_data(G_OBJECT(mrow), "match-col", GINT_TO_POINTER(m->column));

            GtkWidget* mbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
            char* ln_txt = g_strdup_printf("%d", m->line_number);
            GtkWidget* ln_lbl = gtk_label_new(ln_txt);
            gtk_widget_add_css_class(ln_lbl, "quark-search-line-chip");
            gtk_widget_add_css_class(ln_lbl, "monospace");
            g_free(ln_txt);

            GtkWidget* snip_lbl = gtk_label_new(NULL);
            char* markup = build_highlighted_markup(m->line_snippet,
                                                    m->match_start_char,
                                                    m->match_end_char);
            gtk_label_set_markup(GTK_LABEL(snip_lbl), markup);
            g_free(markup);
            gtk_label_set_ellipsize(GTK_LABEL(snip_lbl), PANGO_ELLIPSIZE_END);
            gtk_label_set_xalign(GTK_LABEL(snip_lbl), 0.0f);
            gtk_widget_set_hexpand(snip_lbl, TRUE);
            gtk_widget_add_css_class(snip_lbl, "monospace");
            gtk_widget_set_tooltip_text(mbox, m->line_snippet);

            gtk_box_append(GTK_BOX(mbox), ln_lbl);
            gtk_box_append(GTK_BOX(mbox), snip_lbl);
            gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(mrow), mbox);
            gtk_list_box_append(self->results_list, mrow);
        }
    }
}

static gboolean on_progress_tick(gpointer user_data)
{
    QuarkSearchPanel* self = user_data;
    if (self->disposing || self->active_params == NULL)
    {
        self->progress_timer_id = 0;
        return G_SOURCE_REMOVE;
    }

    int files = g_atomic_int_get(&self->active_params->files_scanned);
    int matches = g_atomic_int_get(&self->active_params->total_matches);
    char* msg = g_strdup_printf("Buscando… %d archivos · %d coincidencias", files, matches);
    gtk_label_set_text(self->lbl_status, msg);
    g_free(msg);
    return G_SOURCE_CONTINUE;
}

static void on_search_finished(GObject* src, GAsyncResult* async_res, gpointer user_data)
{
    (void) src;
    SearchJobCtx* ctx = user_data;
    QuarkSearchPanel* self = g_weak_ref_get(&ctx->panel_ref);

    GError* err = NULL;
    QuarkSearchResults* res = quark_search_finish(async_res, &err);

    if (self != NULL && !self->disposing && ctx->gen == self->active_gen)
    {
        if (self->progress_timer_id != 0)
        {
            g_source_remove(self->progress_timer_id);
            self->progress_timer_id = 0;
        }

        g_clear_object(&self->active_cancellable);
        self->active_params = NULL;
        set_searching_ui(self, FALSE);

        if (g_error_matches(err, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        {
            gtk_label_set_text(self->lbl_status, "Búsqueda cancelada");
        }
        else if (err != NULL)
        {
            clear_results(self);
            gtk_widget_add_css_class(GTK_WIDGET(self->lbl_status), "quark-error");
            char* msg = g_strdup_printf("Expresión inválida: %s", err->message);
            gtk_label_set_text(self->lbl_status, msg);
            g_free(msg);
        }
        else
        {
            populate_results(self, res);
        }
    }

    if (res != NULL)
    {
        quark_search_results_free(res);
    }

    g_clear_error(&err);
    quark_search_params_free(ctx->params);
    g_weak_ref_clear(&ctx->panel_ref);
    g_free(ctx);

    if (self != NULL)
    {
        g_object_unref(self);
    }
}

static void start_search(QuarkSearchPanel* self)
{
    if (self->disposing)
    {
        return;
    }

    if (self->debounce_id != 0)
    {
        g_source_remove(self->debounce_id);
        self->debounce_id = 0;
    }

    cancel_active_search(self);
    gtk_widget_remove_css_class(GTK_WIDGET(self->lbl_status), "quark-error");

    const char* query = gtk_editable_get_text(GTK_EDITABLE(self->entry));
    if (query == NULL || query[0] == '\0')
    {
        clear_results(self);
        gtk_label_set_text(self->lbl_status, "Escribe para buscar en el proyecto");
        return;
    }

    char* root_path = self->root_dir != NULL ? g_file_get_path(self->root_dir) : NULL;
    if (root_path == NULL)
    {
        root_path = g_get_current_dir();
    }

    self->active_gen++;
    self->active_cancellable = g_cancellable_new();
    QuarkSearchParams* params = quark_search_params_new(
        root_path,
        query,
        gtk_toggle_button_get_active(self->btn_regex),
        gtk_toggle_button_get_active(self->btn_case));
    g_free(root_path);

    self->active_params = params;
    set_searching_ui(self, TRUE);
    gtk_label_set_text(self->lbl_status, "Buscando…");
    self->progress_timer_id = g_timeout_add(80, on_progress_tick, self);

    SearchJobCtx* ctx = g_new0(SearchJobCtx, 1);
    g_weak_ref_init(&ctx->panel_ref, self);
    ctx->params = params;
    ctx->gen = self->active_gen;

    quark_search_async(params, self->active_cancellable, on_search_finished, ctx);
}

static gboolean on_debounce_fire(gpointer user_data)
{
    QuarkSearchPanel* self = user_data;
    self->debounce_id = 0;
    start_search(self);
    return G_SOURCE_REMOVE;
}

static void schedule_search(QuarkSearchPanel* self)
{
    if (self->debounce_id != 0)
    {
        g_source_remove(self->debounce_id);
    }

    self->debounce_id = g_timeout_add(220, on_debounce_fire, self);
}

static void on_entry_changed(GtkSearchEntry* entry, gpointer user_data)
{
    (void) entry;
    schedule_search(QUARK_SEARCH_PANEL(user_data));
}

static void on_entry_activate(GtkSearchEntry* entry, gpointer user_data)
{
    (void) entry;
    start_search(QUARK_SEARCH_PANEL(user_data));
}

static void on_option_toggled(GtkToggleButton* btn, gpointer user_data)
{
    (void) btn;
    QuarkSearchPanel* self = user_data;
    const char* q = gtk_editable_get_text(GTK_EDITABLE(self->entry));
    if (q != NULL && q[0] != '\0')
    {
        start_search(self);
    }
}

static void on_cancel_clicked(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    cancel_active_search(QUARK_SEARCH_PANEL(user_data));
}

static void on_close_clicked(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    g_signal_emit(QUARK_SEARCH_PANEL(user_data), signals[SIG_REQUEST_CLOSE], 0);
}

static gboolean on_entry_key(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    (void) state;
    if (keyval == GDK_KEY_Escape)
    {
        g_signal_emit(QUARK_SEARCH_PANEL(user_data), signals[SIG_REQUEST_CLOSE], 0);
        return TRUE;
    }

    return FALSE;
}

static void on_row_activated(GtkListBox* box, GtkListBoxRow* row, gpointer user_data)
{
    (void) box;
    QuarkSearchPanel* self = user_data;
    const char* path = g_object_get_data(G_OBJECT(row), "match-path");
    if (path == NULL)
    {
        return;
    }

    int line = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "match-line"));
    int col = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "match-col"));
    GFile* f = g_file_new_for_path(path);
    g_signal_emit(self, signals[SIG_OPEN_MATCH], 0, f, line, col);
    g_object_unref(f);
}

static void quark_search_panel_dispose(GObject* obj)
{
    QuarkSearchPanel* self = QUARK_SEARCH_PANEL(obj);
    self->disposing = TRUE;
    if (self->debounce_id != 0)
    {
        g_source_remove(self->debounce_id);
        self->debounce_id = 0;
    }

    cancel_active_search(self);
    g_clear_object(&self->root_dir);
    G_OBJECT_CLASS(quark_search_panel_parent_class)->dispose(obj);
}

static void quark_search_panel_class_init(QuarkSearchPanelClass* klass)
{
    GObjectClass* oc = G_OBJECT_CLASS(klass);
    oc->dispose = quark_search_panel_dispose;

    signals[SIG_OPEN_MATCH] = g_signal_new(
        "open-match", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 3, G_TYPE_FILE, G_TYPE_INT, G_TYPE_INT);

    signals[SIG_REQUEST_CLOSE] = g_signal_new(
        "request-close", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void quark_search_panel_init(QuarkSearchPanel* self)
{
    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_size_request(GTK_WIDGET(self), 320, -1);
    gtk_widget_add_css_class(GTK_WIDGET(self), "quark-search-panel");

    /* Cabecera */
    GtkWidget* hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(hdr, "quark-search-header");

    GtkWidget* title = gtk_label_new("BUSCAR EN PROYECTO");
    gtk_widget_add_css_class(title, "m3-label-small");
    gtk_widget_set_hexpand(title, TRUE);
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);

    self->lbl_root = GTK_LABEL(gtk_label_new("Actual"));
    gtk_widget_add_css_class(GTK_WIDGET(self->lbl_root), "quark-search-root-chip");
    gtk_label_set_ellipsize(self->lbl_root, PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(self->lbl_root, 18);

    GtkWidget* close_btn = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_button_set_has_frame(GTK_BUTTON(close_btn), FALSE);
    gtk_widget_set_focus_on_click(close_btn, FALSE);
    gtk_widget_set_tooltip_text(close_btn, "Cerrar buscador (Ctrl+H / Esc)");
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_close_clicked), self);

    gtk_box_append(GTK_BOX(hdr), title);
    gtk_box_append(GTK_BOX(hdr), GTK_WIDGET(self->lbl_root));
    gtk_box_append(GTK_BOX(hdr), close_btn);
    gtk_box_append(GTK_BOX(self), hdr);

    /* Fila de búsqueda + toggles */
    GtkWidget* controls = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(controls, "quark-search-controls");

    GtkWidget* input_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    self->entry = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(self->entry), TRUE);
    gtk_search_entry_set_placeholder_text(self->entry, "Texto o patrón…");

    self->btn_case = GTK_TOGGLE_BUTTON(gtk_toggle_button_new_with_label("Aa"));
    gtk_widget_set_tooltip_text(GTK_WIDGET(self->btn_case), "Distinguir mayúsculas/minúsculas");
    gtk_widget_add_css_class(GTK_WIDGET(self->btn_case), "quark-search-opt-btn");

    self->btn_regex = GTK_TOGGLE_BUTTON(gtk_toggle_button_new_with_label(".*"));
    gtk_widget_set_tooltip_text(GTK_WIDGET(self->btn_regex), "Usar expresión regular (Regex)");
    gtk_widget_add_css_class(GTK_WIDGET(self->btn_regex), "quark-search-opt-btn");

    gtk_box_append(GTK_BOX(input_row), GTK_WIDGET(self->entry));
    gtk_box_append(GTK_BOX(input_row), GTK_WIDGET(self->btn_case));
    gtk_box_append(GTK_BOX(input_row), GTK_WIDGET(self->btn_regex));
    gtk_box_append(GTK_BOX(controls), input_row);

    /* Fila de estado / progreso / cancelar */
    GtkWidget* status_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    self->spinner = GTK_SPINNER(gtk_spinner_new());
    gtk_widget_set_visible(GTK_WIDGET(self->spinner), FALSE);

    self->lbl_status = GTK_LABEL(gtk_label_new("Escribe para buscar en el proyecto"));
    gtk_widget_set_hexpand(GTK_WIDGET(self->lbl_status), TRUE);
    gtk_label_set_xalign(self->lbl_status, 0.0f);
    gtk_label_set_ellipsize(self->lbl_status, PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(GTK_WIDGET(self->lbl_status), "m3-body-small");

    self->btn_cancel = gtk_button_new_with_label("Cancelar");
    gtk_widget_add_css_class(self->btn_cancel, "m3-outlined-btn");
    gtk_widget_set_visible(self->btn_cancel, FALSE);
    g_signal_connect(self->btn_cancel, "clicked", G_CALLBACK(on_cancel_clicked), self);

    gtk_box_append(GTK_BOX(status_row), GTK_WIDGET(self->spinner));
    gtk_box_append(GTK_BOX(status_row), GTK_WIDGET(self->lbl_status));
    gtk_box_append(GTK_BOX(status_row), self->btn_cancel);
    gtk_box_append(GTK_BOX(controls), status_row);

    gtk_box_append(GTK_BOX(self), controls);

    /* Lista de resultados */
    GtkWidget* scr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scr, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    self->results_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_selection_mode(self->results_list, GTK_SELECTION_NONE);
    gtk_widget_add_css_class(GTK_WIDGET(self->results_list), "quark-search-results");
    g_signal_connect(self->results_list, "row-activated", G_CALLBACK(on_row_activated), self);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scr), GTK_WIDGET(self->results_list));
    gtk_box_append(GTK_BOX(self), scr);

    g_signal_connect(self->entry, "search-changed", G_CALLBACK(on_entry_changed), self);
    g_signal_connect(self->entry, "activate", G_CALLBACK(on_entry_activate), self);
    g_signal_connect(self->btn_case, "toggled", G_CALLBACK(on_option_toggled), self);
    g_signal_connect(self->btn_regex, "toggled", G_CALLBACK(on_option_toggled), self);

    GtkEventController* kctl = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(kctl, GTK_PHASE_CAPTURE);
    g_signal_connect(kctl, "key-pressed", G_CALLBACK(on_entry_key), self);
    gtk_widget_add_controller(GTK_WIDGET(self->entry), kctl);
}

GtkWidget* quark_search_panel_new(void)
{
    return g_object_new(QUARK_TYPE_SEARCH_PANEL, NULL);
}

void quark_search_panel_set_root_dir(QuarkSearchPanel* self, GFile* dir)
{
    g_return_if_fail(QUARK_IS_SEARCH_PANEL(self));
    g_clear_object(&self->root_dir);
    if (dir != NULL)
    {
        self->root_dir = g_object_ref(dir);
        char* base = g_file_get_basename(dir);
        gtk_label_set_text(self->lbl_root, base != NULL ? base : "Proyecto");
        char* path = g_file_get_parse_name(dir);
        gtk_widget_set_tooltip_text(GTK_WIDGET(self->lbl_root), path);
        g_free(path);
        g_free(base);
    }
    else
    {
        gtk_label_set_text(self->lbl_root, "Actual");
        gtk_widget_set_tooltip_text(GTK_WIDGET(self->lbl_root), "Directorio de trabajo actual");
    }
}

void quark_search_panel_focus_entry(QuarkSearchPanel* self)
{
    g_return_if_fail(QUARK_IS_SEARCH_PANEL(self));
    gtk_widget_grab_focus(GTK_WIDGET(self->entry));
    gtk_editable_select_region(GTK_EDITABLE(self->entry), 0, -1);
}
