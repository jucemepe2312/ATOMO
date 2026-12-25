/*
 * quark_completion.h - Async prefix/fuzzy/frequency completion engine for Quark.
 */
#ifndef QUARK_COMPLETION_H
#define QUARK_COMPLETION_H

#include <gio/gio.h>
#include <glib.h>

G_BEGIN_DECLS

#define QUARK_COMP_DEFAULT_MAX_DEPTH   4
#define QUARK_COMP_DEFAULT_MAX_ENTRIES 500
#define QUARK_COMP_DEFAULT_MAX_RESULTS 25

typedef enum
{
    QUARK_COMP_KIND_FILE = 0,
    QUARK_COMP_KIND_DIR,
    QUARK_COMP_KIND_BUILTIN,
    QUARK_COMP_KIND_COMMAND,
    QUARK_COMP_KIND_KEYWORD,
    QUARK_COMP_KIND_SNIPPET
} QuarkCompletionKind;

typedef struct
{
    char* label;
    char* insert_text;
    char* detail;
    QuarkCompletionKind kind;
    int score;
} QuarkCompletionItem;

QuarkCompletionItem* quark_completion_item_new(
    const char* label,
    const char* insert_text,
    const char* detail,
    QuarkCompletionKind kind,
    int score);

void quark_completion_item_free(gpointer item);

/**
 * quark_completion_score:
 * @query: user-typed prefix or fuzzy query (empty string matches with base score)
 * @candidate: candidate string to score
 * @allow_fuzzy: %TRUE to allow non-contiguous subsequence matching
 * @freq_bonus: usage frequency bonus (e.g. from quark_completion_get_freq())
 *
 * Prioritizes exact > case-sensitive prefix > case-insensitive prefix >
 * word-boundary/substring > fuzzy subsequence, then recent usage frequency.
 *
 * Returns: positive score on match, or 0 if @candidate does not match @query.
 */
int quark_completion_score(
    const char* query,
    const char* candidate,
    gboolean allow_fuzzy,
    int freq_bonus);

/**
 * quark_completion_record_use:
 * @key: accepted completion label/text
 *
 * Increments the bounded in-memory usage frequency counter for @key.
 */
void quark_completion_record_use(const char* key);

/**
 * quark_completion_get_freq:
 * @key: completion label/text
 *
 * Returns: capped frequency bonus suitable for quark_completion_score().
 */
int quark_completion_get_freq(const char* key);

/**
 * quark_completion_escape_path:
 * @raw: raw filesystem path segment or relative path
 *
 * Escapes spaces and shell special characters using backslashes.
 *
 * Returns: (transfer full): shell-safe escaped path.
 */
char* quark_completion_escape_path(const char* raw);

/**
 * quark_completion_unescape_path:
 * @escaped: shell-escaped path fragment
 *
 * Returns: (transfer full): unescaped path fragment.
 */
char* quark_completion_unescape_path(const char* escaped);

/**
 * quark_completion_scan_paths_async:
 * @root_dir: directory root to scan
 * @query: filter query (prefix/fuzzy; may contain `/` or `~/`)
 * @max_depth: maximum recursion depth (0 uses QUARK_COMP_DEFAULT_MAX_DEPTH)
 * @max_entries: maximum filesystem entries scanned (0 uses QUARK_COMP_DEFAULT_MAX_ENTRIES)
 * @allow_fuzzy: whether to allow fuzzy matching
 * @max_results: maximum items returned (0 uses QUARK_COMP_DEFAULT_MAX_RESULTS)
 * @cancellable: (nullable): cancellable handle
 * @callback: completion callback invoked on the main loop
 * @user_data: user data for @callback
 */
void quark_completion_scan_paths_async(
    const char* root_dir,
    const char* query,
    guint max_depth,
    guint max_entries,
    gboolean allow_fuzzy,
    guint max_results,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data);

/**
 * quark_completion_scan_paths_finish:
 * @res: #GAsyncResult
 * @error: (out) (optional): error return location
 *
 * Returns: (transfer full) (nullable) (element-type QuarkCompletionItem): sorted items array.
 */
GPtrArray* quark_completion_scan_paths_finish(GAsyncResult* res, GError** error);

/**
 * quark_completion_get_commands_async:
 * @query: command query (prefix/fuzzy)
 * @allow_fuzzy: whether to allow fuzzy matching
 * @max_results: maximum items returned (0 uses QUARK_COMP_DEFAULT_MAX_RESULTS)
 * @cancellable: (nullable): cancellable handle
 * @callback: completion callback invoked on the main loop
 * @user_data: user data for @callback
 *
 * Suggests Fermion built-in commands (`git-integration ...`, `cd`, `clear`, etc.)
 * and cached executables discovered from `$PATH`.
 */
void quark_completion_get_commands_async(
    const char* query,
    gboolean allow_fuzzy,
    guint max_results,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data);

/**
 * quark_completion_get_commands_finish:
 * @res: #GAsyncResult
 * @error: (out) (optional): error return location
 *
 * Returns: (transfer full) (nullable) (element-type QuarkCompletionItem): sorted items array.
 */
GPtrArray* quark_completion_get_commands_finish(GAsyncResult* res, GError** error);

G_END_DECLS

#endif /* QUARK_COMPLETION_H */
