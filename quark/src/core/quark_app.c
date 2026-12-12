/*
 * quark_app.c - Inicialización y ejecución de GtkApplication para Quark.
 */
#include "quark_app.h"
#include "../config/config.h"
#include "../themes/theme_manager.h"
#include "../ui/window.h"

#ifdef HAVE_LIBADWAITA
#include <adwaita.h>
#endif

#include <gtk/gtk.h>

typedef struct
{
    QuarkWindowCtx* win_ctx;
    gboolean startup_failed;
} AppState;

static void on_startup(GApplication* app, gpointer user_data)
{
    AppState* st = user_data;

#ifdef HAVE_LIBADWAITA
    adw_init();
#endif

    quark_config_get_default();
    QuarkThemeManager* tm = quark_theme_manager_get_default();
    quark_theme_manager_init_display(tm);

    st->win_ctx = quark_window_create(GTK_APPLICATION(app));
    if (st->win_ctx == NULL)
    {
        st->startup_failed = TRUE;
    }
}

static void on_activate(GApplication* app, gpointer user_data)
{
    (void) app;
    AppState* st = user_data;
    if (st->win_ctx != NULL)
    {
        GtkWindow* win = quark_window_get_widget(st->win_ctx);
        if (win != NULL)
        {
            gtk_window_present(win);
        }
    }
}

static void on_open(
    GApplication* app,
    GFile**files,
    gint n_files,
    const gchar* hint,
    gpointer user_data)
{
    (void) app;
    (void) hint;
    AppState* st = user_data;
    if (st->win_ctx == NULL)
    {
        return;
    }

    for (int i = 0; i < n_files; i++)
    {
        quark_window_open_path(st->win_ctx, files[i]);
    }

    GtkWindow* win = quark_window_get_widget(st->win_ctx);
    if (win != NULL)
    {
        gtk_window_present(win);
    }
}

int quark_app_run(int argc, char**argv)
{
    AppState st = {NULL, FALSE};

#ifdef HAVE_LIBADWAITA
    GtkApplication* app = GTK_APPLICATION(adw_application_new(QUARK_APPLICATION_ID,
        G_APPLICATION_HANDLES_OPEN));
#else
    GtkApplication* app = gtk_application_new(QUARK_APPLICATION_ID, G_APPLICATION_HANDLES_OPEN);
#endif

    g_signal_connect(app, "startup", G_CALLBACK(on_startup), &st);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &st);
    g_signal_connect(app, "open", G_CALLBACK(on_open), &st);

    int status = g_application_run(G_APPLICATION(app), argc, argv);

    quark_window_free(st.win_ctx);
    quark_config_save(quark_config_get_default());
    g_object_unref(app);

    return st.startup_failed ? 1 : status;
}
