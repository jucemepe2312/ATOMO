/*
 * preferences_dialog.h - Ventana de Preferencias Material You Expressive para Quark.
 */
#ifndef QUARK_PREFERENCES_DIALOG_H
#define QUARK_PREFERENCES_DIALOG_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define QUARK_TYPE_PREFERENCES_DIALOG (quark_preferences_dialog_get_type())
G_DECLARE_FINAL_TYPE(QuarkPreferencesDialog, quark_preferences_dialog, QUARK, PREFERENCES_DIALOG,
    GtkWindow)

/**
 * quark_preferences_dialog_new:
 * @parent: (nullable): ventana padre transitoria
 *
 * Crea el diálogo de Preferencias de Quark con navegación lateral
 * (`Apariencia`, `Editor`, `Terminal`, `Atajos`, `Avanzado`) y aplicación
 * de cambios en caliente.
 *
 * Returns: (transfer full): nueva instancia de #QuarkPreferencesDialog.
 */
GtkWidget* quark_preferences_dialog_new(GtkWindow* parent);

G_END_DECLS

#endif /* QUARK_PREFERENCES_DIALOG_H */
