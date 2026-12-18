/*
 * quark_shortcuts.c - Definición centralizada y despacho de atajos de Quark.
 */
#include "quark_shortcuts.h"

static const QuarkShortcutDef QUARK_SHORTCUTS[] = {
    { "win.nuevo",               "<Control>n",                   NULL,                             "Nuevo documento",                       TRUE  },
    { "win.abrir",               "<Control>o",                   NULL,                             "Abrir archivo(s)",                      TRUE  },
    { "win.abrir-carpeta",       "<Control><Shift>o",            NULL,                             "Abrir carpeta en explorador",           TRUE  },
    { "win.guardar",             "<Control>s",                   NULL,                             "Guardar archivo",                       TRUE  },
    { "win.guardar-como",        "<Control><Shift>s",            NULL,                             "Guardar como…",                         TRUE  },
    { "win.formatear",           "<Control><Shift>i",            NULL,                             "Formatear código C/C++",                TRUE  },
    { "win.cerrar-pestana",      "<Control>w",                   NULL,                             "Cerrar pestaña actual",                 TRUE  },
    { "win.next-tab",            "<Control>Tab",                 "<Control>KP_Tab",                "Siguiente pestaña",                     TRUE  },
    { "win.prev-tab",            "<Control><Shift>Tab",          "<Control><Shift>ISO_Left_Tab",   "Pestaña anterior",                      TRUE  },
    { "win.search-project",      "<Control>h",                   NULL,                             "Buscar en el proyecto",                 TRUE  },
    { "win.sidebar",             "<Control>b",                   "F9",                             "Mostrar/ocultar barra lateral",         TRUE  },
    { "win.terminal",            "<Control>j",                   "F12",                            "Mostrar/ocultar terminal Fermion",      TRUE  },
    { "win.toggle-theme",        "<Control><Shift>d",            NULL,                             "Alternar tema claro/oscuro",            TRUE  },
    { "win.terminal-clear-line", "<Control><Shift>d",            NULL,                             "Borrar línea actual en terminal",       FALSE },
    { "win.preferences",         "<Control>comma",               NULL,                             "Abrir Preferencias",                    TRUE  },
};

const QuarkShortcutDef* quark_shortcuts_get_defs(gsize* count)
{
    if (count != NULL)
    {
        *count = G_N_ELEMENTS(QUARK_SHORTCUTS);
    }

    return QUARK_SHORTCUTS;
}

static const QuarkShortcutDef* find_def(const char* action)
{
    for (gsize i = 0; i < G_N_ELEMENTS(QUARK_SHORTCUTS); i++)
    {
        if (g_strcmp0(QUARK_SHORTCUTS[i].action, action) == 0)
        {
            return &QUARK_SHORTCUTS[i];
        }
    }

    return NULL;
}

void quark_shortcuts_apply(GtkApplication* app, QuarkConfig* cfg)
{
    g_return_if_fail(GTK_IS_APPLICATION(app) && QUARK_IS_CONFIG(cfg));

    GHashTable* map = quark_config_get_keybindings_map(cfg);

    for (gsize i = 0; i < G_N_ELEMENTS(QUARK_SHORTCUTS); i++)
    {
        const QuarkShortcutDef* def = &QUARK_SHORTCUTS[i];
        if (!def->configurable)
        {
            continue;
        }

        const char* primary = g_hash_table_lookup(map, def->action);
        if (primary == NULL || primary[0] == '\0')
        {
            primary = def->default_accel;
        }

        if (def->extra_accel != NULL)
        {
            const char* list[] = {primary, def->extra_accel, NULL};
            gtk_application_set_accels_for_action(app, def->action, list);
        }
        else
        {
            const char* list[] = {primary, NULL};
            gtk_application_set_accels_for_action(app, def->action, list);
        }
    }

    /* Aplicar también cualquier acción personalizada adicional en el mapa */
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, map);
    while (g_hash_table_iter_next(&it, &k, &v))
    {
        const char* act = k;
        const char* acc = v;
        if (find_def(act) == NULL && acc != NULL && acc[0] != '\0')
        {
            const char* list[] = {acc, NULL};
            gtk_application_set_accels_for_action(app, act, list);
        }
    }

    g_hash_table_unref(map);
}

static gboolean on_window_key_capture(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) keycode;
    GtkWidget* win = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctl));
    QuarkFermionPanel* fermion = user_data;
    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods & GDK_CONTROL_MASK) != 0;
    gboolean shift = (mods & GDK_SHIFT_MASK) != 0;
    gboolean alt = (mods & GDK_ALT_MASK) != 0;

    if (!ctrl || alt)
    {
        return FALSE;
    }

    /* Ctrl+Tab / Ctrl+Shift+Tab: GtkNotebook/GtkTextView interceptan Tab para foco;
     * los despachamos aquí en fase de captura para garantizar el ciclo de pestañas. */
    if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab || keyval == GDK_KEY_KP_Tab)
    {
        gboolean prev = shift || (keyval == GDK_KEY_ISO_Left_Tab);
        gtk_widget_activate_action(win, prev ? "win.prev-tab" : "win.next-tab", NULL);
        return TRUE;
    }

    /* Ctrl+Shift+D contextual: borra la línea entera si Fermion tiene el foco */
    if (shift && (keyval == GDK_KEY_D || keyval == GDK_KEY_d)
        && fermion != NULL && quark_fermion_panel_has_focus(fermion))
    {
        gtk_widget_activate_action(win, "win.terminal-clear-line", NULL);
        return TRUE;
    }

    return FALSE;
}

void quark_shortcuts_attach_window(GtkWindow* win, QuarkFermionPanel* fermion)
{
    g_return_if_fail(GTK_IS_WINDOW(win));

    GtkEventController* ctl = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(ctl, GTK_PHASE_CAPTURE);
    g_signal_connect(ctl, "key-pressed", G_CALLBACK(on_window_key_capture), fermion);
    gtk_widget_add_controller(GTK_WIDGET(win), ctl);
}
