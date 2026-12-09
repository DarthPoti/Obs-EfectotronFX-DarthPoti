/*
 * EfectotronFX by DarthPoti - ventana de la guia (Qt)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Interfaz en C para la ventana de la guia. En macOS y Linux se compila
 * dentro del plugin; en Windows va en efectotronfx-guia.dll (compilada con
 * MSVC, como el Qt de OBS) y el plugin la carga al abrir la guia.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(MV_GUIDE_DLL)
#define MV_GUIDE_API __declspec(dllexport)
#else
#define MV_GUIDE_API
#endif

struct mv_guide_page {
	const char *chip;  /* "Paso 2 de 7", "Novedades"... */
	const char *title; /* titulo grande */
	const char *text;  /* texto (\n = salto de linea) */
	const char *image; /* ruta a un .png (puede ser NULL) */
};

struct mv_guide_labels {
	const char *window_title;
	const char *prev;   /* "Atras" */
	const char *next;   /* "Siguiente" */
	const char *close;  /* "Cerrar guia" */
	const char *done;   /* "Entendido" (ultimo paso) */
	const char *footer; /* "EfectotronFX 1.0.1 by DarthPoti" */
};

#define MV_GUIDE_ABI 1

/* Abre (o trae al frente) la ventana de la guia. parent = ventana principal
 * de OBS (obs_frontend_get_main_window). Llamar desde el hilo de la
 * interfaz. Copia todos los textos. Devuelve 1 si la ha mostrado. */
MV_GUIDE_API int mv_guide_qt_show(int abi, void *parent, const struct mv_guide_labels *labels,
				  const struct mv_guide_page *pages, int count, int start);
typedef int (*mv_guide_qt_show_fn)(int abi, void *parent, const struct mv_guide_labels *labels,
				   const struct mv_guide_page *pages, int count, int start);

/* ---------- menu Herramientas > CodePoti ----------
 * Todos los plugins by DarthPoti comparten un submenu "CodePoti" dentro de
 * Herramientas (QMenu con objectName "CodePotiMenu"); cada plugin pone sus
 * opciones en su propio submenu ("CodePoti.<Plugin>"). El primero que carga
 * lo crea y los demas se anaden a el. Devuelve 1 si ha anadido la opcion; 0
 * si no se pudo (entonces se usa obs_frontend_add_tools_menu_item). */
typedef void (*mv_menu_cb)(void *data);
MV_GUIDE_API int mv_menu_qt_add(int abi, void *main_window, const char *plugin, const char *label, mv_menu_cb cb,
				void *data);
typedef int (*mv_menu_qt_add_fn)(int abi, void *main_window, const char *plugin, const char *label, mv_menu_cb cb,
				 void *data);
/* Quita las opciones de este plugin (al cerrar OBS, antes de descargar el
 * plugin, para que Qt no llame a codigo que ya no esta). */
MV_GUIDE_API void mv_menu_qt_remove_all(void);
typedef void (*mv_menu_qt_remove_all_fn)(void);

/* ---------- galeria de efectos ----------
 * Ventana con las miniaturas animadas de cada efecto (tira de 24 fotogramas
 * de 192x108 en horizontal, 12 fps). Al pulsar "Aplicar" (o doble clic) se
 * llama a cb(data, id) desde el hilo de la interfaz; lo que devuelve se
 * muestra como estado (texto UTF-8, puede ser NULL). */
struct mv_gallery_item {
	int id;
	const char *name;  /* nombre del efecto */
	const char *strip; /* ruta a la tira .png (o NULL) */
};

struct mv_gallery_labels {
	const char *window_title;
	const char *hint;  /* explicacion de arriba */
	const char *apply; /* "Aplicar a la fuente seleccionada" */
	const char *close; /* "Cerrar" */
	const char *footer;
};

typedef const char *(*mv_gallery_cb)(void *data, int id);
MV_GUIDE_API int mv_gallery_qt_show(int abi, void *parent, const struct mv_gallery_labels *labels,
				    const struct mv_gallery_item *items, int count, mv_gallery_cb cb, void *data);
typedef int (*mv_gallery_qt_show_fn)(int abi, void *parent, const struct mv_gallery_labels *labels,
				     const struct mv_gallery_item *items, int count, mv_gallery_cb cb, void *data);
/* cierra la galeria si esta abierta (al salir de OBS) */
MV_GUIDE_API void mv_gallery_qt_close(void);
typedef void (*mv_gallery_qt_close_fn)(void);

#ifdef __cplusplus
}
#endif
