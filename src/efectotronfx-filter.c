/*
 * EfectotronFX by DarthPoti - filtro "EfectotronFX by DarthPoti"
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Dos capas de efecto sobre la fuente:
 *  - Efecto fijo (opcional, "Ninguno" de serie): combo de hasta 3 efectos
 *    que entra y sale con atajos, botones, el ojo del filtro o al salir en
 *    directo. "Disparo" = entra, dura X s y sale solo.
 *  - Momentos del juego: el plugin vigila una fuente (la del juego) y,
 *    cuando reconoce un momento (ronda ganada, derrota...), lanza el combo
 *    de ese momento como un disparo. Solo mira la imagen: nunca lee la
 *    memoria del juego.
 *
 * Reglas de estabilidad (gama Tron):
 *  - Atajos y botones solo dejan una orden atomica para el hilo grafico.
 *  - Los mutex de este archivo solo protegen copias de memoria; con uno
 *    cogido nunca se llama a OBS.
 *  - Si un efecto no compila, la imagen pasa tal cual (nunca rompe OBS).
 *  - Sin nada activo no se dibuja nada extra: gasto cero.
 */
#include <obs-module.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include "atomico.h"
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <graphics/vec4.h>
#include <math.h>
#include <string.h>
#include "efectotronfx.h"
#include "easing.h"
#include "detector.h"
#include "momentos.h"

enum efx_cmd {
	CMD_NONE = 0,
	CMD_ON,
	CMD_OFF,
	CMD_TOGGLE,
	CMD_SHOT,
	CMD_RESTART, /* el ojo se acaba de encender: entrar desde 0 */
};

#define COMBO 3
#define SAMPLE_NS 64000000ULL   /* unas 15 veces por segundo */
#define STAGE_FRAMES 2          /* fotogramas que se le dan a la GPU antes de leer la muestra */
#define SURE_SCORE 0.90f        /* parecido tan alto que basta una muestra */
#define REARM_NS 600000000ULL   /* el cartel tiene que faltar este tiempo para rearmarse */
#define MID_W (EFX_AN_W * 2)
#define MID_H (EFX_AN_H * 2)

/* duracion y efecto de serie de cada momento */
static const int moment_def_effect[EFX_M_COUNT] = {EFX_COLOR, EFX_VINETA, EFX_HOLOGRAMA, EFX_VHS};
static const double moment_def_dur[EFX_M_COUNT] = {2.0, 2.0, 5.0, 5.0};

struct layer_state {
	bool target;     /* true = activo */
	float t;         /* progreso lineal 0..1 */
	float level;     /* progreso con curva, lo que ve el shader */
	float shot_left; /* segundos de disparo que quedan (0 = sin disparo) */
};

struct kind_state {
	int hits;     /* muestras seguidas por encima del umbral */
	uint64_t miss_ns; /* desde cuando falta el cartel (0 = no falta), para rearmar */
	bool armed;
	uint64_t last_ns;
	float last_score;
};

struct efx {
	obs_source_t *ctx;

	/* graficos (solo hilo grafico) */
	gs_effect_t *effects[EFX_COUNT];
	bool failed[EFX_COUNT];
	gs_texture_t *tex[EFX_COUNT];
	bool tex_failed[EFX_COUNT];
	gs_texrender_t *tr_a, *tr_b;     /* combos */
	gs_texrender_t *tr_mid, *tr_small; /* muestra para el detector */
	gs_stagesurf_t *stage;
	bool staged;
	int staged_age; /* fotogramas desde que se pidio la muestra */

	/* ajustes (los escribe update; el hilo grafico los lee sueltos) */
	struct efx_vals vals[EFX_COUNT];
	struct efx_vals mvals[EFX_M_COUNT][EFX_COUNT]; /* ajustes propios de cada momento */
	volatile long base[COMBO]; /* -1 = nada */
	volatile float in_s, out_s, shot_s;
	volatile long curve;
	volatile bool start_on;
	volatile bool live_only;

	volatile bool mom_on;
	volatile bool kind_on[EFX_M_COUNT];
	volatile long kind_fx[EFX_M_COUNT][COMBO];
	volatile float kind_dur[EFX_M_COUNT];
	volatile float wait_s;
	volatile float round_wait;
	volatile bool gap_on;   /* tiempo minimo entre lanzamientos */
	volatile float gap_s;
	uint64_t last_launch;   /* hilo grafico */
	bool last_was_round;    /* lo ultimo lanzado fue un efecto de ronda */
	volatile bool show_box;
	struct efx_rect box;

	/* textos compartidos con otros hilos (solo memcpy bajo smtx) */
	pthread_mutex_t smtx;
	char watch_name[256];
	char game[64];
	char hooked_exe[128];

	/* ultima imagen analizada (para "Capturar ahora") */
	pthread_mutex_t fmtx;
	uint8_t *frame; /* EFX_AN_W*EFX_AN_H*4, RGBA */
	bool frame_ok;

	/* orden pendiente de atajos, botones y senales */
	volatile long cmd;
	volatile long test_kind; /* boton "Probar" de un momento: kind+1 */

	/* estado (solo hilo grafico) */
	bool inited;
	struct layer_state bl; /* efecto fijo */
	struct layer_state ml; /* momento */
	long mfx[COMBO];       /* combo del momento en curso */
	volatile long mkind;   /* momento en curso (sus ajustes) */
	bool was_active;       /* para "solo en directo" */
	float time;            /* reloj del efecto */

	/* detector (solo hilo grafico) */
	uint64_t last_sample;
	long plist_ver;
	struct efx_profile **plist;
	size_t plist_n;
	struct kind_state ks[EFX_M_COUNT];
	int pend_kind; /* ronda esperando a confirmar que no es final de partida */
	uint64_t pend_until;
	float pend_score;
	char pend_who[96];
	char cur_game[64];

	/* fuente vigilada (tick) */
	obs_weak_source_t *watch;
	char watch_cur[256];
	bool watch_resolved;
	float watch_retry;
	obs_weak_source_t *hook_src; /* fuente cuyas senales "hooked" escuchamos */

	obs_hotkey_id hk_on, hk_off, hk_toggle, hk_shot;
	obs_weak_source_t *hk_parent;
};

/* hilo grafico: se esta sacando una muestra para un detector. Mientras, los
 * filtros EfectotronFX dejan pasar la imagen limpia: si no, un efecto en marcha
 * taparia el cartel siguiente (ronda -> partida) */
static bool g_sampling;

static const char *efx_name(void *u)
{
	(void)u;
	return obs_module_text("EfectotronFX");
}

static void send_cmd(struct efx *f, long cmd)
{
	if (!f)
		return;
	efx_atomic_set_long(&f->cmd, cmd);
}

/* pre: "" para el efecto fijo, "m_<momento>_" para los ajustes de cada momento */
static void ctrl_key(char *buf, size_t n, const char *pre, const struct efx_effect_def *d, const struct efx_ctrl *c)
{
	snprintf(buf, n, "%s%s_%s", pre, d->id, c->key);
}

static void moment_prefix(int k, char *buf, size_t n)
{
	snprintf(buf, n, "m_%s_", efx_moment_ids[k]);
}

static long clamp_fx(long long e)
{
	return (e >= 0 && e < EFX_COUNT) ? (long)e : -1;
}

static void read_vals(obs_data_t *s, const char *pre, int e, struct efx_vals *out)
{
	const struct efx_effect_def *d = &efx_effects[e];
	struct efx_vals v = {{0}};
	for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
		const struct efx_ctrl *c = &d->ctrls[i];
		char key[96];
		ctrl_key(key, sizeof(key), pre, d, c);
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
		d->derive(s, pre, &v);
	*out = v;
}

static void base_keys(int i, char *buf, size_t n)
{
	if (i == 0)
		snprintf(buf, n, "efecto");
	else
		snprintf(buf, n, "efecto_%d", i + 1);
}

static void kind_key(int k, const char *suffix, char *buf, size_t n)
{
	snprintf(buf, n, "m_%s%s", efx_moment_ids[k], suffix);
}

static void efx_update(void *data, obs_data_t *s)
{
	struct efx *f = data;
	for (int e = 0; e < EFX_COUNT; e++)
		read_vals(s, "", e, &f->vals[e]); /* unos pocos floats: como mucho, un fotograma a medias */
	for (int k = 0; k < EFX_M_COUNT; k++) {
		char pre[48];
		moment_prefix(k, pre, sizeof(pre));
		for (int e = 0; e < EFX_COUNT; e++)
			read_vals(s, pre, e, &f->mvals[k][e]);
	}
	char key[64];
	for (int i = 0; i < COMBO; i++) {
		base_keys(i, key, sizeof(key));
		f->base[i] = clamp_fx(obs_data_get_int(s, key));
	}
	f->in_s = (float)obs_data_get_int(s, "entrada_ms") / 1000.0f;
	f->out_s = (float)obs_data_get_int(s, "salida_ms") / 1000.0f;
	f->shot_s = (float)obs_data_get_double(s, "disparo_s");
	f->curve = (long)obs_data_get_int(s, "curva");
	f->start_on = obs_data_get_bool(s, "inicio_activo");
	f->live_only = obs_data_get_bool(s, "solo_en_directo");

	f->mom_on = obs_data_get_bool(s, "momentos");
	for (int k = 0; k < EFX_M_COUNT; k++) {
		kind_key(k, "", key, sizeof(key));
		f->kind_on[k] = obs_data_get_bool(s, key);
		for (int i = 0; i < COMBO; i++) {
			char sfx[16];
			snprintf(sfx, sizeof(sfx), "_ef%d", i + 1);
			kind_key(k, sfx, key, sizeof(key));
			f->kind_fx[k][i] = clamp_fx(obs_data_get_int(s, key));
		}
		kind_key(k, "_dur", key, sizeof(key));
		f->kind_dur[k] = (float)obs_data_get_double(s, key);
	}
	f->wait_s = (float)obs_data_get_double(s, "m_espera");
	f->round_wait = (float)obs_data_get_double(s, "m_espera_ronda");
	f->gap_on = obs_data_get_bool(s, "pausa_on");
	f->gap_s = (float)obs_data_get_double(s, "pausa_s");
	f->show_box = obs_data_get_bool(s, "cap_ver");
	f->box = (struct efx_rect){(float)obs_data_get_double(s, "cap_x") / 100.0f,
				   (float)obs_data_get_double(s, "cap_y") / 100.0f,
				   (float)obs_data_get_double(s, "cap_w") / 100.0f,
				   (float)obs_data_get_double(s, "cap_h") / 100.0f};

	char watch[256], game[64];
	snprintf(watch, sizeof(watch), "%s", obs_data_get_string(s, "vigilar"));
	snprintf(game, sizeof(game), "%s", obs_data_get_string(s, "juego"));
	pthread_mutex_lock(&f->smtx);
	memcpy(f->watch_name, watch, sizeof(watch));
	memcpy(f->game, game, sizeof(game));
	pthread_mutex_unlock(&f->smtx);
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

/* ---------- transiciones (hilo grafico, cada fotograma) ---------- */

/* "Tiempo minimo entre efectos": evita lanzamientos dobles o por error.
 * Devuelve false (y no cuenta) si aun no ha pasado el tiempo. */
static bool launch_allowed(struct efx *f, const char *what)
{
	uint64_t now = os_gettime_ns();
	if (f->gap_on && f->last_launch &&
	    now - f->last_launch < (uint64_t)((double)f->gap_s * 1e9)) {
		obs_source_t *parent = obs_filter_get_parent(f->ctx);
		blog(LOG_INFO, "[EfectotronFX] '%s': %s ignorado (tiempo minimo entre efectos: %.1f s)",
		     parent ? obs_source_get_name(parent) : "?", what, f->gap_s);
		return false;
	}
	f->last_launch = now;
	f->last_was_round = false;
	return true;
}

/* avisa a los demas plugins by DarthPoti (DuoQ lo comenta en el chat). La
 * señal la declara DuoQ: si no esta instalado, OBS la ignora */
static void avisar(const char *accion, const char *detalle)
{
	struct calldata cd;
	calldata_init(&cd);
	calldata_set_string(&cd, "plugin", "EfectotronFX");
	calldata_set_string(&cd, "accion", accion);
	calldata_set_string(&cd, "usuario", "");
	calldata_set_string(&cd, "detalle", detalle ? detalle : "");
	calldata_set_int(&cd, "cantidad", 1);
	signal_handler_signal(obs_get_signal_handler(), "codepoti_accion", &cd);
	calldata_free(&cd);
}

static void apply_cmd(struct efx *f, long cmd)
{
	struct layer_state *l = &f->bl;
	switch (cmd) {
	case CMD_ON:
		if (!l->target && !launch_allowed(f, "activar"))
			break;
		l->target = true;
		l->shot_left = 0.0f;
		break;
	case CMD_OFF:
		l->target = false;
		l->shot_left = 0.0f;
		break;
	case CMD_TOGGLE:
		if (!l->target && !launch_allowed(f, "alternar"))
			break;
		l->target = !l->target;
		l->shot_left = 0.0f;
		break;
	case CMD_SHOT: {
		if (!launch_allowed(f, "disparo"))
			break;
		avisar("efecto_lanzado", obs_source_get_name(f->ctx));
		/* la duracion es la total: entrada + tiempo activo + salida */
		float active = f->shot_s - f->in_s - f->out_s;
		l->target = true;
		l->shot_left = active > 0.02f ? active : 0.02f;
		break;
	}
	case CMD_RESTART:
		l->t = 0.0f;
		f->ml.t = 0.0f;
		break;
	default:
		break;
	}
}

static void step_layer(struct efx *f, struct layer_state *l, float seconds)
{
	/* disparo: cuando ha entrado del todo, cuenta los segundos y sale */
	if (l->shot_left > 0.0f && l->target && l->t >= 1.0f) {
		l->shot_left -= seconds;
		if (l->shot_left <= 0.0f) {
			l->shot_left = 0.0f;
			l->target = false;
		}
	}
	if (l->target && l->t < 1.0f) {
		l->t = f->in_s > 0.001f ? l->t + seconds / f->in_s : 1.0f;
		if (l->t > 1.0f)
			l->t = 1.0f;
	} else if (!l->target && l->t > 0.0f) {
		l->t = f->out_s > 0.001f ? l->t - seconds / f->out_s : 0.0f;
		if (l->t < 0.0f)
			l->t = 0.0f;
	}
	l->level = efectotronfx_ease((int)f->curve, l->t);
}

static inline bool is_round(int k)
{
	return k == EFX_M_RONDA_GANADA || k == EFX_M_RONDA_PERDIDA;
}

static inline bool is_match(int k)
{
	return k == EFX_M_VICTORIA || k == EFX_M_DERROTA;
}

/* lanza el combo de un momento como un disparo */
static void fire_moment(struct efx *f, int k, const char *why, float score)
{
	obs_source_t *parent = obs_filter_get_parent(f->ctx);
	bool any = false;
	f->mkind = k;
	for (int i = 0; i < COMBO; i++) {
		f->mfx[i] = f->kind_fx[k][i];
		any |= f->mfx[i] >= 0;
	}
	blog(LOG_INFO, "[EfectotronFX] '%s': momento %s (%s, parecido %.2f)%s",
	     parent ? obs_source_get_name(parent) : "?", efx_moment_ids[k], why, score,
	     any ? "" : " sin efecto elegido");
	/* el momento ha pasado aunque no tenga efecto: un ensayo no cuenta */
	if (!any && strcmp(why, "prueba") != 0)
		avisar(efx_moment_ids[k], "");
	if (!any)
		return;
	/* el boton "Probar" siempre funciona */
	if (strcmp(why, "prueba") != 0) {
		/* final de partida: sustituye al efecto de la ultima ronda, que acaba
		 * de salir, aunque no haya pasado el tiempo minimo entre efectos */
		if (is_match(k) && f->last_was_round)
			f->last_launch = 0;
		if (!launch_allowed(f, efx_moment_ids[k]))
			return;
		f->last_was_round = is_round(k);
		avisar(efx_moment_ids[k], "");
	}
	float active = f->kind_dur[k] - f->in_s - f->out_s;
	f->ml.target = true;
	f->ml.shot_left = active > 0.02f ? active : 0.02f;
}

/* ---------- fuente vigilada ---------- */

static void hooked_cb(void *data, calldata_t *cd)
{
	struct efx *f = data;
	const char *exe = calldata_string(cd, "executable");
	char buf[128];
	snprintf(buf, sizeof(buf), "%s", exe ? exe : "");
	pthread_mutex_lock(&f->smtx);
	memcpy(f->hooked_exe, buf, sizeof(buf));
	pthread_mutex_unlock(&f->smtx);
	blog(LOG_INFO, "[EfectotronFX] la captura de juego ha enganchado %s", buf[0] ? buf : "(sin nombre)");
}

static void unhooked_cb(void *data, calldata_t *cd)
{
	struct efx *f = data;
	(void)cd;
	pthread_mutex_lock(&f->smtx);
	f->hooked_exe[0] = 0;
	pthread_mutex_unlock(&f->smtx);
}

static void hook_detach(struct efx *f)
{
	obs_source_t *s = obs_weak_source_get_source(f->hook_src);
	if (s) {
		signal_handler_t *sh = obs_source_get_signal_handler(s);
		signal_handler_disconnect(sh, "hooked", hooked_cb, f);
		signal_handler_disconnect(sh, "unhooked", unhooked_cb, f);
		obs_source_release(s);
	}
	obs_weak_source_release(f->hook_src);
	f->hook_src = NULL;
	pthread_mutex_lock(&f->smtx);
	f->hooked_exe[0] = 0;
	pthread_mutex_unlock(&f->smtx);
}

static void hook_attach(struct efx *f, obs_source_t *s)
{
	if (!s || strcmp(obs_source_get_unversioned_id(s), "game_capture") != 0)
		return;
	signal_handler_t *sh = obs_source_get_signal_handler(s);
	signal_handler_connect(sh, "hooked", hooked_cb, f);
	signal_handler_connect(sh, "unhooked", unhooked_cb, f);
	f->hook_src = obs_source_get_weak_source(s);
}

/* busca la fuente por nombre (en el tick, nunca en el hilo de render) */
static void update_watch(struct efx *f, obs_source_t *parent, float seconds)
{
	char name[256];
	pthread_mutex_lock(&f->smtx);
	memcpy(name, f->watch_name, sizeof(name));
	pthread_mutex_unlock(&f->smtx);

	bool changed = strcmp(name, f->watch_cur) != 0;
	f->watch_retry -= seconds;
	if (!changed && (f->watch_resolved || f->watch_retry > 0.0f))
		return;
	f->watch_retry = 2.0f;
	memcpy(f->watch_cur, name, sizeof(name));

	obs_source_t *src = name[0] ? obs_get_source_by_name(name) : obs_source_get_ref(parent);
	obs_weak_source_t *w = src ? obs_source_get_weak_source(src) : NULL;
	if (changed || !f->watch_resolved || !obs_weak_source_references_source(f->watch, src)) {
		hook_detach(f);
		hook_attach(f, src);
		obs_weak_source_release(f->watch);
		f->watch = w;
		w = NULL;
		if (src && name[0])
			blog(LOG_INFO, "[EfectotronFX] '%s' vigila la fuente '%s'", obs_source_get_name(parent), name);
	}
	obs_weak_source_release(w);
	f->watch_resolved = src != NULL;
	obs_source_release(src);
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
		f->bl.target = f->start_on && !f->live_only;
		f->bl.t = f->bl.level = f->bl.target ? 1.0f : 0.0f;
		f->was_active = false;
	}

	if (f->mom_on || f->show_box)
		update_watch(f, parent, seconds);

	if (f->live_only) {
		bool active = obs_source_active(parent);
		if (active != f->was_active) {
			f->bl.target = active;
			f->bl.shot_left = 0.0f;
		}
		f->was_active = active;
	}

	bool before = f->bl.target;
	long cmd = efx_atomic_exchange_long(&f->cmd, CMD_NONE);
	if (cmd != CMD_NONE)
		apply_cmd(f, cmd);
	/* ronda confirmada (no llego el cartel de partida): aqui y no en el
	 * detector, que se para si la fuente deja de dar imagen */
	if (f->pend_kind >= 0 && os_gettime_ns() >= f->pend_until) {
		int k = f->pend_kind;
		f->pend_kind = -1;
		fire_moment(f, k, f->pend_who, f->pend_score);
	}
	long tk = efx_atomic_exchange_long(&f->test_kind, 0);
	if (tk > 0 && tk <= EFX_M_COUNT)
		fire_moment(f, (int)tk - 1, "prueba", 1.0f);

	step_layer(f, &f->bl, seconds);
	step_layer(f, &f->ml, seconds);
	if (before != f->bl.target)
		blog(LOG_INFO, "[EfectotronFX] '%s': %s (reloj %.2f s)", obs_source_get_name(parent),
		     f->bl.target ? "entra" : "sale", f->time);

	f->time += seconds;
	if (f->time > 3600.0f) /* evita perder precision en floats con horas de directo */
		f->time -= 3600.0f;
}

/* ---------- detector (hilo grafico, callback de render principal) ---------- */

static bool exe_match(const struct efx_profile *p, const char *exe)
{
	for (int i = 0; exe[0] && i < p->nexes; i++)
		if (astrcmpi(p->exes[i], exe) == 0)
			return true;
	return false;
}

static void detect(struct efx *f)
{
	long ver = efx_profiles_version();
	if (ver != f->plist_ver || !f->plist) {
		efx_profiles_release(f->plist, f->plist_n);
		f->plist_n = efx_profiles_get(&f->plist);
		f->plist_ver = ver;
	}
	char game[64], exe[128];
	pthread_mutex_lock(&f->smtx);
	memcpy(game, f->game, sizeof(game));
	memcpy(exe, f->hooked_exe, sizeof(exe));
	pthread_mutex_unlock(&f->smtx);

	/* Automatico: si la captura de juego dice que ejecutable es, solo ese
	 * perfil; si no (capturadora, Mac, clips...), todos los perfiles. */
	bool automatic = !game[0] || !strcmp(game, "auto");
	bool exe_known = false;
	if (automatic)
		for (size_t i = 0; i < f->plist_n; i++)
			exe_known |= exe_match(f->plist[i], exe);

	float best[EFX_M_COUNT] = {0};
	const char *who[EFX_M_COUNT] = {NULL};
	float thr[EFX_M_COUNT];
	for (int k = 0; k < EFX_M_COUNT; k++)
		thr[k] = 0.75f;
	for (size_t i = 0; i < f->plist_n; i++) {
		const struct efx_profile *p = f->plist[i];
		if (automatic ? (exe_known && !exe_match(p, exe)) : strcmp(p->id, game) != 0)
			continue;
		for (int m = 0; m < p->nmoments; m++) {
			const struct efx_moment_def *md = &p->moments[m];
			/* victoria/derrota se miran aunque esten apagadas: sirven
			 * para descartar la ronda que va justo antes */
			if (!f->kind_on[md->kind] && md->kind != EFX_M_VICTORIA && md->kind != EFX_M_DERROTA)
				continue;
			for (int r = 0; r < md->nrefs; r++) {
				float s = efx_ref_score(&md->refs[r], f->frame, EFX_AN_W * 4, md->rect);
				if (s > best[md->kind]) {
					best[md->kind] = s;
					who[md->kind] = p->name;
					thr[md->kind] = md->threshold;
				}
			}
		}
	}

	uint64_t now = os_gettime_ns();
	for (int k = 0; k < EFX_M_COUNT; k++) {
		struct kind_state *st = &f->ks[k];
		st->last_score = best[k];
		if (best[k] >= thr[k]) {
			st->hits++;
			st->miss_ns = 0;
		} else {
			st->hits = 0;
			if (best[k] < thr[k] * 0.6f) {
				if (!st->miss_ns)
					st->miss_ns = now;
				else if (now - st->miss_ns >= REARM_NS)
					st->armed = true;
			}
		}
		/* si el parecido es casi total basta una muestra; si no, dos seguidas
		 * para no saltar por un fotograma raro. Se rearma cuando el cartel
		 * desaparece; y una espera minima */
		bool sure = best[k] >= thr[k] && best[k] >= SURE_SCORE;
		if ((sure || st->hits >= 2) && st->armed &&
		    (st->last_ns == 0 || now - st->last_ns >= (uint64_t)(f->wait_s * 1e9))) {
			st->armed = false;
			st->last_ns = now;
			if (is_match(k) && f->pend_kind >= 0) {
				blog(LOG_INFO, "[EfectotronFX] ronda descartada: era el final de la partida");
				f->pend_kind = -1;
			}
			if (is_round(k) && f->round_wait > 0.05f && f->kind_on[k]) {
				/* opcional (de serie 0 s): en la ultima ronda el cartel de ronda
				 * sale antes que el de partida; se espera a ver si llega */
				f->pend_kind = k;
				f->pend_score = best[k];
				snprintf(f->pend_who, sizeof(f->pend_who), "%s", who[k] ? who[k] : "?");
				f->pend_until = now + (uint64_t)((double)f->round_wait * 1e9);
			} else if (f->kind_on[k]) {
				fire_moment(f, k, who[k] ? who[k] : "?", best[k]);
			}
		}
	}
}

/* 1) lee la muestra pedida hace un par de fotogramas (ya terminada en la GPU:
 * no hay espera) */
static void read_sample(struct efx *f)
{
	if (f->staged) {
		uint8_t *data;
		uint32_t linesize;
		if (gs_stagesurface_map(f->stage, &data, &linesize)) {
			pthread_mutex_lock(&f->fmtx);
			for (int y = 0; y < EFX_AN_H; y++)
				memcpy(f->frame + (size_t)y * EFX_AN_W * 4, data + (size_t)y * linesize, EFX_AN_W * 4);
			f->frame_ok = true;
			pthread_mutex_unlock(&f->fmtx);
			gs_stagesurface_unmap(f->stage);
			if (f->mom_on)
				detect(f);
		}
		f->staged = false;
	}
}

static void sample_frame(struct efx *f, obs_source_t *src)
{
	/* 2) dibuja la fuente reducida: 2 pasos de la mitad = media de pixeles */
	uint32_t w = obs_source_get_width(src), h = obs_source_get_height(src);
	if (!w || !h)
		return;
	if (!f->tr_mid)
		f->tr_mid = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (!f->tr_small)
		f->tr_small = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (!f->stage)
		f->stage = gs_stagesurface_create(EFX_AN_W, EFX_AN_H, GS_RGBA);
	if (!f->tr_mid || !f->tr_small || !f->stage)
		return;

	struct vec4 clear;
	vec4_zero(&clear);
	const bool prev_linear = gs_set_linear_srgb(false);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

	gs_texrender_reset(f->tr_mid);
	if (gs_texrender_begin(f->tr_mid, MID_W, MID_H)) {
		gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
		gs_ortho(0.0f, (float)w, 0.0f, (float)h, -100.0f, 100.0f);
		g_sampling = true;
		obs_source_video_render(src);
		g_sampling = false;
		gs_texrender_end(f->tr_mid);

		gs_texrender_reset(f->tr_small);
		if (gs_texrender_begin(f->tr_small, EFX_AN_W, EFX_AN_H)) {
			gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
			gs_ortho(0.0f, (float)MID_W, 0.0f, (float)MID_H, -100.0f, 100.0f);
			gs_effect_t *def = obs_get_base_effect(OBS_EFFECT_DEFAULT);
			gs_texture_t *tex = gs_texrender_get_texture(f->tr_mid);
			gs_effect_set_texture(gs_effect_get_param_by_name(def, "image"), tex);
			while (gs_effect_loop(def, "Draw"))
				gs_draw_sprite(tex, 0, MID_W, MID_H);
			gs_texrender_end(f->tr_small);
			gs_stage_texture(f->stage, gs_texrender_get_texture(f->tr_small));
			f->staged = true;
			f->staged_age = 0;
		}
	}
	gs_blend_state_pop();
	gs_set_linear_srgb(prev_linear);
}

static void efx_main_render(void *data, uint32_t cx, uint32_t cy)
{
	struct efx *f = data;
	(void)cx;
	(void)cy;
	/* el asistente tambien necesita imagen aunque los momentos esten apagados */
	if (!f->mom_on && !f->show_box)
		return;
	if (f->staged && ++f->staged_age >= STAGE_FRAMES)
		read_sample(f);
	uint64_t now = os_gettime_ns();
	if (f->staged || now - f->last_sample < SAMPLE_NS)
		return;
	f->last_sample = now;
	obs_source_t *src = obs_weak_source_get_source(f->watch);
	if (!src) {
		obs_source_t *parent = obs_filter_get_parent(f->ctx);
		src = parent ? obs_source_get_ref(parent) : NULL;
	}
	if (!src)
		return;
	sample_frame(f, src);
	obs_source_release(src);
}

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

static void set_layer_params(struct efx *f, gs_effect_t *e, long idx, const struct efx_vals *vp, float level,
			     uint32_t cx, uint32_t cy)
{
	struct vec2 size;
	vec2_set(&size, (float)cx, (float)cy);
	gs_eparam_t *p = gs_effect_get_param_by_name(e, "tam");
	if (p)
		gs_effect_set_vec2(p, &size);
	set_float(e, "nivel", level);
	set_float(e, "tiempo", f->time);
	struct efx_vals v = *vp;
	set_float(e, "p0", v.p[0]);
	set_float(e, "p1", v.p[1]);
	set_float(e, "p2", v.p[2]);
	set_float(e, "p3", v.p[3]);
	set_vec3(e, "colA", v.colA);
	set_vec3(e, "colB", v.colB);
	gs_eparam_t *mp = gs_effect_get_param_by_name(e, "marco");
	if (mp)
		gs_effect_set_texture(mp, get_texture(f, idx));
}

/* recuadro del asistente de captura, encima de todo */
static void draw_box(struct efx *f, uint32_t cx, uint32_t cy)
{
	if (!f->show_box)
		return;
	struct efx_rect r = f->box;
	float x = r.x * cx, y = r.y * cy, w = r.w * cx, h = r.h * cy;
	float t = cy / 270.0f + 1.0f; /* grosor: visible en la vista previa */
	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	struct vec4 col;
	vec4_set(&col, 1.0f, 0.85f, 0.1f, 1.0f);
	gs_effect_set_vec4(gs_effect_get_param_by_name(solid, "color"), &col);
	const float rects[4][4] = {{x - t, y - t, w + 2 * t, t}, {x - t, y + h, w + 2 * t, t}, {x - t, y, t, h}, {x + w, y, t, h}};
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
	while (gs_effect_loop(solid, "Solid")) {
		for (int i = 0; i < 4; i++) {
			gs_matrix_push();
			gs_matrix_translate3f(rects[i][0], rects[i][1], 0.0f);
			gs_draw_sprite(NULL, 0, (uint32_t)fmaxf(rects[i][2], 1.0f), (uint32_t)fmaxf(rects[i][3], 1.0f));
			gs_matrix_pop();
		}
	}
	gs_blend_state_pop();
}

struct layer {
	long idx;
	const struct efx_vals *v;
	float level;
	gs_effect_t *e;
};

static void efx_render(void *data, gs_effect_t *unused)
{
	struct efx *f = data;
	(void)unused;
	if (g_sampling) {
		obs_source_skip_video_filter(f->ctx);
		return;
	}
	obs_source_t *target = obs_filter_get_target(f->ctx);
	uint32_t cx = target ? obs_source_get_base_width(target) : 0;
	uint32_t cy = target ? obs_source_get_base_height(target) : 0;

	/* capas activas: primero el efecto fijo, despues el del momento */
	struct layer layers[COMBO * 2];
	int n = 0;
	if (cx && cy) {
		for (int pass = 0; pass < 2; pass++) {
			float level = pass == 0 ? f->bl.level : f->ml.level;
			if (level <= 0.001f)
				continue;
			for (int i = 0; i < COMBO; i++) {
				long idx = pass == 0 ? f->base[i] : f->mfx[i];
				gs_effect_t *e = idx >= 0 ? get_effect(f, idx) : NULL;
				if (!e)
					continue;
				long mk = f->mkind;
				const struct efx_vals *v = pass == 0 || mk < 0 || mk >= EFX_M_COUNT ? &f->vals[idx]
												  : &f->mvals[mk][idx];
				layers[n++] = (struct layer){idx, v, level, e};
			}
		}
	}

	if (n == 0) {
		obs_source_skip_video_filter(f->ctx);
		draw_box(f, cx, cy);
		return;
	}

	/* los efectos estan pensados con los colores tal cual se ven (sRGB),
	 * como en la vista previa de diseno: sin conversion a luz lineal */
	const bool prev_linear = gs_set_linear_srgb(false);

	if (n == 1) {
		if (obs_source_process_filter_begin(f->ctx, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING)) {
			set_layer_params(f, layers[0].e, layers[0].idx, layers[0].v, layers[0].level, cx, cy);
			/* los shaders devuelven alfa premultiplicado: asi lo semitransparente
			 * (holograma, bordes del CRT) se mezcla bien con lo que hay detras */
			gs_blend_state_push();
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
			obs_source_process_filter_end(f->ctx, layers[0].e, cx, cy);
			gs_blend_state_pop();
		}
		gs_set_linear_srgb(prev_linear);
		draw_box(f, cx, cy);
		return;
	}

	/* combo: la fuente a una textura y cada efecto encima del anterior */
	if (!f->tr_a)
		f->tr_a = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (!f->tr_b)
		f->tr_b = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	struct vec4 clear;
	vec4_zero(&clear);
	gs_texrender_reset(f->tr_a);
	bool ok = f->tr_a && f->tr_b && gs_texrender_begin(f->tr_a, cx, cy);
	if (ok) {
		gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
		gs_ortho(0.0f, (float)cx, 0.0f, (float)cy, -100.0f, 100.0f);
		if (obs_source_process_filter_begin(f->ctx, GS_RGBA, OBS_NO_DIRECT_RENDERING)) {
			gs_blend_state_push();
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
			obs_source_process_filter_end(f->ctx, obs_get_base_effect(OBS_EFFECT_DEFAULT), cx, cy);
			gs_blend_state_pop();
		} else {
			ok = false;
		}
		gs_texrender_end(f->tr_a);
	}
	if (!ok) {
		gs_set_linear_srgb(prev_linear);
		obs_source_skip_video_filter(f->ctx);
		return;
	}
	gs_texture_t *tex = gs_texrender_get_texture(f->tr_a);
	gs_texrender_t *next = f->tr_b;
	for (int i = 0; i < n && tex; i++) {
		bool last = i == n - 1;
		gs_effect_t *e = layers[i].e;
		set_layer_params(f, e, layers[i].idx, layers[i].v, layers[i].level, cx, cy);
		gs_effect_set_texture(gs_effect_get_param_by_name(e, "image"), tex);
		gs_blend_state_push();
		if (last) {
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
			while (gs_effect_loop(e, "Draw"))
				gs_draw_sprite(tex, 0, cx, cy);
		} else {
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
			gs_texrender_reset(next);
			if (gs_texrender_begin(next, cx, cy)) {
				gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
				gs_ortho(0.0f, (float)cx, 0.0f, (float)cy, -100.0f, 100.0f);
				while (gs_effect_loop(e, "Draw"))
					gs_draw_sprite(tex, 0, cx, cy);
				gs_texrender_end(next);
				tex = gs_texrender_get_texture(next);
				next = next == f->tr_b ? f->tr_a : f->tr_b;
			}
		}
		gs_blend_state_pop();
	}
	gs_set_linear_srgb(prev_linear);
	draw_box(f, cx, cy);
}

/* ---------- ciclo de vida ---------- */

static void enable_cb(void *data, calldata_t *cd)
{
	struct efx *f = data;
	if (calldata_bool(cd, "enabled") && (f->bl.target || f->ml.target))
		send_cmd(f, CMD_RESTART);
}

static void *efx_create(obs_data_t *s, obs_source_t *ctx)
{
	struct efx *f = bzalloc(sizeof(*f));
	f->ctx = ctx;
	f->hk_on = f->hk_off = f->hk_toggle = f->hk_shot = OBS_INVALID_HOTKEY_ID;
	pthread_mutex_init(&f->smtx, NULL);
	pthread_mutex_init(&f->fmtx, NULL);
	f->frame = bzalloc((size_t)EFX_AN_W * EFX_AN_H * 4);
	for (int k = 0; k < EFX_M_COUNT; k++)
		f->ks[k].armed = true;
	f->mfx[0] = f->mfx[1] = f->mfx[2] = -1;
	f->mkind = -1;
	f->plist_ver = -1;
	f->pend_kind = -1;
	efx_update(f, s);
	signal_handler_connect(obs_source_get_signal_handler(ctx), "enable", enable_cb, f);
	obs_add_tick_callback(efx_tick, f);
	obs_add_main_render_callback(efx_main_render, f);
	return f;
}

static void efx_destroy(void *data)
{
	struct efx *f = data;
	obs_remove_main_render_callback(efx_main_render, f);
	obs_remove_tick_callback(efx_tick, f);
	signal_handler_disconnect(obs_source_get_signal_handler(f->ctx), "enable", enable_cb, f);
	unregister_hotkeys(f);
	hook_detach(f);
	obs_weak_source_release(f->watch);
	obs_enter_graphics();
	for (int i = 0; i < EFX_COUNT; i++) {
		gs_effect_destroy(f->effects[i]);
		gs_texture_destroy(f->tex[i]);
	}
	gs_texrender_destroy(f->tr_a);
	gs_texrender_destroy(f->tr_b);
	gs_texrender_destroy(f->tr_mid);
	gs_texrender_destroy(f->tr_small);
	gs_stagesurface_destroy(f->stage);
	obs_leave_graphics();
	efx_profiles_release(f->plist, f->plist_n);
	pthread_mutex_destroy(&f->smtx);
	pthread_mutex_destroy(&f->fmtx);
	bfree(f->frame);
	bfree(f);
}

static void efx_filter_remove(void *data, obs_source_t *parent)
{
	(void)parent;
	unregister_hotkeys(data);
}

static void efx_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "efecto", -1);
	obs_data_set_default_int(s, "efecto_2", -1);
	obs_data_set_default_int(s, "efecto_3", -1);
	for (int k = -1; k < EFX_M_COUNT; k++) {
		char pre[48] = "";
		if (k >= 0)
			moment_prefix(k, pre, sizeof(pre));
		for (int e = 0; e < EFX_COUNT; e++) {
			const struct efx_effect_def *d = &efx_effects[e];
			for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
				const struct efx_ctrl *c = &d->ctrls[i];
				char key[96];
				ctrl_key(key, sizeof(key), pre, d, c);
				if (c->type == EFX_SLIDER)
					obs_data_set_default_double(s, key, c->def);
				else if (c->type == EFX_BOOL)
					obs_data_set_default_bool(s, key, c->def != 0.0);
				else
					obs_data_set_default_int(s, key, (long long)(uint32_t)c->def);
			}
		}
	}
	/* de serie: holograma rojo al perder (azul al ganar) */
	obs_data_set_default_int(s, "m_ronda_perdida_holograma_color", 1);
	obs_data_set_default_int(s, "m_derrota_holograma_color", 1);
	obs_data_set_default_int(s, "entrada_ms", 400);
	obs_data_set_default_int(s, "salida_ms", 400);
	obs_data_set_default_double(s, "disparo_s", 2.0);
	obs_data_set_default_int(s, "curva", EFECTOTRONFX_EASE_SUAVE);
	obs_data_set_default_bool(s, "inicio_activo", true);
	obs_data_set_default_bool(s, "solo_en_directo", false);
	obs_data_set_default_bool(s, "pausa_on", false);
	obs_data_set_default_double(s, "pausa_s", 5.0);

	obs_data_set_default_bool(s, "momentos", false); /* se activa con su casilla */
	obs_data_set_default_string(s, "vigilar", "");
	obs_data_set_default_string(s, "juego", "auto");
	obs_data_set_default_double(s, "m_espera", 4.0);
	obs_data_set_default_double(s, "m_espera_ronda", 0.0);
	char key[64];
	for (int k = 0; k < EFX_M_COUNT; k++) {
		kind_key(k, "", key, sizeof(key));
		obs_data_set_default_bool(s, key, true);
		kind_key(k, "_ef1", key, sizeof(key));
		obs_data_set_default_int(s, key, moment_def_effect[k]);
		kind_key(k, "_ef2", key, sizeof(key));
		obs_data_set_default_int(s, key, -1);
		kind_key(k, "_ef3", key, sizeof(key));
		obs_data_set_default_int(s, key, -1);
		kind_key(k, "_dur", key, sizeof(key));
		obs_data_set_default_double(s, key, moment_def_dur[k]);
	}
	obs_data_set_default_string(s, "cap_perfil", "");
	obs_data_set_default_int(s, "cap_momento", EFX_M_RONDA_GANADA);
	obs_data_set_default_double(s, "cap_x", 40.0);
	obs_data_set_default_double(s, "cap_y", 12.0);
	obs_data_set_default_double(s, "cap_w", 20.0);
	obs_data_set_default_double(s, "cap_h", 10.0);
	obs_data_set_default_bool(s, "cap_ver", false);
}

/* ---------- favoritos (combos guardados, para todos los filtros) ---------- */

static char *fav_path(void)
{
	return obs_module_config_path("favoritos.json");
}

static obs_data_array_t *fav_load(obs_data_t **root_out)
{
	char *path = fav_path();
	obs_data_t *root = path ? obs_data_create_from_json_file_safe(path, "bak") : NULL;
	bfree(path);
	if (!root)
		root = obs_data_create();
	obs_data_array_t *arr = obs_data_get_array(root, "favoritos");
	if (!arr) {
		arr = obs_data_array_create();
		obs_data_set_array(root, "favoritos", arr);
	}
	*root_out = root;
	return arr;
}

static void fav_save(obs_data_t *root)
{
	char *dir = obs_module_config_path("");
	if (dir)
		os_mkdirs(dir);
	bfree(dir);
	char *path = fav_path();
	if (path)
		obs_data_save_json_safe(root, path, "tmp", "bak");
	bfree(path);
}

static void status(obs_properties_t *props, const char *key, const char *text)
{
	obs_property_t *p = obs_properties_get(props, key);
	if (p) {
		obs_property_set_description(p, text);
		obs_property_set_visible(p, text && *text);
	}
}

static void fill_fav_list(obs_property_t *list)
{
	obs_property_list_clear(list);
	obs_data_t *root;
	obs_data_array_t *arr = fav_load(&root);
	for (size_t i = 0; i < obs_data_array_count(arr); i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		const char *n = obs_data_get_string(it, "nombre");
		obs_property_list_add_string(list, n, n);
		obs_data_release(it);
	}
	obs_data_array_release(arr);
	obs_data_release(root);
}

static bool btn_fav_save(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	const char *name = obs_data_get_string(s, "fav_nombre");
	if (!name || !*name) {
		status(props, "fav_estado", obs_module_text("Fav.FaltaNombre"));
		obs_data_release(s);
		return true;
	}
	obs_data_t *aj = obs_data_create();
	char key[64];
	bool any = false;
	for (int i = 0; i < COMBO; i++) {
		base_keys(i, key, sizeof(key));
		long e = clamp_fx(obs_data_get_int(s, key));
		obs_data_set_int(aj, key, e);
		if (e < 0)
			continue;
		any = true;
		const struct efx_effect_def *d = &efx_effects[e];
		for (int c = 0; c < EFX_MAX_CTRLS && d->ctrls[c].key; c++) {
			ctrl_key(key, sizeof(key), "", d, &d->ctrls[c]);
			if (d->ctrls[c].type == EFX_SLIDER)
				obs_data_set_double(aj, key, obs_data_get_double(s, key));
			else if (d->ctrls[c].type == EFX_BOOL)
				obs_data_set_bool(aj, key, obs_data_get_bool(s, key));
			else
				obs_data_set_int(aj, key, obs_data_get_int(s, key));
		}
	}
	if (!any) {
		status(props, "fav_estado", obs_module_text("Fav.SinEfecto"));
	} else {
		obs_data_t *root;
		obs_data_array_t *arr = fav_load(&root);
		for (size_t i = 0; i < obs_data_array_count(arr); i++) { /* mismo nombre: se sustituye */
			obs_data_t *it = obs_data_array_item(arr, i);
			bool same = !strcmp(obs_data_get_string(it, "nombre"), name);
			obs_data_release(it);
			if (same) {
				obs_data_array_erase(arr, i);
				break;
			}
		}
		obs_data_t *it = obs_data_create();
		obs_data_set_string(it, "nombre", name);
		obs_data_set_obj(it, "ajustes", aj);
		obs_data_array_push_back(arr, it);
		obs_data_release(it);
		fav_save(root);
		obs_data_array_release(arr);
		obs_data_release(root);
		struct dstr m = {0};
		dstr_printf(&m, obs_module_text("Fav.Guardado"), name);
		status(props, "fav_estado", m.array);
		dstr_free(&m);
		obs_data_set_string(s, "favorito", name);
		obs_property_t *list = obs_properties_get(props, "favorito");
		if (list)
			fill_fav_list(list);
	}
	obs_data_release(aj);
	obs_data_release(s);
	return true;
}

static bool btn_fav_apply(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	const char *name = obs_data_get_string(s, "favorito");
	obs_data_t *root;
	obs_data_array_t *arr = fav_load(&root);
	bool done = false;
	for (size_t i = 0; name && *name && i < obs_data_array_count(arr) && !done; i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		if (!strcmp(obs_data_get_string(it, "nombre"), name)) {
			obs_data_t *aj = obs_data_get_obj(it, "ajustes");
			obs_data_t *upd = obs_data_create();
			obs_data_apply(upd, aj);
			obs_source_update(f->ctx, upd);
			obs_data_release(upd);
			obs_data_release(aj);
			done = true;
		}
		obs_data_release(it);
	}
	obs_data_array_release(arr);
	obs_data_release(root);
	obs_data_release(s);
	status(props, "fav_estado", obs_module_text(done ? "Fav.Aplicado" : "Fav.Elige"));
	if (done)
		send_cmd(f, CMD_SHOT); /* para verlo al momento */
	return true;
}

static bool btn_fav_delete(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	const char *name = obs_data_get_string(s, "favorito");
	obs_data_t *root;
	obs_data_array_t *arr = fav_load(&root);
	for (size_t i = 0; name && *name && i < obs_data_array_count(arr); i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		bool same = !strcmp(obs_data_get_string(it, "nombre"), name);
		obs_data_release(it);
		if (same) {
			obs_data_array_erase(arr, i);
			fav_save(root);
			break;
		}
	}
	obs_data_array_release(arr);
	obs_data_release(root);
	obs_data_release(s);
	obs_property_t *list = obs_properties_get(props, "favorito");
	if (list)
		fill_fav_list(list);
	status(props, "fav_estado", "");
	return true;
}

/* ---------- asistente: crear tus propios momentos ---------- */

/* perfil del asistente: el elegido o uno nuevo con el nombre escrito */
static bool cap_target(obs_data_t *s, char *id, size_t n, const char **name_out)
{
	const char *sel = obs_data_get_string(s, "cap_perfil");
	const char *name = obs_data_get_string(s, "cap_nombre");
	*name_out = name;
	if (sel && *sel) {
		snprintf(id, n, "%s", sel);
		return true;
	}
	if (!name || !*name)
		return false;
	efx_profile_make_id(id, n, name);
	struct efx_profile *p = efx_profile_get(id);
	if (p && !p->user) /* no pisar uno de ejemplo */
		strncat(id, "-mio", n - strlen(id) - 1);
	efx_profile_release(p);
	return true;
}

static bool copy_frame(struct efx *f, uint8_t *dst)
{
	pthread_mutex_lock(&f->fmtx);
	bool ok = f->frame_ok;
	if (ok)
		memcpy(dst, f->frame, (size_t)EFX_AN_W * EFX_AN_H * 4);
	pthread_mutex_unlock(&f->fmtx);
	return ok;
}

static struct efx_rect cap_rect(obs_data_t *s)
{
	return (struct efx_rect){(float)obs_data_get_double(s, "cap_x") / 100.0f,
				 (float)obs_data_get_double(s, "cap_y") / 100.0f,
				 (float)obs_data_get_double(s, "cap_w") / 100.0f,
				 (float)obs_data_get_double(s, "cap_h") / 100.0f};
}

static void fill_profiles(obs_property_t *list, bool with_auto, bool only_user)
{
	obs_property_list_clear(list);
	if (with_auto)
		obs_property_list_add_string(list, obs_module_text("Juego.Auto"), "auto");
	else
		obs_property_list_add_string(list, obs_module_text("Cap.Nuevo"), "");
	struct efx_profile **pl;
	size_t n = efx_profiles_get(&pl);
	for (size_t i = 0; i < n; i++) {
		if (only_user && !pl[i]->user)
			continue;
		struct dstr t = {0};
		dstr_copy(&t, pl[i]->name);
		if (pl[i]->user && with_auto)
			dstr_cat(&t, obs_module_text("Juego.Tuyo"));
		obs_property_list_add_string(list, t.array, pl[i]->id);
		dstr_free(&t);
	}
	efx_profiles_release(pl, n);
}

static bool btn_capture(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	char id[64];
	const char *name;
	struct dstr m = {0};
	int kind = (int)obs_data_get_int(s, "cap_momento");
	uint8_t *frame = bmalloc((size_t)EFX_AN_W * EFX_AN_H * 4);
	struct efx_ref ref = {0};
	if (!cap_target(s, id, sizeof(id), &name)) {
		dstr_copy(&m, obs_module_text("Cap.FaltaNombre"));
	} else if (kind < 0 || kind >= EFX_M_COUNT) {
		dstr_copy(&m, "?");
	} else if (!copy_frame(f, frame)) {
		dstr_copy(&m, obs_module_text("Cap.SinImagen"));
	} else if (!efx_ref_from_frame(&ref, frame, EFX_AN_W * 4, cap_rect(s))) {
		dstr_copy(&m, obs_module_text("Cap.SinContraste"));
	} else {
		int count = efx_profile_add_ref(id, name, obs_data_get_string(s, "cap_exe"), kind, cap_rect(s), &ref);
		if (count < 0) {
			dstr_copy(&m, obs_module_text("Cap.Error"));
		} else {
			dstr_printf(&m, obs_module_text("Cap.Hecho"), obs_module_text(efx_moment_text[kind]), count);
			obs_data_t *upd = obs_data_create();
			obs_data_set_string(upd, "cap_perfil", id);
			obs_source_update(f->ctx, upd);
			obs_data_release(upd);
			obs_property_t *l = obs_properties_get(props, "cap_perfil");
			if (l)
				fill_profiles(l, false, true);
			l = obs_properties_get(props, "juego");
			if (l)
				fill_profiles(l, true, false);
			blog(LOG_INFO, "[EfectotronFX] referencia capturada: %s en el perfil '%s' (%d)",
			     efx_moment_ids[kind], id, count);
		}
	}
	efx_ref_free(&ref);
	bfree(frame);
	status(props, "cap_estado", m.array);
	dstr_free(&m);
	obs_data_release(s);
	return true;
}

static bool btn_cap_test(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	char id[64];
	const char *name;
	struct dstr m = {0};
	int kind = (int)obs_data_get_int(s, "cap_momento");
	uint8_t *frame = bmalloc((size_t)EFX_AN_W * EFX_AN_H * 4);
	struct efx_profile *pr = cap_target(s, id, sizeof(id), &name) ? efx_profile_get(id) : NULL;
	const struct efx_moment_def *md = NULL;
	for (int i = 0; pr && i < pr->nmoments; i++)
		if (pr->moments[i].kind == kind)
			md = &pr->moments[i];
	if (!md || md->nrefs == 0) {
		dstr_copy(&m, obs_module_text("Cap.SinReferencias"));
	} else if (!copy_frame(f, frame)) {
		dstr_copy(&m, obs_module_text("Cap.SinImagen"));
	} else {
		float best = 0.0f;
		for (int r = 0; r < md->nrefs; r++) {
			float sc = efx_ref_score(&md->refs[r], frame, EFX_AN_W * 4, md->rect);
			if (sc > best)
				best = sc;
		}
		dstr_printf(&m, obs_module_text(best >= md->threshold ? "Cap.PruebaSi" : "Cap.PruebaNo"),
			    (int)lroundf(best * 100.0f), (int)lroundf(md->threshold * 100.0f));
	}
	efx_profile_release(pr);
	bfree(frame);
	status(props, "cap_estado", m.array);
	dstr_free(&m);
	obs_data_release(s);
	return true;
}

static bool btn_cap_clear(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	const char *id = obs_data_get_string(s, "cap_perfil");
	int kind = (int)obs_data_get_int(s, "cap_momento");
	bool ok = id && *id && kind >= 0 && kind < EFX_M_COUNT && efx_profile_clear_moment(id, kind);
	status(props, "cap_estado", obs_module_text(ok ? "Cap.Borrado" : "Cap.EligePerfil"));
	obs_data_release(s);
	return true;
}

static bool btn_profile_delete(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	char id[64];
	snprintf(id, sizeof(id), "%s", obs_data_get_string(s, "cap_perfil"));
	bool ok = id[0] && efx_profile_delete(id);
	obs_data_release(s);
	if (ok) {
		obs_data_t *upd = obs_data_create();
		obs_data_set_string(upd, "cap_perfil", "");
		obs_source_update(f->ctx, upd);
		obs_data_release(upd);
		obs_property_t *l = obs_properties_get(props, "cap_perfil");
		if (l)
			fill_profiles(l, false, true);
		l = obs_properties_get(props, "juego");
		if (l)
			fill_profiles(l, true, false);
	}
	status(props, "cap_estado", obs_module_text(ok ? "Cap.PerfilBorrado" : "Cap.EligePerfil"));
	return true;
}

static bool btn_export(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	const char *path = obs_data_get_string(s, "exp_ruta");
	const char *id = obs_data_get_string(s, "exp_perfil");
	struct dstr m = {0};
	if (!id || !*id || !strcmp(id, "auto")) {
		dstr_copy(&m, obs_module_text("Exp.EligePerfil"));
	} else if (!path || !*path) {
		dstr_copy(&m, obs_module_text("Exp.EligeRuta"));
	} else {
		struct dstr full = {0};
		dstr_copy(&full, path);
		const char *ext = os_get_path_extension(path);
		if (!ext || astrcmpi(ext, ".json") != 0)
			dstr_cat(&full, ".json");
		bool ok = efx_profile_export(id, full.array);
		dstr_printf(&m, obs_module_text(ok ? "Exp.Hecho" : "Exp.Error"), full.array);
		dstr_free(&full);
	}
	status(props, "exp_estado", m.array);
	dstr_free(&m);
	obs_data_release(s);
	return true;
}

static bool btn_import(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)p;
	struct efx *f = data;
	obs_data_t *s = obs_source_get_settings(f->ctx);
	char *id = efx_profile_import(obs_data_get_string(s, "imp_ruta"));
	struct dstr m = {0};
	if (id) {
		struct efx_profile *pr = efx_profile_get(id);
		dstr_printf(&m, obs_module_text("Imp.Hecho"), pr ? pr->name : id);
		efx_profile_release(pr);
		obs_property_t *l = obs_properties_get(props, "juego");
		if (l)
			fill_profiles(l, true, false);
		l = obs_properties_get(props, "exp_perfil");
		if (l) {
			fill_profiles(l, true, false);
			obs_property_list_item_remove(l, 0);
		}
		l = obs_properties_get(props, "cap_perfil");
		if (l)
			fill_profiles(l, false, true);
	} else {
		dstr_copy(&m, obs_module_text("Imp.Error"));
	}
	bfree(id);
	status(props, "exp_estado", m.array);
	dstr_free(&m);
	obs_data_release(s);
	return true;
}

/* ---------- panel de ajustes ---------- */

static void set_preview(obs_properties_t *props, obs_data_t *s)
{
	obs_property_t *pv = obs_properties_get(props, "vista_previa");
	if (!pv)
		return;
	long sel = clamp_fx(obs_data_get_int(s, "efecto"));
	char *url = NULL;
	if (sel >= 0) {
		char rel[64];
		snprintf(rel, sizeof(rel), "galeria/%s.png", efx_effects[sel].id);
		url = efectotronfx_file_url(rel);
	}
	struct dstr h = {0};
	if (url)
		dstr_printf(&h, "<img src=\"%s\" width=\"240\" height=\"135\">", url);
	obs_property_set_description(pv, h.array ? h.array : "");
	obs_property_set_visible(pv, url != NULL);
	dstr_free(&h);
	bfree(url);
}

/* muestra u oculta los ajustes de un efecto (con su titulo si es de un momento);
 * los que dependen de otro (p. ej. color propio del holograma) solo si toca */
static void show_effect_ctrls(obs_properties_t *props, obs_data_t *s, const char *pre, int e, bool show)
{
	const struct efx_effect_def *d = &efx_effects[e];
	char key[96];
	if (*pre) {
		snprintf(key, sizeof(key), "%s%s__titulo", pre, d->id);
		obs_property_set_visible(obs_properties_get(props, key), show);
	}
	for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++) {
		const struct efx_ctrl *c = &d->ctrls[i];
		bool vis = show;
		if (vis && c->visible_if) {
			char dep[96];
			snprintf(dep, sizeof(dep), "%s%s_%s", pre, d->id, c->visible_if);
			vis = obs_data_get_int(s, dep) == c->visible_val;
		}
		ctrl_key(key, sizeof(key), pre, d, c);
		obs_property_set_visible(obs_properties_get(props, key), vis);
	}
}

/* que se ve: ajustes de los efectos en uso, combos, asistente... */
static bool refresh_visibility(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	(void)p;
	set_preview(props, s);
	bool used[EFX_COUNT] = {false};
	char key[64];
	for (int i = 0; i < COMBO; i++) {
		base_keys(i, key, sizeof(key));
		long e = clamp_fx(obs_data_get_int(s, key));
		if (e >= 0)
			used[e] = true;
	}
	/* "Combinar con" solo tiene sentido con un efecto elegido */
	long e1 = clamp_fx(obs_data_get_int(s, "efecto"));
	long e2 = clamp_fx(obs_data_get_int(s, "efecto_2"));
	obs_property_set_visible(obs_properties_get(props, "efecto_2"), e1 >= 0);
	obs_property_set_visible(obs_properties_get(props, "efecto_3"), e1 >= 0 && e2 >= 0);
	obs_property_set_visible(obs_properties_get(props, "g_activacion"), e1 >= 0);
	obs_property_set_visible(obs_properties_get(props, "g_control"), e1 >= 0);

	bool mom = obs_data_get_bool(s, "momentos");
	for (int k = 0; k < EFX_M_COUNT; k++) {
		kind_key(k, "", key, sizeof(key));
		obs_property_set_visible(obs_properties_get(props, key), mom);
		long a = -1, b = -1;
		for (int i = 0; i < COMBO; i++) {
			char sfx[16];
			snprintf(sfx, sizeof(sfx), "_ef%d", i + 1);
			kind_key(k, sfx, key, sizeof(key));
			long e = clamp_fx(obs_data_get_int(s, key));
			if (i == 0)
				a = e;
			if (i == 1)
				b = e;
		}
		kind_key(k, "_ef2", key, sizeof(key));
		obs_property_set_visible(obs_properties_get(props, key), a >= 0);
		kind_key(k, "_ef3", key, sizeof(key));
		obs_property_set_visible(obs_properties_get(props, key), a >= 0 && b >= 0);
		/* ajustes propios de este momento: los de sus efectos elegidos */
		bool mine[EFX_COUNT] = {false};
		for (int i = 0; i < COMBO; i++) {
			char sfx[16];
			snprintf(sfx, sizeof(sfx), "_ef%d", i + 1);
			kind_key(k, sfx, key, sizeof(key));
			long e = clamp_fx(obs_data_get_int(s, key));
			if (e >= 0 && (i == 0 || (i == 1 && a >= 0) || (i == 2 && a >= 0 && b >= 0)))
				mine[e] = true;
		}
		char pre[48];
		moment_prefix(k, pre, sizeof(pre));
		for (int e = 0; e < EFX_COUNT; e++)
			show_effect_ctrls(props, s, pre, e, mine[e]);
	}

	for (int e = 0; e < EFX_COUNT; e++) {
		const struct efx_effect_def *d = &efx_effects[e];
		char g[64];
		snprintf(g, sizeof(g), "g_%s", d->id);
		obs_property_set_visible(obs_properties_get(props, g), used[e]);
		show_effect_ctrls(props, s, "", e, true);
	}

	/* asistente: el nombre y el ejecutable solo para un perfil nuevo */
	const char *cp = obs_data_get_string(s, "cap_perfil");
	bool nuevo = !cp || !*cp;
	obs_property_set_visible(obs_properties_get(props, "cap_nombre"), nuevo);
	obs_property_set_visible(obs_properties_get(props, "cap_exe"), nuevo);
	obs_property_set_visible(obs_properties_get(props, "cap_borrar_perfil"), !nuevo);
	return true;
}

static void add_ctrl(obs_properties_t *g, const char *pre, const struct efx_effect_def *d, const struct efx_ctrl *c)
{
	char key[96];
	ctrl_key(key, sizeof(key), pre, d, c);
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
		obs_property_set_modified_callback(p, refresh_visibility);
	}
	(void)p;
}

static obs_property_t *add_effect_list(obs_properties_t *g, const char *key, const char *text, const char *none_text)
{
	obs_property_t *list = obs_properties_add_list(g, key, obs_module_text(text), OBS_COMBO_TYPE_LIST,
						       OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(list, obs_module_text(none_text), -1);
	for (int i = 0; i < EFX_COUNT; i++)
		obs_property_list_add_int(list, obs_module_text(efx_effects[i].name_key), i);
	obs_property_set_modified_callback(list, refresh_visibility);
	return list;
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

#define BTN_TEST(k)                                                                  \
	static bool btn_test_##k(obs_properties_t *props, obs_property_t *p, void *data) \
	{                                                                            \
		(void)props;                                                         \
		(void)p;                                                             \
		struct efx *f = data;                                                \
		efx_atomic_set_long(&f->test_kind, (k) + 1);                          \
		return false;                                                        \
	}
BTN_TEST(0)
BTN_TEST(1)
BTN_TEST(2)
BTN_TEST(3)
static obs_property_clicked_t const test_btns[EFX_M_COUNT] = {btn_test_0, btn_test_1, btn_test_2, btn_test_3};

struct enum_ctx {
	obs_property_t *list;
	obs_source_t *self;
};

static bool add_video_source(void *param, obs_source_t *src)
{
	struct enum_ctx *c = param;
	uint32_t flags = obs_source_get_output_flags(src);
	if ((flags & OBS_SOURCE_VIDEO) && obs_source_get_type(src) == OBS_SOURCE_TYPE_INPUT && src != c->self) {
		const char *n = obs_source_get_name(src);
		if (n && *n)
			obs_property_list_add_string(c->list, n, n);
	}
	return true;
}

static obs_properties_t *efx_properties(void *data)
{
	struct efx *f = data;
	obs_properties_t *props = obs_properties_create();
	efectotronfx_add_info(props, "info", obs_module_text("Info"));

	/* efecto fijo (opcional) + combo */
	add_effect_list(props, "efecto", "Efecto", "Efecto.Ninguno");
	add_effect_list(props, "efecto_2", "Efecto2", "Efecto.NadaMas");
	add_effect_list(props, "efecto_3", "Efecto3", "Efecto.NadaMas");
	obs_properties_add_text(props, "vista_previa", "", OBS_TEXT_INFO);

	/* favoritos */
	obs_properties_t *fv = obs_properties_create();
	obs_property_t *fl = obs_properties_add_list(fv, "favorito", obs_module_text("Fav.Lista"), OBS_COMBO_TYPE_LIST,
						     OBS_COMBO_FORMAT_STRING);
	fill_fav_list(fl);
	obs_properties_add_button2(fv, "fav_aplicar", obs_module_text("Fav.Aplicar"), btn_fav_apply, data);
	obs_properties_add_button2(fv, "fav_borrar", obs_module_text("Fav.Borrar"), btn_fav_delete, data);
	obs_properties_add_text(fv, "fav_nombre", obs_module_text("Fav.Nombre"), OBS_TEXT_DEFAULT);
	obs_properties_add_button2(fv, "fav_guardar", obs_module_text("Fav.Guardar"), btn_fav_save, data);
	obs_properties_add_text(fv, "fav_estado", "", OBS_TEXT_INFO);
	obs_property_set_visible(obs_properties_get(fv, "fav_estado"), false);
	obs_properties_add_group(props, "g_favoritos", obs_module_text("Grupo.Favoritos"), OBS_GROUP_NORMAL, fv);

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

	/* tiempo minimo entre efectos (fijo y momentos) */
	obs_properties_t *pg = obs_properties_create();
	obs_property_t *ps = obs_properties_add_float_slider(pg, "pausa_s", obs_module_text("Pausa.Segundos"), 1.0,
							     600.0, 0.5);
	obs_property_float_set_suffix(ps, " s");
	obs_property_set_long_description(ps, obs_module_text("Pausa.Ayuda"));
	obs_properties_add_group(props, "pausa_on", obs_module_text("Grupo.Pausa"), OBS_GROUP_CHECKABLE, pg);

	/* momentos del juego */
	obs_properties_t *mg = obs_properties_create();
	obs_properties_add_text(mg, "m_info", obs_module_text("Momentos.Info"), OBS_TEXT_INFO);
	obs_property_t *vl = obs_properties_add_list(mg, "vigilar", obs_module_text("Momentos.Vigilar"),
						     OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(vl, obs_module_text("Momentos.EstaFuente"), "");
	struct enum_ctx ec = {vl, obs_filter_get_parent(f->ctx)};
	obs_enum_sources(add_video_source, &ec);
	obs_property_t *jl = obs_properties_add_list(mg, "juego", obs_module_text("Momentos.Juego"),
						     OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_profiles(jl, true, false);
	obs_property_set_long_description(jl, obs_module_text("Momentos.Juego.Ayuda"));
	obs_property_t *es = obs_properties_add_float_slider(mg, "m_espera", obs_module_text("Momentos.Espera"), 1.0,
							     30.0, 0.5);
	obs_property_float_set_suffix(es, " s");
	obs_property_t *er = obs_properties_add_float_slider(mg, "m_espera_ronda", obs_module_text("Momentos.EsperaRonda"),
							     0.0, 10.0, 0.5);
	obs_property_float_set_suffix(er, " s");
	obs_property_set_long_description(er, obs_module_text("Momentos.EsperaRonda.Ayuda"));
	obs_property_t *mgp = obs_properties_add_group(props, "momentos", obs_module_text("Grupo.Momentos"),
						       OBS_GROUP_CHECKABLE, mg);
	obs_property_set_modified_callback(mgp, refresh_visibility);

	for (int k = 0; k < EFX_M_COUNT; k++) {
		obs_properties_t *kg = obs_properties_create();
		char key[64];
		kind_key(k, "_ef1", key, sizeof(key));
		add_effect_list(kg, key, "Momento.Efecto", "Efecto.Ninguno");
		kind_key(k, "_ef2", key, sizeof(key));
		add_effect_list(kg, key, "Efecto2", "Efecto.NadaMas");
		kind_key(k, "_ef3", key, sizeof(key));
		add_effect_list(kg, key, "Efecto3", "Efecto.NadaMas");
		kind_key(k, "_dur", key, sizeof(key));
		obs_property_t *du = obs_properties_add_float_slider(kg, key, obs_module_text("Momento.Duracion"), 0.5,
								     30.0, 0.5);
		obs_property_float_set_suffix(du, " s");
		/* ajustes propios de los efectos de este momento (colores, etc.) */
		char pre[48];
		moment_prefix(k, pre, sizeof(pre));
		for (int e = 0; e < EFX_COUNT; e++) {
			const struct efx_effect_def *d = &efx_effects[e];
			char tk[96];
			snprintf(tk, sizeof(tk), "%s%s__titulo", pre, d->id);
			struct dstr tt = {0};
			dstr_printf(&tt, obs_module_text("Momento.AjustesDe"), obs_module_text(d->name_key));
			obs_properties_add_text(kg, tk, tt.array, OBS_TEXT_INFO);
			dstr_free(&tt);
			for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++)
				add_ctrl(kg, pre, d, &d->ctrls[i]);
		}
		kind_key(k, "_probar", key, sizeof(key));
		obs_properties_add_button2(kg, key, obs_module_text("Momento.Probar"), test_btns[k], data);
		kind_key(k, "", key, sizeof(key));
		struct dstr t = {0};
		dstr_printf(&t, obs_module_text("Momento.Grupo"), obs_module_text(efx_moment_text[k]));
		obs_property_t *gp = obs_properties_add_group(props, key, t.array, OBS_GROUP_CHECKABLE, kg);
		obs_property_set_modified_callback(gp, refresh_visibility);
		dstr_free(&t);
	}

	/* ajustes de cada efecto (se ven los que estan en uso) */
	for (int e = 0; e < EFX_COUNT; e++) {
		const struct efx_effect_def *d = &efx_effects[e];
		obs_properties_t *g = obs_properties_create();
		for (int i = 0; i < EFX_MAX_CTRLS && d->ctrls[i].key; i++)
			add_ctrl(g, "", d, &d->ctrls[i]);
		char gid[64];
		snprintf(gid, sizeof(gid), "g_%s", d->id);
		struct dstr t = {0};
		dstr_printf(&t, obs_module_text("Grupo.AjustesDe"), obs_module_text(d->name_key));
		obs_properties_add_group(props, gid, t.array, OBS_GROUP_NORMAL, g);
		dstr_free(&t);
	}

	/* asistente: crea tus propios momentos para cualquier juego */
	obs_properties_t *cg = obs_properties_create();
	obs_properties_add_text(cg, "cap_info", obs_module_text("Cap.Info"), OBS_TEXT_INFO);
	obs_property_t *cpl = obs_properties_add_list(cg, "cap_perfil", obs_module_text("Cap.Perfil"),
						      OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_profiles(cpl, false, true);
	obs_property_set_modified_callback(cpl, refresh_visibility);
	obs_properties_add_text(cg, "cap_nombre", obs_module_text("Cap.Nombre"), OBS_TEXT_DEFAULT);
	obs_property_t *ce = obs_properties_add_text(cg, "cap_exe", obs_module_text("Cap.Exe"), OBS_TEXT_DEFAULT);
	obs_property_set_long_description(ce, obs_module_text("Cap.Exe.Ayuda"));
	obs_property_t *cm = obs_properties_add_list(cg, "cap_momento", obs_module_text("Cap.Momento"),
						     OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	for (int k = 0; k < EFX_M_COUNT; k++)
		obs_property_list_add_int(cm, obs_module_text(efx_moment_text[k]), k);
	obs_properties_add_bool(cg, "cap_ver", obs_module_text("Cap.Ver"));
	const char *rk[4] = {"cap_x", "cap_y", "cap_w", "cap_h"};
	const char *rt[4] = {"Cap.X", "Cap.Y", "Cap.W", "Cap.H"};
	for (int i = 0; i < 4; i++) {
		obs_property_t *sl = obs_properties_add_float_slider(cg, rk[i], obs_module_text(rt[i]), i < 2 ? 0.0 : 1.0,
								     100.0, 0.5);
		obs_property_float_set_suffix(sl, " %");
	}
	obs_properties_add_button2(cg, "cap_capturar", obs_module_text("Cap.Capturar"), btn_capture, data);
	obs_properties_add_button2(cg, "cap_probar", obs_module_text("Cap.Probar"), btn_cap_test, data);
	obs_properties_add_button2(cg, "cap_borrar", obs_module_text("Cap.Borrar"), btn_cap_clear, data);
	obs_properties_add_button2(cg, "cap_borrar_perfil", obs_module_text("Cap.BorrarPerfil"), btn_profile_delete,
				   data);
	obs_properties_add_text(cg, "cap_estado", "", OBS_TEXT_INFO);
	obs_property_set_visible(obs_properties_get(cg, "cap_estado"), false);
	obs_properties_add_group(props, "g_asistente", obs_module_text("Grupo.Asistente"), OBS_GROUP_NORMAL, cg);

	/* exportar / importar perfiles */
	obs_properties_t *xg = obs_properties_create();
	obs_property_t *xl = obs_properties_add_list(xg, "exp_perfil", obs_module_text("Exp.Perfil"),
						     OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_profiles(xl, true, false);
	obs_property_list_item_remove(xl, 0); /* sin "Automatico" */
	obs_properties_add_path(xg, "exp_ruta", obs_module_text("Exp.Ruta"), OBS_PATH_FILE_SAVE,
				"Perfil EfectotronFX (*.json)", NULL);
	obs_properties_add_button2(xg, "exp_boton", obs_module_text("Exp.Boton"), btn_export, data);
	obs_properties_add_path(xg, "imp_ruta", obs_module_text("Imp.Ruta"), OBS_PATH_FILE,
				"Perfil EfectotronFX (*.json)", NULL);
	obs_properties_add_button2(xg, "imp_boton", obs_module_text("Imp.Boton"), btn_import, data);
	obs_properties_add_text(xg, "exp_estado", "", OBS_TEXT_INFO);
	obs_property_set_visible(obs_properties_get(xg, "exp_estado"), false);
	obs_properties_add_group(props, "g_compartir", obs_module_text("Grupo.Compartir"), OBS_GROUP_NORMAL, xg);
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
