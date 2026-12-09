/* EfectotronFX by DarthPoti - herramienta para afinar el detector con clips.
 * Los fotogramas llegan en crudo RGBA 480x270 (ffmpeg -f rawvideo).
 *   detector_clips ref  <crudo> <fotograma> x y w h      -> "w h base64"
 *   detector_clips scan <archivo_ref> x y w h <crudo>... -> puntuacion por fotograma
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/detector.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FB ((size_t)EFX_AN_W * EFX_AN_H * 4)

static int read_frame(FILE *f, long idx, uint8_t *buf)
{
	if (idx >= 0 && fseek(f, (long)(idx * (long)FB), SEEK_SET) != 0)
		return 0;
	return fread(buf, 1, FB, f) == FB;
}

int main(int argc, char **argv)
{
	uint8_t *buf = malloc(FB);
	if (argc >= 8 && !strcmp(argv[1], "ref")) {
		FILE *f = fopen(argv[2], "rb");
		if (!f || !read_frame(f, atol(argv[3]), buf))
			return 1;
		struct efx_rect r = {(float)atof(argv[4]), (float)atof(argv[5]), (float)atof(argv[6]), (float)atof(argv[7])};
		struct efx_ref ref;
		if (!efx_ref_from_frame(&ref, buf, EFX_AN_W * 4, r))
			return 2;
		char *b = efx_b64_encode(ref.rgb, (size_t)ref.w * ref.h * 3);
		printf("%d %d %s\n", ref.w, ref.h, b);
		return 0;
	}
	if (argc >= 8 && !strcmp(argv[1], "scan")) {
		FILE *rf = fopen(argv[2], "r");
		static char line[1 << 20];
		struct efx_ref refs[16];
		int nref = 0;
		while (rf && nref < 16 && fgets(line, sizeof(line), rf)) {
			int w, h;
			char *b64 = malloc(strlen(line) + 1);
			if (sscanf(line, "%d %d %s", &w, &h, b64) == 3) {
				size_t n;
				uint8_t *rgb = efx_b64_decode(b64, &n);
				if (n == (size_t)w * h * 3 && efx_ref_init(&refs[nref], w, h, rgb))
					nref++;
				free(rgb);
			}
			free(b64);
		}
		struct efx_rect r = {(float)atof(argv[3]), (float)atof(argv[4]), (float)atof(argv[5]), (float)atof(argv[6])};
		for (int a = 7; a < argc; a++) {
			FILE *f = fopen(argv[a], "rb");
			long i = 0;
			while (f && read_frame(f, -1, buf)) {
				float best = 0;
				for (int k = 0; k < nref; k++) {
					float s = efx_ref_score(&refs[k], buf, EFX_AN_W * 4, r);
					if (s > best)
						best = s;
				}
				printf("%s %ld %.3f\n", argv[a], i++, best);
			}
			if (f)
				fclose(f);
		}
		return 0;
	}
	fprintf(stderr, "uso: ref|scan ...\n");
	return 1;
}
