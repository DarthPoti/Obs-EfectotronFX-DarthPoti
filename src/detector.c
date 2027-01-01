/* EfectotronFX by DarthPoti - detector de momentos por imagen
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "detector.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static inline float luma(const uint8_t *p)
{
	return 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2];
}

bool efx_ref_init(struct efx_ref *r, int w, int h, const uint8_t *rgb)
{
	memset(r, 0, sizeof(*r));
	if (w < 4 || h < 4 || w > EFX_AN_W || h > EFX_AN_H || !rgb)
		return false;
	size_t n = (size_t)w * h;
	r->rgb = malloc(n * 3);
	r->gray = malloc(n * sizeof(float));
	if (!r->rgb || !r->gray) {
		efx_ref_free(r);
		return false;
	}
	memcpy(r->rgb, rgb, n * 3);
	r->w = w;
	r->h = h;
	double sum = 0, c[3] = {0, 0, 0};
	for (size_t i = 0; i < n; i++) {
		r->gray[i] = luma(rgb + i * 3);
		sum += r->gray[i];
		for (int k = 0; k < 3; k++)
			c[k] += rgb[i * 3 + k];
	}
	float m = (float)(sum / n);
	double ss = 0;
	for (size_t i = 0; i < n; i++) {
		r->gray[i] -= m;
		ss += (double)r->gray[i] * r->gray[i];
	}
	for (int k = 0; k < 3; k++)
		r->mean[k] = (float)(c[k] / n);
	r->norm = (float)sqrt(ss);
	r->std = (float)sqrt(ss / n);
	if (r->std < 4.0f) { /* recuadro liso: no sirve para reconocer nada */
		efx_ref_free(r);
		return false;
	}
	return true;
}

void efx_ref_free(struct efx_ref *r)
{
	free(r->rgb);
	free(r->gray);
	memset(r, 0, sizeof(*r));
}

static void rect_px(struct efx_rect rect, int *x, int *y, int *w, int *h)
{
	*x = (int)lroundf(rect.x * EFX_AN_W);
	*y = (int)lroundf(rect.y * EFX_AN_H);
	*w = (int)lroundf(rect.w * EFX_AN_W);
	*h = (int)lroundf(rect.h * EFX_AN_H);
}

bool efx_ref_from_frame(struct efx_ref *r, const uint8_t *rgba, size_t linesize, struct efx_rect rect)
{
	int x, y, w, h;
	rect_px(rect, &x, &y, &w, &h);
	if (x < 0 || y < 0 || w < 4 || h < 4 || x + w > EFX_AN_W || y + h > EFX_AN_H)
		return false;
	uint8_t *rgb = malloc((size_t)w * h * 3);
	if (!rgb)
		return false;
	for (int j = 0; j < h; j++) {
		const uint8_t *src = rgba + (size_t)(y + j) * linesize + (size_t)x * 4;
		uint8_t *dst = rgb + (size_t)j * w * 3;
		for (int i = 0; i < w; i++) {
			dst[i * 3 + 0] = src[i * 4 + 0];
			dst[i * 3 + 1] = src[i * 4 + 1];
			dst[i * 3 + 2] = src[i * 4 + 2];
		}
	}
	bool ok = efx_ref_init(r, w, h, rgb);
	free(rgb);
	return ok;
}

/* por debajo de esto en la busqueda gruesa no puede ser el cartel */
#define COARSE_MIN 0.30f

/* correlacion normalizada con la esquina en (x, y), mirando un pixel de cada
 * step en cada eje. -1 si se sale de la imagen o no hay contraste */
static float ncc_at(const struct efx_ref *r, const uint8_t *rgba, size_t linesize, int x, int y, int step, float *std)
{
	if (x < 0 || y < 0 || x + r->w > EFX_AN_W || y + r->h > EFX_AN_H)
		return -1.0f;
	double s = 0, ss = 0, sr = 0, g1 = 0, g2 = 0;
	size_t n = 0;
	for (int j = 0; j < r->h; j += step) {
		const uint8_t *p = rgba + (size_t)(y + j) * linesize + (size_t)x * 4;
		const float *g = r->gray + (size_t)j * r->w;
		float ls = 0, lss = 0, lsr = 0, lg = 0, lgg = 0;
		for (int i = 0; i < r->w; i += step) {
			float v = luma(p + i * 4);
			ls += v;
			lss += v * v;
			lsr += v * g[i];
			lg += g[i];
			lgg += g[i] * g[i];
			n++;
		}
		s += ls;
		ss += lss;
		sr += lsr;
		g1 += lg;
		g2 += lgg;
	}
	double var = ss - s * s / n, gvar = g2 - g1 * g1 / n;
	if (var < 1e-3 || gvar < 1e-3)
		return -1.0f;
	*std = (float)sqrt(var / n);
	return (float)((sr - s * g1 / n) / sqrt(var * gvar));
}

float efx_ref_score(const struct efx_ref *r, const uint8_t *rgba, size_t linesize, struct efx_rect rect)
{
	if (!r || !r->gray || !rgba)
		return 0.0f;
	int x0, y0, w, h;
	rect_px(rect, &x0, &y0, &w, &h);
	(void)w;
	(void)h;
	const int tw = r->w, th = r->h;
	const size_t n = (size_t)tw * th;
	float best = -1.0f, std = 0.0f, bstd = 0.0f;
	int bx = 0, by = 0;

	/* 1) busqueda gruesa: posiciones de 2 en 2 y uno de cada cuatro pixeles */
	for (int dy = -EFX_AN_MARGIN; dy <= EFX_AN_MARGIN; dy += 2)
		for (int dx = -EFX_AN_MARGIN; dx <= EFX_AN_MARGIN; dx += 2) {
			float c = ncc_at(r, rgba, linesize, x0 + dx, y0 + dy, 2, &std);
			if (c > best) {
				best = c;
				bstd = std;
				bx = x0 + dx;
				by = y0 + dy;
			}
		}
	/* 2) solo si se parece algo: la mejor posicion y sus vecinas, enteras */
	if (best >= COARSE_MIN) {
		const int cx = bx, cy = by;
		best = -1.0f;
		for (int y = cy - 1; y <= cy + 1; y++)
			for (int x = cx - 1; x <= cx + 1; x++) {
				if (abs(x - x0) > EFX_AN_MARGIN || abs(y - y0) > EFX_AN_MARGIN)
					continue;
				float c = ncc_at(r, rgba, linesize, x, y, 1, &std);
				if (c > best) {
					best = c;
					bstd = std;
					bx = x;
					by = y;
				}
			}
	}
	if (best <= 0.0f)
		return 0.0f;

	/* contraste: un texto desvaido (de fondo) no es el momento */
	float ratio = bstd / r->std;
	if (ratio > 1.0f)
		ratio = 1.0f / ratio;
	float fc = ratio >= 0.6f ? 1.0f : ratio / 0.6f;

	/* color medio: "VICTORIA" verde y "DERROTA" roja no se confunden */
	double c[3] = {0, 0, 0};
	for (int j = 0; j < th; j++) {
		const uint8_t *p = rgba + (size_t)(by + j) * linesize + (size_t)bx * 4;
		for (int i = 0; i < tw; i++, p += 4)
			for (int k = 0; k < 3; k++)
				c[k] += p[k];
	}
	double d = 0;
	for (int k = 0; k < 3; k++) {
		double e = c[k] / n - r->mean[k];
		d += e * e;
	}
	d = sqrt(d);
	float fcol = d <= 30.0 ? 1.0f : d >= 120.0 ? 0.0f : (float)(1.0 - (d - 30.0) / 90.0);
	return best * fc * fcol;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

char *efx_b64_encode(const uint8_t *data, size_t n)
{
	size_t out_n = (n + 2) / 3 * 4;
	char *out = malloc(out_n + 1);
	if (!out)
		return NULL;
	size_t o = 0;
	for (size_t i = 0; i < n; i += 3) {
		uint32_t v = (uint32_t)data[i] << 16;
		if (i + 1 < n)
			v |= (uint32_t)data[i + 1] << 8;
		if (i + 2 < n)
			v |= data[i + 2];
		out[o++] = B64[(v >> 18) & 63];
		out[o++] = B64[(v >> 12) & 63];
		out[o++] = i + 1 < n ? B64[(v >> 6) & 63] : '=';
		out[o++] = i + 2 < n ? B64[v & 63] : '=';
	}
	out[o] = 0;
	return out;
}

static int b64v(char c)
{
	const char *p = c ? strchr(B64, c) : NULL;
	return p ? (int)(p - B64) : -1;
}

uint8_t *efx_b64_decode(const char *s, size_t *out_n)
{
	*out_n = 0;
	if (!s)
		return NULL;
	size_t len = strlen(s);
	uint8_t *out = malloc(len / 4 * 3 + 3);
	if (!out)
		return NULL;
	size_t o = 0;
	uint32_t acc = 0;
	int bits = 0;
	for (size_t i = 0; i < len; i++) {
		int v = b64v(s[i]);
		if (v < 0)
			continue; /* '=', saltos de linea... */
		acc = (acc << 6) | (uint32_t)v;
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			out[o++] = (uint8_t)((acc >> bits) & 0xFF);
		}
	}
	*out_n = o;
	return out;
}
