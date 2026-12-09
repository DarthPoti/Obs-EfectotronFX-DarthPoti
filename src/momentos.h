/* EfectotronFX by DarthPoti - perfiles de juego y momentos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Un perfil dice, para un juego, donde mirar (recuadro) y como se ve cada
 * momento (referencias capturadas). Los perfiles son genericos: vienen
 * algunos de ejemplo (data/perfiles) y cada usuario crea, exporta e
 * importa los suyos (carpeta de configuracion del plugin). */
#pragma once
#include <obs-module.h>
#include "detector.h"

enum efx_moment_kind {
	EFX_M_MUERTE = 0,
	EFX_M_RONDA_GANADA,
	EFX_M_RONDA_PERDIDA,
	EFX_M_VICTORIA,
	EFX_M_DERROTA,
	EFX_M_COUNT
};

extern const char *const efx_moment_ids[EFX_M_COUNT];  /* "muerte"... */
extern const char *const efx_moment_text[EFX_M_COUNT]; /* clave de texto */

#define EFX_MAX_REFS 8
#define EFX_MAX_EXES 4

struct efx_moment_def {
	int kind;
	struct efx_rect rect;
	float threshold;
	int nrefs;
	struct efx_ref refs[EFX_MAX_REFS];
};

/* Perfil inmutable con cuenta de referencias: el hilo grafico lo usa sin
 * bloqueos; un cambio crea un perfil nuevo y sustituye al viejo. */
struct efx_profile {
	volatile long refs;
	char id[64];
	char name[96];
	bool user; /* creado por el usuario (se puede editar y borrar) */
	int nexes;
	char exes[EFX_MAX_EXES][64];
	int nmoments;
	struct efx_moment_def moments[EFX_M_COUNT];
};

void efx_profiles_load(void);
void efx_profiles_free(void);

/* contador que sube cada vez que cambia algun perfil */
long efx_profiles_version(void);

/* copia de la lista (con referencia): liberar con efx_profiles_release */
size_t efx_profiles_get(struct efx_profile ***out);
void efx_profiles_release(struct efx_profile **list, size_t n);
struct efx_profile *efx_profile_get(const char *id); /* addref o NULL */
void efx_profile_release(struct efx_profile *p);

/* --- edicion (hilo de la interfaz) --- */

/* anade una referencia al momento del perfil del usuario (lo crea si no
 * existe). Devuelve cuantas referencias tiene ya ese momento, o -1. */
int efx_profile_add_ref(const char *id, const char *name, const char *exe, int kind, struct efx_rect rect,
			const struct efx_ref *ref);
bool efx_profile_clear_moment(const char *id, int kind);
bool efx_profile_delete(const char *id);
bool efx_profile_export(const char *id, const char *path);
/* devuelve el id con el que ha quedado (bfree) o NULL */
char *efx_profile_import(const char *path);

/* id seguro para archivo a partir de un nombre ("Mi juego" -> "mi-juego") */
void efx_profile_make_id(char *out, size_t n, const char *name);
