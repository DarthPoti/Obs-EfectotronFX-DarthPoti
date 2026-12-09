/* EfectotronFX by DarthPoti - curvas de animacion
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

enum efectotronfx_easing {
	EFECTOTRONFX_EASE_LINEAR = 0,
	EFECTOTRONFX_EASE_SUAVE = 1,   /* entrada y salida suaves (cubica) */
	EFECTOTRONFX_EASE_ENTRADA = 2, /* empieza despacio */
	EFECTOTRONFX_EASE_SALIDA = 3,  /* termina despacio */
	EFECTOTRONFX_EASE_REBOTE = 4,  /* rebota al llegar */
	EFECTOTRONFX_EASE_ELASTICO = 5,
	EFECTOTRONFX_EASE_RETROCESO = 6, /* se pasa un poco y vuelve */
	EFECTOTRONFX_EASE_COUNT
};

/* t en [0,1] -> progreso (puede salirse algo de [0,1] en elastico/retroceso) */
float efectotronfx_ease(int type, float t);
static inline float efectotronfx_lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}
