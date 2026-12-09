/* EfectotronFX by DarthPoti - piezas compartidas
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <obs-module.h>

#define EFECTOTRONFX_FILTER_ID "efectotronfx_filter"

/* Galeria de efectos. Cada efecto es un archivo data/effects/<archivo>
 * con la tecnica "Draw" y los uniforms comunes (image, nivel, tiempo,
 * tam) mas tres controles "humanos" c1, c2 y c3 (0..1). */
enum efx_effect {
	EFX_CRT = 0,
	EFX_COUNT
};

struct efx_effect_def {
	const char *file;     /* data/effects/... */
	const char *name_key; /* texto del desplegable */
	const char *c_keys[3]; /* textos de los tres controles (NULL = sin control) */
	double c_def[3];       /* valores por defecto (0..100) */
};

extern const struct efx_effect_def efx_effects[EFX_COUNT];

/* texto de ayuda con el logo delante (plugin-main.c) */
void efectotronfx_add_info(obs_properties_t *props, const char *name, const char *text);
