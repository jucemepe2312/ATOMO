/*
 * quark_paths.c - Resolución de rutas de recursos y configuración para Quark.
 */
#include "quark_paths.h"

#include <glib/gstdio.h>

static char* get_exe_dir(void)
{
    char* exe = g_file_read_link("/proc/self/exe", NULL);
    if (exe == NULL)
    {
        return NULL;
    }

    char* dir = g_path_get_dirname(exe);
    g_free(exe);
    return dir;
}

char* quark_paths_find_resource(const char* subdir, const char* filename)
{
    g_return_val_if_fail(filename != NULL, NULL);

    char* dir_exe = get_exe_dir();
    char* exe_data = dir_exe != NULL ? g_build_filename(dir_exe, "data", NULL) : NULL;
    char* dev_data = dir_exe != NULL ? g_build_filename(dir_exe, "..", "quark", "data", NULL) : NULL;
    const char* env_dir = g_getenv("QUARK_DATADIR");

    const char * roots[] = {
        env_dir,
        dir_exe,
        exe_data,
        dev_data,
        QUARK_DATADIR,
        "/usr/local/share/atomo/quark/data",
        "quark/data",
        "."
    };

    char* found = NULL;

    for (gsize i = 0; i < G_N_ELEMENTS(roots) && found == NULL; i++)
    {
        if (roots[i] == NULL || roots[i][0] == '\0')
        {
            continue;
        }

        if (subdir != NULL && subdir[0] != '\0')
        {
            char* p = g_build_filename(roots[i], subdir, filename, NULL);
            if (g_file_test(p, G_FILE_TEST_IS_REGULAR))
            {
                found = p;
                break;
            }

            g_free(p);
        }

        char* p_flat = g_build_filename(roots[i], filename, NULL);
        if (g_file_test(p_flat, G_FILE_TEST_IS_REGULAR))
        {
            found = p_flat;
            break;
        }

        g_free(p_flat);
    }

    g_free(exe_data);
    g_free(dev_data);
    g_free(dir_exe);
    return found;
}

char* quark_paths_find_dir(const char* subdir)
{
    g_return_val_if_fail(subdir != NULL, NULL);

    char* dir_exe = get_exe_dir();
    char* exe_data = dir_exe != NULL ? g_build_filename(dir_exe, "data", NULL) : NULL;
    char* dev_data = dir_exe != NULL ? g_build_filename(dir_exe, "..", "quark", "data", NULL) : NULL;
    const char* env_dir = g_getenv("QUARK_DATADIR");

    const char * roots[] = {
        env_dir,
        dir_exe,
        exe_data,
        dev_data,
        QUARK_DATADIR,
        "/usr/local/share/atomo/quark/data",
        "quark/data",
        "."
    };

    char* found = NULL;
    for (gsize i = 0; i < G_N_ELEMENTS(roots) && found == NULL; i++)
    {
        if (roots[i] == NULL || roots[i][0] == '\0')
        {
            continue;
        }

        char* p = g_build_filename(roots[i], subdir, NULL);
        if (g_file_test(p, G_FILE_TEST_IS_DIR))
        {
            found = p;
            break;
        }

        g_free(p);
    }

    g_free(exe_data);
    g_free(dev_data);
    g_free(dir_exe);
    return found;
}

char* quark_paths_user_config_dir(void)
{
    char* dir = g_build_filename(g_get_user_config_dir(), "quark", NULL);
    g_mkdir_with_parents(dir, 0700);
    return dir;
}

char* quark_paths_user_themes_dir(void)
{
    char* cfg = quark_paths_user_config_dir();
    char* dir = g_build_filename(cfg, "themes", NULL);
    g_mkdir_with_parents(dir, 0700);
    g_free(cfg);
    return dir;
}
