/*
 * theme_manager.h - Gestor de temas Material You Expressive y esquemas GtkSourceView.
 */
#ifndef QUARK_THEME_MANAGER_H
#define QUARK_THEME_MANAGER_H

#include <glib-object.h>
#include <gtk/gtk.h>
#include <gtksourceview/gtksource.h>

#include "../config/config.h"
#include "palette_m3.h"

G_BEGIN_DECLS

#define QUARK_TYPE_THEME_MANAGER (quark_theme_manager_get_type())
G_DECLARE_FINAL_TYPE(QuarkThemeManager, quark_theme_manager, QUARK, THEME_MANAGER, GObject)

typedef struct
{
    char* id;
    char* display_name;
    char* css_path;
    char* source_scheme_id;
    gboolean is_dark;
    gboolean is_builtin;
    char* preview_primary;
    char* preview_surface;
    char* preview_tertiary;
} QuarkThemeInfo;

/**
 * quark_theme_manager_get_default:
 *
 * Devuelve la instancia singleton de #QuarkThemeManager.
 *
 * Returns: (transfer none): gestor de temas global.
 */
QuarkThemeManager* quark_theme_manager_get_default(void);

/**
 * quark_theme_manager_init_display:
 * @self: #QuarkThemeManager
 *
 * Registra los proveedores CSS y rutas de esquemas de GtkSourceView
 * en el display por defecto y aplica la configuración inicial.
 */
void quark_theme_manager_init_display(QuarkThemeManager* self);

/**
 * quark_theme_manager_reload_themes:
 * @self: #QuarkThemeManager
 *
 * Vuelve a escanear los temas integrados y los archivos `.css` en
 * `~/.config/quark/themes/`.
 */
void quark_theme_manager_reload_themes(QuarkThemeManager* self);

/**
 * quark_theme_manager_get_themes:
 * @self: #QuarkThemeManager
 *
 * Returns: (transfer none) (element-type QuarkThemeInfo): lista de temas disponibles.
 */
GPtrArray* quark_theme_manager_get_themes(QuarkThemeManager* self);

/**
 * quark_theme_manager_find_theme:
 * @self: #QuarkThemeManager
 * @theme_id: identificador del tema
 *
 * Returns: (transfer none) (nullable): metadatos del tema o %NULL.
 */
const QuarkThemeInfo* quark_theme_manager_find_theme(QuarkThemeManager* self, const char* theme_id);

/**
 * quark_theme_manager_apply:
 * @self: #QuarkThemeManager
 *
 * Aplica en caliente el tema, densidad, fuentes y paleta dinámica
 * definidos en #QuarkConfig, y emite la señal `theme-changed`.
 */
void quark_theme_manager_apply(QuarkThemeManager* self);

/**
 * quark_theme_manager_apply_preview:
 * @self: #QuarkThemeManager
 * @theme_id: (nullable): tema a previsualizar
 * @use_dynamic: si se usa paleta dinámica desde @seed_hex
 * @seed_hex: (nullable): color semilla hexadecimal
 * @dark: modo oscuro para la paleta dinámica
 *
 * Aplica una vista previa inmediata en vivo (sin sobrescribir config).
 */
void quark_theme_manager_apply_preview(QuarkThemeManager* self,
                                       const char* theme_id,
                                       gboolean use_dynamic,
                                       const char* seed_hex,
                                       gboolean dark);

/**
 * quark_theme_manager_is_effective_dark:
 * @self: #QuarkThemeManager
 *
 * Returns: %TRUE si el tema activo efectivo es oscuro.
 */
gboolean quark_theme_manager_is_effective_dark(QuarkThemeManager* self);

/**
 * quark_theme_manager_get_effective_palette:
 * @self: #QuarkThemeManager
 *
 * Returns: (transfer none): paleta Material 3 efectiva actual (para Fermion y vistas previas).
 */
const QuarkM3Palette* quark_theme_manager_get_effective_palette(QuarkThemeManager* self);

/**
 * quark_theme_manager_apply_to_source_buffer:
 * @self: #QuarkThemeManager
 * @buffer: #GtkSourceBuffer al que aplicar el esquema de colores
 *
 * Aplica el #GtkSourceStyleScheme configurado (sincronizado con el tema UI
 * o elegido manualmente por el usuario).
 */
void quark_theme_manager_apply_to_source_buffer(QuarkThemeManager* self, GtkSourceBuffer* buffer);

/**
 * quark_theme_manager_apply_density_to_window:
 * @self: #QuarkThemeManager
 * @window: ventana principal de Quark
 *
 * Actualiza las clases CSS `.m3-density-*` sobre @window.
 */
void quark_theme_manager_apply_density_to_window(QuarkThemeManager* self, GtkWidget* window);

G_END_DECLS

#endif /* QUARK_THEME_MANAGER_H */
