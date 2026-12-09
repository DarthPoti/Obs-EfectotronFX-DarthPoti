/*
 * EfectotronFX by DarthPoti - filtro "EfectotronFX by DarthPoti"
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Aplica un efecto de la galeria a la fuente. El efecto no aparece de golpe:
 * entra y sale con una transicion suave (nivel 0..1) que se lanza con
 * atajos de teclado, botones del panel, al encender el ojo del filtro o
 * cuando la fuente sale en directo. "Disparo" = entra, dura X s y sale solo.
 *
 * Reglas de estabilidad (gama Tron):
 *  - Sin mutex: los atajos y botones solo dejan una orden atomica que el
 *    hilo grafico recoge en el siguiente fotograma.
 *  - Si un efecto no compila, la imagen pasa tal cual (nunca rompe OBS).
 *  - Con el efecto apagado (nivel 0) no se dibuja nada extra: gasto cero.
 */
#include <obs-module.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <math.h>
#include <string.h>
#include "efectotronfx.h"
#include "easing.h"

enum efx_cmd {
	CMD_NONE = 0,
	CMD_ON,
	CMD_OFF,
	CMD_TOGGLE,
	CMD_SHOT,
	CMD_RESTART, /* el ojo se acaba de encender: entrar desde 0 */
};

struct efx {
	obs_source_t *ctx;

	/* graficos (solo hilo grafico) */
	gs_effect_t *effects[EFX_COUNT];
	bool failed[EFX_COUNT];
	gs_texture_t *tex[EFX_COUNT];
	bool tex_failed[EFX_COUNT];

	/* ajustes (los escribe update; los lee el hilo grafico: valores sueltos) */
	volatile long effect;
	struct efx_vals vals; /* controles del efecto elegido, ya convertidos */
	volatile float in_s, out_s, shot_s;
	volatile long curve;
	volatile bool start_on;
	volatile bool live_only;

	/* orden pendiente de atajos, botones y senales */
	volatile long cmd;

	/* estado de la transicion (solo hilo grafico) */
	bool inited;
	bool target;      /* true = activo */
	float t;          /* progreso lineal 0..1 */
	float level;      /* progreso con curva, lo que ve el shader */
	float shot_left;  /* segundos de disparo que quedan (0 = sin disparo) */
	bool was_active;  /* para "solo en directo" */
	float time;       /* reloj del efecto */

	obs_hotkey_id hk_on, hk_off, hk_toggle, hk_shot;
	obs_weak_source_t *hk_parent;
};

static const char *efx_name(void *u)
{
	(void)u;
	return obs_module_text("EfectotronFX");
}

static void send_cmd(struct efx *f, long cmd)
{
	if (!f)
		return;
	os_atomic_set_long(&f->cmd, cmd);
}

static void ctrl_key(char *buf, size_t n, const struct efx_effect_def *d, const struct efx_ctrl *c)
{
	snprintf(buf, n, "%s_%s", d->id, c->key);
}

static void efx_update(void *data, obs_data_t *s)
{
	struct efx *f = data;
	long e = (long)obs_data_get_int(s, "efecto");
	if (e < 0 || e >= EFX_COUNT)
		e = EFX_CRT;
	const struct efx_effect_def *d = &efx_effects[e];
	struct efx_vals v = {{0}};
	for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
		const struct efx_ctrl *c = &d->ctrls[i];
		char key[64];
		ctrl_key(key, sizeof(key), d, c);
		if (c->type == EFX_COLORPICK) {
			uint32_t col = (uint32_t)obs_data_get_int(s, key);
			float *dst = c->slot == EFX_SLOT_COLA ? v.colA : c->slot == EFX_SLOT_COLB ? v.colB : NULL;
			if (dst) {
				dst[0] = (col & 0xFF) / 255.0f;
				dst[1] = ((col >> 8) & 0xFF) / 255.0f;
				dst[2] = ((col >> 16) & 0xFF) / 255.0f;
			}
			continue;
		}
		float val;
		if (c->type == EFX_SLIDER)
			val = (float)(obs_data_get_double(s, key) / 100.0);
		else if (c->type == EFX_BOOL)
			val = obs_data_get_bool(s, key) ? 1.0f : 0.0f;
		else
			val = (float)obs_data_get_int(s, key);
		if (c->slot >= 0 && c->slot < 4)
			v.p[c->slot] = val;
	}
	if (d->derive)
		d->derive(s, &v);
	f->vals = v; /* copia de unos pocos floats: como mucho, un fotograma a medias */
	f->effect = e;
	f->in_s = (float)obs_data_get_int(s, "entrada_ms") / 1000.0f;
	f->out_s = (float)obs_data_get_int(s, "salida_ms") / 1000.0f;
	f->shot_s = (float)obs_data_get_double(s, "disparo_s");
	f->curve = (long)obs_data_get_int(s, "curva");
	f->start_on = obs_data_get_bool(s, "inicio_activo");
	f->live_only = obs_data_get_bool(s, "solo_en_directo");
}

/* ---------- atajos de teclado (en la fuente, como en Movetron) ---------- */

#define HK_CB(fn, CMD)                                                                   \
	static void fn(void *data, obs_hotkey_id id, obs_hotkey_t *k, bool pressed)      \
	{                                                                                \
		(void)id;                                                                \
		(void)k;                                                                 \
		if (pressed)                                                             \
			send_cmd(data, CMD);                                             \
	}
HK_CB(hk_on_cb, CMD_ON)
HK_CB(hk_off_cb, CMD_OFF)
HK_CB(hk_toggle_cb, CMD_TOGGLE)
HK_CB(hk_shot_cb, CMD_SHOT)

static void unregister_hotkeys(struct efx *f)
{
	obs_hotkey_id *ids[] = {&f->hk_on, &f->hk_off, &f->hk_toggle, &f->hk_shot};
	for (size_t i = 0; i < 4; i++) {
		if (*ids[i] != OBS_INVALID_HOTKEY_ID)
			obs_hotkey_unregister(*ids[i]);
		*ids[i] = OBS_INVALID_HOTKEY_ID;
	}
	obs_weak_source_release(f->hk_parent);
	f->hk_parent = NULL;
}

static obs_hotkey_id reg_hk(struct efx *f, obs_source_t *parent, const char *id, const char *text_key,
			    obs_hotkey_func cb)
{
	const char *fname = obs_source_get_name(f->ctx);
	struct dstr n = {0}, d = {0};
	dstr_printf(&n, "efectotronfx_%s.%s", id, fname);
	dstr_printf(&d, obs_module_text(text_key), fname);
	obs_hotkey_id h = obs_hotkey_register_source(parent, n.array, d.array, cb, f);
	dstr_free(&n);
	dstr_free(&d);
	return h;
}

static void register_hotkeys(struct efx *f, obs_source_t *parent)
{
	f->hk_toggle = reg_hk(f, parent, "alternar", "Atajo.Alternar", hk_toggle_cb);
	f->hk_on = reg_hk(f, parent, "activar", "Atajo.Activar", hk_on_cb);
	f->hk_off = reg_hk(f, parent, "desactivar", "Atajo.Desactivar", hk_off_cb);
	f->hk_shot = reg_hk(f, parent, "disparo", "Atajo.Disparo", hk_shot_cb);
	f->hk_parent = obs_source_get_weak_source(parent);
}

/* ---------- transicion (hilo grafico, cada fotograma) ---------- */

static void apply_cmd(struct efx *f, long cmd)
{
	switch (cmd) {
	case CMD_ON:
		f->target = true;
		f->shot_left = 0.0f;
		break;
	case CMD_OFF:
		f->target = false;
		f->shot_left = 0.0f;
		break;
	case CMD_TOGGLE:
		f->target = !f->target;
		f->shot_left = 0.0f;
		break;
	case CMD_SHOT: {
		/* la duracion es la total: entrada + tiempo activo + salida */
		float active = f->shot_s - f->in_s - f->out_s;
		f->target = true;
		f->shot_left = active > 0.02f ? active : 0.02f;
		break;
	}
	case CMD_RESTART:
		f->t = 0.0f;
		break;
	default:
		break;
	}
}

static void efx_tick(void *data, float seconds)
{
	struct efx *f = data;
	obs_source_t *parent = obs_filter_get_parent(f->ctx);
	if (!parent)
		return;
	if (!f->hk_parent)
		register_hotkeys(f, parent);

	if (!f->inited) {
		f->inited = true;
		f->target = f->start_on && !f->live_only;
		f->t = f->level = f->target ? 1.0f : 0.0f;
		f->was_active = false;
	}

	if (f->live_only) {
		bool active = obs_source_active(parent);
		if (active != f->was_active) {
			f->target = active;
			f->shot_left = 0.0f;
		}
		f->was_active = active;
	}

	bool before = f->target;
	long cmd = os_atomic_exchange_long(&f->cmd, CMD_NONE);
	if (cmd != CMD_NONE)
		apply_cmd(f, cmd);

	/* disparo: cuando ha entrado del todo, cuenta los segundos y sale */
	if (f->shot_left > 0.0f && f->target && f->t >= 1.0f) {
		f->shot_left -= seconds;
		if (f->shot_left <= 0.0f) {
			f->shot_left = 0.0f;
			f->target = false;
		}
	}

	if (f->target && f->t < 1.0f) {
		f->t = f->in_s > 0.001f ? f->t + seconds / f->in_s : 1.0f;
		if (f->t > 1.0f)
			f->t = 1.0f;
	} else if (!f->target && f->t > 0.0f) {
		f->t = f->out_s > 0.001f ? f->t - seconds / f->out_s : 0.0f;
		if (f->t < 0.0f)
			f->t = 0.0f;
	}
	f->level = efectotronfx_ease((int)f->curve, f->t);
	if (before != f->target)
		blog(LOG_INFO, "[EfectotronFX] '%s': %s (reloj %.2f s)", obs_source_get_name(parent),
		     f->target ? "entra" : "sale", f->time);

	f->time += seconds;
	if (f->time > 3600.0f) /* evita perder precision en floats con horas de directo */
		f->time -= 3600.0f;
}

/* ---------- render ---------- */

static gs_effect_t *get_effect(struct efx *f, long e)
{
	if (!f->effects[e] && !f->failed[e]) {
		char file[64];
		snprintf(file, sizeof(file), "effects/%s.effect", efx_effects[e].id);
		char *path = obs_module_file(file);
		char *errors = NULL;
		f->effects[e] = path ? gs_effect_create_from_file(path, &errors) : NULL;
		f->failed[e] = !f->effects[e];
		if (f->failed[e])
			blog(LOG_WARNING, "[EfectotronFX] no se pudo cargar %s: %s", file,
			     errors ? errors : "archivo no encontrado");
		bfree(errors);
		bfree(path);
	}
	return f->effects[e];
}

static void set_float(gs_effect_t *e, const char *n, float v)
{
	gs_eparam_t *p = gs_effect_get_param_by_name(e, n);
	if (p)
		gs_effect_set_float(p, v);
}

static void set_vec3(gs_effect_t *e, const char *n, const float *c)
{
	gs_eparam_t *p = gs_effect_get_param_by_name(e, n);
	if (p) {
		struct vec3 v;
		vec3_set(&v, c[0], c[1], c[2]);
		gs_effect_set_vec3(p, &v);
	}
}

/* textura extra del efecto (marco del holograma). gs_texture_create_from_file
 * y no gs_image_file: la estructura de gs_image_file cambio en OBS 33. */
static gs_texture_t *get_texture(struct efx *f, long e)
{
	if (!efx_effects[e].texture)
		return NULL;
	if (!f->tex[e] && !f->tex_failed[e]) {
		char *path = obs_module_file(efx_effects[e].texture);
		f->tex[e] = path ? gs_texture_create_from_file(path) : NULL;
		f->tex_failed[e] = !f->tex[e];
		if (f->tex_failed[e])
			blog(LOG_WARNING, "[EfectotronFX] no se pudo cargar %s", efx_effects[e].texture);
		bfree(path);
	}
	return f->tex[e];
}

static void efx_render(void *data, gs_effect_t *unused)
{
	struct efx *f = data;
	(void)unused;
	float level = f->level;
	obs_source_t *target = obs_filter_get_target(f->ctx);
	uint32_t cx = target ? obs_source_get_base_width(target) : 0;
	uint32_t cy = target ? obs_source_get_base_height(target) : 0;
	long idx = f->effect;
	gs_effect_t *e = (level > 0.001f && cx && cy) ? get_effect(f, idx) : NULL;
	if (!e) {
		obs_source_skip_video_filter(f->ctx);
		return;
	}
	if (!obs_source_process_filter_begin(f->ctx, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING))
		return;
	struct vec2 size;
	vec2_set(&size, (float)cx, (float)cy);
	gs_eparam_t *p = gs_effect_get_param_by_name(e, "tam");
	if (p)
		gs_effect_set_vec2(p, &size);
	set_float(e, "nivel", level);
	set_float(e, "tiempo", f->time);
	struct efx_vals v = f->vals;
	set_float(e, "p0", v.p[0]);
	set_float(e, "p1", v.p[1]);
	set_float(e, "p2", v.p[2]);
	set_float(e, "p3", v.p[3]);
	set_vec3(e, "colA", v.colA);
	set_vec3(e, "colB", v.colB);
	gs_eparam_t *mp = gs_effect_get_param_by_name(e, "marco");
	if (mp)
		gs_effect_set_texture(mp, get_texture(f, idx));
	/* los shaders devuelven alfa premultiplicado: asi lo semitransparente
	 * (holograma, bordes del CRT) se mezcla bien con lo que hay detras */
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	/* los efectos estan pensados con los colores tal cual se ven (sRGB),
	 * como en la vista previa de diseno: sin conversion a luz lineal */
	const bool prev_linear = gs_set_linear_srgb(false);
	obs_source_process_filter_end(f->ctx, e, cx, cy);
	gs_set_linear_srgb(prev_linear);
	gs_blend_state_pop();
}

/* ---------- ciclo de vida ---------- */

static void enable_cb(void *data, calldata_t *cd)
{
	struct efx *f = data;
	if (calldata_bool(cd, "enabled") && f->target)
		send_cmd(f, CMD_RESTART);
}

static void *efx_create(obs_data_t *s, obs_source_t *ctx)
{
	struct efx *f = bzalloc(sizeof(*f));
	f->ctx = ctx;
	f->hk_on = f->hk_off = f->hk_toggle = f->hk_shot = OBS_INVALID_HOTKEY_ID;
	efx_update(f, s);
	signal_handler_connect(obs_source_get_signal_handler(ctx), "enable", enable_cb, f);
	obs_add_tick_callback(efx_tick, f);
	return f;
}

static void efx_destroy(void *data)
{
	struct efx *f = data;
	obs_remove_tick_callback(efx_tick, f);
	signal_handler_disconnect(obs_source_get_signal_handler(f->ctx), "enable", enable_cb, f);
	unregister_hotkeys(f);
	obs_enter_graphics();
	for (int i = 0; i < EFX_COUNT; i++) {
		gs_effect_destroy(f->effects[i]);
		gs_texture_destroy(f->tex[i]);
	}
	obs_leave_graphics();
	bfree(f);
}

static void efx_filter_remove(void *data, obs_source_t *parent)
{
	(void)parent;
	unregister_hotkeys(data);
}

static void efx_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "efecto", EFX_CRT);
	for (int e = 0; e < EFX_COUNT; e++) {
		const struct efx_effect_def *d = &efx_effects[e];
		for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
			const struct efx_ctrl *c = &d->ctrls[i];
			char key[64];
			ctrl_key(key, sizeof(key), d, c);
			if (c->type == EFX_SLIDER)
				obs_data_set_default_double(s, key, c->def);
			else if (c->type == EFX_BOOL)
				obs_data_set_default_bool(s, key, c->def != 0.0);
			else
				obs_data_set_default_int(s, key, (long long)(uint32_t)c->def);
		}
	}
	obs_data_set_default_int(s, "entrada_ms", 400);
	obs_data_set_default_int(s, "salida_ms", 400);
	obs_data_set_default_double(s, "disparo_s", 2.0);
	obs_data_set_default_int(s, "curva", EFECTOTRONFX_EASE_SUAVE);
	obs_data_set_default_bool(s, "inicio_activo", true);
	obs_data_set_default_bool(s, "solo_en_directo", false);
}

/* ---------- panel de ajustes ---------- */

static bool effect_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	(void)p;
	long sel = (long)obs_data_get_int(s, "efecto");
	if (sel < 0 || sel >= EFX_COUNT)
		sel = EFX_CRT;
	/* miniatura del efecto elegido */
	obs_property_t *pv = obs_properties_get(props, "vista_previa");
	if (pv) {
		char rel[64];
		snprintf(rel, sizeof(rel), "galeria/%s.png", efx_effects[sel].id);
		char *url = efectotronfx_file_url(rel);
		struct dstr h = {0};
		if (url)
			dstr_printf(&h, "<img src=\"%s\" width=\"240\" height=\"135\">", url);
		obs_property_set_description(pv, h.array ? h.array : "");
		obs_property_set_visible(pv, url != NULL);
		dstr_free(&h);
		bfree(url);
	}
	for (int e = 0; e < EFX_COUNT; e++) {
		const struct efx_effect_def *d = &efx_effects[e];
		char g[64];
		snprintf(g, sizeof(g), "g_%s", d->id);
		obs_property_set_visible(obs_properties_get(props, g), e == sel);
		/* controles que dependen de otro (p. ej. color propio del holograma) */
		for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
			const struct efx_ctrl *c = &d->ctrls[i];
			if (!c->visible_if)
				continue;
			char key[64], dep[64];
			ctrl_key(key, sizeof(key), d, c);
			snprintf(dep, sizeof(dep), "%s_%s", d->id, c->visible_if);
			obs_property_set_visible(obs_properties_get(props, key),
						 obs_data_get_int(s, dep) == c->visible_val);
		}
	}
	return true;
}

static void add_ctrl(obs_properties_t *g, const struct efx_effect_def *d, const struct efx_ctrl *c)
{
	char key[64];
	ctrl_key(key, sizeof(key), d, c);
	obs_property_t *p = NULL;
	switch (c->type) {
	case EFX_SLIDER:
		p = obs_properties_add_float_slider(g, key, obs_module_text(c->text), 0.0, 100.0, 1.0);
		break;
	case EFX_BOOL:
		p = obs_properties_add_bool(g, key, obs_module_text(c->text));
		break;
	case EFX_COLORPICK:
		p = obs_properties_add_color(g, key, obs_module_text(c->text));
		break;
	default:
		p = obs_properties_add_list(g, key, obs_module_text(c->text), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
		for (int o = 0; o < EFX_MAX_OPTS && c->opts[o]; o++)
			obs_property_list_add_int(p, obs_module_text(c->opts[o]), o);
		obs_property_set_modified_callback(p, effect_changed);
	}
	(void)p;
}

#define BTN(fn, CMD)                                                       \
	static bool fn(obs_properties_t *props, obs_property_t *p, void *data) \
	{                                                                      \
		(void)props;                                                   \
		(void)p;                                                       \
		send_cmd(data, CMD);                                           \
		return false;                                                  \
	}
BTN(btn_on, CMD_ON)
BTN(btn_off, CMD_OFF)
BTN(btn_shot, CMD_SHOT)

static obs_properties_t *efx_properties(void *data)
{
	obs_properties_t *props = obs_properties_create();
	efectotronfx_add_info(props, "info", obs_module_text("Info"));

	obs_property_t *list = obs_properties_add_list(props, "efecto", obs_module_text("Efecto"),
						       OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	for (int i = 0; i < EFX_COUNT; i++)
		obs_property_list_add_int(list, obs_module_text(efx_effects[i].name_key), i);
	obs_property_set_modified_callback(list, effect_changed);
	obs_properties_add_text(props, "vista_previa", "", OBS_TEXT_INFO);

	for (int e = 0; e < EFX_COUNT; e++) {
		const struct efx_effect_def *d = &efx_effects[e];
		obs_properties_t *g = obs_properties_create();
		for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++)
			add_ctrl(g, d, &d->ctrls[i]);
		char gid[64];
		snprintf(gid, sizeof(gid), "g_%s", d->id);
		obs_properties_add_group(props, gid, obs_module_text("Grupo.Ajustes"), OBS_GROUP_NORMAL, g);
	}

	obs_properties_t *ac = obs_properties_create();
	obs_properties_add_bool(ac, "inicio_activo", obs_module_text("InicioActivo"));
	obs_property_t *lo = obs_properties_add_bool(ac, "solo_en_directo", obs_module_text("SoloEnDirecto"));
	obs_property_set_long_description(lo, obs_module_text("SoloEnDirecto.Ayuda"));
	obs_property_t *pi = obs_properties_add_int_slider(ac, "entrada_ms", obs_module_text("Entrada"), 0, 3000, 50);
	obs_property_int_set_suffix(pi, " ms");
	obs_property_t *po = obs_properties_add_int_slider(ac, "salida_ms", obs_module_text("Salida"), 0, 3000, 50);
	obs_property_int_set_suffix(po, " ms");
	obs_property_t *pd = obs_properties_add_float_slider(ac, "disparo_s", obs_module_text("Disparo"), 0.5, 30.0, 0.5);
	obs_property_float_set_suffix(pd, " s");
	obs_property_t *cv = obs_properties_add_list(ac, "curva", obs_module_text("Curva"), OBS_COMBO_TYPE_LIST,
						     OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(cv, obs_module_text("Curva.Suave"), EFECTOTRONFX_EASE_SUAVE);
	obs_property_list_add_int(cv, obs_module_text("Curva.Lineal"), EFECTOTRONFX_EASE_LINEAR);
	obs_property_list_add_int(cv, obs_module_text("Curva.Entrada"), EFECTOTRONFX_EASE_ENTRADA);
	obs_property_list_add_int(cv, obs_module_text("Curva.Salida"), EFECTOTRONFX_EASE_SALIDA);
	obs_property_list_add_int(cv, obs_module_text("Curva.Rebote"), EFECTOTRONFX_EASE_REBOTE);
	obs_property_list_add_int(cv, obs_module_text("Curva.Elastico"), EFECTOTRONFX_EASE_ELASTICO);
	obs_properties_add_group(props, "g_activacion", obs_module_text("Grupo.Activacion"), OBS_GROUP_NORMAL, ac);

	obs_properties_t *ct = obs_properties_create();
	obs_properties_add_button2(ct, "probar_disparo", obs_module_text("ProbarDisparo"), btn_shot, data);
	obs_properties_add_button2(ct, "probar_on", obs_module_text("ProbarActivar"), btn_on, data);
	obs_properties_add_button2(ct, "probar_off", obs_module_text("ProbarDesactivar"), btn_off, data);
	obs_properties_add_text(ct, "control_info", obs_module_text("Control.Info"), OBS_TEXT_INFO);
	obs_properties_add_group(props, "g_control", obs_module_text("Grupo.Control"), OBS_GROUP_NORMAL, ct);
	return props;
}

struct obs_source_info efectotronfx_filter_info = {
	.id = EFECTOTRONFX_FILTER_ID,
	.type = OBS_SOURCE_TYPE_FILTER,
	.output_flags = OBS_SOURCE_VIDEO,
	.get_name = efx_name,
	.create = efx_create,
	.destroy = efx_destroy,
	.update = efx_update,
	.get_defaults = efx_defaults,
	.get_properties = efx_properties,
	.video_render = efx_render,
	.filter_remove = efx_filter_remove,
};
