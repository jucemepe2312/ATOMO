/*
 * terminal_fermion.c - Terminal Fermion sobre VTE (PTY real) con pestañas y splits.
 */
#include "terminal_fermion.h"
#include "../config/config.h"
#include "../themes/theme_manager.h"

#include <signal.h>
#include <unistd.h>
#include <vte/vte.h>

enum { SIG_HIDE, SIG_EDITOR_FOCUS, SIG_RUN_DIR, N_SIGNALS };
static guint signals[N_SIGNALS];

struct _QuarkFermionPanel
{
    GtkBox parent_instance;
    QuarkConfig* cfg;
    QuarkThemeManager* tm;
    GtkNotebook* nb;
    VteTerminal* activa;
    gboolean cerrando;
};

G_DEFINE_FINAL_TYPE(QuarkFermionPanel, quark_fermion_panel, GTK_TYPE_BOX)

static GtkWidget* nuevo_terminal(QuarkFermionPanel* self, const char* cwd);
static void nueva_pestana(QuarkFermionPanel* self);
static void cerrar_terminal(QuarkFermionPanel* self, VteTerminal* t);

static GPid pid_de(VteTerminal* t)
{
    return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(t), "pid"));
}

static char* cwd_de(VteTerminal* t)
{
    if (t == NULL || pid_de(t) <= 0)
    {
        return NULL;
    }

    char* enlace = g_strdup_printf("/proc/%d/cwd", (int) pid_de(t));
    char* ruta = g_file_read_link(enlace, NULL);
    g_free(enlace);
    return ruta;
}

/* Llama a fn en cada terminal que cuelga de w */
static void recorrer(GtkWidget* w, void (*fn)(VteTerminal*, gpointer), gpointer ud)
{
    if (VTE_IS_TERMINAL(w))
    {
        fn(VTE_TERMINAL(w), ud);
        return;
    }

    for (GtkWidget* h = gtk_widget_get_first_child(w); h != NULL; h = gtk_widget_get_next_sibling(h))
    {
        recorrer(h, fn, ud);
    }
}

/* ---------- Apariencia ---------- */

static void aplicar_estilo(VteTerminal* t, gpointer ud)
{
    QuarkFermionPanel* self = ud;
    const char* tema = quark_config_get_terminal_theme(self->cfg);
    gboolean oscuro = quark_theme_manager_is_effective_dark(self->tm);
    const char* fondo = oscuro ? "#121318" : "#FBF8FF";
    const char* texto = oscuro ? "#E3E1E9" : "#1A1B21";

    if (g_strcmp0(tema, "material-light") == 0)
    {
        fondo = "#FBF8FF";
        texto = "#1A1B21";
    }
    else if (g_strcmp0(tema, "material-dark") == 0)
    {
        fondo = "#121318";
        texto = "#E3E1E9";
    }
    else if (g_strcmp0(tema, "expressive-violet") == 0)
    {
        fondo = "#141218";
        texto = "#E6E0E9";
    }
    else if (g_strcmp0(tema, "expressive-mint") == 0)
    {
        fondo = "#F4FBF6";
        texto = "#171D1A";
    }

    GdkRGBA f, x;
    gdk_rgba_parse(&f, fondo);
    gdk_rgba_parse(&x, texto);
    vte_terminal_set_colors(t, &x, &f, NULL, 0);

    PangoFontDescription* d =
        pango_font_description_from_string(quark_config_get_terminal_font(self->cfg));
    vte_terminal_set_font(t, d);
    pango_font_description_free(d);
}

static void aplicar_todos(QuarkFermionPanel* self)
{
    if (!self->cerrando)
    {
        recorrer(GTK_WIDGET(self->nb), aplicar_estilo, self);
    }
}

static void zoom(VteTerminal* t, int delta)
{
    double s = vte_terminal_get_font_scale(t);
    vte_terminal_set_font_scale(t, delta == 0 ? 1.0 : CLAMP(s + delta * 0.1, 0.6, 2.5));
}

/* ---------- Sesiones ---------- */

static void al_lanzar(VteTerminal* t, GPid pid, GError* error, gpointer ud)
{
    (void) ud;
    if (t == NULL)
    {
        return;
    }

    if (error != NULL)
    {
        char* msg = g_strdup_printf("fermion: %s\r\n", error->message);
        vte_terminal_feed(t, msg, -1);
        g_free(msg);
        return;
    }

    g_object_set_data(G_OBJECT(t), "pid", GINT_TO_POINTER(pid));
}

static void al_salir(VteTerminal* t, int estado, gpointer ud)
{
    (void) estado;
    QuarkFermionPanel* self = ud;
    g_object_set_data(G_OBJECT(t), "pid", NULL);
    if (!self->cerrando)
    {
        cerrar_terminal(self, t);
    }
}

static void al_enfocar(GtkEventControllerFocus* c, gpointer ud)
{
    QuarkFermionPanel* self = ud;
    self->activa = VTE_TERMINAL(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(c)));
}

static gboolean al_teclear(GtkEventControllerKey* c, guint tecla, guint codigo,
                           GdkModifierType estado, gpointer ud)
{
    (void) codigo;
    QuarkFermionPanel* self = ud;
    VteTerminal* t = VTE_TERMINAL(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(c)));
    if ((estado & GDK_CONTROL_MASK) == 0)
    {
        return FALSE;
    }

    if (estado & GDK_SHIFT_MASK)
    {
        switch (gdk_keyval_to_lower(tecla))
        {
            case GDK_KEY_c: vte_terminal_copy_clipboard_format(t, VTE_FORMAT_TEXT); return TRUE;
            case GDK_KEY_v: vte_terminal_paste_clipboard(t); return TRUE;
            case GDK_KEY_e: g_signal_emit(self, signals[SIG_EDITOR_FOCUS], 0); return TRUE;
            default: break;
        }
    }

    switch (tecla)
    {
        case GDK_KEY_plus:
        case GDK_KEY_KP_Add: zoom(t, 1); return TRUE;
        case GDK_KEY_minus:
        case GDK_KEY_KP_Subtract: zoom(t, -1); return TRUE;
        case GDK_KEY_0: zoom(t, 0); return TRUE;
        default: return FALSE;
    }
}

static GtkWidget* nuevo_terminal(QuarkFermionPanel* self, const char* cwd)
{
    VteTerminal* t = VTE_TERMINAL(vte_terminal_new());
    gtk_widget_set_hexpand(GTK_WIDGET(t), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(t), TRUE);
    vte_terminal_set_scrollback_lines(t, 5000);
    aplicar_estilo(t, self);

    GtkEventController* tecla = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(tecla, GTK_PHASE_CAPTURE);
    g_signal_connect(tecla, "key-pressed", G_CALLBACK(al_teclear), self);
    gtk_widget_add_controller(GTK_WIDGET(t), tecla);

    GtkEventController* foco = gtk_event_controller_focus_new();
    g_signal_connect(foco, "enter", G_CALLBACK(al_enfocar), self);
    gtk_widget_add_controller(GTK_WIDGET(t), foco);
    g_signal_connect(t, "child-exited", G_CALLBACK(al_salir), self);

    const char* shell = quark_config_get_terminal_shell(self->cfg);
    if (shell == NULL || !g_file_test(shell, G_FILE_TEST_IS_EXECUTABLE))
    {
        shell = g_getenv("SHELL") != NULL ? g_getenv("SHELL") : "/bin/sh";
    }

    char* argv[] = {(char*) shell, NULL};
    vte_terminal_spawn_async(t, VTE_PTY_DEFAULT, cwd != NULL ? cwd : g_get_home_dir(), argv, NULL,
                             G_SPAWN_DEFAULT, NULL, NULL, NULL, -1, NULL, al_lanzar, NULL);

    GtkWidget* scr = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scr), GTK_WIDGET(t));
    gtk_widget_set_hexpand(scr, TRUE);
    gtk_widget_set_vexpand(scr, TRUE);
    self->activa = t;
    return scr;
}

static void renumerar(QuarkFermionPanel* self)
{
    int n = gtk_notebook_get_n_pages(self->nb);
    for (int i = 0; i < n; i++)
    {
        char* nombre = g_strdup_printf("Sesión %d", i + 1);
        gtk_notebook_set_tab_label_text(self->nb, gtk_notebook_get_nth_page(self->nb, i), nombre);
        g_free(nombre);
    }
}

static void nueva_pestana(QuarkFermionPanel* self)
{
    char* cwd = cwd_de(self->activa);
    GtkWidget* caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget* scr = nuevo_terminal(self, cwd);
    gtk_box_append(GTK_BOX(caja), scr);
    int i = gtk_notebook_append_page(self->nb, caja, NULL);
    renumerar(self);
    gtk_notebook_set_current_page(self->nb, i);
    gtk_widget_grab_focus(GTK_WIDGET(self->activa));
    g_free(cwd);
}

/* Pone nuevo donde estaba viejo (dentro de la caja de la pestaña o de un GtkPaned) */
static void sustituir(GtkWidget* padre, GtkWidget* viejo, GtkWidget* nuevo)
{
    if (GTK_IS_PANED(padre))
    {
        if (gtk_paned_get_start_child(GTK_PANED(padre)) == viejo)
        {
            gtk_paned_set_start_child(GTK_PANED(padre), nuevo);
        }
        else
        {
            gtk_paned_set_end_child(GTK_PANED(padre), nuevo);
        }
    }
    else
    {
        gtk_box_remove(GTK_BOX(padre), viejo);
        gtk_box_append(GTK_BOX(padre), nuevo);
    }
}

static void dividir(QuarkFermionPanel* self, GtkOrientation orientacion)
{
    if (self->activa == NULL)
    {
        return;
    }

    GtkWidget* scr = gtk_widget_get_parent(GTK_WIDGET(self->activa));
    GtkWidget* padre = gtk_widget_get_parent(scr);
    char* cwd = cwd_de(self->activa);
    GtkWidget* paned = gtk_paned_new(orientacion);
    gtk_widget_set_hexpand(paned, TRUE);
    gtk_widget_set_vexpand(paned, TRUE);

    g_object_ref(scr);
    sustituir(padre, scr, paned);
    gtk_paned_set_start_child(GTK_PANED(paned), scr);
    g_object_unref(scr);
    gtk_paned_set_end_child(GTK_PANED(paned), nuevo_terminal(self, cwd));
    gtk_widget_grab_focus(GTK_WIDGET(self->activa));
    g_free(cwd);
}

static void tomar_primero(VteTerminal* t, gpointer ud)
{
    VteTerminal** destino = ud;
    if (*destino == NULL)
    {
        *destino = t;
    }
}

static void enfocar_pagina_actual(QuarkFermionPanel* self, GtkWidget* pagina)
{
    VteTerminal* t = NULL;
    if (pagina != NULL)
    {
        recorrer(pagina, tomar_primero, &t);
    }

    self->activa = t;
    if (t != NULL)
    {
        gtk_widget_grab_focus(GTK_WIDGET(t));
    }
}

static void cerrar_terminal(QuarkFermionPanel* self, VteTerminal* t)
{
    GtkWidget* scr = gtk_widget_get_parent(GTK_WIDGET(t));
    GtkWidget* padre = gtk_widget_get_parent(scr);
    if (pid_de(t) > 0)
    {
        kill(pid_de(t), SIGHUP);
    }

    g_signal_handlers_disconnect_by_func(t, al_salir, self);
    self->activa = NULL;

    if (GTK_IS_PANED(padre))
    {
        GtkWidget* otro = gtk_paned_get_start_child(GTK_PANED(padre)) == scr
            ? gtk_paned_get_end_child(GTK_PANED(padre))
            : gtk_paned_get_start_child(GTK_PANED(padre));
        GtkWidget* abuelo = gtk_widget_get_parent(padre);
        g_object_ref(otro);
        gtk_paned_set_start_child(GTK_PANED(padre), NULL);
        gtk_paned_set_end_child(GTK_PANED(padre), NULL);
        sustituir(abuelo, padre, otro);
        g_object_unref(otro);
    }
    else
    {
        gtk_notebook_remove_page(self->nb, gtk_notebook_page_num(self->nb, padre));
        if (gtk_notebook_get_n_pages(self->nb) == 0)
        {
            nueva_pestana(self);
            g_signal_emit(self, signals[SIG_HIDE], 0);
            return;
        }

        renumerar(self);
    }

    int i = gtk_notebook_get_current_page(self->nb);
    enfocar_pagina_actual(self, gtk_notebook_get_nth_page(self->nb, i));
}

static void al_cambiar_pagina(GtkNotebook* nb, GtkWidget* pagina, guint n, gpointer ud)
{
    (void) nb;
    (void) n;
    QuarkFermionPanel* self = ud;
    if (!self->cerrando)
    {
        VteTerminal* t = NULL;
        recorrer(pagina, tomar_primero, &t);
        self->activa = t;
    }
}

/* ---------- Botones ---------- */

static void b_nueva(GtkButton* b, gpointer ud) { (void) b; nueva_pestana(ud); }
static void b_div_h(GtkButton* b, gpointer ud) { (void) b; dividir(ud, GTK_ORIENTATION_HORIZONTAL); }
static void b_div_v(GtkButton* b, gpointer ud) { (void) b; dividir(ud, GTK_ORIENTATION_VERTICAL); }

static void b_cerrar(GtkButton* b, gpointer ud)
{
    (void) b;
    QuarkFermionPanel* self = ud;
    if (self->activa != NULL)
    {
        cerrar_terminal(self, self->activa);
    }
}

static void b_dir(GtkButton* b, gpointer ud)
{
    (void) b;
    g_signal_emit(ud, signals[SIG_RUN_DIR], 0);
}

static void boton(GtkWidget* caja, const char* icono, const char* ayuda, GCallback cb, gpointer ud)
{
    GtkWidget* btn = gtk_button_new_from_icon_name(icono);
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_focus_on_click(btn, FALSE);
    gtk_widget_set_tooltip_text(btn, ayuda);
    gtk_widget_add_css_class(btn, "fermion-icon-btn");
    if (cb != NULL)
    {
        g_signal_connect(btn, "clicked", cb, ud);
    }
    else
    {
        gtk_actionable_set_action_name(GTK_ACTIONABLE(btn), "win.terminal");
    }

    gtk_box_append(GTK_BOX(caja), btn);
}

/* ---------- Ciclo de vida ---------- */

static void quark_fermion_panel_dispose(GObject* obj)
{
    quark_fermion_panel_shutdown(QUARK_FERMION_PANEL(obj));
    G_OBJECT_CLASS(quark_fermion_panel_parent_class)->dispose(obj);
}

static void quark_fermion_panel_class_init(QuarkFermionPanelClass* klass)
{
    G_OBJECT_CLASS(klass)->dispose = quark_fermion_panel_dispose;
    const char* nombres[] = {"request-hide", "request-editor-focus", "request-run-in-file-dir"};
    for (int i = 0; i < N_SIGNALS; i++)
    {
        signals[i] = g_signal_new(nombres[i], G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
                                  NULL, NULL, NULL, G_TYPE_NONE, 0);
    }
}

static void quark_fermion_panel_init(QuarkFermionPanel* self)
{
    self->cfg = quark_config_get_default();
    self->tm = quark_theme_manager_get_default();
    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_VERTICAL);
    gtk_widget_add_css_class(GTK_WIDGET(self), "fermion");

    self->nb = GTK_NOTEBOOK(gtk_notebook_new());
    gtk_widget_set_vexpand(GTK_WIDGET(self->nb), TRUE);
    gtk_notebook_set_scrollable(self->nb, TRUE);

    GtkWidget* titulo = gtk_label_new("FERMION");
    gtk_widget_add_css_class(titulo, "fermion-titulo");
    gtk_notebook_set_action_widget(self->nb, titulo, GTK_PACK_START);

    GtkWidget* barra = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    boton(barra, "list-add-symbolic", "Nueva pestaña", G_CALLBACK(b_nueva), self);
    boton(barra, "folder-symbolic", "Ir al directorio del archivo actual", G_CALLBACK(b_dir), self);
    boton(barra, "view-dual-symbolic", "Dividir horizontalmente", G_CALLBACK(b_div_h), self);
    boton(barra, "object-flip-vertical-symbolic", "Dividir verticalmente", G_CALLBACK(b_div_v), self);
    boton(barra, "list-remove-symbolic", "Cerrar sesión activa", G_CALLBACK(b_cerrar), self);
    boton(barra, "window-close-symbolic", "Ocultar terminal (Ctrl+J / F12)", NULL, NULL);
    gtk_notebook_set_action_widget(self->nb, barra, GTK_PACK_END);
    gtk_box_append(GTK_BOX(self), GTK_WIDGET(self->nb));

    g_signal_connect(self->nb, "switch-page", G_CALLBACK(al_cambiar_pagina), self);
    g_signal_connect_object(self->tm, "theme-changed", G_CALLBACK(aplicar_todos), self,
                            G_CONNECT_SWAPPED);
    g_signal_connect_object(self->cfg, "notify", G_CALLBACK(aplicar_todos), self,
                            G_CONNECT_SWAPPED);
    nueva_pestana(self);
}

/* ---------- API pública ---------- */

GtkWidget* quark_fermion_panel_new(void)
{
    return g_object_new(QUARK_TYPE_FERMION_PANEL, NULL);
}

/* TRUE si la shell está en el prompt (ningún programa en primer plano) */
static gboolean libre(VteTerminal* t)
{
    VtePty* pty = vte_terminal_get_pty(t);
    return pty != NULL && pid_de(t) > 0 && tcgetpgrp(vte_pty_get_fd(pty)) == pid_de(t);
}

static void escribir(VteTerminal* t, const char* s)
{
    vte_terminal_feed_child(t, s, -1);
}

void quark_fermion_panel_set_cwd(QuarkFermionPanel* self, GFile* dir)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self) && G_IS_FILE(dir));
    if (self->cerrando || self->activa == NULL || !libre(self->activa))
    {
        return;
    }

    char* ruta = g_file_get_path(dir);
    char* actual = cwd_de(self->activa);
    if (ruta != NULL && g_strcmp0(ruta, actual) != 0)
    {
        char* q = g_shell_quote(ruta);
        /* Ctrl+E Ctrl+U: descarta lo que hubiera escrito en el prompt */
        char* orden = g_strdup_printf("\005\025 cd %s\n", q);
        escribir(self->activa, orden);
        g_free(orden);
        g_free(q);
    }

    g_free(actual);
    g_free(ruta);
}

void quark_fermion_panel_run_in_dir(QuarkFermionPanel* self, GFile* dir, const char* command)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->cerrando || self->activa == NULL || !libre(self->activa))
    {
        return;
    }

    if (dir != NULL)
    {
        quark_fermion_panel_set_cwd(self, dir);
    }

    if (command != NULL && command[0] != '\0')
    {
        escribir(self->activa, command);
        escribir(self->activa, "\n");
    }
}

void quark_fermion_panel_focus_input(QuarkFermionPanel* self)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (!self->cerrando && self->activa != NULL)
    {
        gtk_widget_grab_focus(GTK_WIDGET(self->activa));
    }
}

gboolean quark_fermion_panel_has_focus(QuarkFermionPanel* self)
{
    g_return_val_if_fail(QUARK_IS_FERMION_PANEL(self), FALSE);
    GtkRoot* raiz = gtk_widget_get_root(GTK_WIDGET(self));
    GtkWidget* foco = raiz != NULL ? gtk_root_get_focus(raiz) : NULL;
    return foco != NULL && gtk_widget_is_ancestor(foco, GTK_WIDGET(self));
}

void quark_fermion_panel_clear_line(QuarkFermionPanel* self)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->activa != NULL && libre(self->activa))
    {
        escribir(self->activa, "\005\025");
    }
}

static void terminar(VteTerminal* t, gpointer ud)
{
    g_signal_handlers_disconnect_by_func(t, al_salir, ud);
    if (pid_de(t) > 0)
    {
        kill(pid_de(t), SIGHUP);
        g_object_set_data(G_OBJECT(t), "pid", NULL);
    }
}

void quark_fermion_panel_shutdown(QuarkFermionPanel* self)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->cerrando)
    {
        return;
    }

    self->cerrando = TRUE;
    self->activa = NULL;
    recorrer(GTK_WIDGET(self->nb), terminar, self);
}
