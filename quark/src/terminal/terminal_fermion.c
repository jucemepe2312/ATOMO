/*
 * terminal_fermion.c - Terminal integrada Fermion (Material 3).
 *
 * Características:
 *  - Múltiples pestañas/sesiones independientes
 *  - Splits horizontales y verticales mediante GtkPaned
 *  - Búsqueda incremental de historial (Ctrl+R) y navegación con borrador (Up/Down)
 *  - Copiar/pegar estándar (Ctrl+Shift+C/V, Ctrl+C contextual) y zoom (Ctrl++/Ctrl+-)
 *  - Escalonamiento limpio de señales (SIGINT -> SIGTERM -> SIGKILL) y recolección sin zombis
 *  - Tema y fuente sincronizados con la configuración de Quark
 */
#include "terminal_fermion.h"
#include "../config/config.h"
#include "../themes/theme_manager.h"

#include <errno.h>
#include <fcntl.h>
#include <glib-unix.h>
#include <signal.h>
#include <stdarg.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define FERMION_MAX_LINEAS  5000
#define FERMION_HIST_MAX    300
#define FERMION_LECTURA_MAX 65536

enum
{
    SIG_REQUEST_HIDE,
    SIG_REQUEST_EDITOR_FOCUS,
    SIG_REQUEST_RUN_IN_FILE_DIR,
    N_SIGNALS
};

static guint signals[N_SIGNALS] = {0};

typedef struct
{
    pid_t pid;
    int fd;
    guint fuente;
    guint child_watch;
    GString* pend;
    int cancelaciones;
} FermionTrabajo;

typedef struct
{
    pid_t pid;
    guint watch_id;
    guint kill_timer_id;
} FermionReaper;

typedef struct _FermionTab FermionTab;

typedef struct
{
    QuarkFermionPanel* panel;
    FermionTab* tab;

    GtkWidget* widget; /* GtkBox (.fermion-pane) */
    GtkRevealer* search_rev;
    GtkSearchEntry* search_entry;
    GtkLabel* search_match_lbl;

    GtkTextView* salida;
    GtkTextBuffer* buf;
    GtkLabel* prompt;
    GtkEntry* entrada;

    GCancellable* cancellable;

    char* cwd;
    char* cwd_previo;
    FermionTrabajo* trabajo;
    GPtrArray* hist;
    guint hist_pos;
    char* hist_draft;
    int search_cursor; /* índice en hist para Ctrl+R */
} FermionPane;

struct _FermionTab
{
    QuarkFermionPanel* panel;
    int id;
    GtkWidget* container; /* GtkBox dentro de GtkStack */
    GtkWidget* tab_chip; /* GtkBox con botón + cerrar */
    GtkWidget* tab_btn;
    GtkWidget* tab_lbl;
    GPtrArray* panes; /* FermionPane* */
    FermionPane* last_pane;
};

struct _QuarkFermionPanel
{
    GtkBox parent_instance;

    QuarkConfig* cfg;
    QuarkThemeManager* tm;

    GtkWidget* tabs_box;
    GtkLabel* lbl_cwd;
    GtkSpinner* spinner;
    GtkLabel* status_badge;
    GtkWidget* btn_stop;
    GtkWidget* btn_close_pane;
    GtkStack* stack;

    GPtrArray* tabs; /* FermionTab* */
    FermionTab* active_tab;
    FermionPane* active_pane;
    int next_tab_id;
    gboolean disposing;
};

G_DEFINE_FINAL_TYPE(
    QuarkFermionPanel,
    quark_fermion_panel,
    GTK_TYPE_BOX)

static FermionTab* fermion_create_tab(QuarkFermionPanel* self, const char* initial_cwd);

static void fermion_close_tab(QuarkFermionPanel* self, FermionTab* tab);

static void fermion_close_pane(QuarkFermionPanel* self, FermionPane* pane);

static void fermion_select_tab(QuarkFermionPanel* self, FermionTab* tab);

static void fermion_set_active_pane(QuarkFermionPanel* self, FermionPane* pane);

static void pane_clear(FermionPane* pane);

/* ---------- Utilidades de ruta ---------- */

static char* fermion_ruta_corta(const char* cwd, const char* home)
{
    size_t lh = strlen(home);
    if (lh > 0 && g_str_has_prefix(cwd, home) && (cwd[lh] == '\0' || cwd[lh] == '/'))
    {
        return g_strdup_printf("~%s", cwd + lh);
    }

    return g_strdup(cwd);
}

static char* fermion_nombre_prompt(const char* cwd, const char* home)
{
    if (strcmp(cwd, home) == 0)
    {
        return g_strdup("~");
    }

    if (strcmp(cwd, "/") == 0)
    {
        return g_strdup("/");
    }

    return g_path_get_basename(cwd);
}

static char* fermion_resolver_destino(
    const char* arg,
    const char* cwd,
    const char* home,
    const char* previo)
{
    char* a = g_strstrip(g_strdup(arg));
    char* crudo = NULL;

    if (a[0] == '\0')
    {
        crudo = g_strdup(home);
    }
    else
    {
        GError* err = NULL;
        crudo = g_shell_unquote(a, &err);
        g_clear_error(&err);
        if (crudo == NULL)
        {
            g_free(a);
            return NULL;
        }
    }

    char* destino;
    if (strcmp(crudo, "~") == 0)
    {
        destino = g_strdup(home);
    }
    else if (g_str_has_prefix(crudo, "~/"))
    {
        destino = g_build_filename(home, crudo + 2, NULL);
    }
    else if (strcmp(crudo, "-") == 0 && previo != NULL)
    {
        destino = g_strdup(previo);
    }
    else
    {
        destino = g_strdup(crudo);
    }

    char* absoluta = g_canonicalize_filename(destino, cwd);
    g_free(destino);
    g_free(crudo);
    g_free(a);
    return absoluta;
}

/* ---------- Colores sincronizados ---------- */

static void resolve_terminal_palette(
    QuarkFermionPanel* self,
    char out_cmd[16],
    char out_meta[16],
    char out_err[16])
{
    const char* ttheme = quark_config_get_terminal_theme(self->cfg);
    if (g_strcmp0(ttheme, "material-light") == 0)
    {
        g_strlcpy(out_cmd, "#4F5B92", 16);
        g_strlcpy(out_meta, "#5B5D6B", 16);
        g_strlcpy(out_err, "#BA1A1A", 16);
        return;
    }

    if (g_strcmp0(ttheme, "material-dark") == 0)
    {
        g_strlcpy(out_cmd, "#B8C4FF", 16);
        g_strlcpy(out_meta, "#9E9FA8", 16);
        g_strlcpy(out_err, "#FFB4AB", 16);
        return;
    }

    if (g_strcmp0(ttheme, "expressive-violet") == 0)
    {
        g_strlcpy(out_cmd, "#D0BCFF", 16);
        g_strlcpy(out_meta, "#A49EB0", 16);
        g_strlcpy(out_err, "#F2B8B5", 16);
        return;
    }

    if (g_strcmp0(ttheme, "expressive-mint") == 0)
    {
        g_strlcpy(out_cmd, "#006C51", 16);
        g_strlcpy(out_meta, "#53625A", 16);
        g_strlcpy(out_err, "#BA1A1A", 16);
        return;
    }

    const QuarkM3Palette* pal = quark_theme_manager_get_effective_palette(self->tm);
    g_strlcpy(out_cmd, pal->primary, 16);
    g_strlcpy(out_meta, pal->on_surface_variant, 16);
    g_strlcpy(out_err, pal->error, 16);
}

static void pane_apply_colors(FermionPane* pane)
{
    if (pane == NULL || pane->buf == NULL || pane->panel->disposing)
    {
        return;
    }

    char cmd[16], meta[16], err[16];
    resolve_terminal_palette(pane->panel, cmd, meta, err);

    GtkTextTagTable* tabla = gtk_text_buffer_get_tag_table(pane->buf);
    GtkTextTag* t_cmd = gtk_text_tag_table_lookup(tabla, "cmd");
    GtkTextTag* t_meta = gtk_text_tag_table_lookup(tabla, "meta");
    GtkTextTag* t_err = gtk_text_tag_table_lookup(tabla, "stderr");

    if (t_cmd != NULL)
    {
        g_object_set(t_cmd, "foreground", cmd, NULL);
    }

    if (t_meta != NULL)
    {
        g_object_set(t_meta, "foreground", meta, NULL);
    }

    if (t_err != NULL)
    {
        g_object_set(t_err, "foreground", err, NULL);
    }
}

static void panel_apply_colors_all(QuarkFermionPanel* self)
{
    if (self->disposing || self->tabs == NULL)
    {
        return;
    }

    for (guint i = 0; i < self->tabs->len; i++)
    {
        FermionTab* tab = g_ptr_array_index(self->tabs, i);
        for (guint j = 0; j < tab->panes->len; j++)
        {
            FermionPane* pane = g_ptr_array_index(tab->panes, j);
            pane_apply_colors(pane);
        }
    }
}

/* ---------- UI del panel / cabecera ---------- */

static void refresh_header_state(QuarkFermionPanel* self)
{
    if (self->disposing)
    {
        return;
    }

    FermionPane* p = self->active_pane;
    if (p == NULL)
    {
        return;
    }

    const char* home = g_get_home_dir();
    char* short_cwd = fermion_ruta_corta(p->cwd, home);
    gtk_label_set_text(self->lbl_cwd, short_cwd);
    gtk_widget_set_tooltip_text(GTK_WIDGET(self->lbl_cwd), p->cwd);
    g_free(short_cwd);

    gboolean running = (p->trabajo != NULL);
    if (running)
    {
        gtk_spinner_start(self->spinner);
        gtk_widget_set_visible(GTK_WIDGET(self->spinner), TRUE);
        gtk_label_set_text(self->status_badge, "Ejecutando");
        gtk_widget_remove_css_class(GTK_WIDGET(self->status_badge), "idle");
    }
    else
    {
        gtk_spinner_stop(self->spinner);
        gtk_widget_set_visible(GTK_WIDGET(self->spinner), FALSE);
        gtk_label_set_text(self->status_badge, "Listo");
        gtk_widget_add_css_class(GTK_WIDGET(self->status_badge), "idle");
    }

    gtk_widget_set_visible(self->btn_stop, running);

    gboolean can_close_pane = (self->active_tab != NULL && self->active_tab->panes->len > 1);
    gtk_widget_set_visible(self->btn_close_pane, can_close_pane);
}

static void pane_refresh_prompt(FermionPane* pane)
{
    if (pane == NULL || pane->panel->disposing)
    {
        return;
    }

    const char* home = g_get_home_dir();
    char* nombre = fermion_nombre_prompt(pane->cwd, home);
    char* prompt = g_strdup_printf("%s $", nombre);
    gtk_label_set_text(pane->prompt, prompt);
    g_free(prompt);
    g_free(nombre);

    if (pane->tab != NULL && pane->tab->tab_lbl != NULL && pane == pane->tab->last_pane)
    {
        char* base = fermion_nombre_prompt(pane->cwd, home);
        char* ttitle = g_strdup_printf("T%d · %s", pane->tab->id, base);
        gtk_label_set_text(GTK_LABEL(pane->tab->tab_lbl), ttitle);
        g_free(ttitle);
        g_free(base);
    }

    if (pane->panel->active_pane == pane)
    {
        refresh_header_state(pane->panel);
    }
}

/* ---------- Salida y UTF-8 ---------- */

static void pane_write(FermionPane* pane, const char* texto, gssize len, const char* tag)
{
    if (pane == NULL || pane->panel->disposing || pane->buf == NULL)
    {
        return;
    }

    GtkTextIter fin;
    gtk_text_buffer_get_end_iter(pane->buf, &fin);

    if (tag != NULL)
    {
        gtk_text_buffer_insert_with_tags_by_name(pane->buf, &fin, texto, len, tag, NULL);
    }
    else
    {
        gtk_text_buffer_insert(pane->buf, &fin, texto, len);
    }

    int lineas = gtk_text_buffer_get_line_count(pane->buf);
    if (lineas > FERMION_MAX_LINEAS)
    {
        GtkTextIter ini, corte;
        gtk_text_buffer_get_start_iter(pane->buf, &ini);
        gtk_text_buffer_get_iter_at_line(pane->buf, &corte, lineas - FERMION_MAX_LINEAS);
        gtk_text_buffer_delete(pane->buf, &ini, &corte);
    }

    GtkTextMark* mark = gtk_text_buffer_get_mark(pane->buf, "fin");
    if (mark != NULL)
    {
        gtk_text_view_scroll_mark_onscreen(pane->salida, mark);
    }
}

static void pane_vmensaje(
    FermionPane* pane,
    const char* tag,
    const char* fmt,
    va_list ap) G_GNUC_PRINTF(3, 0);

static void pane_vmensaje(FermionPane* pane, const char* tag, const char* fmt, va_list ap)
{
    char* txt = g_strdup_vprintf(fmt, ap);
    pane_write(pane, txt, -1, tag);
    g_free(txt);
}

static void pane_mensaje(FermionPane* pane, const char* fmt,...) G_GNUC_PRINTF(2, 3);

static void pane_mensaje(FermionPane* pane, const char* fmt,...)
{
    va_list ap;
    va_start(ap, fmt);
    pane_vmensaje(pane, "meta", fmt, ap);
    va_end(ap);
}

static void pane_error(FermionPane* pane, const char* fmt,...) G_GNUC_PRINTF(2, 3);

static void pane_error(FermionPane* pane, const char* fmt,...)
{
    va_list ap;
    va_start(ap, fmt);
    pane_vmensaje(pane, "stderr", fmt, ap);
    va_end(ap);
}

static void pane_flush(FermionPane* pane, FermionTrabajo* t, gboolean forzar)
{
    GString* p = t->pend;
    GString* limpio = g_string_sized_new(p->len);
    gsize i = 0;

    while (i < p->len)
    {
        const char* ini = p->str + i;
        guchar c = (guchar) * ini;

        if (c == '\0')
        {
            i++;
            continue;
        }

        if (c < 0x80)
        {
            g_string_append_c(limpio, (char) c);
            i++;
            continue;
        }

        gunichar u = g_utf8_get_char_validated(ini, p->len - i);
        if (u ==(gunichar) - 2)
        {
            if (!forzar)
            {
                break;
            }

            g_string_append(limpio, "\xEF\xBF\xBD");
            i = p->len;
        }
        else if (u ==(gunichar) - 1)
        {
            g_string_append(limpio, "\xEF\xBF\xBD");
            i++;
        }
        else
        {
            gsize l = (gsize)(g_utf8_next_char(ini) - ini);
            g_string_append_len(limpio, ini, (gssize) l);
            i += l;
        }
    }

    g_string_erase(p, 0, (gssize) i);
    if (limpio->len > 0)
    {
        pane_write(pane, limpio->str, (gssize) limpio->len, NULL);
    }

    g_string_free(limpio, TRUE);
}

/* ---------- Manejo seguro de procesos y recolección ---------- */

static void kill_process_group(pid_t pid, int sig)
{
    if (pid <= 0)
    {
        return;
    }

    if (kill(-pid, sig) != 0 && errno == ESRCH)
    {
        kill(pid, sig);
    }
}

static gboolean reaper_kill_timeout(gpointer data)
{
    FermionReaper* r = data;
    r->kill_timer_id = 0;
    kill_process_group(r->pid, SIGKILL);
    return G_SOURCE_REMOVE;
}

static void reaper_child_done(GPid pid, gint status, gpointer data)
{
    (void) pid;
    (void) status;
    FermionReaper* r = data;
    r->watch_id = 0;
    if (r->kill_timer_id != 0)
    {
        g_source_remove(r->kill_timer_id);
        r->kill_timer_id = 0;
    }

    g_free(r);
}

static void trabajo_terminar_y_liberar(FermionTrabajo* t, gboolean async_reap)
{
    if (t == NULL)
    {
        return;
    }

    if (t->fuente != 0)
    {
        g_source_remove(t->fuente);
        t->fuente = 0;
    }

    if (t->child_watch != 0)
    {
        g_source_remove(t->child_watch);
        t->child_watch = 0;
    }

    if (t->fd >= 0)
    {
        close(t->fd);
        t->fd = -1;
    }

    if (t->pid > 0)
    {
        kill_process_group(t->pid, SIGTERM);
        if (async_reap)
        {
            if (waitpid(t->pid, NULL, WNOHANG) == 0)
            {
                FermionReaper* r = g_new0(FermionReaper, 1);
                r->pid = t->pid;
                r->watch_id = g_child_watch_add(t->pid, reaper_child_done, r);
                r->kill_timer_id = g_timeout_add(400, reaper_kill_timeout, r);
            }
        }
        else
        {
            if (waitpid(t->pid, NULL, WNOHANG) == 0)
            {
                g_usleep(30000);
                if (waitpid(t->pid, NULL, WNOHANG) == 0)
                {
                    kill_process_group(t->pid, SIGKILL);
                    waitpid(t->pid, NULL, WNOHANG);
                }
            }
        }

        t->pid = 0;
    }

    if (t->pend != NULL)
    {
        g_string_free(t->pend, TRUE);
        t->pend = NULL;
    }

    g_free(t);
}

static void pane_interrupt_job(FermionPane* pane)
{
    if (pane == NULL || pane->trabajo == NULL)
    {
        return;
    }

    int sig;
    const char* aviso;
    if (pane->trabajo->cancelaciones == 0)
    {
        sig = SIGINT;
        aviso = "^C (SIGINT)\n";
    }
    else if (pane->trabajo->cancelaciones == 1)
    {
        sig = SIGTERM;
        aviso = "[SIGTERM enviado]\n";
    }
    else
    {
        sig = SIGKILL;
        aviso = "[SIGKILL enviado]\n";
    }

    pane->trabajo->cancelaciones++;
    kill_process_group(pane->trabajo->pid, sig);
    pane_mensaje(pane, "%s", aviso);
}

/* ---------- Ejecución asíncrona ---------- */

static gboolean pane_read_cb(gint fd, GIOCondition cond, gpointer data)
{
    (void) cond;
    FermionPane* pane = data;
    FermionTrabajo* t = pane->trabajo;
    if (t == NULL)
    {
        return G_SOURCE_REMOVE;
    }

    char buf[4096];
    ssize_t n = 0;
    gsize total = 0;

    while (total < FERMION_LECTURA_MAX && (n = read(fd, buf, sizeof(buf))) > 0)
    {
        g_string_append_len(t->pend, buf, n);
        total +=(gsize) n;
    }

    if (n == 0 ||(n < 0 && errno != EAGAIN && errno != EINTR))
    {
        pane_flush(pane, t, TRUE);
        t->fuente = 0;
        return G_SOURCE_REMOVE;
    }

    pane_flush(pane, t, FALSE);
    return G_SOURCE_CONTINUE;
}

static void pane_child_finished(GPid pid, gint status, gpointer data)
{
    (void) pid;
    FermionPane* pane = data;
    FermionTrabajo* t = pane->trabajo;
    if (t == NULL)
    {
        return;
    }

    t->child_watch = 0; /* GLib remueve automáticamente el child watch al invocarse */
    t->pid = 0;

    if (t->fuente != 0)
    {
        char buf[4096];
        ssize_t n;
        while ((n = read(t->fd, buf, sizeof(buf))) > 0)
        {
            g_string_append_len(t->pend, buf, n);
        }

        g_source_remove(t->fuente);
        t->fuente = 0;
    }

    pane_flush(pane, t, TRUE);
    if (t->fd >= 0)
    {
        close(t->fd);
        t->fd = -1;
    }

    if (!pane->panel->disposing)
    {
        if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
        {
            pane_mensaje(pane, "[terminó con código %d]\n", WEXITSTATUS(status));
        }
        else if (WIFSIGNALED(status))
        {
            pane_mensaje(pane, "[terminado por la señal %d (%s)]\n",
                         WTERMSIG(status), g_strsignal(WTERMSIG(status)));
        }
    }

    g_string_free(t->pend, TRUE);
    g_free(t);
    pane->trabajo = NULL;

    if (!pane->panel->disposing && pane->panel->active_pane == pane)
    {
        refresh_header_state(pane->panel);
    }
}

static void pane_spawn_command(FermionPane* pane, const char* linea)
{
    int fds[2];
    GError* err = NULL;

    if (!g_unix_open_pipe(fds, FD_CLOEXEC, &err))
    {
        pane_error(pane, "pipe: %s\n", err->message);
        g_clear_error(&err);
        return;
    }

    const char* shell = quark_config_get_terminal_shell(pane->panel->cfg);
    if (shell == NULL || shell[0] == '\0' ||!g_file_test(shell, G_FILE_TEST_IS_EXECUTABLE))
    {
        shell = "/bin/sh";
    }

    char* shell_copy = g_strdup(shell);
    const char* cwd = pane->cwd;

    pid_t pid = fork();
    if (pid < 0)
    {
        pane_error(pane, "fork: %s\n", g_strerror(errno));
        close(fds[0]);
        close(fds[1]);
        g_free(shell_copy);
        return;
    }

    if (pid == 0)
    {
        setpgid(0, 0);

        int nul = open("/dev/null", O_RDONLY | O_CLOEXEC);
        if (nul >= 0)
        {
            dup2(nul, STDIN_FILENO);
            if (nul != STDIN_FILENO)
            {
                close(nul);
            }
        }

        dup2(fds[1], STDOUT_FILENO);
        dup2(fds[1], STDERR_FILENO);
        if (fds[0] > STDERR_FILENO)
        {
            close(fds[0]);
        }

        if (fds[1] > STDERR_FILENO)
        {
            close(fds[1]);
        }

        if (chdir(cwd) != 0)
        {
            const char msg[] = "fermion: no se pudo entrar en el directorio de trabajo\n";
            ssize_t r = write(STDERR_FILENO, msg, sizeof(msg) - 1);
            (void) r;
            _exit(126);
        }

        execl(shell_copy, shell_copy, "-c", linea, (char*) NULL);

        const char msg[] = "fermion: no se pudo ejecutar la shell\n";
        ssize_t r = write(STDERR_FILENO, msg, sizeof(msg) - 1);
        (void) r;
        _exit(127);
    }

    g_free(shell_copy);
    close(fds[1]);
    if (setpgid(pid, pid) != 0)
    {
        /* El hijo pudo ya llamar a setpgid o exec; ignorar EACCES/ESRCH */
    }

    int flags = fcntl(fds[0], F_GETFL);
    if (flags >= 0)
    {
        fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);
    }

    FermionTrabajo* t = g_new0(FermionTrabajo, 1);
    t->pid = pid;
    t->fd = fds[0];
    t->pend = g_string_new(NULL);
    t->fuente = g_unix_fd_add(fds[0], G_IO_IN | G_IO_HUP | G_IO_ERR, pane_read_cb, pane);
    t->child_watch = g_child_watch_add(pid, pane_child_finished, pane);
    pane->trabajo = t;

    if (pane->panel->active_pane == pane)
    {
        refresh_header_state(pane->panel);
    }
}

/* ---------- Órdenes internas e historial ---------- */

static const char* fermion_arg_cd(const char* linea)
{
    if (strcmp(linea, "cd") == 0)
    {
        return "";
    }

    if (g_str_has_prefix(linea, "cd") && g_ascii_isspace(linea[2]))
    {
        const char* a = linea + 2;
        while (g_ascii_isspace(*a))
        {
            a++;
        }

        return a;
    }

    return NULL;
}

static void pane_cd(FermionPane* pane, const char* arg)
{
    char* destino = fermion_resolver_destino(arg, pane->cwd, g_get_home_dir(), pane->cwd_previo);
    if (destino == NULL)
    {
        pane_error(pane, "cd: comillas sin cerrar\n");
        return;
    }

    if (g_file_test(destino, G_FILE_TEST_IS_DIR))
    {
        g_free(pane->cwd_previo);
        pane->cwd_previo = pane->cwd;
        pane->cwd = destino;
        pane_refresh_prompt(pane);
    }
    else
    {
        pane_error(pane, "cd: %s: no existe o no es un directorio\n", arg);
        g_free(destino);
    }
}

static void pane_clear(FermionPane* pane)
{
    if (pane == NULL || pane->buf == NULL)
    {
        return;
    }

    gtk_text_buffer_set_text(pane->buf, "", 0);
}

static void pane_history_add(FermionPane* pane, const char* linea)
{
    if (pane->hist->len == 0
        || g_strcmp0(g_ptr_array_index(pane->hist, pane->hist->len - 1), linea) != 0)
    {
        g_ptr_array_add(pane->hist, g_strdup(linea));
        if (pane->hist->len > FERMION_HIST_MAX)
        {
            g_ptr_array_remove_index(pane->hist, 0);
        }
    }

    pane->hist_pos = pane->hist->len;
    g_clear_pointer(&pane->hist_draft, g_free);
}

static void pane_execute(FermionPane* pane, const char* orden)
{
    char* linea = g_strstrip(g_strdup(orden));
    if (linea[0] == '\0')
    {
        g_free(linea);
        return;
    }

    if (pane->trabajo != NULL)
    {
        pane_error(pane, "Ya hay un comando en ejecución (Ctrl+C para cancelarlo)\n");
        g_free(linea);
        return;
    }

    pane_history_add(pane, linea);

    char* eco = g_strdup_printf("$ %s\n", linea);
    pane_write(pane, eco, -1, "cmd");
    g_free(eco);

    const char* arg_cd = fermion_arg_cd(linea);
    if (strcmp(linea, "exit") == 0)
    {
        if (pane->tab->panes->len > 1)
        {
            fermion_close_pane(pane->panel, pane);
        }
        else if (pane->panel->tabs->len > 1)
        {
            fermion_close_tab(pane->panel, pane->tab);
        }
        else
        {
            g_signal_emit(pane->panel, signals[SIG_REQUEST_HIDE], 0);
        }
    }
    else if (strcmp(linea, "clear") == 0)
    {
        pane_clear(pane);
    }
    else if (arg_cd != NULL)
    {
        pane_cd(pane, arg_cd);
    }
    else
    {
        pane_spawn_command(pane, linea);
    }

    g_free(linea);
}

/* ---------- Búsqueda de historial (Ctrl+R) ---------- */

static void pane_search_update(FermionPane* pane, gboolean step_back)
{
    if (pane->panel->disposing)
    {
        return;
    }

    const char* query = gtk_editable_get_text(GTK_EDITABLE(pane->search_entry));
    if (query == NULL || query[0] == '\0' || pane->hist->len == 0)
    {
        gtk_label_set_text(pane->search_match_lbl, "Escribe para buscar en el historial");
        return;
    }

    char* q_low = g_utf8_strdown(query, -1);
    int start = step_back ? pane->search_cursor - 1 : (int) pane->hist->len - 1;
    if (start < 0 || start >=(int) pane->hist->len)
    {
        start = (int) pane->hist->len - 1;
    }

    int found = -1;
    for (int i = start; i >= 0; i--)
    {
        const char* item = g_ptr_array_index(pane->hist, (guint) i);
        char* i_low = g_utf8_strdown(item, -1);
        gboolean match = strstr(i_low, q_low) != NULL;
        g_free(i_low);
        if (match)
        {
            found = i;
            break;
        }
    }

    g_free(q_low);

    if (found >= 0)
    {
        pane->search_cursor = found;
        const char* match_txt = g_ptr_array_index(pane->hist, (guint) found);
        gtk_editable_set_text(GTK_EDITABLE(pane->entrada), match_txt);
        gtk_editable_set_position(GTK_EDITABLE(pane->entrada), -1);

        char* badge = g_strdup_printf("#%d: %s", found + 1, match_txt);
        gtk_label_set_text(pane->search_match_lbl, badge);
        g_free(badge);
    }
    else
    {
        gtk_label_set_text(pane->search_match_lbl, "Sin coincidencias");
    }
}

static void pane_toggle_search(FermionPane* pane, gboolean show)
{
    if (pane == NULL || pane->panel->disposing)
    {
        return;
    }

    gtk_revealer_set_reveal_child(pane->search_rev, show);
    if (show)
    {
        pane->search_cursor = (int) pane->hist->len;
        gtk_editable_set_text(GTK_EDITABLE(pane->search_entry), "");
        gtk_label_set_text(pane->search_match_lbl, "Ctrl+R siguiente · Enter ejecuta · Esc cierra");
        gtk_widget_grab_focus(GTK_WIDGET(pane->search_entry));
    }
    else
    {
        gtk_widget_grab_focus(GTK_WIDGET(pane->entrada));
    }
}

static void on_search_changed(GtkSearchEntry* entry, gpointer user_data)
{
    (void) entry;
    pane_search_update((FermionPane*) user_data, FALSE);
}

static void on_search_activate(GtkSearchEntry* entry, gpointer user_data)
{
    (void) entry;
    FermionPane* pane = user_data;
    const char* cmd = gtk_editable_get_text(GTK_EDITABLE(pane->entrada));
    char* copy = g_strdup(cmd);
    pane_toggle_search(pane, FALSE);
    if (copy != NULL && copy[0] != '\0')
    {
        gtk_editable_set_text(GTK_EDITABLE(pane->entrada), "");
        pane_execute(pane, copy);
    }

    g_free(copy);
}

static void on_search_close_clicked(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    pane_toggle_search((FermionPane*) user_data, FALSE);
}

static gboolean on_search_key(
    GtkEventControllerKey* ctl,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) ctl;
    (void) keycode;
    FermionPane* pane = user_data;
    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods& GDK_CONTROL_MASK) != 0;

    if (keyval == GDK_KEY_Escape)
    {
        pane_toggle_search(pane, FALSE);
        return TRUE;
    }

    if (ctrl && (keyval == GDK_KEY_r || keyval == GDK_KEY_R))
    {
        pane_search_update(pane, TRUE);
        return TRUE;
    }

    return FALSE;
}

/* ---------- Copiar / Pegar y eventos de teclado ---------- */

static void adjust_terminal_font_size(QuarkFermionPanel* self, int delta)
{
    PangoFontDescription* desc = pango_font_description_from_string(
        quark_config_get_terminal_font(self->cfg));
    int sz = pango_font_description_get_size(desc) / PANGO_SCALE;
    if (sz <= 0)
    {
        sz = 10;
    }

    sz = (delta == 0) ? 10 : CLAMP(sz + delta, 7, 28);
    pango_font_description_set_size(desc, sz* PANGO_SCALE);
    char* str = pango_font_description_to_string(desc);
    quark_config_set_terminal_font(self->cfg, str);
    g_free(str);
    pango_font_description_free(desc);
}

static void pane_copy_selection(FermionPane* pane)
{
    GtkTextIter start, end;
    if (gtk_text_buffer_get_selection_bounds(pane->buf, &start, &end))
    {
        char* text = gtk_text_buffer_get_text(pane->buf, &start, &end, FALSE);
        GdkClipboard* cb = gtk_widget_get_clipboard(GTK_WIDGET(pane->salida));
        gdk_clipboard_set_text(cb, text);
        g_free(text);
        return;
    }

    int s = 0, e = 0;
    if (gtk_editable_get_selection_bounds(GTK_EDITABLE(pane->entrada), &s, &e))
    {
        char* text = gtk_editable_get_chars(GTK_EDITABLE(pane->entrada), s, e);
        if (text != NULL)
        {
            GdkClipboard* cb = gtk_widget_get_clipboard(GTK_WIDGET(pane->entrada));
            gdk_clipboard_set_text(cb, text);
            g_free(text);
        }
    }
}

static void paste_cb(GObject* src, GAsyncResult* res, gpointer user_data)
{
    GError* err = NULL;
    char* text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(src), res, &err);
    if (g_error_matches(err, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
        g_clear_error(&err);
        g_free(text);
        return;
    }

    g_clear_error(&err);

    FermionPane* pane = user_data;
    if (text != NULL && pane != NULL && !pane->panel->disposing)
    {
        g_strdelimit(text, "\r\n", ' ');
        int pos = gtk_editable_get_position(GTK_EDITABLE(pane->entrada));
        gtk_editable_insert_text(GTK_EDITABLE(pane->entrada), text, -1, &pos);
        gtk_editable_set_position(GTK_EDITABLE(pane->entrada), pos);
    }

    g_free(text);
}

static void pane_paste_clipboard(FermionPane* pane)
{
    if (pane == NULL || pane->panel->disposing)
    {
        return;
    }

    GdkClipboard* cb = gtk_widget_get_clipboard(GTK_WIDGET(pane->entrada));
    gdk_clipboard_read_text_async(cb, pane->cancellable, paste_cb, pane);
}

static void on_entry_activate(GtkEntry* e, gpointer user_data)
{
    FermionPane* pane = user_data;
    char* texto = g_strdup(gtk_editable_get_text(GTK_EDITABLE(e)));
    gtk_editable_set_text(GTK_EDITABLE(e), "");
    pane_execute(pane, texto);
    g_free(texto);
}

static void pane_history_navigate(FermionPane* pane, gboolean up)
{
    GtkEditable* ed = GTK_EDITABLE(pane->entrada);
    if (pane->hist->len == 0)
    {
        return;
    }

    if (up)
    {
        if (pane->hist_pos == pane->hist->len)
        {
            g_free(pane->hist_draft);
            pane->hist_draft = g_strdup(gtk_editable_get_text(ed));
        }

        if (pane->hist_pos > 0)
        {
            pane->hist_pos--;
        }
    }
    else
    {
        if (pane->hist_pos < pane->hist->len)
        {
            pane->hist_pos++;
        }
    }

    const char* t = pane->hist_pos < pane->hist->len
    ? g_ptr_array_index(pane->hist, pane->hist_pos)
    : (pane->hist_draft != NULL ? pane->hist_draft : "");
    gtk_editable_set_text(ed, t);
    gtk_editable_set_position(ed, -1);
}

static gboolean handle_common_shortcuts(
    FermionPane* pane,
    guint keyval,
    GdkModifierType state,
    gboolean from_output)
{
    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods& GDK_CONTROL_MASK) != 0;
    gboolean shift = (mods& GDK_SHIFT_MASK) != 0;

    if (ctrl && shift && (keyval == GDK_KEY_C || keyval == GDK_KEY_c))
    {
        pane_copy_selection(pane);
        return TRUE;
    }

    if (ctrl && shift && (keyval == GDK_KEY_V || keyval == GDK_KEY_v))
    {
        if (from_output)
        {
            gtk_widget_grab_focus(GTK_WIDGET(pane->entrada));
        }

        pane_paste_clipboard(pane);
        return TRUE;
    }

    if (ctrl && !shift && (keyval == GDK_KEY_r || keyval == GDK_KEY_R))
    {
        pane_toggle_search(pane, !gtk_revealer_get_reveal_child(pane->search_rev));
        return TRUE;
    }

    if (ctrl && !shift && (keyval == GDK_KEY_l || keyval == GDK_KEY_L))
    {
        pane_clear(pane);
        return TRUE;
    }

    if (ctrl && (keyval == GDK_KEY_plus || keyval == GDK_KEY_equal || keyval == GDK_KEY_KP_Add))
    {
        adjust_terminal_font_size(pane->panel, 1);
        return TRUE;
    }

    if (ctrl && (keyval == GDK_KEY_minus || keyval == GDK_KEY_KP_Subtract))
    {
        adjust_terminal_font_size(pane->panel, -1);
        return TRUE;
    }

    if (ctrl && (keyval == GDK_KEY_0 || keyval == GDK_KEY_KP_0))
    {
        adjust_terminal_font_size(pane->panel, 0);
        return TRUE;
    }

    return FALSE;
}

static gboolean on_entry_key(
    GtkEventControllerKey* c,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) c;
    (void) keycode;
    FermionPane* pane = user_data;
    GtkEditable* ed = GTK_EDITABLE(pane->entrada);
    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods& GDK_CONTROL_MASK) != 0;
    gboolean shift = (mods& GDK_SHIFT_MASK) != 0;

    if (handle_common_shortcuts(pane, keyval, state, FALSE))
    {
        return TRUE;
    }

    if ((keyval == GDK_KEY_Up || keyval == GDK_KEY_Down) && mods == 0)
    {
        pane_history_navigate(pane, keyval == GDK_KEY_Up);
        return TRUE;
    }

    if (ctrl && !shift && (keyval == GDK_KEY_c || keyval == GDK_KEY_C)
        && pane->trabajo != NULL
        && !gtk_editable_get_selection_bounds(ed, NULL, NULL))
    {
        pane_interrupt_job(pane);
        return TRUE;
    }

    if (keyval == GDK_KEY_Escape)
    {
        if (gtk_revealer_get_reveal_child(pane->search_rev))
        {
            pane_toggle_search(pane, FALSE);
        }
        else
        {
            g_signal_emit(pane->panel, signals[SIG_REQUEST_EDITOR_FOCUS], 0);
        }

        return TRUE;
    }

    return FALSE;
}

static gboolean on_output_key(
    GtkEventControllerKey* c,
    guint keyval,
    guint keycode,
    GdkModifierType state,
    gpointer user_data)
{
    (void) c;
    (void) keycode;
    FermionPane* pane = user_data;
    GdkModifierType mods = state & gtk_accelerator_get_default_mod_mask();
    gboolean ctrl = (mods& GDK_CONTROL_MASK) != 0;
    gboolean shift = (mods& GDK_SHIFT_MASK) != 0;

    if (handle_common_shortcuts(pane, keyval, state, TRUE))
    {
        return TRUE;
    }

    if (ctrl && !shift && (keyval == GDK_KEY_c || keyval == GDK_KEY_C)
        && pane->trabajo != NULL
        && !gtk_text_buffer_get_has_selection(pane->buf))
    {
        pane_interrupt_job(pane);
        return TRUE;
    }

    if (keyval == GDK_KEY_Escape)
    {
        gtk_widget_grab_focus(GTK_WIDGET(pane->entrada));
        return TRUE;
    }

    return FALSE;
}

static void on_pane_focus_enter(GtkEventControllerFocus* ctl, gpointer user_data)
{
    (void) ctl;
    FermionPane* pane = user_data;
    if (pane->panel->disposing)
    {
        return;
    }

    fermion_set_active_pane(pane->panel, pane);
}

/* ---------- Creación y destrucción de panes / tabs ---------- */

static FermionPane* fermion_pane_new(QuarkFermionPanel* panel, FermionTab* tab, const char* cwd)
{
    FermionPane* pane = g_new0(FermionPane, 1);
    pane->panel = panel;
    pane->tab = tab;
    pane->cwd = g_strdup(cwd != NULL ? cwd : g_get_home_dir());
    pane->hist = g_ptr_array_new_with_free_func(g_free);
    pane->cancellable = g_cancellable_new();

    pane->widget = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(pane->widget, TRUE);
    gtk_widget_set_vexpand(pane->widget, TRUE);
    gtk_widget_add_css_class(pane->widget, "fermion-pane");

    /* Barra de búsqueda Ctrl+R en GtkRevealer */
    pane->search_rev = GTK_REVEALER(gtk_revealer_new());
    gtk_revealer_set_transition_type(pane->search_rev, GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    gtk_revealer_set_transition_duration(pane->search_rev, 160);

    GtkWidget* sbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(sbox, "fermion-search-bar");
    GtkWidget* slbl = gtk_label_new("Ctrl+R");
    gtk_widget_add_css_class(slbl, "m3-label-small");
    pane->search_entry = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(pane->search_entry), TRUE);
    pane->search_match_lbl = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_ellipsize(pane->search_match_lbl, PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(GTK_WIDGET(pane->search_match_lbl), "m3-body-small");

    GtkWidget* sclose = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_button_set_has_frame(GTK_BUTTON(sclose), FALSE);
    gtk_widget_set_focus_on_click(sclose, FALSE);
    gtk_widget_set_tooltip_text(sclose, "Cerrar búsqueda (Esc)");
    g_signal_connect(sclose, "clicked", G_CALLBACK(on_search_close_clicked), pane);

    gtk_box_append(GTK_BOX(sbox), slbl);
    gtk_box_append(GTK_BOX(sbox), GTK_WIDGET(pane->search_entry));
    gtk_box_append(GTK_BOX(sbox), GTK_WIDGET(pane->search_match_lbl));
    gtk_box_append(GTK_BOX(sbox), sclose);
    gtk_revealer_set_child(pane->search_rev, sbox);
    gtk_box_append(GTK_BOX(pane->widget), GTK_WIDGET(pane->search_rev));

    g_signal_connect(pane->search_entry, "search-changed", G_CALLBACK(on_search_changed), pane);
    g_signal_connect(pane->search_entry, "activate", G_CALLBACK(on_search_activate), pane);
    GtkEventController* skey = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(skey, GTK_PHASE_CAPTURE);
    g_signal_connect(skey, "key-pressed", G_CALLBACK(on_search_key), pane);
    gtk_widget_add_controller(GTK_WIDGET(pane->search_entry), skey);

    /* Salida */
    GtkWidget* scr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scr, TRUE);
    gtk_widget_set_hexpand(scr, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scr), 80);

    pane->salida = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_editable(pane->salida, FALSE);
    gtk_text_view_set_cursor_visible(pane->salida, FALSE);
    gtk_text_view_set_monospace(pane->salida, TRUE);
    gtk_text_view_set_wrap_mode(pane->salida, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(pane->salida, 10);
    gtk_text_view_set_right_margin(pane->salida, 10);
    gtk_text_view_set_top_margin(pane->salida, 6);
    gtk_text_view_set_bottom_margin(pane->salida, 6);
    gtk_widget_add_css_class(GTK_WIDGET(pane->salida), "fermion-salida");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scr), GTK_WIDGET(pane->salida));
    gtk_box_append(GTK_BOX(pane->widget), scr);

    pane->buf = gtk_text_view_get_buffer(pane->salida);
    gtk_text_buffer_create_tag(pane->buf, "cmd", "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_text_buffer_create_tag(pane->buf, "meta", "style", PANGO_STYLE_ITALIC, NULL);
    gtk_text_buffer_create_tag(pane->buf, "stderr", NULL);
    pane_apply_colors(pane);

    GtkTextIter fin;
    gtk_text_buffer_get_end_iter(pane->buf, &fin);
    gtk_text_buffer_create_mark(pane->buf, "fin", &fin, FALSE);

    GtkEventController* okey = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(okey, GTK_PHASE_CAPTURE);
    g_signal_connect(okey, "key-pressed", G_CALLBACK(on_output_key), pane);
    gtk_widget_add_controller(GTK_WIDGET(pane->salida), okey);

    /* Fila de entrada */
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(row, "fermion-fila-entrada");

    pane->prompt = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_ellipsize(pane->prompt, PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(pane->prompt, 24);
    gtk_widget_add_css_class(GTK_WIDGET(pane->prompt), "fermion-prompt");
    gtk_widget_add_css_class(GTK_WIDGET(pane->prompt), "monospace");

    pane->entrada = GTK_ENTRY(gtk_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(pane->entrada), TRUE);
    gtk_entry_set_placeholder_text(pane->entrada, "Orden (Ctrl+R historial · Ctrl+L limpiar)…");
    gtk_widget_add_css_class(GTK_WIDGET(pane->entrada), "fermion-entrada");
    gtk_widget_add_css_class(GTK_WIDGET(pane->entrada), "monospace");

    gtk_box_append(GTK_BOX(row), GTK_WIDGET(pane->prompt));
    gtk_box_append(GTK_BOX(row), GTK_WIDGET(pane->entrada));
    gtk_box_append(GTK_BOX(pane->widget), row);

    g_signal_connect(pane->entrada, "activate", G_CALLBACK(on_entry_activate), pane);

    GtkEventController* ekey = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(ekey, GTK_PHASE_CAPTURE);
    g_signal_connect(ekey, "key-pressed", G_CALLBACK(on_entry_key), pane);
    gtk_widget_add_controller(GTK_WIDGET(pane->entrada), ekey);

    GtkEventController* focus1 = gtk_event_controller_focus_new();
    g_signal_connect(focus1, "enter", G_CALLBACK(on_pane_focus_enter), pane);
    gtk_widget_add_controller(GTK_WIDGET(pane->entrada), focus1);

    GtkEventController* focus2 = gtk_event_controller_focus_new();
    g_signal_connect(focus2, "enter", G_CALLBACK(on_pane_focus_enter), pane);
    gtk_widget_add_controller(GTK_WIDGET(pane->salida), focus2);

    pane_refresh_prompt(pane);
    pane_mensaje(pane, "Fermion · Ctrl+R buscar · Ctrl+L limpiar · Ctrl++/− tamaño\n");

    return pane;
}

static void fermion_pane_free(FermionPane* pane, gboolean async_reap)
{
    if (pane == NULL)
    {
        return;
    }

    if (pane->cancellable != NULL)
    {
        g_cancellable_cancel(pane->cancellable);
        g_clear_object(&pane->cancellable);
    }

    if (pane->trabajo != NULL)
    {
        trabajo_terminar_y_liberar(pane->trabajo, async_reap);
        pane->trabajo = NULL;
    }

    g_free(pane->cwd);
    g_free(pane->cwd_previo);
    g_free(pane->hist_draft);
    g_clear_pointer(&pane->hist, g_ptr_array_unref);
    g_free(pane);
}

static void fermion_set_active_pane(QuarkFermionPanel* self, FermionPane* pane)
{
    if (self->disposing || self->active_pane == pane)
    {
        return;
    }

    if (self->active_pane != NULL && self->active_pane->widget != NULL)
    {
        gtk_widget_remove_css_class(self->active_pane->widget, "focused");
    }

    self->active_pane = pane;
    if (pane != NULL)
    {
        pane->tab->last_pane = pane;
        gtk_widget_add_css_class(pane->widget, "focused");
    }

    refresh_header_state(self);
}

static void fermion_select_tab(QuarkFermionPanel* self, FermionTab* tab)
{
    if (self->disposing || tab == NULL)
    {
        return;
    }

    self->active_tab = tab;

    for (guint i = 0; i < self->tabs->len; i++)
    {
        FermionTab* t = g_ptr_array_index(self->tabs, i);
        if (t == tab)
        {
            gtk_widget_add_css_class(t->tab_btn, "active");
        }
        else
        {
            gtk_widget_remove_css_class(t->tab_btn, "active");
        }
    }

    gtk_stack_set_visible_child(self->stack, tab->container);
    if (tab->last_pane != NULL)
    {
        fermion_set_active_pane(self, tab->last_pane);
        gtk_widget_grab_focus(GTK_WIDGET(tab->last_pane->entrada));
    }
}

static void on_tab_btn_clicked(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    FermionTab* tab = user_data;
    fermion_select_tab(tab->panel, tab);
}

static void on_tab_close_clicked(GtkButton* btn, gpointer user_data)
{
    (void) btn;
    FermionTab* tab = user_data;
    fermion_close_tab(tab->panel, tab);
}

static FermionTab* fermion_create_tab(QuarkFermionPanel* self, const char* initial_cwd)
{
    FermionTab* tab = g_new0(FermionTab, 1);
    tab->panel = self;
    tab->id =++self->next_tab_id;
    tab->panes = g_ptr_array_new();
    tab->container = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(tab->container, TRUE);
    gtk_widget_set_vexpand(tab->container, TRUE);

    char* fallback_cwd = initial_cwd == NULL ? g_get_current_dir() : NULL;
    FermionPane* pane = fermion_pane_new(self, tab, initial_cwd != NULL ? initial_cwd : fallback_cwd);
    g_free(fallback_cwd);

    g_ptr_array_add(tab->panes, pane);
    tab->last_pane = pane;
    gtk_box_append(GTK_BOX(tab->container), pane->widget);

    /* Pill tab en la cabecera */
    tab->tab_chip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    tab->tab_btn = gtk_button_new();
    gtk_widget_set_focus_on_click(tab->tab_btn, FALSE);
    gtk_widget_add_css_class(tab->tab_btn, "fermion-tab-pill");

    GtkWidget* inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    tab->tab_lbl = gtk_label_new("");
    GtkWidget* close_btn = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_button_set_has_frame(GTK_BUTTON(close_btn), FALSE);
    gtk_widget_set_focus_on_click(close_btn, FALSE);
    gtk_widget_add_css_class(close_btn, "fermion-icon-btn");
    gtk_widget_set_tooltip_text(close_btn, "Cerrar sesión");

    gtk_box_append(GTK_BOX(inner), tab->tab_lbl);
    gtk_button_set_child(GTK_BUTTON(tab->tab_btn), inner);
    gtk_box_append(GTK_BOX(tab->tab_chip), tab->tab_btn);
    gtk_box_append(GTK_BOX(tab->tab_chip), close_btn);
    gtk_box_append(GTK_BOX(self->tabs_box), tab->tab_chip);

    g_signal_connect(tab->tab_btn, "clicked", G_CALLBACK(on_tab_btn_clicked), tab);
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_tab_close_clicked), tab);

    gtk_stack_add_child(self->stack, tab->container);
    g_ptr_array_add(self->tabs, tab);

    pane_refresh_prompt(pane);
    fermion_select_tab(self, tab);
    return tab;
}

static void fermion_close_tab(QuarkFermionPanel* self, FermionTab* tab)
{
    if (self->disposing || tab == NULL)
    {
        return;
    }

    if (self->tabs->len <= 1)
    {
        g_signal_emit(self, signals[SIG_REQUEST_HIDE], 0);
        return;
    }

    gboolean was_active = (self->active_tab == tab);
    if (self->active_pane != NULL && self->active_pane->tab == tab)
    {
        self->active_pane = NULL;
    }

    if (was_active)
    {
        self->active_tab = NULL;
    }

    /* Detener trabajos antes de desmontar widgets para evitar señales tardías */
    for (guint i = 0; i < tab->panes->len; i++)
    {
        FermionPane* p = g_ptr_array_index(tab->panes, i);
        if (p->cancellable != NULL)
        {
            g_cancellable_cancel(p->cancellable);
        }

        if (p->trabajo != NULL)
        {
            trabajo_terminar_y_liberar(p->trabajo, TRUE);
            p->trabajo = NULL;
        }
    }

    g_ptr_array_remove(self->tabs, tab);
    gtk_box_remove(GTK_BOX(self->tabs_box), tab->tab_chip);
    gtk_stack_remove(self->stack, tab->container);

    for (guint i = 0; i < tab->panes->len; i++)
    {
        fermion_pane_free(g_ptr_array_index(tab->panes, i), TRUE);
    }

    g_ptr_array_free(tab->panes, TRUE);
    g_free(tab);

    if (was_active && self->tabs->len > 0)
    {
        fermion_select_tab(self, g_ptr_array_index(self->tabs, self->tabs->len - 1));
    }
}

static void fermion_split_active(QuarkFermionPanel* self, GtkOrientation orientation)
{
    FermionPane* orig = self->active_pane;
    if (self->disposing || orig == NULL)
    {
        return;
    }

    FermionTab* tab = orig->tab;
    GtkWidget* orig_w = orig->widget;
    GtkWidget* parent = gtk_widget_get_parent(orig_w);
    if (parent == NULL)
    {
        return;
    }

    gboolean was_start = FALSE;

    g_object_ref(orig_w);
    if (GTK_IS_PANED(parent))
    {
        GtkPaned* pp = GTK_PANED(parent);
        was_start = (gtk_paned_get_start_child(pp) == orig_w);
        if (was_start)
        {
            gtk_paned_set_start_child(pp, NULL);
        }
        else
        {
            gtk_paned_set_end_child(pp, NULL);
        }
    }
    else
    {
        gtk_box_remove(GTK_BOX(parent), orig_w);
    }

    FermionPane* novo = fermion_pane_new(self, tab, orig->cwd);
    g_ptr_array_add(tab->panes, novo);

    GtkPaned* split = GTK_PANED(gtk_paned_new(orientation));
    gtk_widget_set_hexpand(GTK_WIDGET(split), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(split), TRUE);
    gtk_paned_set_resize_start_child(split, TRUE);
    gtk_paned_set_resize_end_child(split, TRUE);
    gtk_paned_set_shrink_start_child(split, FALSE);
    gtk_paned_set_shrink_end_child(split, FALSE);
    gtk_paned_set_start_child(split, orig_w);
    gtk_paned_set_end_child(split, novo->widget);
    g_object_unref(orig_w);

    if (GTK_IS_PANED(parent))
    {
        if (was_start)
        {
            gtk_paned_set_start_child(GTK_PANED(parent), GTK_WIDGET(split));
        }
        else
        {
            gtk_paned_set_end_child(GTK_PANED(parent), GTK_WIDGET(split));
        }
    }
    else
    {
        gtk_box_append(GTK_BOX(parent), GTK_WIDGET(split));
    }

    fermion_set_active_pane(self, novo);
    gtk_widget_grab_focus(GTK_WIDGET(novo->entrada));
}

static void fermion_close_pane(QuarkFermionPanel* self, FermionPane* pane)
{
    if (self->disposing || pane == NULL || pane->tab->panes->len <= 1)
    {
        return;
    }

    FermionTab* tab = pane->tab;
    GtkWidget* pw = pane->widget;
    GtkWidget* parent = gtk_widget_get_parent(pw);
    if (!GTK_IS_PANED(parent))
    {
        return;
    }

    if (pane->cancellable != NULL)
    {
        g_cancellable_cancel(pane->cancellable);
    }

    if (pane->trabajo != NULL)
    {
        trabajo_terminar_y_liberar(pane->trabajo, TRUE);
        pane->trabajo = NULL;
    }

    g_ptr_array_remove(tab->panes, pane);
    if (self->active_pane == pane)
    {
        self->active_pane = NULL;
    }

    if (tab->last_pane == pane)
    {
        tab->last_pane = NULL;
    }

    GtkPaned* pp = GTK_PANED(parent);
    GtkWidget* sibling = (gtk_paned_get_start_child(pp) == pw)
    ? gtk_paned_get_end_child(pp)
    : gtk_paned_get_start_child(pp);

    g_object_ref(sibling);
    gtk_paned_set_start_child(pp, NULL);
    gtk_paned_set_end_child(pp, NULL);

    GtkWidget* grand = gtk_widget_get_parent(parent);
    if (GTK_IS_PANED(grand))
    {
        GtkPaned* gp = GTK_PANED(grand);
        if (gtk_paned_get_start_child(gp) == parent)
        {
            gtk_paned_set_start_child(gp, sibling);
        }
        else
        {
            gtk_paned_set_end_child(gp, sibling);
        }
    }
    else if (GTK_IS_BOX(grand))
    {
        gtk_box_remove(GTK_BOX(grand), parent);
        gtk_box_append(GTK_BOX(grand), sibling);
    }

    g_object_unref(sibling);
    fermion_pane_free(pane, TRUE);

    if (tab->panes->len > 0)
    {
        FermionPane* next = g_ptr_array_index(tab->panes, 0);
        fermion_set_active_pane(self, next);
        gtk_widget_grab_focus(GTK_WIDGET(next->entrada));
    }
}

/* ---------- Botones de cabecera ---------- */

static void on_new_tab(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkFermionPanel* self = user_data;
    const char* cwd = self->active_pane != NULL ? self->active_pane->cwd : NULL;
    fermion_create_tab(self, cwd);
}

static void on_split_h(GtkButton* b, gpointer user_data)
{
    (void) b;
    fermion_split_active(QUARK_FERMION_PANEL(user_data), GTK_ORIENTATION_HORIZONTAL);
}

static void on_split_v(GtkButton* b, gpointer user_data)
{
    (void) b;
    fermion_split_active(QUARK_FERMION_PANEL(user_data), GTK_ORIENTATION_VERTICAL);
}

static void on_close_pane_btn(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkFermionPanel* self = user_data;
    fermion_close_pane(self, self->active_pane);
}

static void on_stop_btn(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkFermionPanel* self = user_data;
    if (self->active_pane != NULL && self->active_pane->trabajo != NULL)
    {
        pane_interrupt_job(self->active_pane);
    }
}

static void on_search_btn(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkFermionPanel* self = user_data;
    if (self->active_pane != NULL)
    {
        gboolean vis = gtk_revealer_get_reveal_child(self->active_pane->search_rev);
        pane_toggle_search(self->active_pane, !vis);
    }
}

static void on_clear_btn(GtkButton* b, gpointer user_data)
{
    (void) b;
    QuarkFermionPanel* self = user_data;
    if (self->active_pane != NULL)
    {
        pane_clear(self->active_pane);
        gtk_widget_grab_focus(GTK_WIDGET(self->active_pane->entrada));
    }
}

static void on_run_file_dir_btn(GtkButton* b, gpointer user_data)
{
    (void) b;
    g_signal_emit(QUARK_FERMION_PANEL(user_data), signals[SIG_REQUEST_RUN_IN_FILE_DIR], 0);
}

static void on_theme_changed(QuarkThemeManager* tm, gpointer user_data)
{
    (void) tm;
    panel_apply_colors_all(QUARK_FERMION_PANEL(user_data));
}

/* ---------- GObject lifecycle ---------- */

static GtkWidget* make_header_btn(
    const char* icon,
    const char* tooltip,
    GCallback cb,
    gpointer ud)
{
    GtkWidget* btn = gtk_button_new_from_icon_name(icon);
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_focus_on_click(btn, FALSE);
    gtk_widget_set_tooltip_text(btn, tooltip);
    gtk_widget_add_css_class(btn, "fermion-icon-btn");
    if (cb != NULL)
    {
        g_signal_connect(btn, "clicked", cb, ud);
    }

    return btn;
}

static void quark_fermion_panel_dispose(GObject* obj)
{
    QuarkFermionPanel* self = QUARK_FERMION_PANEL(obj);
    self->disposing = TRUE;
    self->active_pane = NULL;
    self->active_tab = NULL;

    quark_fermion_panel_shutdown(self);

    G_OBJECT_CLASS(quark_fermion_panel_parent_class)->dispose(obj);
}

static void quark_fermion_panel_finalize(GObject* obj)
{
    QuarkFermionPanel* self = QUARK_FERMION_PANEL(obj);
    if (self->tabs != NULL)
    {
        for (guint i = 0; i < self->tabs->len; i++)
        {
            FermionTab* tab = g_ptr_array_index(self->tabs, i);
            for (guint j = 0; j < tab->panes->len; j++)
            {
                fermion_pane_free(g_ptr_array_index(tab->panes, j), FALSE);
            }

            g_ptr_array_free(tab->panes, TRUE);
            g_free(tab);
        }

        g_ptr_array_free(self->tabs, TRUE);
        self->tabs = NULL;
    }

    G_OBJECT_CLASS(quark_fermion_panel_parent_class)->finalize(obj);
}

static void quark_fermion_panel_class_init(QuarkFermionPanelClass* klass)
{
    GObjectClass* oc = G_OBJECT_CLASS(klass);
    oc->dispose = quark_fermion_panel_dispose;
    oc->finalize = quark_fermion_panel_finalize;

    signals[SIG_REQUEST_HIDE] = g_signal_new(
        "request-hide", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
    signals[SIG_REQUEST_EDITOR_FOCUS] = g_signal_new(
        "request-editor-focus", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
    signals[SIG_REQUEST_RUN_IN_FILE_DIR] = g_signal_new(
        "request-run-in-file-dir", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void quark_fermion_panel_init(QuarkFermionPanel* self)
{
    self->cfg = quark_config_get_default();
    self->tm = quark_theme_manager_get_default();
    self->tabs = g_ptr_array_new();

    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_VERTICAL);
    gtk_widget_add_css_class(GTK_WIDGET(self), "fermion");

    /* Cabecera sobria y compacta */
    GtkWidget* hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(hdr, "fermion-cabecera");

    GtkWidget* title = gtk_label_new("FERMION");
    gtk_widget_add_css_class(title, "fermion-titulo");
    gtk_box_append(GTK_BOX(hdr), title);

    self->tabs_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_widget_add_css_class(self->tabs_box, "fermion-tabs-bar");
    gtk_box_append(GTK_BOX(hdr), self->tabs_box);

    GtkWidget* add_tab = make_header_btn("list-add-symbolic", "Nueva pestaña de terminal",
                                         G_CALLBACK(on_new_tab), self);
    gtk_box_append(GTK_BOX(hdr), add_tab);

    self->lbl_cwd = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_hexpand(GTK_WIDGET(self->lbl_cwd), TRUE);
    gtk_label_set_xalign(self->lbl_cwd, 0.0f);
    gtk_label_set_ellipsize(self->lbl_cwd, PANGO_ELLIPSIZE_START);
    gtk_widget_add_css_class(GTK_WIDGET(self->lbl_cwd), "fermion-cwd");
    gtk_widget_add_css_class(GTK_WIDGET(self->lbl_cwd), "monospace");
    gtk_box_append(GTK_BOX(hdr), GTK_WIDGET(self->lbl_cwd));

    self->spinner = GTK_SPINNER(gtk_spinner_new());
    gtk_widget_set_visible(GTK_WIDGET(self->spinner), FALSE);
    gtk_box_append(GTK_BOX(hdr), GTK_WIDGET(self->spinner));

    self->status_badge = GTK_LABEL(gtk_label_new("Listo"));
    gtk_widget_add_css_class(GTK_WIDGET(self->status_badge), "fermion-status-badge");
    gtk_widget_add_css_class(GTK_WIDGET(self->status_badge), "idle");
    gtk_box_append(GTK_BOX(hdr), GTK_WIDGET(self->status_badge));

    self->btn_stop = make_header_btn("process-stop-symbolic",
                                     "Interrumpir proceso (Ctrl+C: SIGINT / SIGTERM / SIGKILL)",
        G_CALLBACK(on_stop_btn), self);
    gtk_widget_add_css_class(self->btn_stop, "fermion-stop-btn");
    gtk_widget_set_visible(self->btn_stop, FALSE);
    gtk_box_append(GTK_BOX(hdr), self->btn_stop);

    gtk_box_append(GTK_BOX(hdr),
                   make_header_btn("folder-symbolic", "Ir al directorio del archivo actual",
                                   G_CALLBACK(on_run_file_dir_btn), self));
    gtk_box_append(GTK_BOX(hdr),
                   make_header_btn("system-search-symbolic", "Buscar en historial (Ctrl+R)",
                                   G_CALLBACK(on_search_btn), self));
    gtk_box_append(GTK_BOX(hdr), make_header_btn("view-dual-symbolic", "Dividir horizontalmente",
                                                 G_CALLBACK(on_split_h), self));
    gtk_box_append(GTK_BOX(hdr),
                   make_header_btn("object-flip-vertical-symbolic", "Dividir verticalmente",
                                   G_CALLBACK(on_split_v), self));

    self->btn_close_pane = make_header_btn("list-remove-symbolic", "Cerrar panel dividido",
                                           G_CALLBACK(on_close_pane_btn), self);
    gtk_widget_set_visible(self->btn_close_pane, FALSE);
    gtk_box_append(GTK_BOX(hdr), self->btn_close_pane);

    gtk_box_append(GTK_BOX(hdr), make_header_btn("edit-clear-all-symbolic", "Limpiar salida (Ctrl+L)",
                                                 G_CALLBACK(on_clear_btn), self));

    GtkWidget* hide_btn = make_header_btn("window-close-symbolic", "Ocultar terminal (Ctrl+J / F12)",
                                          NULL, NULL);
    gtk_actionable_set_action_name(GTK_ACTIONABLE(hide_btn), "win.terminal");
    gtk_box_append(GTK_BOX(hdr), hide_btn);

    gtk_box_append(GTK_BOX(self), hdr);

    self->stack = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(self->stack, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(self->stack, 150);
    gtk_widget_set_vexpand(GTK_WIDGET(self->stack), TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(self->stack), TRUE);
    gtk_box_append(GTK_BOX(self), GTK_WIDGET(self->stack));

    g_signal_connect_object(self->tm, "theme-changed", G_CALLBACK(on_theme_changed), self, 0);

    fermion_create_tab(self, NULL);
}

/* ---------- API pública ---------- */

GtkWidget* quark_fermion_panel_new(void)
{
    return g_object_new(QUARK_TYPE_FERMION_PANEL, NULL);
}

void quark_fermion_panel_set_cwd(QuarkFermionPanel* self, GFile* dir)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self) && G_IS_FILE(dir));
    if (self->disposing)
    {
        return;
    }

    char* path = g_file_get_path(dir);
    if (path == NULL)
    {
        return;
    }

    FermionPane* p = self->active_pane;
    if (p != NULL && p->trabajo == NULL && g_strcmp0(p->cwd, path) != 0)
    {
        g_free(p->cwd_previo);
        p->cwd_previo = p->cwd;
        p->cwd = path;
        pane_refresh_prompt(p);
    }
    else
    {
        g_free(path);
    }
}

void quark_fermion_panel_run_in_dir(QuarkFermionPanel* self, GFile* dir, const char* command)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->disposing)
    {
        return;
    }

    if (dir != NULL)
    {
        quark_fermion_panel_set_cwd(self, dir);
    }

    FermionPane* p = self->active_pane;
    if (p == NULL)
    {
        return;
    }

    if (command != NULL && command[0] != '\0')
    {
        pane_execute(p, command);
    }
    else if (dir != NULL)
    {
        pane_mensaje(p, "Directorio cambiado a: %s\n", p->cwd);
    }
}

void quark_fermion_panel_focus_input(QuarkFermionPanel* self)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->disposing)
    {
        return;
    }

    if (self->active_pane != NULL)
    {
        gtk_widget_grab_focus(GTK_WIDGET(self->active_pane->entrada));
    }
}

void quark_fermion_panel_shutdown(QuarkFermionPanel* self)
{
    g_return_if_fail(QUARK_IS_FERMION_PANEL(self));
    if (self->tabs == NULL)
    {
        return;
    }

    for (guint i = 0; i < self->tabs->len; i++)
    {
        FermionTab* tab = g_ptr_array_index(self->tabs, i);
        for (guint j = 0; j < tab->panes->len; j++)
        {
            FermionPane* pane = g_ptr_array_index(tab->panes, j);
            if (pane->cancellable != NULL)
            {
                g_cancellable_cancel(pane->cancellable);
            }

            if (pane->trabajo != NULL)
            {
                trabajo_terminar_y_liberar(pane->trabajo, FALSE);
                pane->trabajo = NULL;
            }
        }
    }
}
