/*
 * config.c - Persistencia híbrida GSettings (.gschema.xml) + config.ini (GKeyFile).
 */
#define G_SETTINGS_ENABLE_BACKEND
#include "config.h"
#include "../core/quark_paths.h"

#include <gio/gio.h>
#include <gio/gsettingsbackend.h>
#include <glib/gstdio.h>
#include <string.h>

#define QUARK_SCHEMA_ID   "julio.github.quark"
#define QUARK_SCHEMA_PATH "/julio/github/quark/"
#define QUARK_INI_GROUP   "Quark"

enum
{
    PROP_0,
    PROP_THEME_MODE,
    PROP_THEME_ID,
    PROP_USE_DYNAMIC_PALETTE,
    PROP_SEED_COLOR,
    PROP_UI_DENSITY,
    PROP_EDITOR_FONT,
    PROP_TAB_WIDTH,
    PROP_INSERT_SPACES,
    PROP_SHOW_LINE_NUMBERS,
    PROP_HIGHLIGHT_CURRENT_LINE,
    PROP_WRAP_MODE,
    PROP_AUTO_CLOSE_PAIRS,
    PROP_AUTOCOMPLETE_ENABLED,
    PROP_FORMAT_ENGINE,
    PROP_SYNC_SOURCE_SCHEME,
    PROP_SOURCE_SCHEME_ID,
    PROP_TERMINAL_SHELL,
    PROP_TERMINAL_FONT,
    PROP_TERMINAL_OPACITY,
    PROP_TERMINAL_THEME,
    PROP_PLUGINS_PATH,
    PROP_ENABLE_LOGS,
    PROP_SIDEBAR_VISIBLE,
    N_PROPS
};

enum
{
    SIG_KEYBINDINGS_CHANGED,
    SIG_FORMATTERS_CHANGED,
    N_SIGNALS
};

static GParamSpec * props[N_PROPS] = {NULL};
static guint signals[N_SIGNALS] = {0};

struct _QuarkConfig
{
    GObject parent_instance;

    GSettings* settings;
    GKeyFile* fallback_ini;
    char* ini_path;

    /* Caché en memoria para acceso rápido sin allocs frecuentes */
    QuarkThemeMode theme_mode;
    char* theme_id;
    gboolean use_dynamic_palette;
    char* seed_color;
    QuarkUiDensity ui_density;
    char* editor_font;

    int tab_width;
    gboolean insert_spaces;
    gboolean show_line_numbers;
    gboolean highlight_current_line;
    GtkWrapMode wrap_mode;
    gboolean auto_close_pairs;
    gboolean autocomplete_enabled;
    char* format_engine;

    gboolean sync_source_scheme;
    char* source_scheme_id;

    char* terminal_shell;
    char* terminal_font;
    double terminal_opacity;
    char* terminal_theme;

    char* plugins_path;
    gboolean enable_logs;
    gboolean sidebar_visible;
};

G_DEFINE_FINAL_TYPE(QuarkConfig, quark_config, G_TYPE_OBJECT)

typedef struct
{
    const char* action;
    const char* accel;
} DefaultAccel;

static const DefaultAccel DEFAULT_ACCELS[] = {
    {
        "win.nuevo", "<Control>n"
    },
    {"win.abrir", "<Control>o"},
    {"win.abrir-carpeta", "<Control><Shift>o"},
    {"win.guardar", "<Control>s"},
    {"win.guardar-como", "<Control><Shift>s"},
    {"win.formatear", "<Control><Shift>i"},
    {"win.cerrar-pestana", "<Control>w"},
    {"win.sidebar", "<Control>b"},
    {"win.terminal", "<Control>j"},
    {"win.toggle-theme", "<Control><Shift>d"},
    {"win.preferences", "<Control>comma"},
};

typedef struct
{
    const char* lang;
    const char* formatter;
} DefaultFormatter;

static const DefaultFormatter DEFAULT_FORMATTERS[] = {
    {
        "c", "internal"
    },
    {"cpp", "clang-format"},
    {"python", "ruff format"},
    {"javascript", "prettier"},
};

static GtkWrapMode wrap_from_nick(const char* nick)
{
    if (g_strcmp0(nick, "none") == 0)
    {
        return GTK_WRAP_NONE;
    }

    if (g_strcmp0(nick, "word") == 0)
    {
        return GTK_WRAP_WORD;
    }

    if (g_strcmp0(nick, "char") == 0)
    {
        return GTK_WRAP_CHAR;
    }

    return GTK_WRAP_WORD_CHAR;
}

static const char* wrap_to_nick(GtkWrapMode mode)
{
    switch (mode)
    {
    case GTK_WRAP_NONE:
        return "none";
    case GTK_WRAP_WORD:
        return "word";
    case GTK_WRAP_CHAR:
        return "char";
    default:
        return "word-char";
    }
}

static const char* theme_mode_to_nick(QuarkThemeMode mode)
{
    switch (mode)
    {
    case QUARK_THEME_MODE_AUTO:
        return "auto";
    case QUARK_THEME_MODE_LIGHT:
        return "light";
    default:
        return "dark";
    }
}

static QuarkThemeMode theme_mode_from_nick(const char* nick)
{
    if (g_strcmp0(nick, "auto") == 0)
    {
        return QUARK_THEME_MODE_AUTO;
    }

    if (g_strcmp0(nick, "light") == 0)
    {
        return QUARK_THEME_MODE_LIGHT;
    }

    return QUARK_THEME_MODE_DARK;
}

static const char* density_to_nick(QuarkUiDensity d)
{
    switch (d)
    {
    case QUARK_DENSITY_COMPACT:
        return "compact";
    case QUARK_DENSITY_COMFORTABLE:
        return "comfortable";
    default:
        return "expressive";
    }
}

static QuarkUiDensity density_from_nick(const char* nick)
{
    if (g_strcmp0(nick, "compact") == 0)
    {
        return QUARK_DENSITY_COMPACT;
    }

    if (g_strcmp0(nick, "expressive") == 0)
    {
        return QUARK_DENSITY_EXPRESSIVE;
    }

    return QUARK_DENSITY_COMFORTABLE;
}

/* Migra el antiguo archivo ~/.config/quark/config (si existe y config.ini aún no) */
static void migrate_legacy_config(QuarkConfig* self)
{
    if (g_file_test(self->ini_path, G_FILE_TEST_EXISTS))
    {
        return;
    }

    char* cfg_dir = quark_paths_user_config_dir();
    char* legacy_path = g_build_filename(cfg_dir, "config", NULL);
    g_free(cfg_dir);

    if (!g_file_test(legacy_path, G_FILE_TEST_IS_REGULAR))
    {
        g_free(legacy_path);
        return;
    }

    GKeyFile* legacy = g_key_file_new();
    if (g_key_file_load_from_file(legacy, legacy_path, G_KEY_FILE_NONE, NULL))
    {
        char* tema = g_key_file_get_string(legacy, "Quark", "tema", NULL);
        if (g_strcmp0(tema, "claro") == 0)
        {
            quark_config_set_theme_mode(self, QUARK_THEME_MODE_LIGHT);
            quark_config_set_theme_id(self, "material-light");
        }

        g_free(tema);

        GError* err = NULL;
        gboolean auto_close = g_key_file_get_boolean(legacy, "Quark", "autocierre", &err);
        if (err == NULL)
        {
            quark_config_set_auto_close_pairs(self, auto_close);
        }

        g_clear_error(&err);
    }

    g_key_file_free(legacy);
    g_free(legacy_path);
}

static GSettings* create_settings_with_ini(const char* ini_path)
{
    GSettingsSchema* schema = NULL;
    char* schemas_dir = quark_paths_find_dir("schemas");

    if (schemas_dir != NULL)
    {
        GError* err = NULL;
        GSettingsSchemaSource* src = g_settings_schema_source_new_from_directory(
            schemas_dir, g_settings_schema_source_get_default(), TRUE, &err);
        if (src != NULL)
        {
            schema = g_settings_schema_source_lookup(src, QUARK_SCHEMA_ID, TRUE);
            g_settings_schema_source_unref(src);
        }
        else
        {
            g_clear_error(&err);
        }

        g_free(schemas_dir);
    }

    if (schema == NULL)
    {
        GSettingsSchemaSource* def = g_settings_schema_source_get_default();
        if (def != NULL)
        {
            schema = g_settings_schema_source_lookup(def, QUARK_SCHEMA_ID, TRUE);
        }
    }

    if (schema == NULL)
    {
        return NULL;
    }

    GSettingsBackend* backend = g_keyfile_settings_backend_new(
        ini_path, QUARK_SCHEMA_PATH, QUARK_INI_GROUP);
    GSettings* settings = g_settings_new_full(schema, backend, QUARK_SCHEMA_PATH);

    g_object_unref(backend);
    g_settings_schema_unref(schema);
    return settings;
}

static void load_values_from_storage(QuarkConfig* self)
{
    if (self->settings != NULL)
    {
        char* mode_nick = g_settings_get_string(self->settings, "theme-mode");
        self->theme_mode = theme_mode_from_nick(mode_nick);
        g_free(mode_nick);

        g_free(self->theme_id);
        self->theme_id = g_settings_get_string(self->settings, "theme-id");
        self->use_dynamic_palette = g_settings_get_boolean(self->settings, "use-dynamic-palette");

        g_free(self->seed_color);
        self->seed_color = g_settings_get_string(self->settings, "seed-color");

        char* dens_nick = g_settings_get_string(self->settings, "ui-density");
        self->ui_density = density_from_nick(dens_nick);
        g_free(dens_nick);

        g_free(self->editor_font);
        self->editor_font = g_settings_get_string(self->settings, "editor-font");

        self->tab_width = g_settings_get_int(self->settings, "tab-width");
        self->insert_spaces = g_settings_get_boolean(self->settings, "insert-spaces");
        self->show_line_numbers = g_settings_get_boolean(self->settings, "show-line-numbers");
        self->highlight_current_line = g_settings_get_boolean(self->settings, "highlight-current-line");

        char* wrap_nick = g_settings_get_string(self->settings, "wrap-mode");
        self->wrap_mode = wrap_from_nick(wrap_nick);
        g_free(wrap_nick);

        self->auto_close_pairs = g_settings_get_boolean(self->settings, "auto-close-pairs");
        self->autocomplete_enabled = g_settings_get_boolean(self->settings, "autocomplete-enabled");

        g_free(self->format_engine);
        self->format_engine = g_settings_get_string(self->settings, "format-engine");

        self->sync_source_scheme = g_settings_get_boolean(self->settings, "sync-source-scheme");
        g_free(self->source_scheme_id);
        self->source_scheme_id = g_settings_get_string(self->settings, "source-scheme-id");

        g_free(self->terminal_shell);
        self->terminal_shell = g_settings_get_string(self->settings, "terminal-shell");
        g_free(self->terminal_font);
        self->terminal_font = g_settings_get_string(self->settings, "terminal-font");
        self->terminal_opacity = g_settings_get_double(self->settings, "terminal-opacity");
        g_free(self->terminal_theme);
        self->terminal_theme = g_settings_get_string(self->settings, "terminal-theme");

        g_free(self->plugins_path);
        self->plugins_path = g_settings_get_string(self->settings, "plugins-path");
        self->enable_logs = g_settings_get_boolean(self->settings, "enable-logs");
        self->sidebar_visible = g_settings_get_boolean(self->settings, "sidebar-visible");
        return;
    }

    /* Respaldo directo con GKeyFile si no existe gschemas.compiled */
    GKeyFile* kf = self->fallback_ini;
    char* s = NULL;

    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "theme-mode", NULL);
    self->theme_mode = s != NULL ? theme_mode_from_nick(s) : QUARK_THEME_MODE_DARK;
    g_free(s);

    g_free(self->theme_id);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "theme-id", NULL);
    self->theme_id = s != NULL ? s : g_strdup("material-dark");

    GError* err = NULL;
    gboolean b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "use-dynamic-palette", &err);
    self->use_dynamic_palette = (err == NULL) ? b : FALSE;
    g_clear_error(&err);

    g_free(self->seed_color);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "seed-color", NULL);
    self->seed_color = s != NULL ? s : g_strdup("#6750A4");

    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "ui-density", NULL);
    self->ui_density = s != NULL ? density_from_nick(s) : QUARK_DENSITY_COMFORTABLE;
    g_free(s);

    g_free(self->editor_font);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "editor-font", NULL);
    self->editor_font = s != NULL ? s : g_strdup("JetBrains Mono 11");

    int iv = g_key_file_get_integer(kf, QUARK_INI_GROUP, "tab-width", &err);
    self->tab_width = (err == NULL && iv >= 2 && iv <= 16) ? iv : 4;
    g_clear_error(&err);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "insert-spaces", &err);
    self->insert_spaces = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "show-line-numbers", &err);
    self->show_line_numbers = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "highlight-current-line", &err);
    self->highlight_current_line = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "wrap-mode", NULL);
    self->wrap_mode = s != NULL ? wrap_from_nick(s) : GTK_WRAP_WORD_CHAR;
    g_free(s);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "auto-close-pairs", &err);
    self->auto_close_pairs = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "autocomplete-enabled", &err);
    self->autocomplete_enabled = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    g_free(self->format_engine);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "format-engine", NULL);
    self->format_engine = s != NULL ? s : g_strdup("auto");

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "sync-source-scheme", &err);
    self->sync_source_scheme = (err == NULL) ? b : TRUE;
    g_clear_error(&err);

    g_free(self->source_scheme_id);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "source-scheme-id", NULL);
    self->source_scheme_id = s != NULL ? s : g_strdup("quark-dark");

    g_free(self->terminal_shell);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "terminal-shell", NULL);
    self->terminal_shell = s != NULL ? s : g_strdup("/bin/sh");

    g_free(self->terminal_font);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "terminal-font", NULL);
    self->terminal_font = s != NULL ? s : g_strdup("JetBrains Mono 10");

    double dv = g_key_file_get_double(kf, QUARK_INI_GROUP, "terminal-opacity", &err);
    self->terminal_opacity = (err == NULL && dv >= 0.5 && dv <= 1.0) ? dv : 1.0;
    g_clear_error(&err);

    g_free(self->terminal_theme);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "terminal-theme", NULL);
    self->terminal_theme = s != NULL ? s : g_strdup("sync");

    g_free(self->plugins_path);
    s = g_key_file_get_string(kf, QUARK_INI_GROUP, "plugins-path", NULL);
    self->plugins_path = s != NULL ? s : g_strdup("");

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "enable-logs", &err);
    self->enable_logs = (err == NULL) ? b : FALSE;
    g_clear_error(&err);

    b = g_key_file_get_boolean(kf, QUARK_INI_GROUP, "sidebar-visible", &err);
    self->sidebar_visible = (err == NULL) ? b : TRUE;
    g_clear_error(&err);
}

static void quark_config_finalize(GObject* object)
{
    QuarkConfig* self = QUARK_CONFIG(object);

    quark_config_save(self);

    g_clear_object(&self->settings);
    g_clear_pointer(&self->fallback_ini, g_key_file_free);
    g_free(self->ini_path);

    g_free(self->theme_id);
    g_free(self->seed_color);
    g_free(self->editor_font);
    g_free(self->format_engine);
    g_free(self->source_scheme_id);
    g_free(self->terminal_shell);
    g_free(self->terminal_font);
    g_free(self->terminal_theme);
    g_free(self->plugins_path);

    G_OBJECT_CLASS(quark_config_parent_class)->finalize(object);
}

static void quark_config_get_property(GObject* obj, guint prop_id, GValue* val, GParamSpec* pspec)
{
    QuarkConfig* self = QUARK_CONFIG(obj);
    switch (prop_id)
    {
    case PROP_THEME_MODE:
        g_value_set_int(val, self->theme_mode);
        break;
    case PROP_THEME_ID:
        g_value_set_string(val, self->theme_id);
        break;
    case PROP_USE_DYNAMIC_PALETTE:
        g_value_set_boolean(val, self->use_dynamic_palette);
        break;
    case PROP_SEED_COLOR:
        g_value_set_string(val, self->seed_color);
        break;
    case PROP_UI_DENSITY:
        g_value_set_int(val, self->ui_density);
        break;
    case PROP_EDITOR_FONT:
        g_value_set_string(val, self->editor_font);
        break;
    case PROP_TAB_WIDTH:
        g_value_set_int(val, self->tab_width);
        break;
    case PROP_INSERT_SPACES:
        g_value_set_boolean(val, self->insert_spaces);
        break;
    case PROP_SHOW_LINE_NUMBERS:
        g_value_set_boolean(val, self->show_line_numbers);
        break;
    case PROP_HIGHLIGHT_CURRENT_LINE:
        g_value_set_boolean(val, self->highlight_current_line);
        break;
    case PROP_WRAP_MODE:
        g_value_set_int(val, self->wrap_mode);
        break;
    case PROP_AUTO_CLOSE_PAIRS:
        g_value_set_boolean(val, self->auto_close_pairs);
        break;
    case PROP_AUTOCOMPLETE_ENABLED:
        g_value_set_boolean(val, self->autocomplete_enabled);
        break;
    case PROP_FORMAT_ENGINE:
        g_value_set_string(val, self->format_engine);
        break;
    case PROP_SYNC_SOURCE_SCHEME:
        g_value_set_boolean(val, self->sync_source_scheme);
        break;
    case PROP_SOURCE_SCHEME_ID:
        g_value_set_string(val, self->source_scheme_id);
        break;
    case PROP_TERMINAL_SHELL:
        g_value_set_string(val, self->terminal_shell);
        break;
    case PROP_TERMINAL_FONT:
        g_value_set_string(val, self->terminal_font);
        break;
    case PROP_TERMINAL_OPACITY:
        g_value_set_double(val, self->terminal_opacity);
        break;
    case PROP_TERMINAL_THEME:
        g_value_set_string(val, self->terminal_theme);
        break;
    case PROP_PLUGINS_PATH:
        g_value_set_string(val, self->plugins_path);
        break;
    case PROP_ENABLE_LOGS:
        g_value_set_boolean(val, self->enable_logs);
        break;
    case PROP_SIDEBAR_VISIBLE:
        g_value_set_boolean(val, self->sidebar_visible);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, prop_id, pspec);
        break;
    }
}

static void quark_config_set_property(
    GObject* obj,
    guint prop_id,
    const GValue* val,
    GParamSpec* pspec)
{
    QuarkConfig* self = QUARK_CONFIG(obj);
    switch (prop_id)
    {
    case PROP_THEME_MODE:
        quark_config_set_theme_mode(self, g_value_get_int(val));
        break;
    case PROP_THEME_ID:
        quark_config_set_theme_id(self, g_value_get_string(val));
        break;
    case PROP_USE_DYNAMIC_PALETTE:
        quark_config_set_use_dynamic_palette(self, g_value_get_boolean(val));
        break;
    case PROP_SEED_COLOR:
        quark_config_set_seed_color(self, g_value_get_string(val));
        break;
    case PROP_UI_DENSITY:
        quark_config_set_ui_density(self, g_value_get_int(val));
        break;
    case PROP_EDITOR_FONT:
        quark_config_set_editor_font(self, g_value_get_string(val));
        break;
    case PROP_TAB_WIDTH:
        quark_config_set_tab_width(self, g_value_get_int(val));
        break;
    case PROP_INSERT_SPACES:
        quark_config_set_insert_spaces(self, g_value_get_boolean(val));
        break;
    case PROP_SHOW_LINE_NUMBERS:
        quark_config_set_show_line_numbers(self, g_value_get_boolean(val));
        break;
    case PROP_HIGHLIGHT_CURRENT_LINE:
        quark_config_set_highlight_current_line(self, g_value_get_boolean(val));
        break;
    case PROP_WRAP_MODE:
        quark_config_set_wrap_mode(self, g_value_get_int(val));
        break;
    case PROP_AUTO_CLOSE_PAIRS:
        quark_config_set_auto_close_pairs(self, g_value_get_boolean(val));
        break;
    case PROP_AUTOCOMPLETE_ENABLED:
        quark_config_set_autocomplete_enabled(self, g_value_get_boolean(val));
        break;
    case PROP_FORMAT_ENGINE:
        quark_config_set_format_engine(self, g_value_get_string(val));
        break;
    case PROP_SYNC_SOURCE_SCHEME:
        quark_config_set_sync_source_scheme(self, g_value_get_boolean(val));
        break;
    case PROP_SOURCE_SCHEME_ID:
        quark_config_set_source_scheme_id(self, g_value_get_string(val));
        break;
    case PROP_TERMINAL_SHELL:
        quark_config_set_terminal_shell(self, g_value_get_string(val));
        break;
    case PROP_TERMINAL_FONT:
        quark_config_set_terminal_font(self, g_value_get_string(val));
        break;
    case PROP_TERMINAL_OPACITY:
        quark_config_set_terminal_opacity(self, g_value_get_double(val));
        break;
    case PROP_TERMINAL_THEME:
        quark_config_set_terminal_theme(self, g_value_get_string(val));
        break;
    case PROP_PLUGINS_PATH:
        quark_config_set_plugins_path(self, g_value_get_string(val));
        break;
    case PROP_ENABLE_LOGS:
        quark_config_set_enable_logs(self, g_value_get_boolean(val));
        break;
    case PROP_SIDEBAR_VISIBLE:
        quark_config_set_sidebar_visible(self, g_value_get_boolean(val));
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, prop_id, pspec);
        break;
    }
}

static void quark_config_class_init(QuarkConfigClass* klass)
{
    GObjectClass* oc = G_OBJECT_CLASS(klass);
    oc->finalize = quark_config_finalize;
    oc->get_property = quark_config_get_property;
    oc->set_property = quark_config_set_property;

    props[PROP_THEME_MODE] = g_param_spec_int("theme-mode", "Theme Mode", "Light/Dark/Auto", 0, 2,
        QUARK_THEME_MODE_DARK, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_THEME_ID] = g_param_spec_string("theme-id", "Theme ID", "Active theme id",
        "material-dark", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_USE_DYNAMIC_PALETTE] = g_param_spec_boolean("use-dynamic-palette", "Dynamic Palette",
        "Use seed palette", FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_SEED_COLOR] = g_param_spec_string("seed-color", "Seed Color", "Hex seed color",
        "#6750A4", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_UI_DENSITY] = g_param_spec_int("ui-density", "UI Density",
        "Compact/Comfortable/Expressive", 0, 2, QUARK_DENSITY_COMFORTABLE,
        G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_EDITOR_FONT] = g_param_spec_string("editor-font", "Editor Font",
        "Pango font description", "JetBrains Mono 11", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_TAB_WIDTH] = g_param_spec_int("tab-width", "Tab Width", "Spaces per tab", 2, 16, 4,
        G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_INSERT_SPACES] = g_param_spec_boolean("insert-spaces", "Insert Spaces",
        "Spaces instead of tabs", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_SHOW_LINE_NUMBERS] = g_param_spec_boolean("show-line-numbers", "Line Numbers",
        "Show line numbers", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_HIGHLIGHT_CURRENT_LINE] = g_param_spec_boolean("highlight-current-line",
        "Highlight Line", "Highlight current line", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_WRAP_MODE] = g_param_spec_int("wrap-mode", "Wrap Mode", "GtkWrapMode", 0, 3,
        GTK_WRAP_WORD_CHAR, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_AUTO_CLOSE_PAIRS] = g_param_spec_boolean("auto-close-pairs", "Auto Close Pairs",
        "Auto-close brackets", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_AUTOCOMPLETE_ENABLED] = g_param_spec_boolean("autocomplete-enabled", "Autocomplete",
        "Code completion", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_FORMAT_ENGINE] = g_param_spec_string("format-engine", "Format Engine",
        "auto/internal/clang-format", "auto", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_SYNC_SOURCE_SCHEME] = g_param_spec_boolean("sync-source-scheme", "Sync Source Scheme",
        "Sync scheme with theme", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_SOURCE_SCHEME_ID] = g_param_spec_string("source-scheme-id", "Source Scheme ID",
        "GtkSourceStyleScheme id", "quark-dark", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_TERMINAL_SHELL] = g_param_spec_string("terminal-shell", "Terminal Shell",
        "Default shell", "/bin/sh", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_TERMINAL_FONT] = g_param_spec_string("terminal-font", "Terminal Font",
        "Terminal Pango font", "JetBrains Mono 10", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_TERMINAL_OPACITY] = g_param_spec_double("terminal-opacity", "Terminal Opacity",
        "Terminal opacity", 0.5, 1.0, 1.0, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_TERMINAL_THEME] = g_param_spec_string("terminal-theme", "Terminal Theme",
        "Terminal theme", "sync", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_PLUGINS_PATH] = g_param_spec_string("plugins-path", "Plugins Path", "Plugins directory",
        "", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_ENABLE_LOGS] = g_param_spec_boolean("enable-logs", "Enable Logs", "Verbose logging",
        FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    props[PROP_SIDEBAR_VISIBLE] = g_param_spec_boolean("sidebar-visible", "Sidebar Visible",
        "Show sidebar", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);

    g_object_class_install_properties(oc, N_PROPS, props);

    signals[SIG_KEYBINDINGS_CHANGED] = g_signal_new(
        "keybindings-changed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);

    signals[SIG_FORMATTERS_CHANGED] = g_signal_new(
        "formatters-changed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void quark_config_init(QuarkConfig* self)
{
    char* cfg_dir = quark_paths_user_config_dir();
    self->ini_path = g_build_filename(cfg_dir, "config.ini", NULL);
    g_free(cfg_dir);

    self->settings = create_settings_with_ini(self->ini_path);
    if (self->settings == NULL)
    {
        self->fallback_ini = g_key_file_new();
        g_key_file_load_from_file(self->fallback_ini, self->ini_path, G_KEY_FILE_KEEP_COMMENTS, NULL);
    }

    load_values_from_storage(self);
    migrate_legacy_config(self);
}

QuarkConfig* quark_config_get_default(void)
{
    static QuarkConfig* instance = NULL;
    if (instance == NULL)
    {
        instance = g_object_new(QUARK_TYPE_CONFIG, NULL);
    }

    return instance;
}

void quark_config_save(QuarkConfig* self)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));

    if (self->settings != NULL)
    {
        g_settings_sync();
    }
    else if (self->fallback_ini != NULL)
    {
        GError* err = NULL;
        if (!g_key_file_save_to_file(self->fallback_ini, self->ini_path, &err))
        {
            g_warning("No se pudo guardar %s: %s", self->ini_path, err ? err->message : "error");
            g_clear_error(&err);
        }
    }
}

void quark_config_reset_defaults(QuarkConfig* self)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));

    if (self->settings != NULL)
    {
        const char * keys[] = {
            "theme-mode", "theme-id", "use-dynamic-palette", "seed-color",
            "ui-density", "editor-font", "tab-width", "insert-spaces",
            "show-line-numbers", "highlight-current-line", "wrap-mode",
            "auto-close-pairs", "autocomplete-enabled", "format-engine",
            "formatters-by-lang", "sync-source-scheme", "source-scheme-id",
            "terminal-shell", "terminal-font", "terminal-opacity", "terminal-theme",
            "keybindings", "plugins-path", "enable-logs", "sidebar-visible"
        };
        for (gsize i = 0; i < G_N_ELEMENTS(keys); i++)
        {
            g_settings_reset(self->settings, keys[i]);
        }
    }
    else if (self->fallback_ini != NULL)
    {
        g_key_file_free(self->fallback_ini);
        self->fallback_ini = g_key_file_new();
    }

    load_values_from_storage(self);
    quark_config_save(self);

    for (guint p = PROP_0 + 1; p < N_PROPS; p++)
    {
        g_object_notify_by_pspec(G_OBJECT(self), props[p]);
    }

    g_signal_emit(self, signals[SIG_KEYBINDINGS_CHANGED], 0);
    g_signal_emit(self, signals[SIG_FORMATTERS_CHANGED], 0);
}

/* --- Helpers para setters --- */
static void save_str(QuarkConfig* self, const char* key, const char* val)
{
    if (self->settings != NULL)
    {
        g_settings_set_string(self->settings, key, val);
    }
    else
    {
        g_key_file_set_string(self->fallback_ini, QUARK_INI_GROUP, key, val);
    }

    quark_config_save(self);
}

static void save_bool(QuarkConfig* self, const char* key, gboolean val)
{
    if (self->settings != NULL)
    {
        g_settings_set_boolean(self->settings, key, val);
    }
    else
    {
        g_key_file_set_boolean(self->fallback_ini, QUARK_INI_GROUP, key, val);
    }

    quark_config_save(self);
}

static void save_int(QuarkConfig* self, const char* key, int val)
{
    if (self->settings != NULL)
    {
        g_settings_set_int(self->settings, key, val);
    }
    else
    {
        g_key_file_set_integer(self->fallback_ini, QUARK_INI_GROUP, key, val);
    }

    quark_config_save(self);
}

static void save_double(QuarkConfig* self, const char* key, double val)
{
    if (self->settings != NULL)
    {
        g_settings_set_double(self->settings, key, val);
    }
    else
    {
        g_key_file_set_double(self->fallback_ini, QUARK_INI_GROUP, key, val);
    }

    quark_config_save(self);
}

/* --- Accesores --- */
QuarkThemeMode quark_config_get_theme_mode(QuarkConfig* self)
{
    return self->theme_mode;
}

void quark_config_set_theme_mode(QuarkConfig* self, QuarkThemeMode mode)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    if (self->theme_mode == mode)
    {
        return;
    }

    self->theme_mode = mode;
    save_str(self, "theme-mode", theme_mode_to_nick(mode));
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_THEME_MODE]);
}

const char* quark_config_get_theme_id(QuarkConfig* self)
{
    return self->theme_id;
}

void quark_config_set_theme_id(QuarkConfig* self, const char* theme_id)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && theme_id != NULL);
    if (g_strcmp0(self->theme_id, theme_id) == 0)
    {
        return;
    }

    g_free(self->theme_id);
    self->theme_id = g_strdup(theme_id);
    save_str(self, "theme-id", self->theme_id);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_THEME_ID]);
}

gboolean quark_config_get_use_dynamic_palette(QuarkConfig* self)
{
    return self->use_dynamic_palette;
}

void quark_config_set_use_dynamic_palette(QuarkConfig* self, gboolean enabled)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    enabled = !!enabled;
    if (self->use_dynamic_palette == enabled)
    {
        return;
    }

    self->use_dynamic_palette = enabled;
    save_bool(self, "use-dynamic-palette", enabled);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_USE_DYNAMIC_PALETTE]);
}

const char* quark_config_get_seed_color(QuarkConfig* self)
{
    return self->seed_color;
}

void quark_config_set_seed_color(QuarkConfig* self, const char* hex_color)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && hex_color != NULL);
    if (g_strcmp0(self->seed_color, hex_color) == 0)
    {
        return;
    }

    g_free(self->seed_color);
    self->seed_color = g_strdup(hex_color);
    save_str(self, "seed-color", self->seed_color);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_SEED_COLOR]);
}

QuarkUiDensity quark_config_get_ui_density(QuarkConfig* self)
{
    return self->ui_density;
}

void quark_config_set_ui_density(QuarkConfig* self, QuarkUiDensity density)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    if (self->ui_density == density)
    {
        return;
    }

    self->ui_density = density;
    save_str(self, "ui-density", density_to_nick(density));
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_UI_DENSITY]);
}

const char* quark_config_get_editor_font(QuarkConfig* self)
{
    return self->editor_font;
}

void quark_config_set_editor_font(QuarkConfig* self, const char* font_desc)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && font_desc != NULL);
    if (g_strcmp0(self->editor_font, font_desc) == 0)
    {
        return;
    }

    g_free(self->editor_font);
    self->editor_font = g_strdup(font_desc);
    save_str(self, "editor-font", self->editor_font);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_EDITOR_FONT]);
}

int quark_config_get_tab_width(QuarkConfig* self)
{
    return self->tab_width;
}

void quark_config_set_tab_width(QuarkConfig* self, int width)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    width = CLAMP(width, 2, 16);
    if (self->tab_width == width)
    {
        return;
    }

    self->tab_width = width;
    save_int(self, "tab-width", width);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_TAB_WIDTH]);
}

gboolean quark_config_get_insert_spaces(QuarkConfig* self)
{
    return self->insert_spaces;
}

void quark_config_set_insert_spaces(QuarkConfig* self, gboolean spaces)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    spaces = !!spaces;
    if (self->insert_spaces == spaces)
    {
        return;
    }

    self->insert_spaces = spaces;
    save_bool(self, "insert-spaces", spaces);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_INSERT_SPACES]);
}

gboolean quark_config_get_show_line_numbers(QuarkConfig* self)
{
    return self->show_line_numbers;
}

void quark_config_set_show_line_numbers(QuarkConfig* self, gboolean show)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    show = !!show;
    if (self->show_line_numbers == show)
    {
        return;
    }

    self->show_line_numbers = show;
    save_bool(self, "show-line-numbers", show);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_SHOW_LINE_NUMBERS]);
}

gboolean quark_config_get_highlight_current_line(QuarkConfig* self)
{
    return self->highlight_current_line;
}

void quark_config_set_highlight_current_line(QuarkConfig* self, gboolean highlight)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    highlight = !!highlight;
    if (self->highlight_current_line == highlight)
    {
        return;
    }

    self->highlight_current_line = highlight;
    save_bool(self, "highlight-current-line", highlight);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_HIGHLIGHT_CURRENT_LINE]);
}

GtkWrapMode quark_config_get_wrap_mode(QuarkConfig* self)
{
    return self->wrap_mode;
}

void quark_config_set_wrap_mode(QuarkConfig* self, GtkWrapMode mode)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    if (self->wrap_mode == mode)
    {
        return;
    }

    self->wrap_mode = mode;
    save_str(self, "wrap-mode", wrap_to_nick(mode));
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_WRAP_MODE]);
}

gboolean quark_config_get_auto_close_pairs(QuarkConfig* self)
{
    return self->auto_close_pairs;
}

void quark_config_set_auto_close_pairs(QuarkConfig* self, gboolean enabled)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    enabled = !!enabled;
    if (self->auto_close_pairs == enabled)
    {
        return;
    }

    self->auto_close_pairs = enabled;
    save_bool(self, "auto-close-pairs", enabled);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_AUTO_CLOSE_PAIRS]);
}

gboolean quark_config_get_autocomplete_enabled(QuarkConfig* self)
{
    return self->autocomplete_enabled;
}

void quark_config_set_autocomplete_enabled(QuarkConfig* self, gboolean enabled)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    enabled = !!enabled;
    if (self->autocomplete_enabled == enabled)
    {
        return;
    }

    self->autocomplete_enabled = enabled;
    save_bool(self, "autocomplete-enabled", enabled);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_AUTOCOMPLETE_ENABLED]);
}

const char* quark_config_get_format_engine(QuarkConfig* self)
{
    return self->format_engine;
}

void quark_config_set_format_engine(QuarkConfig* self, const char* engine)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && engine != NULL);
    if (g_strcmp0(self->format_engine, engine) == 0)
    {
        return;
    }

    g_free(self->format_engine);
    self->format_engine = g_strdup(engine);
    save_str(self, "format-engine", self->format_engine);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_FORMAT_ENGINE]);
}

gboolean quark_config_get_sync_source_scheme(QuarkConfig* self)
{
    return self->sync_source_scheme;
}

void quark_config_set_sync_source_scheme(QuarkConfig* self, gboolean sync)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    sync = !!sync;
    if (self->sync_source_scheme == sync)
    {
        return;
    }

    self->sync_source_scheme = sync;
    save_bool(self, "sync-source-scheme", sync);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_SYNC_SOURCE_SCHEME]);
}

const char* quark_config_get_source_scheme_id(QuarkConfig* self)
{
    return self->source_scheme_id;
}

void quark_config_set_source_scheme_id(QuarkConfig* self, const char* scheme_id)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && scheme_id != NULL);
    if (g_strcmp0(self->source_scheme_id, scheme_id) == 0)
    {
        return;
    }

    g_free(self->source_scheme_id);
    self->source_scheme_id = g_strdup(scheme_id);
    save_str(self, "source-scheme-id", self->source_scheme_id);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_SOURCE_SCHEME_ID]);
}

const char* quark_config_get_terminal_shell(QuarkConfig* self)
{
    return self->terminal_shell;
}

void quark_config_set_terminal_shell(QuarkConfig* self, const char* shell)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && shell != NULL);
    if (g_strcmp0(self->terminal_shell, shell) == 0)
    {
        return;
    }

    g_free(self->terminal_shell);
    self->terminal_shell = g_strdup(shell);
    save_str(self, "terminal-shell", self->terminal_shell);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_TERMINAL_SHELL]);
}

const char* quark_config_get_terminal_font(QuarkConfig* self)
{
    return self->terminal_font;
}

void quark_config_set_terminal_font(QuarkConfig* self, const char* font_desc)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && font_desc != NULL);
    if (g_strcmp0(self->terminal_font, font_desc) == 0)
    {
        return;
    }

    g_free(self->terminal_font);
    self->terminal_font = g_strdup(font_desc);
    save_str(self, "terminal-font", self->terminal_font);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_TERMINAL_FONT]);
}

double quark_config_get_terminal_opacity(QuarkConfig* self)
{
    return self->terminal_opacity;
}

void quark_config_set_terminal_opacity(QuarkConfig* self, double opacity)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    opacity = CLAMP(opacity, 0.5, 1.0);
    if (ABS(self->terminal_opacity - opacity) < 0.001)
    {
        return;
    }

    self->terminal_opacity = opacity;
    save_double(self, "terminal-opacity", opacity);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_TERMINAL_OPACITY]);
}

const char* quark_config_get_terminal_theme(QuarkConfig* self)
{
    return self->terminal_theme;
}

void quark_config_set_terminal_theme(QuarkConfig* self, const char* theme)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && theme != NULL);
    if (g_strcmp0(self->terminal_theme, theme) == 0)
    {
        return;
    }

    g_free(self->terminal_theme);
    self->terminal_theme = g_strdup(theme);
    save_str(self, "terminal-theme", self->terminal_theme);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_TERMINAL_THEME]);
}

const char* quark_config_get_plugins_path(QuarkConfig* self)
{
    return self->plugins_path;
}

void quark_config_set_plugins_path(QuarkConfig* self, const char* path)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && path != NULL);
    if (g_strcmp0(self->plugins_path, path) == 0)
    {
        return;
    }

    g_free(self->plugins_path);
    self->plugins_path = g_strdup(path);
    save_str(self, "plugins-path", self->plugins_path);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_PLUGINS_PATH]);
}

gboolean quark_config_get_enable_logs(QuarkConfig* self)
{
    return self->enable_logs;
}

void quark_config_set_enable_logs(QuarkConfig* self, gboolean enabled)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    enabled = !!enabled;
    if (self->enable_logs == enabled)
    {
        return;
    }

    self->enable_logs = enabled;
    save_bool(self, "enable-logs", enabled);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_ENABLE_LOGS]);
}

gboolean quark_config_get_sidebar_visible(QuarkConfig* self)
{
    return self->sidebar_visible;
}

void quark_config_set_sidebar_visible(QuarkConfig* self, gboolean visible)
{
    g_return_if_fail(QUARK_IS_CONFIG(self));
    visible = !!visible;
    if (self->sidebar_visible == visible)
    {
        return;
    }

    self->sidebar_visible = visible;
    save_bool(self, "sidebar-visible", visible);
    g_object_notify_by_pspec(G_OBJECT(self), props[PROP_SIDEBAR_VISIBLE]);
}

const char* quark_config_get_ini_path(QuarkConfig* self)
{
    g_return_val_if_fail(QUARK_IS_CONFIG(self), NULL);
    return self->ini_path;
}

/* --- Diccionarios a{ss} (keybindings y formatters-by-lang) --- */
static GHashTable* read_dict(QuarkConfig* self, const char* key, const char* fallback_group)
{
    GHashTable* map = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);

    if (self->settings != NULL)
    {
        GVariant* v = g_settings_get_value(self->settings, key);
        GVariantIter it;
        const char* k = NULL;
        const char* val = NULL;
        g_variant_iter_init(&it, v);
        while (g_variant_iter_next(&it, "{&s&s}", &k, &val))
        {
            g_hash_table_insert(map, g_strdup(k), g_strdup(val));
        }

        g_variant_unref(v);
    }
    else if (self->fallback_ini != NULL && g_key_file_has_group(self->fallback_ini, fallback_group))
    {
        gsize len = 0;
        char**keys = g_key_file_get_keys(self->fallback_ini, fallback_group, &len, NULL);
        for (gsize i = 0; i < len; i++)
        {
            char* val = g_key_file_get_string(self->fallback_ini, fallback_group, keys[i], NULL);
            if (val != NULL)
            {
                g_hash_table_insert(map, g_strdup(keys[i]), val);
            }
        }

        g_strfreev(keys);
    }

    return map;
}

static void write_dict(
    QuarkConfig* self,
    const char* key,
    const char* fallback_group,
    GHashTable* map)
{
    if (self->settings != NULL)
    {
        GVariantBuilder b;
        g_variant_builder_init(&b, G_VARIANT_TYPE("a{ss}"));
        GHashTableIter it;
        gpointer k, v;
        g_hash_table_iter_init(&it, map);
        while (g_hash_table_iter_next(&it, &k, &v))
        {
            g_variant_builder_add(&b, "{ss}", (const char*) k, (const char*) v);
        }

        g_settings_set_value(self->settings, key, g_variant_builder_end(&b));
    }
    else if (self->fallback_ini != NULL)
    {
        g_key_file_remove_group(self->fallback_ini, fallback_group, NULL);
        GHashTableIter it;
        gpointer k, v;
        g_hash_table_iter_init(&it, map);
        while (g_hash_table_iter_next(&it, &k, &v))
        {
            g_key_file_set_string(self->fallback_ini, fallback_group, (const char*) k, (const char*) v);
        }
    }

    quark_config_save(self);
}

GHashTable* quark_config_get_keybindings_map(QuarkConfig* self)
{
    g_return_val_if_fail(QUARK_IS_CONFIG(self), NULL);
    GHashTable* map = read_dict(self, "keybindings", "Keybindings");
    for (gsize i = 0; i < G_N_ELEMENTS(DEFAULT_ACCELS); i++)
    {
        if (!g_hash_table_contains(map, DEFAULT_ACCELS[i].action))
        {
            g_hash_table_insert(map, g_strdup(DEFAULT_ACCELS[i].action), g_strdup(DEFAULT_ACCELS[i].accel));
        }
    }

    return map;
}

char* quark_config_get_keybinding(QuarkConfig* self, const char* action_name)
{
    g_return_val_if_fail(QUARK_IS_CONFIG(self), NULL);
    if (action_name == NULL)
    {
        return NULL;
    }

    GHashTable* map = quark_config_get_keybindings_map(self);
    char* res = g_strdup(g_hash_table_lookup(map, action_name));
    g_hash_table_unref(map);
    return res;
}

void quark_config_set_keybinding(QuarkConfig* self, const char* action_name, const char* accel)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && action_name != NULL && accel != NULL);
    GHashTable* map = quark_config_get_keybindings_map(self);
    g_hash_table_insert(map, g_strdup(action_name), g_strdup(accel));
    write_dict(self, "keybindings", "Keybindings", map);
    g_hash_table_unref(map);
    g_signal_emit(self, signals[SIG_KEYBINDINGS_CHANGED], 0);
}

GHashTable* quark_config_get_formatters_map(QuarkConfig* self)
{
    g_return_val_if_fail(QUARK_IS_CONFIG(self), NULL);
    GHashTable* map = read_dict(self, "formatters-by-lang", "Formatters");
    for (gsize i = 0; i < G_N_ELEMENTS(DEFAULT_FORMATTERS); i++)
    {
        if (!g_hash_table_contains(map, DEFAULT_FORMATTERS[i].lang))
        {
            g_hash_table_insert(map, g_strdup(DEFAULT_FORMATTERS[i].lang),
                g_strdup(DEFAULT_FORMATTERS[i].formatter));
        }
    }

    return map;
}

char* quark_config_get_formatter_for_lang(QuarkConfig* self, const char* lang_id)
{
    if (lang_id == NULL)
    {
        return NULL;
    }

    GHashTable* map = quark_config_get_formatters_map(self);
    char* res = g_strdup(g_hash_table_lookup(map, lang_id));
    g_hash_table_unref(map);
    return res;
}

void quark_config_set_formatter_for_lang(
    QuarkConfig* self,
    const char* lang_id,
    const char* formatter)
{
    g_return_if_fail(QUARK_IS_CONFIG(self) && lang_id != NULL && formatter != NULL);
    GHashTable* map = quark_config_get_formatters_map(self);
    g_hash_table_insert(map, g_strdup(lang_id), g_strdup(formatter));
    write_dict(self, "formatters-by-lang", "Formatters", map);
    g_hash_table_unref(map);
    g_signal_emit(self, signals[SIG_FORMATTERS_CHANGED], 0);
}
