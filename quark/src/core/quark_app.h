/*
 * quark_app.h - Ciclo de vida principal de la aplicación Quark.
 */
#ifndef QUARK_APP_H
#define QUARK_APP_H

#include <glib.h>

G_BEGIN_DECLS

#define QUARK_APPLICATION_ID "julio.github.quark"

/**
 * quark_app_run:
 * @argc: número de argumentos de línea de comandos
 * @argv: vector de argumentos
 *
 * Inicializa configuración, gestor de temas, ventana principal y ejecuta
 * el bucle principal de GTK4.
 *
 * Returns: código de salida del proceso.
 */
int quark_app_run(int argc, char** argv);

G_END_DECLS

#endif /* QUARK_APP_H */
