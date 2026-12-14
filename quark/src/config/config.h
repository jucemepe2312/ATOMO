/*
 * config.h - Gestión de configuración persistente para Quark (GObject + GSettings/INI).
 */
#ifndef QUARK_CONFIG_H
#define QUARK_CONFIG_H

#include <glib-object.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define QUARK_TYPE_CONFIG (quark_config_get_type())
G_DECLARE_FINAL_TYPE(QuarkConfig, quark_config, QUARK, CONFIG, GObject)

typedef enum
{
    QUARK_THEME_MODE_AUTO = 0,
    QUARK_THEME_MODE_LIGHT = 1,
    QUARK_THEME_MODE_DARK = 2
} QuarkThemeMode;

typedef enum
{
    QUARK_DENSITY_COMPACT = 0,
    QUARK_DENSITY_COMFORTABLE = 1,
    QUARK_DENSITY_EXPRESSIVE = 2
} QuarkUiDensity;

/**
 * quark_config_get_default:
 *
 * Devuelve la instancia singleton de #QuarkConfig.
 *
 * Returns: (transfer none): configuración global de Quark.
 */
QuarkConfig* quark_config_get_default(void);

/**
 * quark_config_reset_defaults:
 * @self: una instancia de #QuarkConfig
 *
 * Restablece todas las claves de configuración a sus valores por defecto
 * y emite señales de notificación para aplicar los cambios en caliente.
 */
void quark_config_reset_defaults(QuarkConfig* self);

/**
 * quark_config_save:
 * @self: una instancia de #QuarkConfig
 *
 * Fuerza el volcado a disco (~/.config/quark/config.ini).
 */
void quark_config_save(QuarkConfig* self);

/* --- Apariencia --- */
QuarkThemeMode quark_config_get_theme_mode(QuarkConfig* self);

void quark_config_set_theme_mode(QuarkConfig* self, QuarkThemeMode mode);

const char* quark_config_get_theme_id(QuarkConfig* self);

void quark_config_set_theme_id(QuarkConfig* self, const char* theme_id);

gboolean quark_config_get_use_dynamic_palette(QuarkConfig* self);

void quark_config_set_use_dynamic_palette(QuarkConfig* self, gboolean enabled);

const char* quark_config_get_seed_color(QuarkConfig* self);

void quark_config_set_seed_color(QuarkConfig* self, const char* hex_color);

QuarkUiDensity quark_config_get_ui_density(QuarkConfig* self);

void quark_config_set_ui_density(QuarkConfig* self, QuarkUiDensity density);

const char* quark_config_get_editor_font(QuarkConfig* self);

void quark_config_set_editor_font(QuarkConfig* self, const char* font_desc);

/* --- Editor --- */
int quark_config_get_tab_width(QuarkConfig* self);

void quark_config_set_tab_width(QuarkConfig* self, int width);

gboolean quark_config_get_insert_spaces(QuarkConfig* self);

void quark_config_set_insert_spaces(QuarkConfig* self, gboolean spaces);

gboolean quark_config_get_show_line_numbers(QuarkConfig* self);

void quark_config_set_show_line_numbers(QuarkConfig* self, gboolean show);

gboolean quark_config_get_highlight_current_line(QuarkConfig* self);

void quark_config_set_highlight_current_line(QuarkConfig* self, gboolean highlight);

GtkWrapMode quark_config_get_wrap_mode(QuarkConfig* self);

void quark_config_set_wrap_mode(QuarkConfig* self, GtkWrapMode mode);

gboolean quark_config_get_auto_close_pairs(QuarkConfig* self);

void quark_config_set_auto_close_pairs(QuarkConfig* self, gboolean enabled);

gboolean quark_config_get_autocomplete_enabled(QuarkConfig* self);

void quark_config_set_autocomplete_enabled(QuarkConfig* self, gboolean enabled);

const char* quark_config_get_format_engine(QuarkConfig* self);

void quark_config_set_format_engine(QuarkConfig* self, const char* engine);

/**
 * quark_config_get_formatter_for_lang:
 * @self: #QuarkConfig
 * @lang_id: identificador de lenguaje (ej. "c", "cpp", "python")
 *
 * Returns: (transfer full) (nullable): comando/motor formateador configurado.
 */
char* quark_config_get_formatter_for_lang(QuarkConfig* self, const char* lang_id);

/**
 * quark_config_set_formatter_for_lang:
 * @self: #QuarkConfig
 * @lang_id: identificador de lenguaje
 * @formatter: nombre o comando del formateador
 */
void quark_config_set_formatter_for_lang(
    QuarkConfig* self,
    const char* lang_id,
    const char* formatter);

/**
 * quark_config_list_formatter_langs:
 * @self: #QuarkConfig
 *
 * Returns: (transfer full): tabla hash (char* -> char*) con los formateadores por lenguaje.
 */
GHashTable* quark_config_get_formatters_map(QuarkConfig* self);

/* --- Esquemas GtkSourceView --- */
gboolean quark_config_get_sync_source_scheme(QuarkConfig* self);

void quark_config_set_sync_source_scheme(QuarkConfig* self, gboolean sync);

const char* quark_config_get_source_scheme_id(QuarkConfig* self);

void quark_config_set_source_scheme_id(QuarkConfig* self, const char* scheme_id);

/* --- Terminal Fermion --- */
const char* quark_config_get_terminal_shell(QuarkConfig* self);

void quark_config_set_terminal_shell(QuarkConfig* self, const char* shell);

const char* quark_config_get_terminal_font(QuarkConfig* self);

void quark_config_set_terminal_font(QuarkConfig* self, const char* font_desc);

double quark_config_get_terminal_opacity(QuarkConfig* self);

void quark_config_set_terminal_opacity(QuarkConfig* self, double opacity);

const char* quark_config_get_terminal_theme(QuarkConfig* self);

void quark_config_set_terminal_theme(QuarkConfig* self, const char* theme);

/* --- Atajos --- */
/**
 * quark_config_get_keybinding:
 * @self: #QuarkConfig
 * @action_name: nombre completo de la acción (ej. "win.nuevo")
 *
 * Returns: (transfer full) (nullable): acelerador GTK (ej. "&lt;Control&gt;n").
 */
char* quark_config_get_keybinding(QuarkConfig* self, const char* action_name);

/**
 * quark_config_set_keybinding:
 * @self: #QuarkConfig
 * @action_name: nombre completo de la acción
 * @accel: acelerador GTK
 */
void quark_config_set_keybinding(QuarkConfig* self, const char* action_name, const char* accel);

/**
 * quark_config_get_keybindings_map:
 * @self: #QuarkConfig
 *
 * Returns: (transfer full): mapa acción -> acelerador.
 */
GHashTable* quark_config_get_keybindings_map(QuarkConfig* self);

/* --- Avanzado --- */
const char* quark_config_get_plugins_path(QuarkConfig* self);

void quark_config_set_plugins_path(QuarkConfig* self, const char* path);

gboolean quark_config_get_enable_logs(QuarkConfig* self);

void quark_config_set_enable_logs(QuarkConfig* self, gboolean enabled);

gboolean quark_config_get_sidebar_visible(QuarkConfig* self);

void quark_config_set_sidebar_visible(QuarkConfig* self, gboolean visible);

const char* quark_config_get_ini_path(QuarkConfig* self);

G_END_DECLS

#endif /* QUARK_CONFIG_H */
