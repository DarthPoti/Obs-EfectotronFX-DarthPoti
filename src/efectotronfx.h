/* EfectotronFX by DarthPoti - piezas compartidas
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <obs-module.h>

#define EFECTOTRONFX_FILTER_ID "efectotronfx_filter"

/* Galeria de efectos. Cada efecto es un archivo data/effects/<id>.effect
 * con la tecnica "Draw" y los uniforms comunes (image, tam, nivel, tiempo)
 * mas sus controles: p0..p3 (numeros) y colA/colB (colores). */
enum efx_effect {
	EFX_CRT = 0,
	EFX_VHS,
	EFX_GLITCH,
	EFX_CRISTAL,
	EFX_HOLOGRAMA,
	EFX_NOCTURNA,
	EFX_PIXELADO,
	EFX_COLOR,
	EFX_TERMICA,
	EFX_VINETA,
	EFX_COUNT
};

enum efx_ctrl_type {
	EFX_SLIDER = 0, /* 0..100 -> 0..1 */
	EFX_LIST,       /* indice -> 0, 1, 2... */
	EFX_BOOL,       /* 0 / 1 */
	EFX_COLORPICK, /* color -> colA o colB */
};

/* hueco donde va cada control */
#define EFX_SLOT_COLA 10
#define EFX_SLOT_COLB 11

#define EFX_MAX_CTRLS 6
#define EFX_MAX_OPTS 6

struct efx_ctrl {
	const char *key;  /* sufijo del ajuste: "<efecto>_<key>" */
	const char *text; /* clave del texto */
	int type;
	double def;       /* deslizador 0..100, lista indice, casilla 0/1, color 0xAABBGGRR */
	int slot;         /* 0..3 = p0..p3, EFX_SLOT_COLA / EFX_SLOT_COLB */
	const char *opts[EFX_MAX_OPTS]; /* textos de la lista */
	const char *visible_if; /* otro control: solo se ve si esa lista vale visible_val */
	int visible_val;
};

struct efx_vals {
	float p[4];
	float colA[3];
	float colB[3];
};

struct efx_effect_def {
	const char *id;       /* nombre del archivo y prefijo de los ajustes */
	const char *name_key; /* texto del desplegable */
	struct efx_ctrl ctrls[EFX_MAX_CTRLS];
	const char *texture;  /* textura extra "marco" (data/effects/...) o NULL */
	/* para calcular uniforms derivados (p. ej. colores del holograma) */
	/* pre = prefijo de las claves ("" = efecto fijo, "m_<momento>_" = momento) */
	void (*derive)(obs_data_t *s, const char *pre, struct efx_vals *v);
};

extern const struct efx_effect_def efx_effects[EFX_COUNT];

/* texto de ayuda con el logo delante (plugin-main.c) */
void efectotronfx_add_info(obs_properties_t *props, const char *name, const char *text);
/* URL file:/// de un archivo de data/ (bfree) o NULL */
char *efectotronfx_file_url(const char *file);
