/* EfectotronFX by DarthPoti - detector de momentos por imagen
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * C puro, sin OBS: compara un recuadro de la imagen (ya reducida a
 * EFX_AN_W x EFX_AN_H, RGBA) con referencias capturadas. Nunca lee la
 * memoria del juego: solo mira la imagen que ya ve OBS. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* resolucion de analisis: la fuente se reduce a esto antes de comparar */
#define EFX_AN_W 480
#define EFX_AN_H 270
/* cuanto se puede mover la referencia dentro del recuadro (px de analisis) */
#define EFX_AN_MARGIN 4

struct efx_ref {
	int w, h;
	uint8_t *rgb;   /* w*h*3 */
	float *gray;    /* w*h, ya sin media */
	float mean[3];  /* color medio 0..255 */
	float std;      /* contraste (desviacion del gris) */
	float norm;     /* raiz de la suma de cuadrados de gray */
};

/* recuadro normalizado 0..1 sobre la imagen */
struct efx_rect {
	float x, y, w, h;
};

/* rgb = w*h*3 bytes; se copia. false si el recuadro no tiene contraste */
bool efx_ref_init(struct efx_ref *r, int w, int h, const uint8_t *rgb);
void efx_ref_free(struct efx_ref *r);

/* recorta rect de una imagen RGBA EFX_AN_W x EFX_AN_H como referencia */
bool efx_ref_from_frame(struct efx_ref *r, const uint8_t *rgba, size_t linesize, struct efx_rect rect);

/* parecido 0..1 entre la referencia y la imagen en rect (+margen).
 * Combina forma (correlacion normalizada), contraste y color: un texto
 * desvaido de fondo o del color contrario no cuenta. */
float efx_ref_score(const struct efx_ref *r, const uint8_t *rgba, size_t linesize, struct efx_rect rect);

/* base64 para guardar referencias en el perfil (JSON) */
char *efx_b64_encode(const uint8_t *data, size_t n); /* malloc */
uint8_t *efx_b64_decode(const char *s, size_t *out_n); /* malloc */
