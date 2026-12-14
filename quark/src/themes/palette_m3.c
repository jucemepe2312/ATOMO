/*
 * palette_m3.c - Generador dinámico de paletas Material Design 3 en C puro.
 */
#include "palette_m3.h"

#include <math.h>
#include <stdio.h>

typedef struct
{
    double h; /* 0..360 */
    double s; /* 0..1 */
    double l; /* 0..1 */
} HSL;

static double clamp01(double v)
{
    if (v < 0.0)
    {
        return 0.0;
    }

    if (v > 1.0)
    {
        return 1.0;
    }

    return v;
}

static double wrap_hue(double h)
{
    double r = fmod(h, 360.0);
    return r < 0.0 ? r + 360.0 : r;
}

static HSL rgb_to_hsl(double r, double g, double b)
{
    double mx = fmax(r, fmax(g, b));
    double mn = fmin(r, fmin(g, b));
    double l = (mx + mn) * 0.5;
    double d = mx - mn;
    HSL out = {0.0, 0.0, l};

    if (d > 1e-6)
    {
        out.s = (l > 0.5) ? d /(2.0 - mx - mn) : d /(mx + mn);
        if (mx == r)
        {
            out.h = (g - b) / d +(g < b ? 6.0 : 0.0);
        }
        else if (mx == g)
        {
            out.h = (b - r) / d + 2.0;
        }
        else
        {
            out.h = (r - g) / d + 4.0;
        }

        out.h *= 60.0;
    }

    return out;
}

static double hue_to_rgb(double p, double q, double t)
{
    if (t < 0.0)
    {
        t += 1.0;
    }

    if (t > 1.0)
    {
        t -= 1.0;
    }

    if (t < 1.0 / 6.0)
    {
        return p +(q - p) * 6.0 * t;
    }

    if (t < 0.5)
    {
        return q;
    }

    if (t < 2.0 / 3.0)
    {
        return p +(q - p) * (2.0 / 3.0 - t) * 6.0;
    }

    return p;
}

static void hsl_to_hex(double h, double s, double l, char out[16])
{
    h = wrap_hue(h) / 360.0;
    s = clamp01(s);
    l = clamp01(l);

    double r, g, b;
    if (s < 1e-6)
    {
        r = g = b = l;
    }
    else
    {
        double q = (l < 0.5) ? l * (1.0 + s) : l + s - l * s;
        double p = 2.0 * l - q;
        r = hue_to_rgb(p, q, h + 1.0 / 3.0);
        g = hue_to_rgb(p, q, h);
        b = hue_to_rgb(p, q, h - 1.0 / 3.0);
    }

    int ri = (int) lround(clamp01(r) * 255.0);
    int gi = (int) lround(clamp01(g) * 255.0);
    int bi = (int) lround(clamp01(b) * 255.0);
    snprintf(out, 16, "#%02X%02X%02X", ri, gi, bi);
}

/* Mapeo tonal inspirado en HCT (tono 0..100) manteniendo croma controlado */
static void tone_color(double hue, double sat, double tone_0_100, char out[16])
{
    double l = clamp01(tone_0_100 / 100.0);
    /* Reducción suave de saturación en tonos muy oscuros o muy claros (Material 3) */
    double dist = fabs(l - 0.5) * 2.0;
    double effective_sat = clamp01(sat * (1.0 - 0.25 * dist * dist));
    hsl_to_hex(hue, effective_sat, l, out);
}

gboolean quark_m3_palette_generate(const char* seed_hex, gboolean dark, QuarkM3Palette* out)
{
    g_return_val_if_fail(out != NULL, FALSE);

    GdkRGBA rgba;
    gboolean valid = (seed_hex != NULL) && gdk_rgba_parse(&rgba, seed_hex);
    if (!valid)
    {
        gdk_rgba_parse(&rgba, "#6750A4");
    }

    HSL seed = rgb_to_hsl(rgba.red, rgba.green, rgba.blue);
    double h_prim = seed.h;
    double s_prim = fmax(seed.s, 0.35);
    double h_sec = h_prim;
    double s_sec = fmin(s_prim * 0.42, 0.32);
    double h_tert = wrap_hue(h_prim + 60.0);
    double s_tert = fmin(fmax(s_prim * 0.65, 0.30), 0.55);
    double s_neut = fmin(s_prim * 0.14, 0.10);
    double s_nvar = fmin(s_prim * 0.22, 0.16);

    if (dark)
    {
        tone_color(h_prim, s_prim, 78.0, out->primary);
        tone_color(h_prim, s_prim, 20.0, out->on_primary);
        tone_color(h_prim, s_prim, 30.0, out->primary_container);
        tone_color(h_prim, s_prim, 90.0, out->on_primary_container);

        tone_color(h_sec, s_sec, 78.0, out->secondary);
        tone_color(h_sec, s_sec, 20.0, out->on_secondary);
        tone_color(h_sec, s_sec, 30.0, out->secondary_container);
        tone_color(h_sec, s_sec, 90.0, out->on_secondary_container);

        tone_color(h_tert, s_tert, 80.0, out->tertiary);
        tone_color(h_tert, s_tert, 20.0, out->on_tertiary);
        tone_color(h_tert, s_tert, 31.0, out->tertiary_container);
        tone_color(h_tert, s_tert, 90.0, out->on_tertiary_container);

        snprintf(out->error, 16, "#FFB4AB");
        snprintf(out->on_error, 16, "#690005");
        snprintf(out->error_container, 16, "#93000A");
        snprintf(out->on_error_container, 16, "#FFDAD6");

        tone_color(h_prim, s_neut, 8.0, out->surface);
        tone_color(h_prim, s_neut, 7.0, out->surface_dim);
        tone_color(h_prim, s_neut, 24.0, out->surface_bright);
        tone_color(h_prim, s_neut, 5.5, out->surface_container_lowest);
        tone_color(h_prim, s_neut, 11.0, out->surface_container_low);
        tone_color(h_prim, s_neut, 13.5, out->surface_container);
        tone_color(h_prim, s_neut, 17.5, out->surface_container_high);
        tone_color(h_prim, s_neut, 22.0, out->surface_container_highest);

        tone_color(h_prim, s_neut, 90.0, out->on_surface);
        tone_color(h_prim, s_nvar, 78.0, out->on_surface_variant);
        tone_color(h_prim, s_nvar, 58.0, out->outline);
        tone_color(h_prim, s_nvar, 30.0, out->outline_variant);
    }
    else
    {
        tone_color(h_prim, s_prim, 40.0, out->primary);
        tone_color(h_prim, s_prim, 99.0, out->on_primary);
        tone_color(h_prim, s_prim, 90.0, out->primary_container);
        tone_color(h_prim, s_prim, 12.0, out->on_primary_container);

        tone_color(h_sec, s_sec, 40.0, out->secondary);
        tone_color(h_sec, s_sec, 99.0, out->on_secondary);
        tone_color(h_sec, s_sec, 90.0, out->secondary_container);
        tone_color(h_sec, s_sec, 12.0, out->on_secondary_container);

        tone_color(h_tert, s_tert, 40.0, out->tertiary);
        tone_color(h_tert, s_tert, 99.0, out->on_tertiary);
        tone_color(h_tert, s_tert, 90.0, out->tertiary_container);
        tone_color(h_tert, s_tert, 12.0, out->on_tertiary_container);

        snprintf(out->error, 16, "#BA1A1A");
        snprintf(out->on_error, 16, "#FFFFFF");
        snprintf(out->error_container, 16, "#FFDAD6");
        snprintf(out->on_error_container, 16, "#410002");

        tone_color(h_prim, s_neut, 98.0, out->surface);
        tone_color(h_prim, s_neut, 87.0, out->surface_dim);
        tone_color(h_prim, s_neut, 99.0, out->surface_bright);
        tone_color(h_prim, s_neut, 100.0, out->surface_container_lowest);
        tone_color(h_prim, s_neut, 96.0, out->surface_container_low);
        tone_color(h_prim, s_neut, 93.5, out->surface_container);
        tone_color(h_prim, s_neut, 91.0, out->surface_container_high);
        tone_color(h_prim, s_neut, 88.5, out->surface_container_highest);

        tone_color(h_prim, s_neut, 12.0, out->on_surface);
        tone_color(h_prim, s_nvar, 30.0, out->on_surface_variant);
        tone_color(h_prim, s_nvar, 48.0, out->outline);
        tone_color(h_prim, s_nvar, 78.0, out->outline_variant);
    }

    return valid;
}

char* quark_m3_palette_to_css(const QuarkM3Palette* p)
{
    g_return_val_if_fail(p != NULL, NULL);

    return g_strdup_printf(
        "/* Paleta Material You dinámica generada en tiempo real */\n"
        "@define-color md_sys_color_primary                 %s;\n"
        "@define-color md_sys_color_on_primary              %s;\n"
        "@define-color md_sys_color_primary_container       %s;\n"
        "@define-color md_sys_color_on_primary_container    %s;\n"
        "@define-color md_sys_color_secondary               %s;\n"
        "@define-color md_sys_color_on_secondary            %s;\n"
        "@define-color md_sys_color_secondary_container     %s;\n"
        "@define-color md_sys_color_on_secondary_container  %s;\n"
        "@define-color md_sys_color_tertiary                %s;\n"
        "@define-color md_sys_color_on_tertiary             %s;\n"
        "@define-color md_sys_color_tertiary_container      %s;\n"
        "@define-color md_sys_color_on_tertiary_container   %s;\n"
        "@define-color md_sys_color_error                   %s;\n"
        "@define-color md_sys_color_on_error                %s;\n"
        "@define-color md_sys_color_error_container         %s;\n"
        "@define-color md_sys_color_on_error_container      %s;\n"
        "@define-color md_sys_color_surface                 %s;\n"
        "@define-color md_sys_color_surface_dim             %s;\n"
        "@define-color md_sys_color_surface_bright          %s;\n"
        "@define-color md_sys_color_surface_container_lowest  %s;\n"
        "@define-color md_sys_color_surface_container_low     %s;\n"
        "@define-color md_sys_color_surface_container         %s;\n"
        "@define-color md_sys_color_surface_container_high    %s;\n"
        "@define-color md_sys_color_surface_container_highest %s;\n"
        "@define-color md_sys_color_on_surface              %s;\n"
        "@define-color md_sys_color_on_surface_variant      %s;\n"
        "@define-color md_sys_color_outline                 %s;\n"
        "@define-color md_sys_color_outline_variant         %s;\n"
        "@define-color quark_bg       @md_sys_color_surface;\n"
        "@define-color quark_panel    @md_sys_color_surface_container_low;\n"
        "@define-color quark_header   @md_sys_color_surface_container;\n"
        "@define-color quark_border   @md_sys_color_outline_variant;\n"
        "@define-color quark_text     @md_sys_color_on_surface;\n"
        "@define-color quark_dim      @md_sys_color_on_surface_variant;\n"
        "@define-color quark_accent   @md_sys_color_primary;\n"
        "@define-color quark_danger   @md_sys_color_error;\n",
        p->primary, p->on_primary, p->primary_container, p->on_primary_container,
        p->secondary, p->on_secondary, p->secondary_container, p->on_secondary_container,
        p->tertiary, p->on_tertiary, p->tertiary_container, p->on_tertiary_container,
        p->error, p->on_error, p->error_container, p->on_error_container,
        p->surface, p->surface_dim, p->surface_bright,
        p->surface_container_lowest, p->surface_container_low, p->surface_container,
        p->surface_container_high, p->surface_container_highest,
        p->on_surface, p->on_surface_variant, p->outline, p->outline_variant);
}
