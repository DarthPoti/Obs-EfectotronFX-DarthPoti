/*
 * EfectotronFX by DarthPoti - galeria de efectos y sus controles
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Cada efecto tiene pocos controles "humanos". Aqui se dice que controles
 * tiene, sus valores por defecto y en que uniform del shader acaban.
 */
#include <stdio.h>
#include "efectotronfx.h"

/* Holograma gama Tron (diseno de Patricia): azul o rojo de la marca, o un
 * color propio; el tono claro sale del base aclarado un 45 %. */
static void holo_derive(obs_data_t *s, const char *pre, struct efx_vals *v)
{
	/* 0 azul, 1 rojo, 2 personalizado, 3 verde */
	static const float base[4][3] = {{0x3E / 255.f, 0x8F / 255.f, 0xD6 / 255.f},
					 {0xCF / 255.f, 0x46 / 255.f, 0x55 / 255.f},
					 {0},
					 {0x3E / 255.f, 0xC9 / 255.f, 0x6E / 255.f}};
	static const float brillo[4][3] = {{0x8C / 255.f, 0xBF / 255.f, 0xFF / 255.f},
					   {0xFF / 255.f, 0x9A / 255.f, 0xA4 / 255.f},
					   {0},
					   {0x9C / 255.f, 0xFF / 255.f, 0xBE / 255.f}};
	char key[96];
	snprintf(key, sizeof(key), "%sholograma_color", pre);
	long long c = obs_data_get_int(s, key);
	if (c == 0 || c == 1 || c == 3) {
		for (int i = 0; i < 3; i++) {
			v->colA[i] = base[c][i];
			v->colB[i] = brillo[c][i];
		}
		return;
	}
	snprintf(key, sizeof(key), "%sholograma_personal", pre);
	uint32_t col = (uint32_t)obs_data_get_int(s, key);
	float rgb[3] = {(col & 0xFF) / 255.f, ((col >> 8) & 0xFF) / 255.f, ((col >> 16) & 0xFF) / 255.f};
	for (int i = 0; i < 3; i++) {
		v->colA[i] = rgb[i];
		v->colB[i] = rgb[i] + (1.0f - rgb[i]) * 0.45f;
	}
}

const struct efx_effect_def efx_effects[EFX_COUNT] = {
	[EFX_CRT] = {"crt", "Efecto.CRT",
		     {{"curvatura", "C.Curvatura", EFX_SLIDER, 45, 0},
		      {"lineas", "C.Lineas", EFX_SLIDER, 60, 1},
		      {"brillo", "C.Brillo", EFX_SLIDER, 50, 2}}},
	[EFX_VHS] = {"vhs", "Efecto.VHS",
		     {{"desgaste", "C.Desgaste", EFX_SLIDER, 50, 0},
		      {"temblor", "C.Temblor", EFX_SLIDER, 40, 1},
		      {"color", "C.ColorCorrido", EFX_SLIDER, 50, 2}}},
	[EFX_GLITCH] = {"glitch", "Efecto.Glitch",
			{{"intensidad", "C.Intensidad", EFX_SLIDER, 60, 0},
			 {"frecuencia", "C.Frecuencia", EFX_SLIDER, 50, 1},
			 {"color", "C.SeparacionColor", EFX_SLIDER, 50, 2}}},
	[EFX_CRISTAL] = {"cristal", "Efecto.Cristal",
			 {{"desenfoque", "C.Desenfoque", EFX_SLIDER, 50, 0},
			  {"tinte", "C.Tinte", EFX_SLIDER, 30, 1},
			  {"brillo", "C.Brillo", EFX_SLIDER, 40, 2},
			  {"tinte_color", "C.ColorTinte", EFX_COLORPICK, 0xFFF0D8B4, EFX_SLOT_COLA}}},
	[EFX_HOLOGRAMA] = {"holograma", "Efecto.Holograma",
			   {{"color", "C.Color", EFX_LIST, 0, -1, {"C.Azul", "C.Rojo", "C.Personal", "C.VerdeHolo"}},
			    {"personal", "C.ColorPersonal", EFX_COLORPICK, 0xFFD68F3E, -1, {NULL}, "color", 2},
			    {"parpadeo", "C.Parpadeo", EFX_SLIDER, 40, 0},
			    {"lineas", "C.Lineas", EFX_SLIDER, 60, 1},
			    {"marco", "C.MarcoHUD", EFX_BOOL, 1, 2},
			    {"modo", "C.ModoEntrada", EFX_LIST, 0, 3, {"C.Transformar", "C.Materializar"}}},
			   "effects/marco-hud.png", holo_derive},
	[EFX_NOCTURNA] = {"nocturna", "Efecto.Nocturna",
			  {{"verde", "C.Verde", EFX_SLIDER, 70, 0},
			   {"grano", "C.Grano", EFX_SLIDER, 45, 1},
			   {"vineta", "C.Vineta", EFX_SLIDER, 60, 2}}},
	[EFX_PIXELADO] = {"pixelado", "Efecto.Pixelado",
			  {{"tamano", "C.TamanoPixel", EFX_SLIDER, 50, 0},
			   {"forma", "C.Forma", EFX_LIST, 0, 1, {"C.Cuadrado", "C.Hexagono"}}}},
	[EFX_COLOR] = {"color", "Efecto.Color",
		       {{"preset", "C.Look", EFX_LIST, 0, 1,
			 {"C.Cine", "C.Frio", "C.Calido", "C.BN", "C.Sepia", "C.Tron"}},
			{"intensidad", "C.Intensidad", EFX_SLIDER, 80, 0}}},
	[EFX_TERMICA] = {"termica", "Efecto.Termica",
			 {{"paleta", "C.Paleta", EFX_LIST, 0, 0, {"C.Hierro", "C.Arcoiris", "C.BlancoCaliente"}},
			  {"contraste", "C.Contraste", EFX_SLIDER, 50, 1}}},
	[EFX_VINETA] = {"vineta", "Efecto.Vineta",
			{{"fuerza", "C.FuerzaVineta", EFX_SLIDER, 60, 0},
			 {"aberracion", "C.Aberracion", EFX_SLIDER, 40, 1},
			 {"color", "C.ColorVineta", EFX_COLORPICK, 0xFF000000, EFX_SLOT_COLA}}},
};
