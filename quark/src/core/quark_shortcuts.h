/*
 * quark_shortcuts.h - Registro centralizado de atajos de teclado y aceleradores de Quark.
 */
#ifndef QUARK_SHORTCUTS_H
#define QUARK_SHORTCUTS_H

#include "../config/config.h"
#include "../terminal/terminal_fermion.h"
#include <gtk/gtk.h>

G_BEGIN_DECLS

typedef struct
{
    const char* action;
    const char* default_accel;
    const char* extra_accel;
    const char* label;
    gboolean configurable;
} QuarkShortcutDef;

/**
 * quark_shortcuts_get_defs:
 * @count: (out): número de definiciones devueltas
 *
 * Devuelve la tabla única centralizada de atajos de Quark.
 *
 * Returns: (transfer none): arreglo estático de #QuarkShortcutDef.
 */
const QuarkShortcutDef* quark_shortcuts_get_defs(gsize* count);

/**
 * quark_shortcuts_apply:
 * @app: #GtkApplication propietaria
 * @cfg: #QuarkConfig con los aceleradores activos
 *
 * Aplica todos los aceleradores de acciones `win.*` sobre @app leyendo
 * las personalizaciones de @cfg y conservando los alias secundarios (p. ej. F9, F12).
 */
void quark_shortcuts_apply(GtkApplication* app, QuarkConfig* cfg);

/**
 * quark_shortcuts_attach_window:
 * @win: ventana principal de Quark
 * @fermion: (nullable): panel Fermion para atajos contextuales de terminal
 *
 * Instala un controlador de teclado en fase de captura sobre @win para
 * garantizar el funcionamiento de `Ctrl+Tab`, `Ctrl+Shift+Tab` (ciclo de pestañas)
 * y `Ctrl+Shift+D` contextual (borrar línea en terminal cuando Fermion tiene el foco).
 */
void quark_shortcuts_attach_window(GtkWindow* win, QuarkFermionPanel* fermion);

G_END_DECLS

#endif /* QUARK_SHORTCUTS_H */
