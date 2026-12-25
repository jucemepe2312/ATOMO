/*
 * quark_completion.c - Async prefix/fuzzy/frequency completion engine.
 */
#include "quark_completion.h"

#include <dirent.h>
#include <string.h>
#include <sys/stat.h>

#define QUARK_COMP_FREQ_MAX_ENTRIES 512
#define QUARK_COMP_PATH_CMD_LIMIT   2000

static GMutex g_freq_lock;
static GHashTable* g_freq_map = NULL;

static GMutex g_path_cmds_lock;
static GPtrArray* g_path_cmds_cache = NULL;
static gboolean g_path_cmds_loaded = FALSE;

static const char* const FERMION_BUILTINS[] = {
    "git-integration enable",
    "git-integration status",
    "git-integration disable",
    "fermion-help",
    "git push",
    "git pull",
    "git status",
    "git commit",
    "git diff",
    "git log",
    "cd ",
    "clear",
    "exit",
    NULL
};

QuarkCompletionItem* quark_completion_item_new(
    const char* label,
    const char* insert_text,
    const char* detail,
    QuarkCompletionKind kind,
    int score)
{
    QuarkCompletionItem* it = g_new0(QuarkCompletionItem, 1);
    it->label = g_strdup(label != NULL ? label : "");
    it->insert_text = g_strdup(insert_text != NULL ? insert_text : it->label);
    it->detail = g_strdup(detail != NULL ? detail : "");
    it->kind = kind;
    it->score = score;
    return it;
}

void quark_completion_item_free(gpointer p)
{
    QuarkCompletionItem* it = p;
    if (it == NULL)
    {
        return;
    }

    g_free(it->label);
    g_free(it->insert_text);
    g_free(it->detail);
    g_free(it);
}

void quark_completion_record_use(const char* key)
{
    if (key == NULL || key[0] == '\0')
    {
        return;
    }

    g_mutex_lock(&g_freq_lock);
    if (g_freq_map == NULL)
    {
        g_freq_map = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    }

    if (g_hash_table_size(g_freq_map) >= QUARK_COMP_FREQ_MAX_ENTRIES
        && !g_hash_table_contains(g_freq_map, key))
    {
        /* Keep bounded by clearing half-aged table when full */
        g_hash_table_remove_all(g_freq_map);
    }

    int cur = GPOINTER_TO_INT(g_hash_table_lookup(g_freq_map, key));
    g_hash_table_replace(g_freq_map, g_strdup(key), GINT_TO_POINTER(MIN(cur + 1, 50)));
    g_mutex_unlock(&g_freq_lock);
}

int quark_completion_get_freq(const char* key)
{
    if (key == NULL || key[0] == '\0')
    {
        return 0;
    }

    g_mutex_lock(&g_freq_lock);
    int val = (g_freq_map != NULL) ? GPOINTER_TO_INT(g_hash_table_lookup(g_freq_map, key)) : 0;
    g_mutex_unlock(&g_freq_lock);
    return MIN(val * 12, 180);
}

static gboolean is_word_boundary(const char* s, gsize idx)
{
    if (idx == 0)
    {
        return TRUE;
    }

    char prev = s[idx - 1];
    return prev == '/' || prev == '_' || prev == '-' || prev == '.' || prev == ' ';
}

int quark_completion_score(
    const char* query,
    const char* candidate,
    gboolean allow_fuzzy,
    int freq_bonus)
{
    if (candidate == NULL || candidate[0] == '\0')
    {
        return 0;
    }

    if (query == NULL || query[0] == '\0')
    {
        return 100 + freq_bonus;
    }

    gsize qlen = strlen(query);
    gsize clen = strlen(candidate);
    if (qlen > clen)
    {
        return 0;
    }

    /* 1. Exact match */
    if (strcmp(query, candidate) == 0)
    {
        return 2000 + freq_bonus;
    }

    /* 2. Case-sensitive prefix */
    if (strncmp(candidate, query, qlen) == 0)
    {
        return 1600 - (int) MIN(clen - qlen, 200) + freq_bonus;
    }

    /* 3. Case-insensitive prefix */
    char* ql = g_utf8_strdown(query, -1);
    char* cl = g_utf8_strdown(candidate, -1);

    if (g_str_has_prefix(cl, ql))
    {
        int score = 1350 - (int) MIN(clen - qlen, 200) + freq_bonus;
        g_free(ql);
        g_free(cl);
        return score;
    }

    /* 4. Word-boundary / substring match */
    const char* sub = strstr(cl, ql);
    if (sub != NULL)
    {
        gsize pos = (gsize) (sub - cl);
        int bonus = is_word_boundary(candidate, pos) ? 180 : 0;
        int score = 900 + bonus - (int) MIN(pos, 150) - (int) MIN(clen - qlen, 150) + freq_bonus;
        g_free(ql);
        g_free(cl);
        return MAX(score, 100);
    }

    /* 5. Fuzzy subsequence match */
    if (!allow_fuzzy)
    {
        g_free(ql);
        g_free(cl);
        return 0;
    }

    const char* qp = ql;
    const char* cp = cl;
    gsize prev_idx = 0;
    gboolean have_prev = FALSE;
    int score = 400;
    int consecutive = 0;

    while (*qp != '\0')
    {
        gunichar qc = g_utf8_get_char(qp);
        gboolean matched = FALSE;
        while (*cp != '\0')
        {
            gunichar cc = g_utf8_get_char(cp);
            gsize idx = (gsize) (cp - cl);
            cp = g_utf8_next_char(cp);
            if (cc == qc)
            {
                if (have_prev && idx == prev_idx + 1)
                {
                    consecutive++;
                    score += 35 + MIN(consecutive * 10, 60);
                }
                else
                {
                    consecutive = 0;
                    if (have_prev)
                    {
                        score -= (int) MIN((idx - prev_idx - 1) * 4, 40);
                    }
                }

                if (is_word_boundary(cl, idx))
                {
                    score += 45;
                }

                prev_idx = idx;
                have_prev = TRUE;
                matched = TRUE;
                break;
            }
        }

        if (!matched)
        {
            g_free(ql);
            g_free(cl);
            return 0;
        }

        qp = g_utf8_next_char(qp);
    }

    score -= (int) MIN(clen - qlen, 120);
    score += freq_bonus;
    g_free(ql);
    g_free(cl);
    return MAX(score, 10);
}

static gboolean needs_shell_escape(char c)
{
    return c == ' ' || c == '\t' || c == '\'' || c == '"' || c == '\\'
        || c == '(' || c == ')' || c == '[' || c == ']' || c == '&'
        || c == ';' || c == '|' || c == '$' || c == '`' || c == '*'
        || c == '?' || c == '<' || c == '>' || c == '#';
}

char* quark_completion_escape_path(const char* raw)
{
    if (raw == NULL)
    {
        return g_strdup("");
    }

    GString* out = g_string_sized_new(strlen(raw) + 8);
    for (const char* p = raw; *p != '\0'; p++)
    {
        if (needs_shell_escape(*p))
        {
            g_string_append_c(out, '\\');
        }

        g_string_append_c(out, *p);
    }

    return g_string_free(out, FALSE);
}

char* quark_completion_unescape_path(const char* escaped)
{
    if (escaped == NULL)
    {
        return g_strdup("");
    }

    GString* out = g_string_sized_new(strlen(escaped));
    for (const char* p = escaped; *p != '\0'; p++)
    {
        if (*p == '\\' && p[1] != '\0')
        {
            p++;
        }

        g_string_append_c(out, *p);
    }

    return g_string_free(out, FALSE);
}

static int compare_items_desc(gconstpointer a, gconstpointer b)
{
    const QuarkCompletionItem* ia = *(const QuarkCompletionItem* const*) a;
    const QuarkCompletionItem* ib = *(const QuarkCompletionItem* const*) b;
    if (ia->score != ib->score)
    {
        return ib->score - ia->score;
    }

    return g_strcmp0(ia->label, ib->label);
}

static gboolean skip_dir_name(const char* name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0
        || strcmp(name, ".git") == 0 || strcmp(name, "node_modules") == 0
        || strcmp(name, ".svn") == 0 || strcmp(name, ".hg") == 0;
}

typedef struct
{
    char* root_dir;
    char* query;
    guint max_depth;
    guint max_entries;
    gboolean allow_fuzzy;
    guint max_results;
} PathScanParams;

static void path_scan_params_free(gpointer p)
{
    PathScanParams* s = p;
    if (s == NULL)
    {
        return;
    }

    g_free(s->root_dir);
    g_free(s->query);
    g_free(s);
}

static void scan_dir_recursive(
    const char* dir_path,
    const char* rel_prefix,
    const char* query,
    guint depth,
    guint max_depth,
    guint* entries_seen,
    guint max_entries,
    gboolean allow_fuzzy,
    gboolean include_hidden,
    GPtrArray* out,
    GCancellable* cancellable)
{
    if (depth > max_depth || *entries_seen >= max_entries || g_cancellable_is_cancelled(cancellable))
    {
        return;
    }

    DIR* d = opendir(dir_path);
    if (d == NULL)
    {
        return;
    }

    struct dirent* ent;
    while ((ent = readdir(d)) != NULL)
    {
        if (*entries_seen >= max_entries || g_cancellable_is_cancelled(cancellable))
        {
            break;
        }

        const char* name = ent->d_name;
        if (skip_dir_name(name))
        {
            continue;
        }

        if (!include_hidden && name[0] == '.')
        {
            continue;
        }

        (*entries_seen)++;

        char* full = g_build_filename(dir_path, name, NULL);
        struct stat st;
        if (lstat(full, &st) != 0)
        {
            g_free(full);
            continue;
        }

        gboolean is_dir = S_ISDIR(st.st_mode);
        char* rel = (rel_prefix != NULL && rel_prefix[0] != '\0')
            ? g_strdup_printf("%s/%s%s", rel_prefix, name, is_dir ? "/" : "")
            : g_strdup_printf("%s%s", name, is_dir ? "/" : "");

        int freq = quark_completion_get_freq(rel);
        int base_score = quark_completion_score(query, name, allow_fuzzy, freq);
        int rel_score = quark_completion_score(query, rel, allow_fuzzy, freq);
        int best = MAX(base_score, rel_score);
        if (best > 0)
        {
            char* escaped = quark_completion_escape_path(rel);
            g_ptr_array_add(out, quark_completion_item_new(
                rel,
                escaped,
                is_dir ? "dir" : "file",
                is_dir ? QUARK_COMP_KIND_DIR : QUARK_COMP_KIND_FILE,
                best));
            g_free(escaped);
        }

        if (is_dir && !S_ISLNK(st.st_mode) && depth < max_depth)
        {
            char* sub_rel = (rel_prefix != NULL && rel_prefix[0] != '\0')
                ? g_build_filename(rel_prefix, name, NULL)
                : g_strdup(name);
            scan_dir_recursive(full, sub_rel, query, depth + 1, max_depth,
                               entries_seen, max_entries, allow_fuzzy, include_hidden,
                               out, cancellable);
            g_free(sub_rel);
        }

        g_free(rel);
        g_free(full);
    }

    closedir(d);
}

static void scan_paths_thread(
    GTask* task,
    gpointer source_object,
    gpointer task_data,
    GCancellable* cancellable)
{
    (void) source_object;
    PathScanParams* p = task_data;
    GPtrArray* results = g_ptr_array_new_with_free_func(quark_completion_item_free);

    char* unescaped = quark_completion_unescape_path(p->query);
    char* scan_root = g_strdup(p->root_dir != NULL ? p->root_dir : g_get_home_dir());
    char* filter_query = NULL;
    char* out_prefix = g_strdup("");
    gboolean include_hidden = FALSE;

    if (unescaped[0] == '~' && (unescaped[1] == '/' || unescaped[1] == '\0'))
    {
        g_free(scan_root);
        const char* after = unescaped + 1;
        if (*after == '/')
        {
            after++;
        }

        const char* slash = strrchr(after, '/');
        if (slash != NULL)
        {
            char* sub = g_strndup(after, (gsize) (slash - after));
            scan_root = g_build_filename(g_get_home_dir(), sub, NULL);
            filter_query = g_strdup(slash + 1);
            g_free(out_prefix);
            out_prefix = g_strdup_printf("~/%s", sub);
            g_free(sub);
        }
        else
        {
            scan_root = g_strdup(g_get_home_dir());
            filter_query = g_strdup(after);
            g_free(out_prefix);
            out_prefix = g_strdup("~");
        }
    }
    else if (unescaped[0] == '/')
    {
        const char* slash = strrchr(unescaped, '/');
        g_free(scan_root);
        if (slash == unescaped)
        {
            scan_root = g_strdup("/");
            filter_query = g_strdup(unescaped + 1);
            g_free(out_prefix);
            out_prefix = g_strdup("");
        }
        else
        {
            scan_root = g_strndup(unescaped, (gsize) (slash - unescaped));
            filter_query = g_strdup(slash + 1);
            g_free(out_prefix);
            out_prefix = g_strdup(scan_root);
        }
    }
    else
    {
        const char* slash = strrchr(unescaped, '/');
        if (slash != NULL)
        {
            char* sub = g_strndup(unescaped, (gsize) (slash - unescaped));
            char* joined = g_build_filename(scan_root, sub, NULL);
            g_free(scan_root);
            scan_root = joined;
            filter_query = g_strdup(slash + 1);
            g_free(out_prefix);
            out_prefix = sub;
        }
        else
        {
            filter_query = g_strdup(unescaped);
        }
    }

    if (filter_query != NULL && filter_query[0] == '.')
    {
        include_hidden = TRUE;
    }

    guint entries_seen = 0;
    guint depth = (strchr(unescaped, '/') != NULL) ? 1 : p->max_depth;
    scan_dir_recursive(scan_root, out_prefix, filter_query, 1, depth,
                       &entries_seen, p->max_entries, p->allow_fuzzy, include_hidden,
                       results, cancellable);

    g_ptr_array_sort(results, compare_items_desc);
    if (results->len > p->max_results)
    {
        g_ptr_array_set_size(results, p->max_results);
    }

    g_free(out_prefix);
    g_free(filter_query);
    g_free(scan_root);
    g_free(unescaped);

    if (g_cancellable_is_cancelled(cancellable))
    {
        g_ptr_array_unref(results);
        g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "Cancelled");
        return;
    }

    g_task_return_pointer(task, results, (GDestroyNotify) g_ptr_array_unref);
}

void quark_completion_scan_paths_async(
    const char* root_dir,
    const char* query,
    guint max_depth,
    guint max_entries,
    gboolean allow_fuzzy,
    guint max_results,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data)
{
    PathScanParams* p = g_new0(PathScanParams, 1);
    p->root_dir = g_strdup(root_dir != NULL ? root_dir : g_get_home_dir());
    p->query = g_strdup(query != NULL ? query : "");
    p->max_depth = max_depth > 0 ? max_depth : QUARK_COMP_DEFAULT_MAX_DEPTH;
    p->max_entries = max_entries > 0 ? max_entries : QUARK_COMP_DEFAULT_MAX_ENTRIES;
    p->allow_fuzzy = allow_fuzzy;
    p->max_results = max_results > 0 ? max_results : QUARK_COMP_DEFAULT_MAX_RESULTS;

    GTask* task = g_task_new(NULL, cancellable, callback, user_data);
    g_task_set_task_data(task, p, path_scan_params_free);
    g_task_run_in_thread(task, scan_paths_thread);
    g_object_unref(task);
}

GPtrArray* quark_completion_scan_paths_finish(GAsyncResult* res, GError** error)
{
    g_return_val_if_fail(G_IS_TASK(res), NULL);
    return g_task_propagate_pointer(G_TASK(res), error);
}

typedef struct
{
    char* query;
    gboolean allow_fuzzy;
    guint max_results;
} CmdParams;

static void cmd_params_free(gpointer p)
{
    CmdParams* c = p;
    if (c != NULL)
    {
        g_free(c->query);
        g_free(c);
    }
}

static void ensure_path_commands_loaded(void)
{
    g_mutex_lock(&g_path_cmds_lock);
    if (g_path_cmds_loaded)
    {
        g_mutex_unlock(&g_path_cmds_lock);
        return;
    }

    g_path_cmds_cache = g_ptr_array_new_with_free_func(g_free);
    GHashTable* seen = g_hash_table_new(g_str_hash, g_str_equal);
    const char* path_env = g_getenv("PATH");
    if (path_env != NULL)
    {
        char** dirs = g_strsplit(path_env, ":", -1);
        for (gsize i = 0; dirs[i] != NULL && g_path_cmds_cache->len < QUARK_COMP_PATH_CMD_LIMIT; i++)
        {
            if (dirs[i][0] == '\0')
            {
                continue;
            }

            DIR* d = opendir(dirs[i]);
            if (d == NULL)
            {
                continue;
            }

            struct dirent* ent;
            while ((ent = readdir(d)) != NULL && g_path_cmds_cache->len < QUARK_COMP_PATH_CMD_LIMIT)
            {
                const char* n = ent->d_name;
                if (n[0] == '.' || g_hash_table_contains(seen, n))
                {
                    continue;
                }

                char* full = g_build_filename(dirs[i], n, NULL);
                if (g_file_test(full, G_FILE_TEST_IS_EXECUTABLE)
                    && !g_file_test(full, G_FILE_TEST_IS_DIR))
                {
                    char* dup = g_strdup(n);
                    g_hash_table_add(seen, dup);
                    g_ptr_array_add(g_path_cmds_cache, dup);
                }

                g_free(full);
            }

            closedir(d);
        }

        g_strfreev(dirs);
    }

    g_hash_table_unref(seen);
    g_path_cmds_loaded = TRUE;
    g_mutex_unlock(&g_path_cmds_lock);
}

static void get_commands_thread(
    GTask* task,
    gpointer source_object,
    gpointer task_data,
    GCancellable* cancellable)
{
    (void) source_object;
    CmdParams* p = task_data;
    ensure_path_commands_loaded();

    GPtrArray* results = g_ptr_array_new_with_free_func(quark_completion_item_free);
    GHashTable* added = g_hash_table_new(g_str_hash, g_str_equal);

    for (gsize i = 0; FERMION_BUILTINS[i] != NULL; i++)
    {
        const char* cmd = FERMION_BUILTINS[i];
        int score = quark_completion_score(p->query, cmd, p->allow_fuzzy,
                                           quark_completion_get_freq(cmd) + 120);
        if (score > 0)
        {
            g_hash_table_add(added, (gpointer) cmd);
            g_ptr_array_add(results, quark_completion_item_new(
                cmd, cmd, "built-in", QUARK_COMP_KIND_BUILTIN, score));
        }
    }

    g_mutex_lock(&g_path_cmds_lock);
    if (g_path_cmds_cache != NULL)
    {
        for (guint i = 0; i < g_path_cmds_cache->len; i++)
        {
            if (g_cancellable_is_cancelled(cancellable))
            {
                break;
            }

            const char* cmd = g_ptr_array_index(g_path_cmds_cache, i);
            if (g_hash_table_contains(added, cmd))
            {
                continue;
            }

            int score = quark_completion_score(p->query, cmd, p->allow_fuzzy,
                                               quark_completion_get_freq(cmd));
            if (score > 0)
            {
                g_ptr_array_add(results, quark_completion_item_new(
                    cmd, cmd, "cmd", QUARK_COMP_KIND_COMMAND, score));
            }
        }
    }

    g_mutex_unlock(&g_path_cmds_lock);
    g_hash_table_unref(added);

    g_ptr_array_sort(results, compare_items_desc);
    if (results->len > p->max_results)
    {
        g_ptr_array_set_size(results, p->max_results);
    }

    if (g_cancellable_is_cancelled(cancellable))
    {
        g_ptr_array_unref(results);
        g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "Cancelled");
        return;
    }

    g_task_return_pointer(task, results, (GDestroyNotify) g_ptr_array_unref);
}

void quark_completion_get_commands_async(
    const char* query,
    gboolean allow_fuzzy,
    guint max_results,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data)
{
    CmdParams* p = g_new0(CmdParams, 1);
    p->query = g_strdup(query != NULL ? query : "");
    p->allow_fuzzy = allow_fuzzy;
    p->max_results = max_results > 0 ? max_results : QUARK_COMP_DEFAULT_MAX_RESULTS;

    GTask* task = g_task_new(NULL, cancellable, callback, user_data);
    g_task_set_task_data(task, p, cmd_params_free);
    g_task_run_in_thread(task, get_commands_thread);
    g_object_unref(task);
}

GPtrArray* quark_completion_get_commands_finish(GAsyncResult* res, GError** error)
{
    g_return_val_if_fail(G_IS_TASK(res), NULL);
    return g_task_propagate_pointer(G_TASK(res), error);
}
