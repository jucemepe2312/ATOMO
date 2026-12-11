/*
 * quark_doc.c - Documento GtkSourceView 5, autocierre de pares y autocompletado.
 */
#include "quark_doc.h"
#include "../config/config.h"
#include "../themes/theme_manager.h"

#include <gtksourceview/completion-providers/words/gtksourcecompletionwords.h>
#include <string.h>

/* ---------- Autocierre de pares ---------- */

static gunichar par_cierre_de(gunichar c)
{
    switch (c)
    {
        case '(':
            return ')';
        case '[':
            return ']';
        case '{':
            return '}';
        case '"':
            return '"';
        case '\'':
            return '\'';
        default:
            return 0;
    }
}

static gboolean par_es_cierre(gunichar c)
{
    return c == ')' || c == ']' || c == '}' || c == '"' || c == '\'';
}

static gunichar car_antes(const GtkTextIter* it)
{
    GtkTextIter t = *it;
    if (!gtk_text_iter_backward_char(&t))
    {
        return 0;
    }
    return gtk_text_iter_get_char(&t);
}

static gboolean sigue_hueco(gunichar c)
{
    return c == 0 || g_unichar_isspace(c) || c == ')' || c == ']' || c == '}' || c == ','
        || c == ';';
}

static gboolean pos_en_contexto(QuarkDoc* d, const GtkTextIter* it, const char* clase,
                                gboolean hasta_fin_de_linea)
{
    GtkTextIter antes = *it;
    if (!gtk_text_iter_backward_char(&antes))
    {
        return FALSE;
    }

    if (!gtk_source_buffer_iter_has_context_class(d->buffer, &antes, clase))
    {
        return FALSE;
    }

    if (hasta_fin_de_linea && gtk_text_iter_ends_line(it))
    {
        return TRUE;
    }
    return gtk_source_buffer_iter_has_context_class(d->buffer, it, clase);
}

static void cursor_a_la_vista(QuarkDoc* d)
{
    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(d->view), gtk_text_buffer_get_insert(tb));
}

static void pares_envolver(QuarkDoc* d, const GtkTextIter* ini, const GtkTextIter* fin,
                           gunichar abre, gunichar cierra)
{
    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    char sa[8], sc[8];
    sa[g_unichar_to_utf8(abre, sa)] = '\0';
    sc[g_unichar_to_utf8(cierra, sc)] = '\0';

    gtk_text_buffer_begin_user_action(tb);
    GtkTextMark* m_ini = gtk_text_buffer_create_mark(tb, NULL, ini, FALSE);
    GtkTextMark* m_fin = gtk_text_buffer_create_mark(tb, NULL, fin, TRUE);
    GtkTextIter it;

    gtk_text_buffer_get_iter_at_mark(tb, &it, m_fin);
    gtk_text_buffer_insert(tb, &it, sc, -1);
    gtk_text_buffer_get_iter_at_mark(tb, &it, m_ini);
    gtk_text_buffer_insert(tb, &it, sa, -1);

    GtkTextIter i2, f2;
    gtk_text_buffer_get_iter_at_mark(tb, &i2, m_ini);
    gtk_text_buffer_get_iter_at_mark(tb, &f2, m_fin);
    gtk_text_buffer_select_range(tb, &f2, &i2);

    gtk_text_buffer_delete_mark(tb, m_ini);
    gtk_text_buffer_delete_mark(tb, m_fin);
    gtk_text_buffer_end_user_action(tb);
    cursor_a_la_vista(d);
}

static gboolean pares_escribir(QuarkDoc* d, gunichar c)
{
    gunichar cierre = par_cierre_de(c);
    if (c == 0 || (cierre == 0 && !par_es_cierre(c)))
    {
        return FALSE;
    }

    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    GtkTextIter ini, fin;

    if (gtk_text_buffer_get_selection_bounds(tb, &ini, &fin))
    {
        if (cierre == 0)
        {
            return FALSE;
        }
        pares_envolver(d, &ini, &fin, c, cierre);
        return TRUE;
    }

    GtkTextIter cur;
    gtk_text_buffer_get_iter_at_mark(tb, &cur, gtk_text_buffer_get_insert(tb));
    gunichar antes = car_antes(&cur);
    gunichar despues = gtk_text_iter_get_char(&cur);
    gboolean comilla = (c == '"' || c == '\'');

    if (comilla && antes == '\\')
    {
        return FALSE;
    }

    if (par_es_cierre(c) && despues == c)
    {
        gtk_text_iter_forward_char(&cur);
        gtk_text_buffer_place_cursor(tb, &cur);
        cursor_a_la_vista(d);
        return TRUE;
    }

    if (cierre == 0)
    {
        return FALSE;
    }

    if (pos_en_contexto(d, &cur, "string", FALSE) || pos_en_contexto(d, &cur, "comment", TRUE))
    {
        return FALSE;
    }

    if (!sigue_hueco(despues))
    {
        return FALSE;
    }

    if (c == '\'' && (g_unichar_isalnum(antes) || antes == '_'))
    {
        return FALSE;
    }

    char par[16];
    int n = g_unichar_to_utf8(c, par);
    n += g_unichar_to_utf8(cierre, par + n);

    gtk_text_buffer_begin_user_action(tb);
    gtk_text_buffer_insert(tb, &cur, par, n);
    gtk_text_iter_backward_char(&cur);
    gtk_text_buffer_place_cursor(tb, &cur);
    gtk_text_buffer_end_user_action(tb);
    cursor_a_la_vista(d);
    return TRUE;
}

static gboolean pares_retroceso(QuarkDoc* d)
{
    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    GtkTextIter ini, fin;
    if (gtk_text_buffer_get_selection_bounds(tb, &ini, &fin))
    {
        return FALSE;
    }

    GtkTextIter cur;
    gtk_text_buffer_get_iter_at_mark(tb, &cur, gtk_text_buffer_get_insert(tb));
    gunichar antes = car_antes(&cur);
    gunichar despues = gtk_text_iter_get_char(&cur);

    if (antes == 0 || despues == 0 || par_cierre_de(antes) != despues)
    {
        return FALSE;
    }

    ini = cur;
    fin = cur;
    gtk_text_iter_backward_char(&ini);
    gtk_text_iter_forward_char(&fin);

    gtk_text_buffer_begin_user_action(tb);
    gtk_text_buffer_delete(tb, &ini, &fin);
    gtk_text_buffer_end_user_action(tb);
    cursor_a_la_vista(d);
    return TRUE;
}

static gboolean pares_enter(QuarkDoc* d)
{
    GtkTextBuffer* tb = GTK_TEXT_BUFFER(d->buffer);
    GtkTextIter ini, fin;
    if (gtk_text_buffer_get_selection_bounds(tb, &ini, &fin))
    {
        return FALSE;
    }

    GtkTextIter cur;
    gtk_text_buffer_get_iter_at_mark(tb, &cur, gtk_text_buffer_get_insert(tb));
    if (car_antes(&cur) != '{' || gtk_text_iter_get_char(&cur) != '}')
    {
        return FALSE;
    }

    ini = cur;
    gtk_text_iter_set_line_offset(&ini, 0);
    fin = ini;
    while (!gtk_text_iter_ends_line(&fin))
    {
        gunichar c = gtk_text_iter_get_char(&fin);
        if (c != ' ' && c != '\t')
        {
            break;
        }
        gtk_text_iter_forward_char(&fin);
    }

    char* sangria = gtk_text_buffer_get_text(tb, &ini, &fin, FALSE);
    GString* nivel = g_string_new(NULL);
    if (strchr(sangria, '\t') == NULL && gtk_source_view_get_insert_spaces_instead_of_tabs(d->view))
    {
        int ancho = gtk_source_view_get_indent_width(d->view);
        if (ancho <= 0)
        {
            ancho = (int) gtk_source_view_get_tab_width(d->view);
        }

        for (int i = 0; i < ancho; i++)
        {
            g_string_append_c(nivel, ' ');
        }
    }
    else
    {
        g_string_append_c(nivel, '\t');
    }

    char* texto = g_strdup_printf("\n%s%s\n%s", sangria, nivel->str, sangria);
    int atras = 1 + (int) g_utf8_strlen(sangria, -1);

    gtk_text_buffer_begin_user_action(tb);
    gtk_text_buffer_insert(tb, &cur, texto, -1);
    gtk_text_iter_backward_chars(&cur, atras);
    gtk_text_buffer_place_cursor(tb, &cur);
    gtk_text_buffer_end_user_action(tb);
    cursor_a_la_vista(d);

    g_free(texto);
    g_string_free(nivel, TRUE);
    g_free(sangria);
    return TRUE;
}

static gboolean on_tecla_pares(GtkEventControllerKey* ctl, guint keyval, guint keycode,
                               GdkModifierType estado, gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    QuarkDoc* d = user_data;
    QuarkConfig* cfg = quark_config_get_default();

    if (!quark_config_get_auto_close_pairs(cfg)
        || !gtk_text_view_get_editable(GTK_TEXT_VIEW(d->view)))
    {
        return FALSE;
    }

    if ((estado & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK | GDK_META_MASK)) != 0)
    {
        return FALSE;
    }

    if (keyval == GDK_KEY_BackSpace)
    {
        return pares_retroceso(d);
    }

    if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter)
    {
        return pares_enter(d);
    }
    return pares_escribir(d, gdk_keyval_to_unicode(keyval));
}

static void on_tab_middle_click(GtkGestureClick* gesture,
                                gint n_press,
                                gdouble x,
                                gdouble y,
                                gpointer user_data)
{
    (void) gesture;
    (void) x;
    (void) y;
    if (n_press != 1)
    {
        return;
    }
    GtkWidget* close_btn = GTK_WIDGET(user_data);
    if (GTK_IS_BUTTON(close_btn))
    {
        g_signal_emit_by_name(close_btn, "clicked");
    }
}

static void doc_free(gpointer p)
{
    QuarkDoc* d = p;
    g_clear_object(&d->words_provider);
    g_clear_object(&d->sfile);
    g_free(d);
}

QuarkDoc* quark_doc_new(GtkNotebook* nb,
                        GCallback on_close_cb,
                        GCallback on_modified_cb,
                        GCallback on_cursor_cb,
                        gpointer user_data)
{
    QuarkDoc* doc = g_new0(QuarkDoc, 1);

    doc->scr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(doc->scr, TRUE);

    doc->view = GTK_SOURCE_VIEW(gtk_source_view_new());
    doc->buffer = GTK_SOURCE_BUFFER(gtk_text_view_get_buffer(GTK_TEXT_VIEW(doc->view)));
    doc->sfile = gtk_source_file_new();

    GtkTextView* tv = GTK_TEXT_VIEW(doc->view);
    gtk_text_view_set_monospace(tv, TRUE);
    gtk_text_view_set_left_margin(tv, 12);
    gtk_text_view_set_right_margin(tv, 12);
    gtk_text_view_set_top_margin(tv, 10);
    gtk_text_view_set_bottom_margin(tv, 10);
    gtk_widget_add_css_class(GTK_WIDGET(doc->view), "quark-code-view");

    gtk_source_view_set_auto_indent(doc->view, TRUE);
    gtk_source_view_set_indent_on_tab(doc->view, TRUE);
    gtk_source_view_set_smart_home_end(doc->view, GTK_SOURCE_SMART_HOME_END_BEFORE);
    gtk_source_buffer_set_highlight_matching_brackets(doc->buffer, TRUE);

    doc->words_provider = gtk_source_completion_words_new("Palabras");
    gtk_source_completion_words_register(doc->words_provider, GTK_TEXT_BUFFER(doc->buffer));
    g_object_set_data(G_OBJECT(doc->scr), "words-registered", GINT_TO_POINTER(FALSE));

    quark_doc_apply_settings(doc);

    GtkEventController* pares = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(pares, GTK_PHASE_CAPTURE);
    g_signal_connect(pares, "key-pressed", G_CALLBACK(on_tecla_pares), doc);
    gtk_widget_add_controller(GTK_WIDGET(doc->view), pares);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(doc->scr), GTK_WIDGET(doc->view));

    doc->label = gtk_label_new(NULL);
    gtk_label_set_ellipsize(GTK_LABEL(doc->label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(doc->label), 28);

    GtkWidget* btn = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_focus_on_click(btn, FALSE);
    gtk_widget_set_tooltip_text(btn, "Cerrar (Ctrl+W)");
    g_object_set_data(G_OBJECT(btn), "doc-scr", doc->scr);
    if (on_close_cb != NULL)
    {
        g_signal_connect(btn, "clicked", on_close_cb, user_data);
    }

    GtkWidget* tab = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(tab), doc->label);
    gtk_box_append(GTK_BOX(tab), btn);

    if (on_close_cb != NULL)
    {
        GtkGesture* mid = gtk_gesture_click_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(mid), GDK_BUTTON_MIDDLE);
        g_signal_connect(mid, "pressed", G_CALLBACK(on_tab_middle_click), btn);
        gtk_widget_add_controller(tab, GTK_EVENT_CONTROLLER(mid));
    }

    g_object_set_data_full(G_OBJECT(doc->scr), "doc", doc, doc_free);

    if (on_modified_cb != NULL)
    {
        g_signal_connect(doc->buffer, "modified-changed", on_modified_cb, doc);
    }

    if (on_cursor_cb != NULL)
    {
        g_signal_connect(doc->buffer, "notify::cursor-position", on_cursor_cb, user_data);
    }

    int idx = gtk_notebook_append_page(nb, doc->scr, tab);
    gtk_notebook_set_tab_reorderable(nb, doc->scr, TRUE);
    gtk_notebook_set_current_page(nb, idx);

    quark_doc_update_tab_label(doc);
    gtk_widget_grab_focus(GTK_WIDGET(doc->view));
    return doc;
}

QuarkDoc* quark_doc_from_page(GtkWidget* page)
{
    if (page == NULL)
    {
        return NULL;
    }
    return g_object_get_data(G_OBJECT(page), "doc");
}

void quark_doc_apply_settings(QuarkDoc* doc)
{
    if (doc == NULL)
    {
        return;
    }
    QuarkConfig* cfg = quark_config_get_default();
    QuarkThemeManager* tm = quark_theme_manager_get_default();

    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(doc->view), quark_config_get_wrap_mode(cfg));
    gtk_source_view_set_tab_width(doc->view, (guint) quark_config_get_tab_width(cfg));
    gtk_source_view_set_indent_width(doc->view, -1);
    gtk_source_view_set_insert_spaces_instead_of_tabs(doc->view,
                                                      quark_config_get_insert_spaces(cfg));
    gtk_source_view_set_show_line_numbers(doc->view, quark_config_get_show_line_numbers(cfg));
    gtk_source_view_set_highlight_current_line(doc->view,
                                               quark_config_get_highlight_current_line(cfg));

    GtkSourceCompletion* comp = gtk_source_view_get_completion(doc->view);
    if (comp != NULL && doc->words_provider != NULL)
    {
        gboolean want = quark_config_get_autocomplete_enabled(cfg);
        gboolean registered = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(doc->scr),
                                                                "words-registered"));
        if (want && !registered)
        {
            gtk_source_completion_add_provider(comp,
                                               GTK_SOURCE_COMPLETION_PROVIDER(doc->words_provider));
            g_object_set_data(G_OBJECT(doc->scr), "words-registered", GINT_TO_POINTER(TRUE));
        }
        else if (!want && registered)
        {
            gtk_source_completion_remove_provider(comp,
                                                  GTK_SOURCE_COMPLETION_PROVIDER(doc->words_provider));
            g_object_set_data(G_OBJECT(doc->scr), "words-registered", GINT_TO_POINTER(FALSE));
        }
    }

    quark_theme_manager_apply_to_source_buffer(tm, doc->buffer);
}

gboolean quark_doc_is_modified(QuarkDoc* doc)
{
    return gtk_text_buffer_get_modified(GTK_TEXT_BUFFER(doc->buffer));
}

gboolean quark_doc_is_pristine(QuarkDoc* doc)
{
    return doc != NULL
        && gtk_source_file_get_location(doc->sfile) == NULL
        && !quark_doc_is_modified(doc)
        && gtk_text_buffer_get_char_count(GTK_TEXT_BUFFER(doc->buffer)) == 0;
}

char* quark_doc_get_display_name(QuarkDoc* doc)
{
    GFile* loc = gtk_source_file_get_location(doc->sfile);
    if (loc != NULL)
    {
        char* base = g_file_get_basename(loc);
        if (base != NULL)
        {
            return base;
        }
    }
    return g_strdup("Sin título");
}

void quark_doc_update_tab_label(QuarkDoc* doc)
{
    char* nombre = quark_doc_get_display_name(doc);
    char* texto = g_strdup_printf("%s%s", quark_doc_is_modified(doc) ? "● " : "", nombre);
    gtk_label_set_text(GTK_LABEL(doc->label), texto);

    GFile* loc = gtk_source_file_get_location(doc->sfile);
    if (loc != NULL)
    {
        char* ruta = g_file_get_parse_name(loc);
        gtk_widget_set_tooltip_text(doc->label, ruta);
        g_free(ruta);
    }
    else
    {
        gtk_widget_set_tooltip_text(doc->label, NULL);
    }

    g_free(texto);
    g_free(nombre);
}

void quark_doc_detect_language(QuarkDoc* doc)
{
    g_return_if_fail(doc != NULL);

    GtkSourceLanguageManager* lm = gtk_source_language_manager_get_default();
    GFile* loc = gtk_source_file_get_location(doc->sfile);
    GtkSourceLanguage* lang = NULL;
    char* base = loc != NULL ? g_file_get_basename(loc) : NULL;

    if (base != NULL)
    {
        lang = gtk_source_language_manager_guess_language(lm, base, NULL);
    }

    if (lang == NULL)
    {
        GtkTextIter ini, fin;
        gtk_text_buffer_get_start_iter(GTK_TEXT_BUFFER(doc->buffer), &ini);
        fin = ini;
        gtk_text_iter_forward_chars(&fin, 512);
        char* sample = gtk_text_buffer_get_text(GTK_TEXT_BUFFER(doc->buffer), &ini, &fin, FALSE);

        if (sample != NULL && sample[0] != '\0')
        {
            gboolean uncertain = FALSE;
            char* ctype = g_content_type_guess(base,
                                               (const guchar*) sample,
                                               strlen(sample),
                                               &uncertain);
            if (ctype != NULL && (!uncertain || base != NULL))
            {
                lang = gtk_source_language_manager_guess_language(lm, base, ctype);
            }
            g_free(ctype);
        }
        g_free(sample);
    }

    g_free(base);
    gtk_source_buffer_set_language(doc->buffer, lang);
    gtk_source_buffer_set_highlight_syntax(doc->buffer, lang != NULL);
}

gboolean quark_doc_is_c_like(QuarkDoc* doc)
{
    GtkSourceLanguage* lang = gtk_source_buffer_get_language(doc->buffer);
    if (lang == NULL)
    {
        return FALSE;
    }
    const char* id = gtk_source_language_get_id(lang);
    return g_strcmp0(id, "c") == 0 || g_strcmp0(id, "cpp") == 0
        || g_strcmp0(id, "chdr") == 0 || g_strcmp0(id, "cpphdr") == 0;
}
