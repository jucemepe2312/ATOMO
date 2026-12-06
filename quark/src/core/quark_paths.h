/*
 * quark_paths.h - Resolución de rutas de recursos y configuración para Quark.
 */
#ifndef QUARK_PATHS_H
#define QUARK_PATHS_H

#include <glib.h>

G_BEGIN_DECLS

#ifndef QUARK_DATADIR
#define QUARK_DATADIR "/usr/local/share/quark"
#endif

/**
 * quark_paths_find_resource:
 * @subdir: (nullable): subcarpeta relativa dentro de data (ej. "ui", "styles", "schemes", "schemas")
 * @filename: nombre del archivo a localizar
 *
 * Busca un recurso de Quark en: `$QUARK_DATADIR`, carpeta del ejecutable,
 * `../quark/data` relativo al ejecutable (desarrollo en repositorio ATOMO),
 * `QUARK_DATADIR` y `./quark/data`.
 *
 * Returns: (transfer full) (nullable): ruta al archivo encontrado, o %NULL.
 */
char* quark_paths_find_resource(const char* subdir, const char* filename);

/**
 * quark_paths_find_dir:
 * @subdir: subcarpeta relativa (ej. "schemes", "schemas", "styles/themes")
 *
 * Busca el primer directorio existente correspondiente a @subdir.
 *
 * Returns: (transfer full) (nullable): ruta al directorio o %NULL.
 */
char* quark_paths_find_dir(const char* subdir);

/**
 * quark_paths_user_config_dir:
 *
 * Devuelve `~/.config/quark` (respetando `$XDG_CONFIG_HOME`).
 *
 * Returns: (transfer full): ruta al directorio de configuración del usuario.
 */
char* quark_paths_user_config_dir(void);

/**
 * quark_paths_user_themes_dir:
 *
 * Devuelve `~/.config/quark/themes` y lo crea si no existe.
 *
 * Returns: (transfer full): ruta al directorio de temas personalizados.
 */
char* quark_paths_user_themes_dir(void);

G_END_DECLS

#endif /* QUARK_PATHS_H */
