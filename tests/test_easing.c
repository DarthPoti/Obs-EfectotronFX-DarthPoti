/* EfectotronFX by DarthPoti - pruebas de las curvas y del comparador de versiones
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <math.h>
#include "../src/easing.h"
#include "../src/updater.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALLO: " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
	for (int t = 0; t < EFECTOTRONFX_EASE_COUNT; t++) {
		CHECK(fabsf(efectotronfx_ease(t, 0.0f)) < 1e-4f, "curva %d no empieza en 0", t);
		CHECK(fabsf(efectotronfx_ease(t, 1.0f) - 1.0f) < 1e-4f, "curva %d no acaba en 1", t);
		CHECK(fabsf(efectotronfx_ease(t, -1.0f)) < 1e-4f, "curva %d fuera de rango por abajo", t);
		CHECK(fabsf(efectotronfx_ease(t, 2.0f) - 1.0f) < 1e-4f, "curva %d fuera de rango por arriba", t);
		float prev = 0.0f, maxjump = 0.0f;
		for (int i = 1; i <= 100; i++) {
			float v = efectotronfx_ease(t, i / 100.0f);
			float j = fabsf(v - prev);
			if (j > maxjump)
				maxjump = j;
			prev = v;
		}
		CHECK(maxjump < 0.2f, "curva %d da saltos bruscos (%f)", t, maxjump);
	}
	CHECK(fabsf(efectotronfx_ease(EFECTOTRONFX_EASE_LINEAR, 0.25f) - 0.25f) < 1e-5f, "lineal");
	CHECK(fabsf(efectotronfx_ease(EFECTOTRONFX_EASE_SUAVE, 0.5f) - 0.5f) < 1e-5f, "suave en la mitad");
	CHECK(efectotronfx_ease(EFECTOTRONFX_EASE_RETROCESO, 0.8f) > 1.0f, "retroceso deberia pasarse");
	CHECK(efectotronfx_version_compare("0.1.0-beta.2", "0.1.0-beta.1") > 0, "versiones beta");
	CHECK(efectotronfx_version_compare("1.0.0", "1.0.0-beta.9") > 0, "final > beta");
	CHECK(efectotronfx_version_compare("v1.2.0", "1.10.0") < 0, "numeros");
	printf(fails ? "%d fallos\n" : "Todo bien\n", fails);
	return fails != 0;
}
