/* EfectotronFX by DarthPoti - prueba con libobs real (Linux, sin interfaz)
 * Crea una escena con un fondo partido rojo/azul, le pone el filtro
 * EfectotronFX (CRT) y comprueba leyendo pixeles que el efecto entra, sale,
 * dispara y se activa solo en directo. Mide tambien lo que cuesta.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <obs.h>
#include <obs-module.h>
#include <util/platform.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <stdlib.h>
#include <unistd.h>

static int warnings = 0;
static int moments_seen = 0, captures_seen = 0, ignored_seen = 0;
static obs_source_t *clip_media = NULL; /* clip en marcha: el registro dice en que segundo va */
static void log_handler(int lvl, const char *fmt, va_list args, void *p)
{
	char buf[4096];
	(void)p;
	vsnprintf(buf, sizeof(buf), fmt, args);
	if (lvl <= LOG_WARNING && (strstr(buf, "fectotronFX") || strstr(buf, "effect") || strstr(buf, "shader"))) {
		warnings++;
		printf("AVISO: %s\n", buf);
	} else if (strstr(buf, "EfectotronFX")) {
		if (clip_media)
			printf("[clip %.2f s] ", obs_source_media_get_time(clip_media) / 1000.0);
		printf("%s\n", buf);
		if (strstr(buf, "momento "))
			moments_seen++;
		if (strstr(buf, "ignorado"))
			ignored_seen++;
		if (strstr(buf, "referencia capturada"))
			captures_seen++;
	}
}

/* fuente de prueba: rectangulo de color; "partido" = mitad roja, mitad azul */
struct tsrc { uint32_t w, h; bool split; uint32_t color; };
static const char *ts_name(void *u) { (void)u; return "prueba"; }
static void *ts_create(obs_data_t *s, obs_source_t *src)
{
	(void)src;
	struct tsrc *t = bzalloc(sizeof(*t));
	t->w = (uint32_t)obs_data_get_int(s, "w");
	t->h = (uint32_t)obs_data_get_int(s, "h");
	t->split = obs_data_get_bool(s, "split");
	t->color = (uint32_t)obs_data_get_int(s, "color");
	return t;
}
static void ts_destroy(void *d) { bfree(d); }
static void ts_update(void *d, obs_data_t *s)
{
	struct tsrc *t = d;
	t->split = obs_data_get_bool(s, "split");
	t->color = (uint32_t)obs_data_get_int(s, "color");
}
static uint32_t ts_w(void *d) { return ((struct tsrc *)d)->w; }
static uint32_t ts_h(void *d) { return ((struct tsrc *)d)->h; }
static void rect(gs_effect_t *solid, uint32_t argb, float x, float y, float w, float h)
{
	struct vec4 c;
	vec4_from_rgba(&c, argb);
	gs_effect_set_vec4(gs_effect_get_param_by_name(solid, "color"), &c);
	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.0f);
	while (gs_effect_loop(solid, "Solid"))
		gs_draw_sprite(NULL, 0, (uint32_t)w, (uint32_t)h);
	gs_matrix_pop();
}
static void ts_render(void *d, gs_effect_t *e)
{
	struct tsrc *t = d;
	(void)e;
	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	if (t->split) {
		rect(solid, 0xFF0000FF, 0, 0, t->w / 2.0f, t->h); /* rojo (formato ABGR) */
		rect(solid, 0xFFFF0000, t->w / 2.0f, 0, t->w / 2.0f, t->h); /* azul */
	} else {
		rect(solid, t->color, 0, 0, t->w, t->h);
	}
}
static struct obs_source_info ts_info = {
	.id = "prueba_color", .type = OBS_SOURCE_TYPE_INPUT, .output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW,
	.get_name = ts_name, .create = ts_create, .destroy = ts_destroy, .update = ts_update,
	.get_width = ts_w, .get_height = ts_h, .video_render = ts_render,
};

static obs_source_t *color_src(const char *name, int w, int h, bool split, uint32_t color)
{
	obs_data_t *s = obs_data_create();
	obs_data_set_int(s, "w", w);
	obs_data_set_int(s, "h", h);
	obs_data_set_bool(s, "split", split);
	obs_data_set_int(s, "color", color);
	obs_source_t *src = obs_source_create("prueba_color", name, s, NULL);
	obs_data_release(s);
	return src;
}

/* renderiza la escena y devuelve el pixel (x,y) como 0xRRGGBB */
static uint8_t frame[1920 * 1080 * 4];
static void grab(obs_source_t *scene)
{
	obs_enter_graphics();
	gs_texrender_t *tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_stagesurf_t *st = gs_stagesurface_create(1920, 1080, GS_RGBA);
	if (gs_texrender_begin(tr, 1920, 1080)) {
		struct vec4 z;
		vec4_zero(&z);
		gs_clear(GS_CLEAR_COLOR, &z, 0, 0);
		gs_ortho(0, 1920, 0, 1080, -100, 100);
		obs_source_video_render(scene);
		gs_texrender_end(tr);
	}
	gs_stage_texture(st, gs_texrender_get_texture(tr));
	uint8_t *data;
	uint32_t ls;
	if (gs_stagesurface_map(st, &data, &ls)) {
		for (int y = 0; y < 1080; y++)
			memcpy(frame + y * 1920 * 4, data + y * ls, 1920 * 4);
		gs_stagesurface_unmap(st);
	}
	gs_stagesurface_destroy(st);
	gs_texrender_destroy(tr);
	obs_leave_graphics();
}
static const char *shots_dir = NULL;
static void save_shot(const char *name)
{
	if (!shots_dir)
		return;
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s.ppm", shots_dir, name);
	FILE *f = fopen(path, "wb");
	if (!f)
		return;
	fprintf(f, "P6\n1920 1080\n255\n");
	for (int i = 0; i < 1920 * 1080; i++)
		fwrite(frame + i * 4, 1, 3, f);
	fclose(f);
}

static void px(int x, int y, int *r, int *g, int *b)
{
	uint8_t *p = frame + (y * 1920 + x) * 4;
	*r = p[0];
	*g = p[1];
	*b = p[2];
}


static int fails = 0;
#define CHECK(c, ...) do { if (c) { printf("ok: " __VA_ARGS__); printf("\n"); } else { printf("FALLO: " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void click(obs_source_t *filter, const char *name)
{
	obs_properties_t *props = obs_source_properties(filter);
	obs_property_t *p = obs_properties_get(props, name);
	if (!p)
		printf("FALLO: no existe el boton %s\n", name), fails++;
	else
		obs_property_button_clicked(p, filter);
	obs_properties_destroy(props);
}

static void upd_bool(obs_source_t *f, const char *k, bool v)
{
	obs_data_t *s = obs_data_create();
	obs_data_set_bool(s, k, v);
	obs_source_update(f, s);
	obs_data_release(s);
}

static void upd_double(obs_source_t *f, const char *k, double v)
{
	obs_data_t *s = obs_data_create();
	obs_data_set_double(s, k, v);
	obs_source_update(f, s);
	obs_data_release(s);
}

/* esquina del fondo: con CRT queda fuera del tubo (transparente = negro aqui) */
static int corner_red(void)
{
	int r, g, b;
	px(4, 4, &r, &g, &b);
	return r;
}

/* lineas de barrido: diferencia de brillo entre filas vecinas en el centro */
static int scan_diff(void)
{
	int mx = 0, mn = 255;
	for (int y = 530; y < 536; y++) {
		int r, g, b;
		px(480, y, &r, &g, &b);
		if (r > mx) mx = r;
		if (r < mn) mn = r;
	}
	return mx - mn;
}

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "uso: harness modulo.so carpeta_data [capturas]\n");
		return 2;
	}
	base_set_log_handler(log_handler, NULL);
	if (argc > 3)
		shots_dir = argv[3];
	char cfg[256];
	snprintf(cfg, sizeof(cfg), "/tmp/efx-prueba-%d", (int)getpid());
	if (!obs_startup("es-ES", cfg, NULL)) { printf("obs_startup fallo\n"); return 1; }
	struct obs_video_info ovi = {0};
	ovi.graphics_module = "libobs-opengl";
	ovi.fps_num = 30; ovi.fps_den = 1;
	ovi.base_width = ovi.output_width = 1920;
	ovi.base_height = ovi.output_height = 1080;
	ovi.output_format = VIDEO_FORMAT_NV12;
	ovi.adapter = 0; ovi.gpu_conversion = true;
	ovi.colorspace = VIDEO_CS_709; ovi.range = VIDEO_RANGE_PARTIAL;
	ovi.scale_type = OBS_SCALE_BICUBIC;
	int vr = obs_reset_video(&ovi);
	if (vr != OBS_VIDEO_SUCCESS) { printf("obs_reset_video fallo (%d)\n", vr); return 1; }
	struct obs_audio_info ai = {48000, SPEAKERS_STEREO};
	obs_reset_audio(&ai); /* sin audio, la fuente multimedia de los clips se cae */
	obs_register_source(&ts_info);

	obs_module_t *mod = NULL;
	int r = obs_open_module(&mod, argv[1], argv[2]);
	if (r != MODULE_SUCCESS || !obs_init_module(mod)) { printf("no se pudo cargar el modulo (%d)\n", r); return 1; }
	printf("modulo cargado: %s\n", obs_source_get_display_name("efectotronfx_filter"));

	obs_scene_t *scene = obs_scene_create("Escena");
	obs_source_t *scene_src = obs_scene_get_source(scene);
	obs_source_t *fondo = color_src("Fondo", 1920, 1080, true, 0);
	obs_scene_add(scene, fondo);
	obs_set_output_source(0, scene_src);

	obs_source_t *f = NULL;
	if (getenv("EFX_CLIPS"))
		goto clips;

	/* sin filtro: referencia */
	os_sleep_ms(300);
	grab(scene_src);
	CHECK(corner_red() > 240, "sin filtro la esquina es roja (%d)", corner_red());

	/* ---- 1) filtro nuevo: activo desde el principio ---- */
	obs_data_t *fs = obs_data_create();
	obs_data_set_int(fs, "efecto", 0); /* CRT (de serie viene "Ninguno") */
	f = obs_source_create("efectotronfx_filter", "EfectotronFX", fs, NULL);
	obs_data_release(fs);
	obs_source_filter_add(fondo, f);
	os_sleep_ms(500);
	grab(scene_src);
	save_shot("1-crt-activo");
	CHECK(corner_red() < 20, "CRT activo: la esquina queda fuera del tubo (%d)", corner_red());
	CHECK(scan_diff() > 15, "CRT activo: se ven lineas de barrido (diferencia %d)", scan_diff());
	CHECK(warnings == 0, "el efecto compila sin avisos");

	/* ---- 2) desactivar: sale con transicion y vuelve la imagen original ---- */
	click(f, "probar_off");
	os_sleep_ms(150);
	grab(scene_src);
	int mid = corner_red();
	save_shot("2-saliendo");
	os_sleep_ms(700);
	grab(scene_src);
	CHECK(mid > 5 && mid < 250, "a mitad de la salida la mezcla es parcial (%d)", mid);
	CHECK(corner_red() > 240 && scan_diff() < 4, "desactivado: imagen original (esquina %d, lineas %d)", corner_red(), scan_diff());

	/* ---- 3) disparo de 1 s: entra, dura y sale solo ---- */
	upd_double(f, "disparo_s", 2.0);
	click(f, "probar_disparo");
	os_sleep_ms(800); /* 400 ms de entrada + algo (disparo de 2 s en total) */
	grab(scene_src);
	CHECK(corner_red() < 20, "disparo: el efecto esta puesto (%d)", corner_red());
	/* 1 s de disparo + 400 ms de salida: se espera hasta 4 s (CI lento) */
	uint64_t ts = os_gettime_ns();
	for (int i = 0; i < 40; i++) {
		os_sleep_ms(100);
		grab(scene_src);
		if (corner_red() > 240)
			break;
	}
	double gone = (os_gettime_ns() - ts) / 1e6 + 800.0;
	CHECK(corner_red() > 240 && gone > 1700.0, "disparo: se ha ido solo a los %.0f ms (%d)", gone, corner_red());

	/* ---- 4) coste: escena con y sin efecto ---- */
	uint64_t t0 = os_gettime_ns();
	for (int i = 0; i < 30; i++)
		grab(scene_src);
	double off_ms = (os_gettime_ns() - t0) / 30e6;
	click(f, "probar_on");
	os_sleep_ms(600);
	t0 = os_gettime_ns();
	for (int i = 0; i < 30; i++)
		grab(scene_src);
	double on_ms = (os_gettime_ns() - t0) / 30e6;
	printf("coste por fotograma 1080p (render + lectura, software): apagado %.2f ms, CRT %.2f ms, efecto %.2f ms\n",
	       off_ms, on_ms, on_ms - off_ms);

	/* ---- 5) solo en directo ---- */
	upd_bool(f, "solo_en_directo", true);
	os_sleep_ms(600);
	grab(scene_src);
	CHECK(corner_red() < 20, "solo en directo: la escena esta en directo y el efecto se ve (%d)", corner_red());
	obs_set_output_source(0, NULL);
	os_sleep_ms(800);
	grab(scene_src);
	CHECK(corner_red() > 240, "solo en directo: al salir de directo el efecto se va (%d)", corner_red());
	obs_set_output_source(0, scene_src);
	os_sleep_ms(800);
	grab(scene_src);
	CHECK(corner_red() < 20, "solo en directo: al volver a directo entra otra vez (%d)", corner_red());

	/* ---- 6) ojo: apagar y encender ---- */
	obs_source_set_enabled(f, false);
	os_sleep_ms(200);
	grab(scene_src);
	CHECK(corner_red() > 240, "ojo apagado: imagen original (%d)", corner_red());
	obs_source_set_enabled(f, true);
	os_sleep_ms(100);
	grab(scene_src);
	int entering = corner_red();
	os_sleep_ms(600);
	grab(scene_src);
	CHECK(entering > 5 && corner_red() < 20, "ojo encendido: entra con transicion (%d -> %d)", entering, corner_red());


	/* ---- 8) galeria: cada efecto compila y cambia la imagen ---- */
	{
		static const char *ids[] = {"crt", "vhs", "glitch", "cristal", "holograma",
					    "nocturna", "pixelado", "color", "termica", "vineta"};
		obs_source_t *img = NULL;
		const char *img_path = getenv("EFX_IMAGEN");
		if (img_path) {
			obs_module_t *im = NULL;
			if (obs_open_module(&im, "/usr/lib/x86_64-linux-gnu/obs-plugins/image-source.so",
					    "/usr/share/obs/obs-plugins/image-source") == MODULE_SUCCESS &&
			    obs_init_module(im)) {
				obs_data_t *is = obs_data_create();
				obs_data_set_string(is, "file", img_path);
				img = obs_source_create("image_source", "Imagen", is, NULL);
				obs_data_release(is);
			}
		}
		obs_source_t *base = img ? img : color_src("Fondo2", 1920, 1080, true, 0);
		obs_scene_t *sc2 = obs_scene_create("Galeria");
		obs_source_t *sc2_src = obs_scene_get_source(sc2);
		/* detras, un fondo de colores: asi se ven los efectos con transparencia (holograma) */
		obs_source_t *detras = color_src("Detras", 1920, 1080, false, 0xFF4A2E2A); /* morado oscuro (ABGR) */
		obs_scene_add(sc2, detras);
		obs_sceneitem_t *it2 = obs_scene_add(sc2, base);
		if (img) {
			struct vec2 sc;
			os_sleep_ms(500);
			uint32_t w = obs_source_get_width(img);
			float k = w ? 1920.0f / (float)w : 1.0f;
			vec2_set(&sc, k, k);
			obs_sceneitem_set_scale(it2, &sc);
		}
		obs_set_output_source(0, sc2_src);
		os_sleep_ms(300);
		grab(sc2_src);
		static uint8_t ref[1920 * 1080 * 4];
		memcpy(ref, frame, sizeof(ref));
		save_shot("galeria-0-original");
		obs_source_t *g = obs_source_create("efectotronfx_filter", "Galeria", NULL, NULL);
		obs_source_filter_add(base, g);
		for (int i = 0; i < 10; i++) {
			int w0 = warnings;
			obs_data_t *s = obs_data_create();
			obs_data_set_int(s, "efecto", i);
			obs_data_set_int(s, "entrada_ms", 0);
			obs_source_update(g, s);
			obs_data_release(s);
			os_sleep_ms(400);
			grab(sc2_src);
			long long diff = 0;
			for (int k = 0; k < 1920 * 1080 * 4; k += 4 * 7)
				diff += abs((int)frame[k] - (int)ref[k]) + abs((int)frame[k + 1] - (int)ref[k + 1]) +
					abs((int)frame[k + 2] - (int)ref[k + 2]);
			char name[64];
			snprintf(name, sizeof(name), "galeria-%d-%s", i + 1, ids[i]);
			save_shot(name);
			/* EFX_MINIATURAS: 24 fotogramas a 12 fps para la tira de la galeria */
			if (getenv("EFX_MINIATURAS")) {
				for (int k = 0; k < 24; k++) {
					grab(sc2_src);
					snprintf(name, sizeof(name), "mini-%s-%02d", ids[i], k);
					save_shot(name);
					os_sleep_ms(83);
				}
			}
			CHECK(warnings == w0 && diff > 100000, "efecto %s: compila y cambia la imagen (diferencia %lld)", ids[i], diff);
		}
		obs_source_filter_remove(base, g);
		obs_source_release(g);
		obs_set_output_source(0, NULL);
		obs_source_release(base);
		obs_source_release(detras);
		obs_scene_release(sc2);
	}


	/* ---- 8b) tiempo minimo entre efectos ---- */
	{
		obs_set_output_source(0, scene_src);
		obs_data_t *s = obs_data_create();
		obs_data_set_bool(s, "pausa_on", true);
		obs_data_set_double(s, "pausa_s", 3.0);
		obs_data_set_double(s, "disparo_s", 1.0);
		obs_data_set_bool(s, "solo_en_directo", false);
		obs_source_update(f, s);
		obs_data_release(s);
		click(f, "probar_off");
		os_sleep_ms(1500);
		click(f, "probar_disparo");
		os_sleep_ms(200);
		click(f, "probar_disparo");
		os_sleep_ms(200);
		CHECK(ignored_seen == 1, "tiempo mínimo: el segundo disparo seguido se ignora (%d)", ignored_seen);
		os_sleep_ms(3200);
		click(f, "probar_disparo");
		os_sleep_ms(200);
		CHECK(ignored_seen == 1, "tiempo mínimo: pasado el tiempo vuelve a lanzarse (%d)", ignored_seen);
		upd_bool(f, "pausa_on", false);
		os_sleep_ms(1500);
	}

	/* ---- 9) combo: CRT + termica cambia el centro respecto a CRT solo ---- */
	{
		int r0, g0, b0, r1, g1, b1;
		obs_set_output_source(0, scene_src);
		upd_bool(f, "solo_en_directo", false);
		click(f, "probar_on");
		os_sleep_ms(600);
		grab(scene_src);
		px(480, 540, &r0, &g0, &b0);
		obs_data_t *s = obs_data_create();
		obs_data_set_int(s, "efecto_2", 8); /* termica */
		obs_source_update(f, s);
		obs_data_release(s);
		os_sleep_ms(300);
		grab(scene_src);
		save_shot("9-combo-crt-termica");
		px(480, 540, &r1, &g1, &b1);
		int d = abs(r1 - r0) + abs(g1 - g0) + abs(b1 - b0);
		CHECK(d > 40 && corner_red() < 20 && warnings == 0,
		      "combo CRT + térmica: se aplican los dos (cambio %d, esquina %d)", d, corner_red());
		s = obs_data_create();
		obs_data_set_int(s, "efecto_2", -1);
		obs_data_set_int(s, "efecto", -1); /* Ninguno */
		obs_source_update(f, s);
		obs_data_release(s);
		os_sleep_ms(300);
		grab(scene_src);
		CHECK(corner_red() > 240, "efecto fijo «Ninguno»: imagen normal (%d)", corner_red());
	}

	/* ---- 10) asistente + momento: captura una referencia y el momento salta ---- */
	{
		obs_data_t *s = obs_data_create();
		obs_data_set_bool(s, "cap_ver", true);
		obs_data_set_bool(s, "momentos", true);
		obs_data_set_string(s, "juego", "otro"); /* que no salte mientras se captura */
		obs_data_set_string(s, "cap_perfil", "");
		obs_data_set_string(s, "cap_nombre", "Juego de prueba");
		obs_data_set_int(s, "cap_momento", 0); /* ronda ganada */
		obs_data_set_double(s, "cap_x", 40.0);
		obs_data_set_double(s, "cap_y", 40.0);
		obs_data_set_double(s, "cap_w", 20.0);
		obs_data_set_double(s, "cap_h", 20.0);
		obs_data_set_int(s, "m_ronda_ganada_ef1", 0); /* CRT */
		obs_data_set_double(s, "m_ronda_ganada_dur", 2.0);
		obs_data_set_double(s, "m_espera", 1.0);
		obs_data_set_double(s, "m_espera_ronda", 0.0);
		obs_source_update(f, s);
		obs_data_release(s);
		os_sleep_ms(800);
		click(f, "cap_capturar");
		CHECK(captures_seen == 1, "asistente: referencia capturada (%d)", captures_seen);
		obs_data_t *fsets = obs_source_get_settings(f);
		const char *pid = obs_data_get_string(fsets, "cap_perfil");
		CHECK(!strcmp(pid, "juego-de-prueba"), "asistente: perfil creado (%s)", pid);
		obs_data_release(fsets);
		upd_bool(f, "cap_ver", false);
		/* sin el dibujo: no salta */
		obs_data_t *cs = obs_data_create();
		obs_data_set_bool(cs, "split", false);
		obs_data_set_int(cs, "color", 0xFF808080);
		obs_source_update(fondo, cs);
		obs_data_release(cs);
		/* la muestra en camino aun tiene el dibujo: que se vacie antes de activar el perfil */
		os_sleep_ms(300);
		s = obs_data_create();
		obs_data_set_string(s, "juego", "juego-de-prueba");
		obs_source_update(f, s);
		obs_data_release(s);
		os_sleep_ms(1500);
		int before = moments_seen;
		CHECK(before == 0, "momento: con la imagen lisa no salta (%d)", before);
		/* vuelve el dibujo: salta y se ve el efecto del momento */
		cs = obs_data_create();
		obs_data_set_bool(cs, "split", true);
		obs_source_update(fondo, cs);
		obs_data_release(cs);
		int seen_fx = 0;
		for (int i = 0; i < 30 && !seen_fx; i++) {
			os_sleep_ms(100);
			grab(scene_src);
			seen_fx = moments_seen > 0 && corner_red() < 20;
		}
		save_shot("10-momento");
		CHECK(moments_seen == 1 && seen_fx, "momento: salta una vez y se ve su efecto (%d)", moments_seen);
		os_sleep_ms(3500);
		grab(scene_src);
		CHECK(moments_seen == 1 && corner_red() > 240,
		      "momento: el efecto se va solo y no se repite mientras sigue en pantalla (%d, %d)", moments_seen,
		      corner_red());
		/* exportar e importar */
		char path[300];
		snprintf(path, sizeof(path), "%s/exportado.json", cfg);
		s = obs_data_create();
		obs_data_set_string(s, "exp_perfil", "juego-de-prueba");
		obs_data_set_string(s, "exp_ruta", path);
		obs_data_set_string(s, "imp_ruta", path);
		obs_source_update(f, s);
		obs_data_release(s);
		click(f, "exp_boton");
		CHECK(os_file_exists(path), "exportar: archivo creado");
		click(f, "imp_boton");
		obs_properties_t *props = obs_source_properties(f);
		obs_property_t *jl = obs_properties_get(props, "juego");
		size_t nj = jl ? obs_property_list_item_count(jl) : 0;
		obs_properties_destroy(props);
		CHECK(nj >= 3, "importar: el perfil está en la lista de juegos (%zu opciones)", nj);

		/* 10b) ajustes propios de cada momento: holograma verde al ganar, rojo al perder */
		s = obs_data_create();
		obs_data_set_string(s, "juego", "otro");
		obs_data_set_int(s, "m_ronda_ganada_ef1", 4); /* holograma */
		obs_data_set_int(s, "m_ronda_ganada_holograma_color", 3); /* verde */
		obs_data_set_int(s, "m_ronda_ganada_holograma_modo", 0);
		obs_data_set_double(s, "m_ronda_ganada_dur", 3.0);
		obs_data_set_int(s, "m_derrota_ef1", 4); /* holograma, rojo de serie al perder */
		obs_data_set_double(s, "m_derrota_dur", 3.0);
		obs_source_update(f, s);
		obs_data_release(s);
		os_sleep_ms(300); /* OBS aplica los ajustes en el siguiente fotograma */
		cs = obs_data_create();
		obs_data_set_bool(cs, "split", false);
		obs_data_set_int(cs, "color", 0xFFC0C0C0);
		obs_source_update(fondo, cs);
		obs_data_release(cs);
		props = obs_source_properties(f);
		fsets = obs_source_get_settings(f);
		obs_properties_apply_settings(props, fsets);
		bool vis_g = obs_property_visible(obs_properties_get(props, "m_ronda_ganada_holograma_color"));
		bool vis_p = obs_property_visible(obs_properties_get(props, "m_ronda_perdida_holograma_color"));
		CHECK(vis_g && !vis_p, "momentos: cada uno enseña los ajustes de sus efectos (%d %d)", vis_g, vis_p);
		CHECK(obs_data_get_int(fsets, "m_derrota_holograma_color") == 1, "momentos: holograma rojo de serie al perder");
		obs_data_release(fsets);
		obs_properties_destroy(props);
		long sum[2][3] = {{0}};
		const char *probar[2] = {"m_ronda_ganada_probar", "m_derrota_probar"};
		for (int t = 0; t < 2; t++) {
			click(f, probar[t]);
			os_sleep_ms(800);
			/* varios fotogramas: el holograma tiene caidas de parpadeo */
			for (int fr = 0; fr < 6; fr++) {
				os_sleep_ms(120);
				grab(scene_src);
				if (fr == 0)
					save_shot(t ? "10b-derrota-rojo" : "10b-ronda-verde");
				for (int y = 100; y < 1000; y += 20)
					for (int x = 100; x < 1800; x += 20) {
						int r, g, b;
						px(x, y, &r, &g, &b);
						sum[t][0] += r, sum[t][1] += g, sum[t][2] += b;
					}
			}
			os_sleep_ms(2600);
		}
		CHECK(sum[0][1] > sum[0][0] && sum[1][0] > sum[1][1],
		      "momentos: holograma verde al ganar (r %ld g %ld) y rojo al perder (r %ld g %ld)", sum[0][0],
		      sum[0][1], sum[1][0], sum[1][1]);
		upd_bool(f, "momentos", false);
	}

clips:
	/* ---- 11) (local) clips de un juego: EFX_CLIPS="a.mp4:b.mp4" ---- */
	if (getenv("EFX_CLIPS")) {
		/* peor caso: el holograma de ronda sigue puesto cuando llega el cartel
		 * de la partida, y con tiempo minimo entre efectos */
		obs_module_t *fm = NULL;
		if (obs_open_module(&fm, "/usr/lib/x86_64-linux-gnu/obs-plugins/obs-ffmpeg.so",
				    "/usr/share/obs/obs-plugins/obs-ffmpeg") == MODULE_SUCCESS)
			obs_init_module(fm);
		char *list = strdup(getenv("EFX_CLIPS"));
		for (char *clip = strtok(list, ":"); clip; clip = strtok(NULL, ":")) {
			obs_scene_t *sc = obs_scene_create("Clip");
			obs_source_t *sc_src = obs_scene_get_source(sc);
			obs_data_t *ms = obs_data_create();
			obs_data_set_string(ms, "local_file", clip);
			obs_data_set_bool(ms, "is_local_file", true);
			obs_source_t *media = obs_source_create("ffmpeg_source", "Juego", ms, NULL);
			obs_data_release(ms);
			obs_scene_add(sc, media);
			obs_data_t *es = obs_data_create();
			obs_data_set_bool(es, "momentos", true);
			obs_data_set_bool(es, "pausa_on", true);
			obs_data_set_double(es, "pausa_s", 10.0);
			const char *ids[4] = {"ronda_ganada", "ronda_perdida", "victoria", "derrota"};
			for (int i = 0; i < 4; i++) {
				char key[64];
				snprintf(key, sizeof(key), "m_%s_ef1", ids[i]);
				obs_data_set_int(es, key, 4); /* holograma */
				snprintf(key, sizeof(key), "m_%s_dur", ids[i]);
				obs_data_set_double(es, key, 6.0);
			}
			obs_source_t *ef = obs_source_create("efectotronfx_filter", "Momentos", es, NULL);
			obs_data_release(es);
			obs_source_filter_add(media, ef);
			obs_set_output_source(0, sc_src);
			int m0 = moments_seen;
			printf("--- clip %s\n", clip);
			os_sleep_ms(500);
			clip_media = media;
			os_sleep_ms((uint32_t)obs_source_media_get_duration(media));
			clip_media = NULL;
			printf("--- momentos en el clip: %d\n", moments_seen - m0);
			obs_set_output_source(0, NULL);
			obs_source_filter_remove(media, ef);
			obs_source_release(ef);
			obs_source_release(media);
			obs_scene_release(sc);
		}
		free(list);
	}

	/* ---- 7) quitar el filtro y cerrar sin colgarse ---- */
	if (f)
		obs_source_filter_remove(fondo, f);
	obs_source_release(f);
	obs_set_output_source(0, NULL);
	obs_source_release(fondo);
	obs_scene_release(scene);
	os_sleep_ms(200);
	obs_shutdown();
	CHECK(warnings == 0, "sin avisos en todo el recorrido (%d)", warnings);
	printf(fails ? "\n%d FALLOS\n" : "\nTODO OK\n", fails);
	return fails ? 1 : 0;
}
