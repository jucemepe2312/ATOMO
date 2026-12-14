/*
 * preferences_dialog.c - Diálogo de Preferencias Material You Expressive.
 */
#include "preferences_dialog.h"
#include "../config/config.h"
#include "../core/quark_paths.h"
#include "../themes/theme_manager.h"

#include <gtksourceview/gtksource.h>
#include <stdio.h>
#include <string.h>

struct _QuarkPreferencesDialog
{
    GtkWindow parent_instance;

    QuarkConfig* cfg;
    QuarkThemeManager* tm;

    gboolean syncing_ui;

    /* Apariencia */
    GtkDropDown* dd_theme_mode;
    GtkBox* themes_flow_box;
    GtkSwitch* sw_dynamic_palette;
    GtkColorDialogButton* btn_seed_color;
    GtkDropDown* dd_density;
    GtkFontDialogButton* btn_editor_font;
    GtkSwitch* sw_sync_scheme;
    GtkDropDown* dd_source_scheme;
    GtkBox* preview_swatches;

    /* Editor */
    GtkSpinButton* sp_tab_width;
    GtkSwitch* sw_insert_spaces;
    GtkSwitch* sw_line_numbers;
    GtkSwitch* sw_highlight_line;
    GtkDropDown* dd_wrap_mode;
    GtkSwitch* sw_auto_close;
    GtkSwitch* sw_autocomplete;
    GtkDropDown* dd_format_engine;
    GtkListBox* formatters_list;

    /* Terminal */
    GtkEntry* ent_term_shell;
    GtkFontDialogButton* btn_term_font;
    GtkScale* scale_term_opacity;
    GtkDropDown* dd_term_theme;

    /* Atajos */
    GtkListBox* keybindings_list;
    GtkButton* capturing_btn;
    char* capturing_action;

    /* Avanzado */
    GtkEntry* ent_plugins_path;
    GtkSwitch* sw_enable_logs;
};

G_DEFINE_FINAL_TYPE(
    QuarkPreferencesDialog,
    quark_preferences_dialog,
    GTK_TYPE_WINDOW)

static void sync_controls_from_config(QuarkPreferencesDialog* self);

static void rebuild_theme_cards(QuarkPreferencesDialog* self);

static void rebuild_keybindings_list(QuarkPreferencesDialog* self);

static void rebuild_formatters_list(QuarkPreferencesDialog* self);

/* ---------- Helpers visuales Material 3 ---------- */

static GtkWidget* make_section_header(const char* title, const char* subtitle)
{
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_bottom(box, 14);

    GtkWidget* t = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    gtk_widget_add_css_class(t, "m3-headline-small");
    gtk_box_append(GTK_BOX(box), t);

    if (subtitle != NULL)
    {
        GtkWidget* s = gtk_label_new(subtitle);
        gtk_label_set_xalign(GTK_LABEL(s), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(s), TRUE);
        gtk_widget_add_css_class(s, "m3-body-small");
        gtk_box_append(GTK_BOX(box), s);
    }

    return box;
}

static GtkWidget* make_group_title(const char* text)
{
    GtkWidget* lbl = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_widget_add_css_class(lbl, "m3-title-small");
    gtk_widget_set_margin_top(lbl, 8);
    gtk_widget_set_margin_bottom(lbl, 6);
    return lbl;
}

static GtkWidget* make_group_card(void)
{
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(box, "quark-prefs-group");
    return box;
}

static GtkWidget* make_pref_row(const char* title, const char* subtitle, GtkWidget* control)
{
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(row, "quark-prefs-row");

    GtkWidget* labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(labels, TRUE);
    gtk_widget_set_valign(labels, GTK_ALIGN_CENTER);

    GtkWidget* t = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    gtk_widget_add_css_class(t, "m3-body-medium");
    gtk_box_append(GTK_BOX(labels), t);

    if (subtitle != NULL && subtitle[0] != '\0')
    {
        GtkWidget* s = gtk_label_new(subtitle);
        gtk_label_set_xalign(GTK_LABEL(s), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(s), TRUE);
        gtk_widget_add_css_class(s, "m3-body-small");
        gtk_box_append(GTK_BOX(labels), s);
    }

    gtk_box_append(GTK_BOX(row), labels);
    if (control != NULL)
    {
        gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(row), control);
    }

    return row;
}

static void draw_color_swatch(
    GtkDrawingArea* area,
    cairo_t* cr,
    int width,
    int height,
    gpointer data)
{
    (void) area;
    const GdkRGBA* rgba = data;
    double cx = width * 0.5;
    double cy = height * 0.5;
    double r = MIN(width, height) * 0.5 - 1.0;
    if (r <= 0.0)
    {
        return;
    }

    cairo_arc(cr, cx, cy, r, 0.0, 2.0 * G_PI);
    gdk_cairo_set_source_rgba(cr, rgba);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0.5, 0.5, 0.5, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

static GtkWidget* make_color_swatch(const char* hex, const char* tooltip)
{
    GtkWidget* sw = gtk_drawing_area_new();
    gtk_widget_set_size_request(sw, 16, 16);
    gtk_widget_add_css_class(sw, "quark-swatch");
    if (tooltip != NULL)
    {
        gtk_widget_set_tooltip_text(sw, tooltip);
    }

    GdkRGBA* rgba = g_new0(GdkRGBA, 1);
    if (!gdk_rgba_parse(rgba, hex != NULL ? hex : "#808080"))
    {
        gdk_rgba_parse(rgba, "#808080");
    }

    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(sw), draw_color_swatch, rgba, g_free);
    return sw;
}

static GtkWidget* wrap_scrolled_page(GtkWidget* content)
{
    gtk_widget_add_css_class(content, "quark-prefs-page");
    GtkWidget* scr = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scr), content);
    return scr;
}

/* ---------- Vista previa en vivo de paleta ---------- */

static void update_palette_preview(QuarkPreferencesDialog* self)
{
    if (self->preview_swatches == NULL)
    {
        return;
    }

    GtkWidget* child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(self->preview_swatches))) != NULL)
    {
        gtk_box_remove(self->preview_swatches, child);
    }

    const QuarkM3Palette* p = quark_theme_manager_get_effective_palette(self->tm);
    const struct
    {
        const char* label;
        const char* hex;
    } items[] = {
        {
            "Primary", p->primary
        },
        {"Primary Container", p->primary_container},
        {"Secondary", p->secondary},
        {"Tertiary", p->tertiary},
        {"Surface", p->surface},
        {"Surface High", p->surface_container_high},
    };

    for (gsize i = 0; i < G_N_ELEMENTS(items); i++)
    {
        GtkWidget* pill = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_box_append(GTK_BOX(pill), make_color_swatch(items[i].hex, items[i].hex));
        GtkWidget* lbl = gtk_label_new(items[i].label);
        gtk_widget_add_css_class(lbl, "m3-body-small");
        gtk_box_append(GTK_BOX(pill), lbl);
        gtk_box_append(self->preview_swatches, pill);
    }
}

/* ---------- Callbacks de Apariencia ---------- */

static void on_theme_mode_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    guint sel = gtk_drop_down_get_selected(self->dd_theme_mode);
    quark_config_set_theme_mode(self->cfg, (QuarkThemeMode) sel);
    update_palette_preview(self);
}

static void on_theme_card_clicked(GtkButton* btn, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    const char* theme_id = g_object_get_data(G_OBJECT(btn), "theme-id");
    if (theme_id == NULL)
    {
        return;
    }

    self->syncing_ui = TRUE;
    quark_config_set_use_dynamic_palette(self->cfg, FALSE);
    gtk_switch_set_active(self->sw_dynamic_palette, FALSE);

    const QuarkThemeInfo* info = quark_theme_manager_find_theme(self->tm, theme_id);
    if (info != NULL)
    {
        QuarkThemeMode mode = info->is_dark ? QUARK_THEME_MODE_DARK : QUARK_THEME_MODE_LIGHT;
        quark_config_set_theme_mode(self->cfg, mode);
        gtk_drop_down_set_selected(self->dd_theme_mode, (guint) mode);
    }

    quark_config_set_theme_id(self->cfg, theme_id);
    self->syncing_ui = FALSE;

    rebuild_theme_cards(self);
    update_palette_preview(self);
}

static void on_dynamic_palette_toggled(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    gboolean active = gtk_switch_get_active(self->sw_dynamic_palette);
    quark_config_set_use_dynamic_palette(self->cfg, active);
    rebuild_theme_cards(self);
    update_palette_preview(self);
}

static void on_seed_color_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    const GdkRGBA* rgba = gtk_color_dialog_button_get_rgba(self->btn_seed_color);
    if (rgba == NULL)
    {
        return;
    }

    char hex[16];
    snprintf(hex, sizeof(hex), "#%02X%02X%02X",
             (int)(CLAMP(rgba->red, 0.0, 1.0) * 255.0 + 0.5),
        (int)(CLAMP(rgba->green, 0.0, 1.0) * 255.0 + 0.5),
        (int)(CLAMP(rgba->blue, 0.0, 1.0) * 255.0 + 0.5));

    self->syncing_ui = TRUE;
    quark_config_set_use_dynamic_palette(self->cfg, TRUE);
    gtk_switch_set_active(self->sw_dynamic_palette, TRUE);
    self->syncing_ui = FALSE;

    quark_config_set_seed_color(self->cfg, hex);
    update_palette_preview(self);
}

static void on_density_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    quark_config_set_ui_density(self->cfg,
        (QuarkUiDensity) gtk_drop_down_get_selected(self->dd_density));
}

static void on_editor_font_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    PangoFontDescription* desc = gtk_font_dialog_button_get_font_desc(self->btn_editor_font);
    if (desc != NULL)
    {
        char* str = pango_font_description_to_string(desc);
        quark_config_set_editor_font(self->cfg, str);
        g_free(str);
    }
}

static void on_sync_scheme_toggled(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    gboolean sync = gtk_switch_get_active(self->sw_sync_scheme);
    quark_config_set_sync_source_scheme(self->cfg, sync);
    gtk_widget_set_sensitive(GTK_WIDGET(self->dd_source_scheme), !sync);
}

static void on_source_scheme_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    (void) pspec;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    GtkStringObject* str = GTK_STRING_OBJECT(gtk_drop_down_get_selected_item(self->dd_source_scheme));
    if (str != NULL)
    {
        quark_config_set_source_scheme_id(self->cfg, gtk_string_object_get_string(str));
    }
}

static void on_reload_user_themes(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    QuarkPreferencesDialog* self = user_data;
    quark_theme_manager_reload_themes(self->tm);
    rebuild_theme_cards(self);
}

static void on_open_themes_dir(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    char* dir = quark_paths_user_themes_dir();
    GFile* f = g_file_new_for_path(dir);
    GtkFileLauncher* launcher = gtk_file_launcher_new(f);
    gtk_file_launcher_launch(launcher, GTK_WINDOW(user_data), NULL, NULL, NULL);
    g_object_unref(launcher);
    g_object_unref(f);
    g_free(dir);
}

static void rebuild_theme_cards(QuarkPreferencesDialog* self)
{
    if (self->themes_flow_box == NULL)
    {
        return;
    }

    GtkWidget* child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(self->themes_flow_box))) != NULL)
    {
        gtk_box_remove(self->themes_flow_box, child);
    }

    const char* active_id = quark_config_get_theme_id(self->cfg);
    gboolean dyn = quark_config_get_use_dynamic_palette(self->cfg);
    GPtrArray* list = quark_theme_manager_get_themes(self->tm);

    GtkWidget* row_box = NULL;
    for (guint i = 0; i < list->len; i++)
    {
        if (i % 2 == 0)
        {
            row_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
            gtk_box_set_homogeneous(GTK_BOX(row_box), TRUE);
            gtk_box_append(self->themes_flow_box, row_box);
        }

        const QuarkThemeInfo* t = g_ptr_array_index(list, i);
        GtkWidget* card = gtk_button_new();
        gtk_widget_add_css_class(card, "quark-theme-card");
        if (!dyn && g_strcmp0(active_id, t->id) == 0)
        {
            gtk_widget_add_css_class(card, "selected");
        }

        GtkWidget* inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget* swatches = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_set_valign(swatches, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(swatches), make_color_swatch(t->preview_surface, "Surface"));
        gtk_box_append(GTK_BOX(swatches), make_color_swatch(t->preview_primary, "Primary"));
        gtk_box_append(GTK_BOX(swatches), make_color_swatch(t->preview_tertiary, "Tertiary"));

        GtkWidget* txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(txt, TRUE);
        GtkWidget* name_lbl = gtk_label_new(t->display_name);
        gtk_label_set_xalign(GTK_LABEL(name_lbl), 0.0f);
        gtk_widget_add_css_class(name_lbl, "m3-title-small");
        GtkWidget* kind_lbl = gtk_label_new(t->is_dark ? "Oscuro" : "Claro");
        gtk_label_set_xalign(GTK_LABEL(kind_lbl), 0.0f);
        gtk_widget_add_css_class(kind_lbl, "m3-body-small");

        gtk_box_append(GTK_BOX(txt), name_lbl);
        gtk_box_append(GTK_BOX(txt), kind_lbl);
        gtk_box_append(GTK_BOX(inner), swatches);
        gtk_box_append(GTK_BOX(inner), txt);
        gtk_button_set_child(GTK_BUTTON(card), inner);

        g_object_set_data_full(G_OBJECT(card), "theme-id", g_strdup(t->id), g_free);
        g_signal_connect(card, "clicked", G_CALLBACK(on_theme_card_clicked), self);
        gtk_box_append(GTK_BOX(row_box), card);
    }
}

static GtkWidget* build_appearance_page(QuarkPreferencesDialog* self)
{
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(page), make_section_header(
        "Apariencia",
        "Personaliza el sistema Material You Expressive, la paleta dinámica por color semilla y la tipografía."));

    /* Grupo Tema y Paleta */
    gtk_box_append(GTK_BOX(page), make_group_title("Tema y paleta dinámica"));
    GtkWidget* g1 = make_group_card();

    const char * modes[] = {"Automático (Sistema)", "Claro", "Oscuro", NULL};
    self->dd_theme_mode = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(modes));
    g_signal_connect(self->dd_theme_mode, "notify::selected", G_CALLBACK(on_theme_mode_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Modo de color", "Claro, oscuro o automático del sistema",
        GTK_WIDGET(self->dd_theme_mode)));

    self->sw_dynamic_palette = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_dynamic_palette, "notify::active", G_CALLBACK(on_dynamic_palette_toggled),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Paleta dinámica Material You", "Genera todos los tokens a partir del color semilla",
        GTK_WIDGET(self->sw_dynamic_palette)));

    GtkColorDialog* cdlg = gtk_color_dialog_new();
    gtk_color_dialog_set_with_alpha(cdlg, FALSE);
    self->btn_seed_color = GTK_COLOR_DIALOG_BUTTON(gtk_color_dialog_button_new(cdlg));
    g_signal_connect(self->btn_seed_color, "notify::rgba", G_CALLBACK(on_seed_color_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Color semilla",
        "Editor simple de tema: genera primary, secondary, tertiary y superficies",
        GTK_WIDGET(self->btn_seed_color)));

    self->preview_swatches = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10));
    gtk_widget_set_margin_top(GTK_WIDGET(self->preview_swatches), 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(self->preview_swatches), 6);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Vista previa en vivo", NULL, GTK_WIDGET(self->preview_swatches)));
    gtk_box_append(GTK_BOX(page), g1);

    /* Tarjetas de temas */
    GtkWidget* themes_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget* ttitle = make_group_title("Temas instalados y personalizados (~/.config/quark/themes)");
    gtk_widget_set_hexpand(ttitle, TRUE);
    GtkWidget* btn_reload = gtk_button_new_with_label("Recargar");
    gtk_widget_add_css_class(btn_reload, "m3-tonal-btn");
    g_signal_connect(btn_reload, "clicked", G_CALLBACK(on_reload_user_themes), self);
    GtkWidget* btn_folder = gtk_button_new_with_label("Abrir carpeta");
    gtk_widget_add_css_class(btn_folder, "m3-outlined-btn");
    g_signal_connect(btn_folder, "clicked", G_CALLBACK(on_open_themes_dir), self);
    gtk_box_append(GTK_BOX(themes_hdr), ttitle);
    gtk_box_append(GTK_BOX(themes_hdr), btn_reload);
    gtk_box_append(GTK_BOX(themes_hdr), btn_folder);
    gtk_box_append(GTK_BOX(page), themes_hdr);

    self->themes_flow_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 10));
    gtk_box_append(GTK_BOX(page), GTK_WIDGET(self->themes_flow_box));

    /* Densidad y tipografía */
    gtk_box_append(GTK_BOX(page), make_group_title("Densidad, tipografía y esquema de código"));
    GtkWidget* g2 = make_group_card();

    const char * densities[] = {"Compacto", "Cómodo", "Expresivo", NULL};
    self->dd_density = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(densities));
    g_signal_connect(self->dd_density, "notify::selected", G_CALLBACK(on_density_changed), self);
    gtk_box_append(GTK_BOX(g2),
        make_pref_row("Densidad de interfaz", "Escala de espaciado basada en grid de 4px/8px",
        GTK_WIDGET(self->dd_density)));

    GtkFontDialog* fdlg = gtk_font_dialog_new();
    self->btn_editor_font = GTK_FONT_DIALOG_BUTTON(gtk_font_dialog_button_new(fdlg));
    g_signal_connect(self->btn_editor_font, "notify::font-desc", G_CALLBACK(on_editor_font_changed),
        self);
    gtk_box_append(GTK_BOX(g2),
        make_pref_row("Fuente del editor", "Familia y tamaño para GtkSourceView",
        GTK_WIDGET(self->btn_editor_font)));

    self->sw_sync_scheme = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_sync_scheme, "notify::active", G_CALLBACK(on_sync_scheme_toggled), self);
    gtk_box_append(GTK_BOX(g2),
        make_pref_row("Sincronizar esquema de código", "Alinea GtkSourceStyleScheme con el tema UI activo",
        GTK_WIDGET(self->sw_sync_scheme)));

    GtkSourceStyleSchemeManager* sm = gtk_source_style_scheme_manager_get_default();
    const char* const* scheme_ids = gtk_source_style_scheme_manager_get_scheme_ids(sm);
    self->dd_source_scheme = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(scheme_ids));
    g_signal_connect(self->dd_source_scheme, "notify::selected", G_CALLBACK(on_source_scheme_changed),
        self);
    gtk_box_append(GTK_BOX(g2),
        make_pref_row("Esquema GtkSourceView manual",
        "Usado cuando la sincronización automática está desactivada",
        GTK_WIDGET(self->dd_source_scheme)));

    gtk_box_append(GTK_BOX(page), g2);
    return wrap_scrolled_page(page);
}

/* ---------- Página Editor ---------- */

static void on_tab_width_changed(GtkSpinButton* sp, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    quark_config_set_tab_width(self->cfg, gtk_spin_button_get_value_as_int(sp));
}

static void on_insert_spaces_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_insert_spaces(self->cfg, gtk_switch_get_active(self->sw_insert_spaces));
    }
}

static void on_line_numbers_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_show_line_numbers(self->cfg, gtk_switch_get_active(self->sw_line_numbers));
    }
}

static void on_highlight_line_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_highlight_current_line(self->cfg, gtk_switch_get_active(self->sw_highlight_line));
    }
}

static void on_wrap_changed(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_wrap_mode(self->cfg, (GtkWrapMode) gtk_drop_down_get_selected(self->dd_wrap_mode));
    }
}

static void on_auto_close_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_auto_close_pairs(self->cfg, gtk_switch_get_active(self->sw_auto_close));
    }
}

static void on_autocomplete_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_autocomplete_enabled(self->cfg, gtk_switch_get_active(self->sw_autocomplete));
    }
}

static void on_format_engine_changed(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    static const char * engines[] = {"auto", "internal", "clang-format"};
    guint idx = gtk_drop_down_get_selected(self->dd_format_engine);
    if (idx < G_N_ELEMENTS(engines))
    {
        quark_config_set_format_engine(self->cfg, engines[idx]);
    }
}

static void on_formatter_entry_activate(GtkEntry* entry, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    const char* lang = g_object_get_data(G_OBJECT(entry), "lang-id");
    const char* val = gtk_editable_get_text(GTK_EDITABLE(entry));
    if (lang != NULL && val != NULL)
    {
        quark_config_set_formatter_for_lang(self->cfg, lang, val);
    }
}

static void rebuild_formatters_list(QuarkPreferencesDialog* self)
{
    if (self->formatters_list == NULL)
    {
        return;
    }

    GtkWidget* child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(self->formatters_list))) != NULL)
    {
        gtk_list_box_remove(self->formatters_list, child);
    }

    GHashTable* map = quark_config_get_formatters_map(self->cfg);
    GList* keys = g_list_sort(g_hash_table_get_keys(map), (GCompareFunc) g_strcmp0);

    for (GList * l = keys; l != NULL; l = l->next)
    {
        const char* lang = l->data;
        const char* fmt = g_hash_table_lookup(map, lang);

        GtkWidget* entry = gtk_entry_new();
        gtk_editable_set_text(GTK_EDITABLE(entry), fmt != NULL ? fmt : "");
        gtk_widget_set_size_request(entry, 210, -1);
        g_object_set_data_full(G_OBJECT(entry), "lang-id", g_strdup(lang), g_free);
        g_signal_connect(entry, "activate", G_CALLBACK(on_formatter_entry_activate), self);

        GtkWidget* save = gtk_button_new_from_icon_name("emblem-ok-symbolic");
        gtk_widget_add_css_class(save, "m3-tonal-btn");
        gtk_widget_set_tooltip_text(save, "Aplicar formateador");
        g_signal_connect_swapped(save, "clicked", G_CALLBACK(on_formatter_entry_activate), entry);

        GtkWidget* ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_box_append(GTK_BOX(ctrl), entry);
        gtk_box_append(GTK_BOX(ctrl), save);

        gtk_list_box_append(self->formatters_list,
            make_pref_row(lang, "Motor o comando formateador", ctrl));
    }

    g_list_free(keys);
    g_hash_table_unref(map);
}

static GtkWidget* build_editor_page(QuarkPreferencesDialog* self)
{
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(page), make_section_header(
        "Editor",
        "Ajusta el comportamiento de GtkSourceView, indentación y formateadores por lenguaje."));

    gtk_box_append(GTK_BOX(page), make_group_title("Edición y visualización"));
    GtkWidget* g1 = make_group_card();

    self->sp_tab_width = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(2, 16, 1));
    g_signal_connect(self->sp_tab_width, "value-changed", G_CALLBACK(on_tab_width_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Tamaño de tabulación", "Número de espacios por nivel de sangría",
        GTK_WIDGET(self->sp_tab_width)));

    self->sw_insert_spaces = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_insert_spaces, "notify::active", G_CALLBACK(on_insert_spaces_toggled),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Insertar espacios", "Usa espacios en lugar de carácter Tab",
        GTK_WIDGET(self->sw_insert_spaces)));

    self->sw_line_numbers = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_line_numbers, "notify::active", G_CALLBACK(on_line_numbers_toggled),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Numeración de líneas", "Muestra el margen de líneas a la izquierda",
        GTK_WIDGET(self->sw_line_numbers)));

    self->sw_highlight_line = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_highlight_line, "notify::active", G_CALLBACK(on_highlight_line_toggled),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Resaltar línea actual", "Destaca suavemente la línea del cursor",
        GTK_WIDGET(self->sw_highlight_line)));

    const char * wraps[] = {"Sin ajuste", "Por palabra", "Por carácter", "Palabra y carácter", NULL};
    self->dd_wrap_mode = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(wraps));
    g_signal_connect(self->dd_wrap_mode, "notify::selected", G_CALLBACK(on_wrap_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Ajuste de línea", "Cómo se dividen las líneas largas",
        GTK_WIDGET(self->dd_wrap_mode)));

    self->sw_auto_close = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_auto_close, "notify::active", G_CALLBACK(on_auto_close_toggled), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Autocierre de pares", "Cierra automáticamente (), [], {}, \"\" y ''",
        GTK_WIDGET(self->sw_auto_close)));

    self->sw_autocomplete = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_autocomplete, "notify::active", G_CALLBACK(on_autocomplete_toggled),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Autocompletado de palabras", "Sugerencias basadas en palabras del documento",
        GTK_WIDGET(self->sw_autocomplete)));
    gtk_box_append(GTK_BOX(page), g1);

    gtk_box_append(GTK_BOX(page), make_group_title("Formateador de código"));
    GtkWidget* g2 = make_group_card();
    const char * engines[] = {"Automático (interno / clang-format)", "Interno de Quark (Allman)",
            "clang-format", NULL};
    self->dd_format_engine = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(engines));
    g_signal_connect(self->dd_format_engine, "notify::selected", G_CALLBACK(on_format_engine_changed),
        self);
    gtk_box_append(GTK_BOX(g2),
        make_pref_row("Motor C/C++ por defecto", "Selector usado al ejecutar Ctrl+Mayús+I",
        GTK_WIDGET(self->dd_format_engine)));

    self->formatters_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_selection_mode(self->formatters_list, GTK_SELECTION_NONE);
    gtk_box_append(GTK_BOX(g2), GTK_WIDGET(self->formatters_list));
    gtk_box_append(GTK_BOX(page), g2);

    return wrap_scrolled_page(page);
}

/* ---------- Página Terminal ---------- */

static void flush_text_entries(QuarkPreferencesDialog* self)
{
    if (self->syncing_ui)
    {
        return;
    }

    if (self->ent_term_shell != NULL)
    {
        const char* sh = gtk_editable_get_text(GTK_EDITABLE(self->ent_term_shell));
        if (sh != NULL && sh[0] != '\0')
        {
            quark_config_set_terminal_shell(self->cfg, sh);
        }
    }

    if (self->ent_plugins_path != NULL)
    {
        const char* pp = gtk_editable_get_text(GTK_EDITABLE(self->ent_plugins_path));
        if (pp != NULL)
        {
            quark_config_set_plugins_path(self->cfg, pp);
        }
    }
}

static void on_term_shell_commit(GtkEntry* ed, gpointer user_data)
{
    (void) ed;
    flush_text_entries(QUARK_PREFERENCES_DIALOG(user_data));
}

static void on_term_shell_leave(GtkEventControllerFocus* ctl, gpointer user_data)
{
    (void) ctl;
    flush_text_entries(QUARK_PREFERENCES_DIALOG(user_data));
}

static void on_term_font_changed(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    PangoFontDescription* desc = gtk_font_dialog_button_get_font_desc(self->btn_term_font);
    if (desc != NULL)
    {
        char* str = pango_font_description_to_string(desc);
        quark_config_set_terminal_font(self->cfg, str);
        g_free(str);
    }
}

static void on_term_opacity_changed(GtkRange* r, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_terminal_opacity(self->cfg, gtk_range_get_value(r));
    }
}

static void on_term_theme_changed(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (self->syncing_ui)
    {
        return;
    }

    static const char * tthemes[] = {"sync", "material-dark", "material-light", "expressive-violet",
            "expressive-mint"};
    guint idx = gtk_drop_down_get_selected(self->dd_term_theme);
    if (idx < G_N_ELEMENTS(tthemes))
    {
        quark_config_set_terminal_theme(self->cfg, tthemes[idx]);
    }
}

static GtkWidget* build_terminal_page(QuarkPreferencesDialog* self)
{
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(page), make_section_header(
        "Terminal Fermion",
        "Configura la shell por defecto, fuente monoespaciada, transparencia y paleta."));

    GtkWidget* g1 = make_group_card();

    self->ent_term_shell = GTK_ENTRY(gtk_entry_new());
    gtk_widget_set_size_request(GTK_WIDGET(self->ent_term_shell), 200, -1);
    g_signal_connect(self->ent_term_shell, "activate", G_CALLBACK(on_term_shell_commit), self);
    GtkEventController* sh_focus = gtk_event_controller_focus_new();
    g_signal_connect(sh_focus, "leave", G_CALLBACK(on_term_shell_leave), self);
    gtk_widget_add_controller(GTK_WIDGET(self->ent_term_shell), sh_focus);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Shell por defecto", "Ejecutable usado al lanzar comandos (ej. /bin/sh, /bin/bash)",
        GTK_WIDGET(self->ent_term_shell)));

    GtkFontDialog* fdlg = gtk_font_dialog_new();
    self->btn_term_font = GTK_FONT_DIALOG_BUTTON(gtk_font_dialog_button_new(fdlg));
    g_signal_connect(self->btn_term_font, "notify::font-desc", G_CALLBACK(on_term_font_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Fuente de terminal", "Familia y tamaño monoespaciado de Fermion",
        GTK_WIDGET(self->btn_term_font)));

    self->scale_term_opacity = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 1.0,
        0.05));
    gtk_widget_set_size_request(GTK_WIDGET(self->scale_term_opacity), 180, -1);
    gtk_scale_set_draw_value(self->scale_term_opacity, TRUE);
    g_signal_connect(self->scale_term_opacity, "value-changed", G_CALLBACK(on_term_opacity_changed),
        self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Transparencia", "Opacidad de los paneles de Fermion (0.50 – 1.00)",
        GTK_WIDGET(self->scale_term_opacity)));

    const char * tthemes[] = {
        "Sincronizado con Quark", "Material Dark", "Material Light", "Expressive Violet", "Expressive Mint",
            NULL
    };
    self->dd_term_theme = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(tthemes));
    g_signal_connect(self->dd_term_theme, "notify::selected", G_CALLBACK(on_term_theme_changed), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Tema de colores", "Esquema cromático de prompts y salidas",
        GTK_WIDGET(self->dd_term_theme)));

    gtk_box_append(GTK_BOX(page), g1);
    return wrap_scrolled_page(page);
}

/* ---------- Página Atajos ---------- */

static const struct
{
    const char* action;
    const char* label;
} ACTION_LABELS[] = {
    {
        "win.nuevo", "Nuevo documento"
    },
    {"win.abrir", "Abrir archivo(s)"},
    {"win.abrir-carpeta", "Abrir carpeta en explorador"},
    {"win.guardar", "Guardar archivo"},
    {"win.guardar-como", "Guardar como…"},
    {"win.formatear", "Formatear código C/C++"},
    {"win.cerrar-pestana", "Cerrar pestaña actual"},
    {"win.sidebar", "Mostrar/ocultar barra lateral"},
    {"win.terminal", "Mostrar/ocultar terminal Fermion"},
    {"win.toggle-theme", "Alternar tema claro/oscuro"},
    {"win.preferences", "Abrir Preferencias"},
};

static const char* label_for_action(const char* action)
{
    for (gsize i = 0; i < G_N_ELEMENTS(ACTION_LABELS); i++)
    {
        if (g_strcmp0(ACTION_LABELS[i].action, action) == 0)
        {
            return ACTION_LABELS[i].label;
        }
    }

    return action;
}

static void cancel_capture(QuarkPreferencesDialog* self)
{
    if (self->capturing_btn != NULL)
    {
        char* cur = quark_config_get_keybinding(self->cfg, self->capturing_action);
        gtk_button_set_label(self->capturing_btn, cur != NULL ? cur : "");
        g_free(cur);
        self->capturing_btn = NULL;
    }

    g_clear_pointer(&self->capturing_action, g_free);
}

static void on_shortcut_btn_clicked(GtkButton* btn, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    const char* action = g_object_get_data(G_OBJECT(btn), "action-name");
    if (action == NULL)
    {
        return;
    }

    if (self->capturing_btn == btn)
    {
        cancel_capture(self);
        return;
    }

    cancel_capture(self);
    self->capturing_btn = btn;
    self->capturing_action = g_strdup(action);
    gtk_button_set_label(btn, "Pulsa una combinación… (Esc cancela)");
}

static gboolean on_dialog_key_capture(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    QuarkPreferencesDialog* self = user_data;
    if (self->capturing_btn == NULL)
    {
        if (keyval == GDK_KEY_Escape)
        {
            gtk_window_close(GTK_WINDOW(self));
            return TRUE;
        }

        return FALSE;
    }

    if (keyval == GDK_KEY_Escape)
    {
        cancel_capture(self);
        return TRUE;
    }

    /* Ignorar teclas modificadoras solas */
    if (keyval == GDK_KEY_Control_L || keyval == GDK_KEY_Control_R
        || keyval == GDK_KEY_Shift_L || keyval == GDK_KEY_Shift_R
        || keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R
        || keyval == GDK_KEY_Super_L || keyval == GDK_KEY_Super_R)
    {
        return TRUE;
    }

    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    char* accel = gtk_accelerator_name(keyval, mods);
    if (accel != NULL && accel[0] != '\0')
    {
        char* action = g_strdup(self->capturing_action);
        self->capturing_btn = NULL;
        g_clear_pointer(&self->capturing_action, g_free);
        quark_config_set_keybinding(self->cfg, action, accel);
        g_free(action);
        g_free(accel);
        rebuild_keybindings_list(self);
    }
    else
    {
        g_free(accel);
    }

    return TRUE;
}

static void rebuild_keybindings_list(QuarkPreferencesDialog* self)
{
    if (self->keybindings_list == NULL)
    {
        return;
    }

    cancel_capture(self);
    GtkWidget* child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(self->keybindings_list))) != NULL)
    {
        gtk_list_box_remove(self->keybindings_list, child);
    }

    GHashTable* map = quark_config_get_keybindings_map(self->cfg);
    for (gsize i = 0; i < G_N_ELEMENTS(ACTION_LABELS); i++)
    {
        const char* act = ACTION_LABELS[i].action;
        const char* accel = g_hash_table_lookup(map, act);

        GtkWidget* btn = gtk_button_new_with_label(accel != NULL ? accel : "(sin atajo)");
        gtk_widget_add_css_class(btn, "m3-tonal-btn");
        gtk_widget_add_css_class(btn, "monospace");
        g_object_set_data_full(G_OBJECT(btn), "action-name", g_strdup(act), g_free);
        g_signal_connect(btn, "clicked", G_CALLBACK(on_shortcut_btn_clicked), self);

        gtk_list_box_append(self->keybindings_list,
                            make_pref_row(label_for_action(act), act, btn));
    }

    g_hash_table_unref(map);
}

static GtkWidget* build_shortcuts_page(QuarkPreferencesDialog* self)
{
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(page), make_section_header(
        "Atajos de teclado",
        "Haz clic en cualquier botón y pulsa la nueva combinación de teclas para aplicarla en caliente."));

    GtkWidget* card = make_group_card();
    self->keybindings_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_selection_mode(self->keybindings_list, GTK_SELECTION_NONE);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(self->keybindings_list));
    gtk_box_append(GTK_BOX(page), card);

    return wrap_scrolled_page(page);
}

/* ---------- Página Avanzado ---------- */

static void on_plugins_path_commit(GtkEntry* ed, gpointer user_data)
{
    (void) ed;
    flush_text_entries(QUARK_PREFERENCES_DIALOG(user_data));
}

static void on_plugins_path_leave(GtkEventControllerFocus* ctl, gpointer user_data)
{
    (void) ctl;
    flush_text_entries(QUARK_PREFERENCES_DIALOG(user_data));
}

static void on_browse_plugins_done(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    GFile* dir = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (dir != NULL)
    {
        char* path = g_file_get_path(dir);
        if (path != NULL)
        {
            gtk_editable_set_text(GTK_EDITABLE(self->ent_plugins_path), path);
            flush_text_entries(self);
            g_free(path);
        }

        g_object_unref(dir);
    }
}

static void on_browse_plugins_clicked(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkPreferencesDialog* self = user_data;
    GtkFileDialog* dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Seleccionar carpeta de plugins");
    gtk_file_dialog_select_folder(dlg, GTK_WINDOW(self), NULL, on_browse_plugins_done, self);
    g_object_unref(dlg);
}

static void on_logs_toggled(GObject* o, GParamSpec* p, gpointer user_data)
{
    (void) o;
    (void) p;
    QuarkPreferencesDialog* self = user_data;
    if (!self->syncing_ui)
    {
        quark_config_set_enable_logs(self->cfg, gtk_switch_get_active(self->sw_enable_logs));
    }
}

static void on_reset_confirmed(GObject* src, GAsyncResult* res, gpointer user_data)
{
    QuarkPreferencesDialog* self = user_data;
    int r = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(src), res, NULL);
    if (r == 1)
    {
        quark_config_reset_defaults(self->cfg);
        sync_controls_from_config(self);
    }
}

static void on_reset_clicked(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkPreferencesDialog* self = user_data;
    GtkAlertDialog* dlg = gtk_alert_dialog_new("¿Restablecer toda la configuración?");
    gtk_alert_dialog_set_detail(dlg,
        "Se restaurarán los valores por defecto de apariencia, editor, terminal y atajos.");
    const char * btns[] = {"Cancelar", "Restablecer", NULL};
    gtk_alert_dialog_set_buttons(dlg, btns);
    gtk_alert_dialog_set_cancel_button(dlg, 0);
    gtk_alert_dialog_choose(dlg, GTK_WINDOW(self), NULL, on_reset_confirmed, self);
    g_object_unref(dlg);
}

static GtkWidget* build_advanced_page(QuarkPreferencesDialog* self)
{
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(page), make_section_header(
        "Avanzado",
        "Rutas de extensibilidad, diagnóstico y restauración de fábrica."));

    GtkWidget* g1 = make_group_card();

    self->ent_plugins_path = GTK_ENTRY(gtk_entry_new());
    gtk_widget_set_size_request(GTK_WIDGET(self->ent_plugins_path), 200, -1);
    g_signal_connect(self->ent_plugins_path, "activate", G_CALLBACK(on_plugins_path_commit), self);
    GtkEventController* pp_focus = gtk_event_controller_focus_new();
    g_signal_connect(pp_focus, "leave", G_CALLBACK(on_plugins_path_leave), self);
    gtk_widget_add_controller(GTK_WIDGET(self->ent_plugins_path), pp_focus);
    GtkWidget* btn_browse = gtk_button_new_from_icon_name("folder-open-symbolic");
    gtk_widget_add_css_class(btn_browse, "m3-tonal-btn");
    g_signal_connect(btn_browse, "clicked", G_CALLBACK(on_browse_plugins_clicked), self);
    GtkWidget* pbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_append(GTK_BOX(pbox), GTK_WIDGET(self->ent_plugins_path));
    gtk_box_append(GTK_BOX(pbox), btn_browse);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Ruta de plugins", "Directorio opcional de extensiones de Quark", pbox));

    self->sw_enable_logs = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->sw_enable_logs, "notify::active", G_CALLBACK(on_logs_toggled), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Registro detallado (logs)", "Emite trazas de diagnóstico en consola",
        GTK_WIDGET(self->sw_enable_logs)));

    const char* ini = quark_config_get_ini_path(self->cfg);
    GtkWidget* ini_lbl = gtk_label_new(ini != NULL ? ini : "~/.config/quark/config.ini");
    gtk_label_set_selectable(GTK_LABEL(ini_lbl), TRUE);
    gtk_widget_add_css_class(ini_lbl, "m3-body-small");
    gtk_widget_add_css_class(ini_lbl, "monospace");
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Archivo de configuración", "Persistencia GSettings / INI en disco", ini_lbl));

    GtkWidget* btn_reset = gtk_button_new_with_label("Restablecer valores por defecto");
    gtk_widget_add_css_class(btn_reset, "destructive-action");
    gtk_widget_add_css_class(btn_reset, "m3-pill");
    g_signal_connect(btn_reset, "clicked", G_CALLBACK(on_reset_clicked), self);
    gtk_box_append(GTK_BOX(g1),
        make_pref_row("Restauración completa", "Vuelve a los valores iniciales de Quark", btn_reset));

    gtk_box_append(GTK_BOX(page), g1);
    return wrap_scrolled_page(page);
}

/* ---------- Sincronización inicial ---------- */

static void select_string_in_dropdown(GtkDropDown* dd, const char* target)
{
    GListModel* model = gtk_drop_down_get_model(dd);
    guint n = g_list_model_get_n_items(model);
    for (guint i = 0; i < n; i++)
    {
        GtkStringObject* obj = g_list_model_get_item(model, i);
        gboolean eq = g_strcmp0(gtk_string_object_get_string(obj), target) == 0;
        g_object_unref(obj);
        if (eq)
        {
            gtk_drop_down_set_selected(dd, i);
            return;
        }
    }
}

static void sync_controls_from_config(QuarkPreferencesDialog* self)
{
    self->syncing_ui = TRUE;

    gtk_drop_down_set_selected(self->dd_theme_mode, (guint) quark_config_get_theme_mode(self->cfg));
    gtk_switch_set_active(self->sw_dynamic_palette, quark_config_get_use_dynamic_palette(self->cfg));

    GdkRGBA rgba;
    if (gdk_rgba_parse(&rgba, quark_config_get_seed_color(self->cfg)))
    {
        gtk_color_dialog_button_set_rgba(self->btn_seed_color, &rgba);
    }

    gtk_drop_down_set_selected(self->dd_density, (guint) quark_config_get_ui_density(self->cfg));

    PangoFontDescription* ed_font = pango_font_description_from_string(quark_config_get_editor_font(self->cfg));
    gtk_font_dialog_button_set_font_desc(self->btn_editor_font, ed_font);
    pango_font_description_free(ed_font);

    gboolean sync_scheme = quark_config_get_sync_source_scheme(self->cfg);
    gtk_switch_set_active(self->sw_sync_scheme, sync_scheme);
    gtk_widget_set_sensitive(GTK_WIDGET(self->dd_source_scheme), !sync_scheme);
    select_string_in_dropdown(self->dd_source_scheme, quark_config_get_source_scheme_id(self->cfg));

    gtk_spin_button_set_value(self->sp_tab_width, quark_config_get_tab_width(self->cfg));
    gtk_switch_set_active(self->sw_insert_spaces, quark_config_get_insert_spaces(self->cfg));
    gtk_switch_set_active(self->sw_line_numbers, quark_config_get_show_line_numbers(self->cfg));
    gtk_switch_set_active(self->sw_highlight_line, quark_config_get_highlight_current_line(self->cfg));
    gtk_drop_down_set_selected(self->dd_wrap_mode, (guint) quark_config_get_wrap_mode(self->cfg));
    gtk_switch_set_active(self->sw_auto_close, quark_config_get_auto_close_pairs(self->cfg));
    gtk_switch_set_active(self->sw_autocomplete, quark_config_get_autocomplete_enabled(self->cfg));

    const char* eng = quark_config_get_format_engine(self->cfg);
    guint eng_idx = g_strcmp0(eng, "internal") == 0 ? 1 : (g_strcmp0(eng, "clang-format") == 0 ? 2 : 0);
    gtk_drop_down_set_selected(self->dd_format_engine, eng_idx);

    gtk_editable_set_text(GTK_EDITABLE(self->ent_term_shell),
        quark_config_get_terminal_shell(self->cfg));
    PangoFontDescription* tf_font = pango_font_description_from_string(quark_config_get_terminal_font(self->cfg));
    gtk_font_dialog_button_set_font_desc(self->btn_term_font, tf_font);
    pango_font_description_free(tf_font);
    gtk_range_set_value(GTK_RANGE(self->scale_term_opacity),
        quark_config_get_terminal_opacity(self->cfg));

    const char* tt = quark_config_get_terminal_theme(self->cfg);
    guint tt_idx = 0;
    if (g_strcmp0(tt, "material-dark") == 0)
    {
        tt_idx = 1;
    }
    else if (g_strcmp0(tt, "material-light") == 0)
    {
        tt_idx = 2;
    }
    else if (g_strcmp0(tt, "expressive-violet") == 0)
    {
        tt_idx = 3;
    }
    else if (g_strcmp0(tt, "expressive-mint") == 0)
    {
        tt_idx = 4;
    }

    gtk_drop_down_set_selected(self->dd_term_theme, tt_idx);

    gtk_editable_set_text(GTK_EDITABLE(self->ent_plugins_path),
        quark_config_get_plugins_path(self->cfg));
    gtk_switch_set_active(self->sw_enable_logs, quark_config_get_enable_logs(self->cfg));

    self->syncing_ui = FALSE;

    rebuild_theme_cards(self);
    rebuild_formatters_list(self);
    rebuild_keybindings_list(self);
    update_palette_preview(self);
}

/* ---------- GObject ---------- */

static void quark_preferences_dialog_finalize(GObject* obj)
{
    QuarkPreferencesDialog* self = QUARK_PREFERENCES_DIALOG(obj);
    g_free(self->capturing_action);
    G_OBJECT_CLASS(quark_preferences_dialog_parent_class)->finalize(obj);
}

static void quark_preferences_dialog_class_init(QuarkPreferencesDialogClass* klass)
{
    GObjectClass* oc = G_OBJECT_CLASS(klass);
    oc->finalize = quark_preferences_dialog_finalize;
}

static gboolean on_prefs_close_request(GtkWindow* win, gpointer user_data)
{
    (void) win;
    flush_text_entries(QUARK_PREFERENCES_DIALOG(user_data));
    return FALSE;
}

static void quark_preferences_dialog_init(QuarkPreferencesDialog* self)
{
    self->cfg = quark_config_get_default();
    self->tm = quark_theme_manager_get_default();

    gtk_window_set_title(GTK_WINDOW(self), "Preferencias de Quark");
    gtk_window_set_default_size(GTK_WINDOW(self), 780, 540);
    gtk_window_set_modal(GTK_WINDOW(self), FALSE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(self), TRUE);
    gtk_widget_add_css_class(GTK_WIDGET(self), "quark-prefs-window");

    GtkWidget* hb = gtk_header_bar_new();
    gtk_window_set_titlebar(GTK_WINDOW(self), hb);

    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(stack), 160);
    gtk_widget_set_hexpand(stack, TRUE);
    gtk_widget_set_vexpand(stack, TRUE);

    GtkWidget* sidebar = gtk_stack_sidebar_new();
    gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar), GTK_STACK(stack));
    gtk_widget_set_size_request(sidebar, 175, -1);
    gtk_widget_add_css_class(sidebar, "quark-prefs-sidebar");

    gtk_stack_add_titled(GTK_STACK(stack), build_appearance_page(self), "appearance", "Apariencia");
    gtk_stack_add_titled(GTK_STACK(stack), build_editor_page(self), "editor", "Editor");
    gtk_stack_add_titled(GTK_STACK(stack), build_terminal_page(self), "terminal", "Terminal");
    gtk_stack_add_titled(GTK_STACK(stack), build_shortcuts_page(self), "shortcuts", "Atajos");
    gtk_stack_add_titled(GTK_STACK(stack), build_advanced_page(self), "advanced", "Avanzado");

    gtk_box_append(GTK_BOX(root), sidebar);
    gtk_box_append(GTK_BOX(root), stack);
    gtk_window_set_child(GTK_WINDOW(self), root);

    g_signal_connect(self, "close-request", G_CALLBACK(on_prefs_close_request), self);

    GtkEventController* kctl = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(kctl, GTK_PHASE_CAPTURE);
    g_signal_connect(kctl, "key-pressed", G_CALLBACK(on_dialog_key_capture), self);
    gtk_widget_add_controller(GTK_WIDGET(self), kctl);

    sync_controls_from_config(self);
}

GtkWidget* quark_preferences_dialog_new(GtkWindow* parent)
{
    GtkWidget* dlg = g_object_new(QUARK_TYPE_PREFERENCES_DIALOG, NULL);
    if (parent != NULL)
    {
        gtk_window_set_transient_for(GTK_WINDOW(dlg), parent);
    }

    return dlg;
}
