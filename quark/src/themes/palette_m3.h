/*
 * palette_m3.h - Generador dinámico de paletas Material You (M3) a partir de color semilla.
 */
#ifndef QUARK_PALETTE_M3_H
#define QUARK_PALETTE_M3_H

#include <gdk/gdk.h>
#include <glib.h>

G_BEGIN_DECLS

typedef struct
{
    char primary[16];
    char on_primary[16];
    char primary_container[16];
    char on_primary_container[16];

    char secondary[16];
    char on_secondary[16];
    char secondary_container[16];
    char on_secondary_container[16];

    char tertiary[16];
    char on_tertiary[16];
    char tertiary_container[16];
    char on_tertiary_container[16];

    char error[16];
    char on_error[16];
    char error_container[16];
    char on_error_container[16];

    char surface[16];
    char surface_dim[16];
    char surface_bright[16];
    char surface_container_lowest[16];
    char surface_container_low[16];
    char surface_container[16];
    char surface_container_high[16];
    char surface_container_highest[16];

    char on_surface[16];
    char on_surface_variant[16];
    char outline[16];
    char outline_variant[16];
} QuarkM3Palette;

/**
 * quark_m3_palette_generate:
 * @seed_hex: color semilla hexadecimal (ej. "#6750A4")
 * @dark: %TRUE para esquema oscuro, %FALSE para esquema claro
 * @out: (out): estructura donde se escriben los colores hexadecimales generados
 *
 * Genera una paleta completa Material Design 3 (primary, secondary, tertiary,
 * contenedores tonales de superficie y roles de contraste AA) a partir de @seed_hex.
 *
 * Returns: %TRUE si @seed_hex era válido (en caso contrario usa respaldo #6750A4).
 */
gboolean quark_m3_palette_generate(const char* seed_hex, gboolean dark, QuarkM3Palette* out);

/**
 * quark_m3_palette_to_css:
 * @palette: paleta generada con quark_m3_palette_generate()
 *
 * Serializa @palette en reglas `@define-color md_sys_color_*` compatibles
 * con GTK 4.10+ (incluyendo alias `@quark_*`).
 *
 * Returns: (transfer full): texto CSS listo para cargar en #GtkCssProvider.
 */
char* quark_m3_palette_to_css(const QuarkM3Palette* palette);

G_END_DECLS

#endif /* QUARK_PALETTE_M3_H */
