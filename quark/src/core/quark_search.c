/*
 * quark_search.c - Buscador recursivo asíncrono tipo grep con soporte .gitignore y GRegex.
 */
#include "quark_search.h"

#include <dirent.h>
#include <fnmatch.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define QUARK_SEARCH_MAX_MATCHES  2000
#define QUARK_SEARCH_MAX_FILES    800
#define QUARK_SEARCH_MAX_FILE_SZ  (8 * 1024 * 1024)
#define QUARK_SEARCH_SNIPPET_MAX  160

typedef struct
{
    char* pattern;
    char* base_rel; /* ruta relativa del directorio donde vive este .gitignore ("" para raíz) */
    gboolean dir_only;
    gboolean anchored;
    gboolean has_slash;
    gboolean negated;
} GitignoreRule;

static void match_free(gpointer p)
{
    QuarkSearchMatch* m = p;
    if (m != NULL)
    {
        g_free(m->line_snippet);
        g_free(m);
    }
}

static void file_result_free(gpointer p)
{
    QuarkSearchFileResult* fr = p;
    if (fr != NULL)
    {
        g_free(fr->full_path);
        g_free(fr->rel_path);
        g_ptr_array_unref(fr->matches);
        g_free(fr);
    }
}

void quark_search_results_free(QuarkSearchResults* res)
{
    if (res == NULL)
    {
        return;
    }

    if (res->files != NULL)
    {
        g_ptr_array_unref(res->files);
    }

    g_free(res);
}

QuarkSearchParams* quark_search_params_new(
    const char* root_path,
    const char* query,
    gboolean use_regex,
    gboolean case_sensitive)
{
    QuarkSearchParams* p = g_new0(QuarkSearchParams, 1);
    p->root_path = g_strdup(root_path);
    p->query = g_strdup(query);
    p->use_regex = use_regex;
    p->case_sensitive = case_sensitive;
    return p;
}

void quark_search_params_free(QuarkSearchParams* params)
{
    if (params == NULL)
    {
        return;
    }

    g_free(params->root_path);
    g_free(params->query);
    g_free(params);
}

static void gitignore_rule_free(gpointer p)
{
    GitignoreRule* r = p;
    if (r != NULL)
    {
        g_free(r->pattern);
        g_free(r->base_rel);
        g_free(r);
    }
}

static void load_gitignore_into(
    GPtrArray* rules,
    const char* dir_path,
    const char* rel_dir)
{
    char* gi_path = g_build_filename(dir_path, ".gitignore", NULL);
    char* content = NULL;
    gsize len = 0;
    if (!g_file_get_contents(gi_path, &content, &len, NULL))
    {
        g_free(gi_path);
        return;
    }

    g_free(gi_path);
    char** lines = g_strsplit(content, "\n", -1);
    g_free(content);

    for (gsize i = 0; lines[i] != NULL; i++)
    {
        char* raw = lines[i];
        gsize sl = strlen(raw);
        if (sl > 0 && raw[sl - 1] == '\r')
        {
            raw[sl - 1] = '\0';
        }

        g_strstrip(raw);
        if (raw[0] == '\0' || raw[0] == '#')
        {
            continue;
        }

        gboolean negated = FALSE;
        if (raw[0] == '!')
        {
            negated = TRUE;
            raw++;
        }

        gboolean anchored = FALSE;
        if (raw[0] == '/')
        {
            anchored = TRUE;
            raw++;
        }

        sl = strlen(raw);
        if (sl == 0)
        {
            continue;
        }

        gboolean dir_only = FALSE;
        if (raw[sl - 1] == '/')
        {
            dir_only = TRUE;
            raw[sl - 1] = '\0';
        }

        if (raw[0] == '\0')
        {
            continue;
        }

        GitignoreRule* r = g_new0(GitignoreRule, 1);
        r->pattern = g_strdup(raw);
        r->base_rel = g_strdup(rel_dir != NULL ? rel_dir : "");
        r->dir_only = dir_only;
        r->anchored = anchored;
        r->has_slash = (strchr(raw, '/') != NULL);
        r->negated = negated;
        g_ptr_array_add(rules, r);
    }

    g_strfreev(lines);
}

static gboolean is_always_ignored_name(const char* name)
{
    return strcmp(name, ".git") == 0
        || strcmp(name, "node_modules") == 0
        || strcmp(name, ".svn") == 0
        || strcmp(name, ".hg") == 0;
}

static gboolean matches_gitignore(
    GPtrArray* rules,
    const char* name,
    const char* rel_path,
    gboolean is_dir)
{
    if (is_always_ignored_name(name))
    {
        return TRUE;
    }

    gboolean ignored = FALSE;
    for (guint i = 0; i < rules->len; i++)
    {
        const GitignoreRule* r = g_ptr_array_index(rules, i);
        if (r->dir_only && !is_dir)
        {
            continue;
        }

        const char* sub_rel = rel_path;
        if (r->base_rel[0] != '\0')
        {
            gsize bl = strlen(r->base_rel);
            if (!g_str_has_prefix(rel_path, r->base_rel) || rel_path[bl] != '/')
            {
                continue;
            }

            sub_rel = rel_path + bl + 1;
        }

        gboolean hit = FALSE;
        if (r->anchored || r->has_slash)
        {
            hit = (fnmatch(r->pattern, sub_rel, FNM_PATHNAME) == 0);
        }
        else
        {
            hit = (fnmatch(r->pattern, name, 0) == 0);
        }

        if (hit)
        {
            ignored = !r->negated;
        }
    }

    return ignored;
}

static gboolean is_binary_file(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (f == NULL)
    {
        return TRUE;
    }

    unsigned char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf), f);
    fclose(f);

    for (size_t i = 0; i < n; i++)
    {
        if (buf[i] == '\0')
        {
            return TRUE;
        }
    }

    return FALSE;
}

static char* make_snippet_and_offsets(
    const char* utf8_line,
    int match_byte_start,
    int match_byte_end,
    int* out_col,
    int* out_hl_start,
    int* out_hl_end)
{
    /* Quitar salto de línea y espacios iniciales para vista compacta */
    gsize line_len = strlen(utf8_line);
    while (line_len > 0 && (utf8_line[line_len - 1] == '\n' || utf8_line[line_len - 1] == '\r'))
    {
        line_len--;
    }

    int lead = 0;
    while (lead < (int) line_len && (utf8_line[lead] == ' ' || utf8_line[lead] == '\t'))
    {
        lead++;
    }

    *out_col = (int) g_utf8_strlen(utf8_line, (gssize) CLAMP(match_byte_start, 0, (int) line_len));

    int eff_start = MAX(0, match_byte_start - lead);
    int eff_end = MAX(eff_start, match_byte_end - lead);
    const char* trimmed = utf8_line + lead;
    int trimmed_len = MAX(0, (int) line_len - lead);

    glong total_chars = g_utf8_strlen(trimmed, trimmed_len);
    glong m_char_s = g_utf8_strlen(trimmed, CLAMP(eff_start, 0, trimmed_len));
    glong m_char_e = g_utf8_strlen(trimmed, CLAMP(eff_end, 0, trimmed_len));

    if (total_chars <= QUARK_SEARCH_SNIPPET_MAX)
    {
        *out_hl_start = (int) m_char_s;
        *out_hl_end = (int) m_char_e;
        return g_strndup(trimmed, (gsize) trimmed_len);
    }

    glong win_start = MAX(0, m_char_s - 40);
    glong win_end = MIN(total_chars, win_start + QUARK_SEARCH_SNIPPET_MAX);
    const char* p_start = g_utf8_offset_to_pointer(trimmed, win_start);
    const char* p_end = g_utf8_offset_to_pointer(trimmed, win_end);

    GString* snip = g_string_new(win_start > 0 ? "…" : "");
    int prefix_chars = win_start > 0 ? 1 : 0;
    g_string_append_len(snip, p_start, (gssize) (p_end - p_start));
    if (win_end < total_chars)
    {
        g_string_append(snip, "…");
    }

    *out_hl_start = (int) (m_char_s - win_start + prefix_chars);
    *out_hl_end = (int) CLAMP(m_char_e - win_start + prefix_chars,
                              *out_hl_start,
                              (glong) g_utf8_strlen(snip->str, -1));
    return g_string_free(snip, FALSE);
}

static void search_file(
    const char* full_path,
    const char* rel_path,
    GRegex* regex,
    QuarkSearchParams* params,
    QuarkSearchResults* results,
    GCancellable* cancellable)
{
    if (is_binary_file(full_path))
    {
        return;
    }

    FILE* f = fopen(full_path, "r");
    if (f == NULL)
    {
        return;
    }

    g_atomic_int_inc(&params->files_scanned);
    results->files_scanned++;

    char line_buf[8192];
    int line_no = 0;
    QuarkSearchFileResult* file_res = NULL;

    while (fgets(line_buf, sizeof(line_buf), f) != NULL)
    {
        if (g_cancellable_is_cancelled(cancellable))
        {
            break;
        }

        line_no++;
        char* valid_line = g_utf8_make_valid(line_buf, -1);
        GMatchInfo* mi = NULL;

        if (g_regex_match(regex, valid_line, 0, &mi))
        {
            while (g_match_info_matches(mi))
            {
                gint s_byte = 0, e_byte = 0;
                if (g_match_info_fetch_pos(mi, 0, &s_byte, &e_byte))
                {
                    if (file_res == NULL)
                    {
                        file_res = g_new0(QuarkSearchFileResult, 1);
                        file_res->full_path = g_strdup(full_path);
                        file_res->rel_path = g_strdup(rel_path);
                        file_res->matches = g_ptr_array_new_with_free_func(match_free);
                    }

                    QuarkSearchMatch* m = g_new0(QuarkSearchMatch, 1);
                    m->line_number = line_no;
                    m->line_snippet = make_snippet_and_offsets(
                        valid_line, s_byte, e_byte,
                        &m->column, &m->match_start_char, &m->match_end_char);
                    g_ptr_array_add(file_res->matches, m);

                    g_atomic_int_inc(&params->total_matches);
                    results->total_matches++;

                    if (results->total_matches >= QUARK_SEARCH_MAX_MATCHES)
                    {
                        results->truncated = TRUE;
                        break;
                    }
                }

                if (s_byte == e_byte)
                {
                    break;
                }

                if (!g_match_info_next(mi, NULL))
                {
                    break;
                }
            }
        }

        g_clear_pointer(&mi, g_match_info_free);
        g_free(valid_line);

        if (results->truncated)
        {
            break;
        }
    }

    fclose(f);

    if (file_res != NULL)
    {
        if (file_res->matches->len > 0)
        {
            g_ptr_array_add(results->files, file_res);
        }
        else
        {
            file_result_free(file_res);
        }
    }
}

static int cmp_str_ptr(const void* a, const void* b)
{
    const char* sa = *(const char* const*) a;
    const char* sb = *(const char* const*) b;
    return g_strcmp0(sa, sb);
}

static void walk_dir(
    const char* dir_path,
    const char* rel_dir,
    GPtrArray* rules,
    GRegex* regex,
    QuarkSearchParams* params,
    QuarkSearchResults* results,
    GCancellable* cancellable)
{
    if (g_cancellable_is_cancelled(cancellable) || results->truncated)
    {
        return;
    }

    guint saved_rules_len = rules->len;
    load_gitignore_into(rules, dir_path, rel_dir);

    DIR* d = opendir(dir_path);
    if (d == NULL)
    {
        g_ptr_array_set_size(rules, saved_rules_len);
        return;
    }

    GPtrArray* names = g_ptr_array_new_with_free_func(g_free);
    struct dirent* ent;
    while ((ent = readdir(d)) != NULL)
    {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
        {
            continue;
        }

        g_ptr_array_add(names, g_strdup(ent->d_name));
    }

    closedir(d);
    g_ptr_array_sort(names, cmp_str_ptr);

    for (guint i = 0; i < names->len; i++)
    {
        if (g_cancellable_is_cancelled(cancellable) || results->truncated)
        {
            break;
        }

        const char* name = g_ptr_array_index(names, i);
        char* full = g_build_filename(dir_path, name, NULL);
        char* rel = (rel_dir != NULL && rel_dir[0] != '\0')
                    ? g_build_filename(rel_dir, name, NULL)
                    : g_strdup(name);

        struct stat st;
        if (lstat(full, &st) == 0 && !S_ISLNK(st.st_mode))
        {
            gboolean is_dir = S_ISDIR(st.st_mode);
            if (!matches_gitignore(rules, name, rel, is_dir))
            {
                if (is_dir)
                {
                    walk_dir(full, rel, rules, regex, params, results, cancellable);
                }
                else if (S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= QUARK_SEARCH_MAX_FILE_SZ)
                {
                    if (results->files->len >= QUARK_SEARCH_MAX_FILES)
                    {
                        results->truncated = TRUE;
                    }
                    else
                    {
                        search_file(full, rel, regex, params, results, cancellable);
                    }
                }
            }
        }

        g_free(rel);
        g_free(full);
    }

    g_ptr_array_unref(names);
    g_ptr_array_set_size(rules, saved_rules_len);
}

static void search_thread_func(
    GTask* task,
    gpointer source_object,
    gpointer task_data,
    GCancellable* cancellable)
{
    (void) source_object;
    QuarkSearchParams* params = task_data;

    if (params == NULL || params->root_path == NULL || params->query == NULL || params->query[0] == '\0')
    {
        QuarkSearchResults* empty = g_new0(QuarkSearchResults, 1);
        empty->files = g_ptr_array_new_with_free_func(file_result_free);
        g_task_return_pointer(task, empty, (GDestroyNotify) quark_search_results_free);
        return;
    }

    GError* err = NULL;
    char* pattern = params->use_regex
                    ? g_strdup(params->query)
                    : g_regex_escape_string(params->query, -1);

    GRegexCompileFlags flags = G_REGEX_OPTIMIZE;
    if (!params->case_sensitive)
    {
        flags |= G_REGEX_CASELESS;
    }

    GRegex* regex = g_regex_new(pattern, flags, 0, &err);
    g_free(pattern);
    if (regex == NULL)
    {
        g_task_return_error(task, err);
        return;
    }

    QuarkSearchResults* results = g_new0(QuarkSearchResults, 1);
    results->files = g_ptr_array_new_with_free_func(file_result_free);

    GPtrArray* rules = g_ptr_array_new_with_free_func(gitignore_rule_free);
    walk_dir(params->root_path, "", rules, regex, params, results, cancellable);
    g_ptr_array_unref(rules);
    g_regex_unref(regex);

    if (g_cancellable_is_cancelled(cancellable))
    {
        quark_search_results_free(results);
        g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "Búsqueda cancelada");
        return;
    }

    g_task_return_pointer(task, results, (GDestroyNotify) quark_search_results_free);
}

void quark_search_async(
    QuarkSearchParams* params,
    GCancellable* cancellable,
    GAsyncReadyCallback callback,
    gpointer user_data)
{
    g_return_if_fail(params != NULL);

    GTask* task = g_task_new(NULL, cancellable, callback, user_data);
    g_task_set_task_data(task, params, NULL);
    g_task_run_in_thread(task, search_thread_func);
    g_object_unref(task);
}

QuarkSearchResults* quark_search_finish(GAsyncResult* res, GError** error)
{
    g_return_val_if_fail(G_IS_TASK(res), NULL);
    return g_task_propagate_pointer(G_TASK(res), error);
}
