/*
 * theme_manager.c - Gestor de temas Material You Expressive y GtkSourceView.
 */
#include "theme_manager.h"
#include "../core/quark_paths.h"

#ifdef HAVE_LIBADWAITA
#include <adwaita.h>
#endif

#include <glib/gstdio.h>
#include <string.h>

enum
{
    SIG_THEME_CHANGED,
    N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0 };

struct _QuarkThemeManager
{
    GObject parent_instance;

    QuarkConfig* cfg;
    GPtrArray* themes;

    GtkCssProvider* tokens_provider;
    GtkCssProvider* palette_provider;
    GtkCssProvider* app_provider;
    GtkCssProvider* fonts_provider;

    gboolean display_initialized;
    gboolean effective_dark;
    char* effective_theme_id;
    QuarkM3Palette effective_palette;
};

G_DEFINE_FINAL_TYPE(QuarkThemeManager, quark_theme_manager, G_TYPE_OBJECT)

static void theme_info_free(gpointer data)
{
    QuarkThemeInfo* info = data;
    if (info == NULL) return;
    g_free(info->id);
    g_free(info->display_name);
    g_free(info->css_path);
    g_free(info->source_scheme_id);
    g_free(info->preview_primary);
    g_free(info->preview_surface);
    g_free(info->preview_tertiary);
    g_free(info);
}

static void load_css_string(GtkCssProvider* provider, const char* css)
{
#if GTK_CHECK_VERSION(4, 12, 0)
    gtk_css_provider_load_from_string(provider, css);
#else
    gtk_css_provider_load_from_data(provider, css, -1);
#endif
}

static gboolean system_prefers_dark(void)
{
#ifdef HAVE_LIBADWAITA
    AdwStyleManager* sm = adw_style_manager_get_default();
    if (sm != NULL)
    {
        return adw_style_manager_get_dark(sm);
    }
#endif
#if GTK_CHECK_VERSION(4, 20, 0)
    GtkInterfaceColorScheme scheme = GTK_INTERFACE_COLOR_SCHEME_DEFAULT;
    g_object_get(gtk_settings_get_default(), "gtk-interface-color-scheme", &scheme, NULL);
    return scheme == GTK_INTERFACE_COLOR_SCHEME_DARK;
#else
    gboolean prefer_dark = FALSE;
    g_object_get(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", &prefer_dark, NULL);
    return prefer_dark;
#endif
}

static void set_gtk_dark_preference(gboolean dark)
{
#ifdef HAVE_LIBADWAITA
    AdwStyleManager* sm = adw_style_manager_get_default();
    if (sm != NULL)
    {
        adw_style_manager_set_color_scheme(
            sm, dark ? ADW_COLOR_SCHEME_FORCE_DARK : ADW_COLOR_SCHEME_FORCE_LIGHT);
    }
#endif
#if GTK_CHECK_VERSION(4, 20, 0)
    g_object_set(gtk_settings_get_default(), "gtk-interface-color-scheme",
                 dark ? GTK_INTERFACE_COLOR_SCHEME_DARK : GTK_INTERFACE_COLOR_SCHEME_LIGHT,
                 NULL);
#else
    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", dark, NULL);
#endif
}

static void register_builtin_themes(QuarkThemeManager* self)
{
    struct
    {
        const char* id;
        const char* name;
        const char* file;
        const char* scheme;
        gboolean dark;
        const char* prim;
        const char* surf;
        const char* tert;
    } builtins[] = {
        { "material-light", "Material Light", "material-light.css", "quark-light", FALSE, "#4F5B92", "#FAF8FF", "#75546F" },
        { "material-dark", "Material Dark", "material-dark.css", "quark-dark", TRUE, "#B8C4FF", "#121318", "#E4BADA" },
        { "expressive-violet", "Expressive Violet", "expressive-violet.css", "expressive-violet", TRUE, "#D0BCFF", "#141218", "#EFB8C8" },
        { "expressive-mint", "Expressive Mint", "expressive-mint.css", "expressive-mint", FALSE, "#006C51", "#F5FBF6", "#3F6374" },
    };

    for (gsize i = 0; i < G_N_ELEMENTS(builtins); i++)
    {
        QuarkThemeInfo* info = g_new0(QuarkThemeInfo, 1);
        info->id = g_strdup(builtins[i].id);
        info->display_name = g_strdup(builtins[i].name);
        info->css_path = quark_paths_find_resource("styles/themes", builtins[i].file);
        info->source_scheme_id = g_strdup(builtins[i].scheme);
        info->is_dark = builtins[i].dark;
        info->is_builtin = TRUE;
        info->preview_primary = g_strdup(builtins[i].prim);
        info->preview_surface = g_strdup(builtins[i].surf);
        info->preview_tertiary = g_strdup(builtins[i].tert);
        g_ptr_array_add(self->themes, info);
    }
}

static void scan_user_themes(QuarkThemeManager* self)
{
    char* dir_path = quark_paths_user_themes_dir();
    GDir* dir = g_dir_open(dir_path, 0, NULL);
    if (dir == NULL)
    {
        g_free(dir_path);
        return;
    }

    const char* name;
    while ((name = g_dir_read_name(dir)) != NULL)
    {
        if (!g_str_has_suffix(name, ".css"))
        {
            continue;
        }

        char* full = g_build_filename(dir_path, name, NULL);
        if (!g_file_test(full, G_FILE_TEST_IS_REGULAR))
        {
            g_free(full);
            continue;
        }

        gsize len = strlen(name);
        char* id = g_strndup(name, len - 4);
        if (quark_theme_manager_find_theme(self, id) != NULL)
        {
            g_free(id);
            g_free(full);
            continue;
        }

        char* contents = NULL;
        gboolean dark = g_str_has_suffix(id, "-dark") || strstr(id, "dark") != NULL;
        if (g_file_get_contents(full, &contents, NULL, NULL))
        {
            if (strstr(contents, "color-scheme: light") != NULL)
            {
                dark = FALSE;
            }
            else if (strstr(contents, "color-scheme: dark") != NULL)
            {
                dark = TRUE;
            }
            g_free(contents);
        }

        QuarkThemeInfo* info = g_new0(QuarkThemeInfo, 1);
        info->id = id;
        info->display_name = g_strdup_printf("%s (Usuario)", id);
        info->css_path = full;
        info->source_scheme_id = g_strdup(dark ? "quark-dark" : "quark-light");
        info->is_dark = dark;
        info->is_builtin = FALSE;
        info->preview_primary = g_strdup(dark ? "#B8C4FF" : "#4F5B92");
        info->preview_surface = g_strdup(dark ? "#121318" : "#FAF8FF");
        info->preview_tertiary = g_strdup(dark ? "#E4BADA" : "#75546F");
        g_ptr_array_add(self->themes, info);
    }

    g_dir_close(dir);
    g_free(dir_path);
}

void quark_theme_manager_reload_themes(QuarkThemeManager* self)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self));
    g_ptr_array_set_size(self->themes, 0);
    register_builtin_themes(self);
    scan_user_themes(self);
}

const QuarkThemeInfo* quark_theme_manager_find_theme(QuarkThemeManager* self, const char* theme_id)
{
    g_return_val_if_fail(QUARK_IS_THEME_MANAGER(self), NULL);
    if (theme_id == NULL) return NULL;

    for (guint i = 0; i < self->themes->len; i++)
    {
        const QuarkThemeInfo* t = g_ptr_array_index(self->themes, i);
        if (g_strcmp0(t->id, theme_id) == 0)
        {
            return t;
        }
    }
    return NULL;
}

GPtrArray* quark_theme_manager_get_themes(QuarkThemeManager* self)
{
    g_return_val_if_fail(QUARK_IS_THEME_MANAGER(self), NULL);
    return self->themes;
}

static void register_source_schemes(void)
{
    GtkSourceStyleSchemeManager* sm = gtk_source_style_scheme_manager_get_default();
    char* schemes_dir = quark_paths_find_dir("schemes");
    if (schemes_dir != NULL)
    {
        gtk_source_style_scheme_manager_prepend_search_path(sm, schemes_dir);
        g_free(schemes_dir);
    }
}

/* Convierte "JetBrains Mono 11" -> familia "JetBrains Mono" y tamaño 11 */
static void parse_font_desc(const char* font_str, char** out_family, int* out_size)
{
    PangoFontDescription* desc = pango_font_description_from_string(
        (font_str != NULL && font_str[0] != '\0') ? font_str : "JetBrains Mono 11");
    const char* fam = pango_font_description_get_family(desc);
    int sz = pango_font_description_get_size(desc);

    *out_family = g_strdup(fam != NULL ? fam : "JetBrains Mono");
    *out_size = sz > 0 ? sz / PANGO_SCALE : 11;
    pango_font_description_free(desc);
}

static void resolve_terminal_surface_colors(QuarkThemeManager* self,
                                          const char** out_bg,
                                          const char** out_fg,
                                          const char** out_prompt,
                                          const char** out_input_bg)
{
    const char* tt = quark_config_get_terminal_theme(self->cfg);
    if (g_strcmp0(tt, "material-light") == 0)
    {
        *out_bg = "#FFFFFF";
        *out_fg = "#1A1B21";
        *out_prompt = "#4F5B92";
        *out_input_bg = "#EEEDF4";
    }
    else if (g_strcmp0(tt, "material-dark") == 0)
    {
        *out_bg = "#0D0E13";
        *out_fg = "#E3E1E9";
        *out_prompt = "#B8C4FF";
        *out_input_bg = "#1E1F25";
    }
    else if (g_strcmp0(tt, "expressive-violet") == 0)
    {
        *out_bg = "#0F0D13";
        *out_fg = "#E6E0E9";
        *out_prompt = "#D0BCFF";
        *out_input_bg = "#211F26";
    }
    else if (g_strcmp0(tt, "expressive-mint") == 0)
    {
        *out_bg = "#FFFFFF";
        *out_fg = "#171D1A";
        *out_prompt = "#006C51";
        *out_input_bg = "#E9EFEA";
    }
    else
    {
        *out_bg = "@md_sys_color_surface_container_lowest";
        *out_fg = "@md_sys_color_on_surface";
        *out_prompt = "@md_sys_color_primary";
        *out_input_bg = "@md_sys_color_surface_container";
    }
}

static void apply_fonts_and_terminal_opacity(QuarkThemeManager* self)
{
    if (!self->display_initialized) return;

    char* ed_fam = NULL;
    int ed_sz = 11;
    parse_font_desc(quark_config_get_editor_font(self->cfg), &ed_fam, &ed_sz);

    char* term_fam = NULL;
    int term_sz = 10;
    parse_font_desc(quark_config_get_terminal_font(self->cfg), &term_fam, &term_sz);

    double opacity = quark_config_get_terminal_opacity(self->cfg);
    char op_buf[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_dtostr(op_buf, sizeof(op_buf), opacity);

    const char* t_bg = NULL;
    const char* t_fg = NULL;
    const char* t_prompt = NULL;
    const char* t_input_bg = NULL;
    resolve_terminal_surface_colors(self, &t_bg, &t_fg, &t_prompt, &t_input_bg);

    char* css = g_strdup_printf(
        ".quark-window textview.quark-code-view {\n"
        "    font-family: \"%s\", monospace;\n"
        "    font-size: %dpt;\n"
        "}\n"
        "textview.fermion-salida,\n"
        "textview.fermion-salida text,\n"
        ".fermion-prompt,\n"
        "entry.fermion-entrada {\n"
        "    font-family: \"%s\", monospace;\n"
        "    font-size: %dpt;\n"
        "}\n"
        ".fermion-pane {\n"
        "    background-color: alpha(%s, %s);\n"
        "}\n"
        "textview.fermion-salida,\n"
        "textview.fermion-salida text {\n"
        "    color: %s;\n"
        "}\n"
        ".fermion-prompt {\n"
        "    color: %s;\n"
        "}\n"
        "entry.fermion-entrada {\n"
        "    background-color: %s;\n"
        "    color: %s;\n"
        "}\n",
        ed_fam, ed_sz, term_fam, term_sz, t_bg, op_buf, t_fg, t_prompt, t_input_bg, t_fg);

    load_css_string(self->fonts_provider, css);
    g_free(css);
    g_free(ed_fam);
    g_free(term_fam);
}

static void sync_effective_palette_from_theme(QuarkThemeManager* self, const QuarkThemeInfo* info, gboolean dark)
{
    const char* seed = "#4F5B92";
    if (info != NULL && info->preview_primary != NULL)
    {
        seed = info->preview_primary;
    }
    quark_m3_palette_generate(seed, dark, &self->effective_palette);

    if (info != NULL && info->preview_primary != NULL)
    {
        g_strlcpy(self->effective_palette.primary, info->preview_primary, 16);
    }
    if (info != NULL && info->preview_surface != NULL)
    {
        g_strlcpy(self->effective_palette.surface, info->preview_surface, 16);
    }
    if (info != NULL && info->preview_tertiary != NULL)
    {
        g_strlcpy(self->effective_palette.tertiary, info->preview_tertiary, 16);
    }
}

static const char* counterpart_theme_id(const char* theme_id, gboolean dark)
{
    if (g_strcmp0(theme_id, "expressive-mint") == 0 || g_strcmp0(theme_id, "expressive-violet") == 0)
    {
        return dark ? "expressive-violet" : "expressive-mint";
    }
    return dark ? "material-dark" : "material-light";
}

static void apply_internal(QuarkThemeManager* self,
                           const char* theme_id,
                           gboolean use_dynamic,
                           const char* seed_hex,
                           gboolean dark)
{
    self->effective_dark = dark;
    g_free(self->effective_theme_id);
    self->effective_theme_id = g_strdup(theme_id != NULL ? theme_id : (dark ? "material-dark" : "material-light"));

    if (use_dynamic)
    {
        quark_m3_palette_generate(seed_hex, dark, &self->effective_palette);
    }
    else
    {
        const QuarkThemeInfo* info = quark_theme_manager_find_theme(self, self->effective_theme_id);
        if (info == NULL)
        {
            info = quark_theme_manager_find_theme(self, dark ? "material-dark" : "material-light");
            if (info != NULL)
            {
                g_free(self->effective_theme_id);
                self->effective_theme_id = g_strdup(info->id);
            }
        }
        sync_effective_palette_from_theme(self, info, dark);
    }

    if (!self->display_initialized)
    {
        g_signal_emit(self, signals[SIG_THEME_CHANGED], 0);
        return;
    }

    set_gtk_dark_preference(dark);

    if (use_dynamic)
    {
        char* css = quark_m3_palette_to_css(&self->effective_palette);
        load_css_string(self->palette_provider, css);
        g_free(css);
    }
    else
    {
        const QuarkThemeInfo* info = quark_theme_manager_find_theme(self, self->effective_theme_id);
        if (info != NULL && info->css_path != NULL)
        {
            char* css = NULL;
            if (g_file_get_contents(info->css_path, &css, NULL, NULL))
            {
                load_css_string(self->palette_provider, css);
                g_free(css);
            }
        }
    }

    apply_fonts_and_terminal_opacity(self);
    g_signal_emit(self, signals[SIG_THEME_CHANGED], 0);
}

void quark_theme_manager_init_display(QuarkThemeManager* self)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self));
    if (self->display_initialized) return;

    register_source_schemes();

    GdkDisplay* display = gdk_display_get_default();
    if (display == NULL) return;

    char* tokens_path = quark_paths_find_resource("styles", "quark-tokens.css");
    if (tokens_path != NULL)
    {
        gtk_css_provider_load_from_path(self->tokens_provider, tokens_path);
        g_free(tokens_path);
    }

    char* app_path = quark_paths_find_resource("styles", "quark.css");
    if (app_path != NULL)
    {
        gtk_css_provider_load_from_path(self->app_provider, app_path);
        g_free(app_path);
    }

    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(self->tokens_provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(self->palette_provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(self->app_provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(self->fonts_provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 3);

    self->display_initialized = TRUE;
    quark_theme_manager_apply(self);
}

void quark_theme_manager_apply(QuarkThemeManager* self)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self));

    QuarkThemeMode mode = quark_config_get_theme_mode(self->cfg);
    const char* theme_id = quark_config_get_theme_id(self->cfg);
    gboolean use_dyn = quark_config_get_use_dynamic_palette(self->cfg);
    const char* seed = quark_config_get_seed_color(self->cfg);

    gboolean dark = TRUE;
    if (mode == QUARK_THEME_MODE_LIGHT)
    {
        dark = FALSE;
    }
    else if (mode == QUARK_THEME_MODE_DARK)
    {
        dark = TRUE;
    }
    else
    {
        dark = system_prefers_dark();
    }

    /* Si no usa paleta dinámica y la polaridad de theme-mode difiere del tema elegido,
     * emparejamos dentro de la misma familia (material / expressive) o usamos el estándar */
    const char* target_id = theme_id;
    const QuarkThemeInfo* info = quark_theme_manager_find_theme(self, theme_id);
    if (!use_dyn)
    {
        if (info == NULL || info->is_dark != dark)
        {
            target_id = counterpart_theme_id(theme_id, dark);
        }
    }

    apply_internal(self, target_id, use_dyn, seed, dark);
}

void quark_theme_manager_apply_preview(QuarkThemeManager* self,
                                       const char* theme_id,
                                       gboolean use_dynamic,
                                       const char* seed_hex,
                                       gboolean dark)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self));
    const QuarkThemeInfo* info = quark_theme_manager_find_theme(self, theme_id);
    if (!use_dynamic && info != NULL)
    {
        dark = info->is_dark;
    }
    apply_internal(self, theme_id, use_dynamic, seed_hex, dark);
}

gboolean quark_theme_manager_is_effective_dark(QuarkThemeManager* self)
{
    g_return_val_if_fail(QUARK_IS_THEME_MANAGER(self), TRUE);
    return self->effective_dark;
}

const QuarkM3Palette* quark_theme_manager_get_effective_palette(QuarkThemeManager* self)
{
    g_return_val_if_fail(QUARK_IS_THEME_MANAGER(self), NULL);
    return &self->effective_palette;
}

void quark_theme_manager_apply_to_source_buffer(QuarkThemeManager* self, GtkSourceBuffer* buffer)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self) && GTK_SOURCE_IS_BUFFER(buffer));

    GtkSourceStyleSchemeManager* sm = gtk_source_style_scheme_manager_get_default();
    const char* candidates[5] = { NULL };
    int idx = 0;

    if (quark_config_get_sync_source_scheme(self->cfg))
    {
        const char* active_theme = self->effective_theme_id != NULL
            ? self->effective_theme_id
            : quark_config_get_theme_id(self->cfg);
        const QuarkThemeInfo* info = quark_theme_manager_find_theme(self, active_theme);
        if (!quark_config_get_use_dynamic_palette(self->cfg)
            && info != NULL
            && info->source_scheme_id != NULL
            && info->is_dark == self->effective_dark)
        {
            candidates[idx++] = info->source_scheme_id;
        }
        if (self->effective_dark)
        {
            candidates[idx++] = "quark-dark";
            candidates[idx++] = "Adwaita-dark";
            candidates[idx++] = "classic-dark";
        }
        else
        {
            candidates[idx++] = "quark-light";
            candidates[idx++] = "Adwaita";
            candidates[idx++] = "classic";
        }
    }
    else
    {
        candidates[idx++] = quark_config_get_source_scheme_id(self->cfg);
        candidates[idx++] = self->effective_dark ? "quark-dark" : "quark-light";
        candidates[idx++] = self->effective_dark ? "Adwaita-dark" : "Adwaita";
    }

    for (int i = 0; i < idx; i++)
    {
        if (candidates[i] == NULL) continue;
        GtkSourceStyleScheme* scheme = gtk_source_style_scheme_manager_get_scheme(sm, candidates[i]);
        if (scheme != NULL)
        {
            gtk_source_buffer_set_style_scheme(buffer, scheme);
            return;
        }
    }
}

void quark_theme_manager_apply_density_to_window(QuarkThemeManager* self, GtkWidget* window)
{
    g_return_if_fail(QUARK_IS_THEME_MANAGER(self) && GTK_IS_WIDGET(window));

    gtk_widget_remove_css_class(window, "m3-density-compact");
    gtk_widget_remove_css_class(window, "m3-density-comfortable");
    gtk_widget_remove_css_class(window, "m3-density-expressive");

    switch (quark_config_get_ui_density(self->cfg))
    {
        case QUARK_DENSITY_COMPACT:
            gtk_widget_add_css_class(window, "m3-density-compact");
            break;
        case QUARK_DENSITY_COMFORTABLE:
            gtk_widget_add_css_class(window, "m3-density-comfortable");
            break;
        default:
            gtk_widget_add_css_class(window, "m3-density-expressive");
            break;
    }
}

static void on_config_visual_changed(GObject* obj, GParamSpec* pspec, gpointer user_data)
{
    (void) obj;
    QuarkThemeManager* self = QUARK_THEME_MANAGER(user_data);
    const char* name = pspec != NULL ? pspec->name : "";

    if (g_strcmp0(name, "editor-font") == 0
        || g_strcmp0(name, "terminal-font") == 0
        || g_strcmp0(name, "terminal-opacity") == 0
        || g_strcmp0(name, "terminal-theme") == 0)
    {
        apply_fonts_and_terminal_opacity(self);
        g_signal_emit(self, signals[SIG_THEME_CHANGED], 0);
        return;
    }

    if (g_strcmp0(name, "sync-source-scheme") == 0
        || g_strcmp0(name, "source-scheme-id") == 0
        || g_strcmp0(name, "ui-density") == 0)
    {
        g_signal_emit(self, signals[SIG_THEME_CHANGED], 0);
        return;
    }

    if (g_strcmp0(name, "theme-mode") == 0
        || g_strcmp0(name, "theme-id") == 0
        || g_strcmp0(name, "use-dynamic-palette") == 0
        || g_strcmp0(name, "seed-color") == 0)
    {
        quark_theme_manager_apply(self);
    }
}

static void quark_theme_manager_finalize(GObject* obj)
{
    QuarkThemeManager* self = QUARK_THEME_MANAGER(obj);

    g_free(self->effective_theme_id);
    g_clear_pointer(&self->themes, g_ptr_array_unref);
    g_clear_object(&self->tokens_provider);
    g_clear_object(&self->palette_provider);
    g_clear_object(&self->app_provider);
    g_clear_object(&self->fonts_provider);

    G_OBJECT_CLASS(quark_theme_manager_parent_class)->finalize(obj);
}

static void quark_theme_manager_class_init(QuarkThemeManagerClass* klass)
{
    GObjectClass* oc = G_OBJECT_CLASS(klass);
    oc->finalize = quark_theme_manager_finalize;

    signals[SIG_THEME_CHANGED] = g_signal_new(
        "theme-changed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void quark_theme_manager_init(QuarkThemeManager* self)
{
    self->cfg = quark_config_get_default();
    self->themes = g_ptr_array_new_with_free_func(theme_info_free);

    self->tokens_provider = gtk_css_provider_new();
    self->palette_provider = gtk_css_provider_new();
    self->app_provider = gtk_css_provider_new();
    self->fonts_provider = gtk_css_provider_new();

    quark_theme_manager_reload_themes(self);
    g_signal_connect(self->cfg, "notify", G_CALLBACK(on_config_visual_changed), self);
}

QuarkThemeManager* quark_theme_manager_get_default(void)
{
    static QuarkThemeManager* instance = NULL;
    if (instance == NULL)
    {
        instance = g_object_new(QUARK_TYPE_THEME_MANAGER, NULL);
    }
    return instance;
}
