/*
 * terminal_fermion.h - Terminal integrada Fermion con pestañas, y splits (VTE).
 */
#ifndef QUARK_TERMINAL_FERMION_H
#define QUARK_TERMINAL_FERMION_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define QUARK_TYPE_FERMION_PANEL (quark_fermion_panel_get_type())
G_DECLARE_FINAL_TYPE(QuarkFermionPanel, quark_fermion_panel, QUARK, FERMION_PANEL, GtkBox)

/**
 * quark_fermion_panel_new:
 *
 * Crea un panel completo de la terminal Fermion con soporte de múltiples
 * sesiones/pestañas, splits horizontales/verticales y tema sincronizado.
 *
 * Returns: (transfer full): nuevo widget #QuarkFermionPanel.
 */
GtkWidget* quark_fermion_panel_new(void);

/**
 * quark_fermion_panel_set_cwd:
 * @self: #QuarkFermionPanel
 * @dir: directorio local (#GFile)
 *
 * Actualiza el directorio de trabajo de la sesión activa (si no hay un comando
 * corriendo en ella).
 */
void quark_fermion_panel_set_cwd(QuarkFermionPanel* self, GFile* dir);

/**
 * quark_fermion_panel_run_in_dir:
 * @self: #QuarkFermionPanel
 * @dir: (nullable): directorio donde ejecutar la orden (si es %NULL usa el cwd actual)
 * @command: (nullable): comando a ejecutar; si es %NULL solo cambia el directorio
 *
 * API editor↔terminal: cambia al directorio @dir (por ejemplo, la carpeta del
 * archivo abierto en el editor) y opcionalmente ejecuta @command en la sesión activa.
 */
void quark_fermion_panel_run_in_dir(QuarkFermionPanel* self, GFile* dir, const char* command);

/**
 * quark_fermion_panel_focus_input:
 * @self: #QuarkFermionPanel
 *
 * Enfoca la línea de órdenes de la sesión/panel activo.
 */
void quark_fermion_panel_focus_input(QuarkFermionPanel* self);

/**
 * quark_fermion_panel_shutdown:
 * @self: #QuarkFermionPanel
 *
 * Envía `SIGTERM` a cualquier proceso hijo en ejecución en todas las sesiones.
 */
void quark_fermion_panel_shutdown(QuarkFermionPanel* self);

gboolean quark_fermion_panel_has_focus(QuarkFermionPanel* self);
void quark_fermion_panel_clear_line(QuarkFermionPanel* self);

G_END_DECLS

#endif /* QUARK_TERMINAL_FERMION_H */

