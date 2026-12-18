/*
 * quark_search.h - Motor de búsqueda recursiva asíncrona (literal / regex) para Quark.
 */
#ifndef QUARK_SEARCH_H
#define QUARK_SEARCH_H

#include <gio/gio.h>
#include <glib.h>

G_BEGIN_DECLS

typedef struct
{
    int line_number;      /* 1-based */
    int column;           /* 0-based (caracteres UTF-8) */
    int match_start_char; /* inicio del resaltado dentro de line_snippet */
    int match_end_char;   /* fin del resaltado dentro de line_snippet */
    char* line_snippet;
} QuarkSearchMatch;

typedef struct
{
    char* full_path;
    char* rel_path;
    GPtrArray* matches; /* QuarkSearchMatch* */
} QuarkSearchFileResult;

typedef struct
{
    GPtrArray* files; /* QuarkSearchFileResult* */
    guint files_scanned;
    guint total_matches;
    gboolean truncated;
} QuarkSearchResults;

typedef struct
{
    char* root_path;
    char* query;
    gboolean use_regex;
    gboolean case_sensitive;
    volatile gint files_scanned;
    volatile gint total_matches;
} QuarkSearchParams;

/**
 * quark_search_results_free:
 * @res: (nullable): resultados devueltos por quark_search_finish()
 *
 * Libera toda la memoria asociada a los resultados de búsqueda.
 */
void quark_search_results_free(QuarkSearchResults* res);

/**
 * quark_search_params_new:
 * @root_path: directorio raíz donde buscar
 * @query: patrón literal o expresión regular
 * @use_regex: %TRUE para interpretar @query como expresión regular PCRE
 * @case_sensitive: %TRUE para distinguir mayúsculas/minúsculas
 *
 * Returns: (transfer full): parámetros de búsqueda (contadores atómicos consultables en vivo).
 */
QuarkSearchParams* quark_search_params_new(
    const char* root_path,
    const char* query,
    gboolean use_regex,
    gboolean case_sensitive);

/**
 * quark_search_params_free:
 * @params: parámetros a liberar
 */
void quark_search_params_free(QuarkSearchParams* params);

/**
 * quark_search_async:
 * @params: (transfer none): parámetros de la búsqueda (deben vivir hasta el callback)
 * @cancellable: (nullable): cancelador de la operación
 * @callback: función invocada al finalizar en el hilo principal
 * @user_data: datos de usuario para @callback
 *
 * Ejecuta la búsqueda recursiva en un hilo de trabajo sin bloquear la UI,
 * respetando `.gitignore` e ignorando `.git`, `node_modules` y binarios.
 */
void quark_search_async(
    QuarkSearchParams* params,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data);

/**
 * quark_search_finish:
 * @res: #GAsyncResult recibido en el callback
 * @error: (out) (optional): error si falló la compilación regex o se canceló
 *
 * Returns: (transfer full) (nullable): #QuarkSearchResults o %NULL si hubo error.
 */
QuarkSearchResults* quark_search_finish(GAsyncResult* res, GError** error);

G_END_DECLS

#endif /* QUARK_SEARCH_H */
