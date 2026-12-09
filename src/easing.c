/* EfectotronFX by DarthPoti - curvas de animacion
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "easing.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float bounce_out(float t)
{
	const float n = 7.5625f, d = 2.75f;
	if (t < 1.0f / d)
		return n * t * t;
	if (t < 2.0f / d) {
		t -= 1.5f / d;
		return n * t * t + 0.75f;
	}
	if (t < 2.5f / d) {
		t -= 2.25f / d;
		return n * t * t + 0.9375f;
	}
	t -= 2.625f / d;
	return n * t * t + 0.984375f;
}

float efectotronfx_ease(int type, float t)
{
	if (t <= 0.0f)
		return 0.0f;
	if (t >= 1.0f)
		return 1.0f;
	switch (type) {
	case EFECTOTRONFX_EASE_SUAVE:
		return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3.0f) / 2.0f;
	case EFECTOTRONFX_EASE_ENTRADA:
		return t * t * t;
	case EFECTOTRONFX_EASE_SALIDA:
		return 1.0f - powf(1.0f - t, 3.0f);
	case EFECTOTRONFX_EASE_REBOTE:
		return bounce_out(t);
	case EFECTOTRONFX_EASE_ELASTICO:
		return powf(2.0f, -10.0f * t) * sinf((t * 10.0f - 0.75f) * (float)(2.0 * M_PI / 3.0)) + 1.0f;
	case EFECTOTRONFX_EASE_RETROCESO: {
		const float c1 = 1.70158f, c3 = c1 + 1.0f;
		return 1.0f + c3 * powf(t - 1.0f, 3.0f) + c1 * powf(t - 1.0f, 2.0f);
	}
	default:
		return t;
	}
}
