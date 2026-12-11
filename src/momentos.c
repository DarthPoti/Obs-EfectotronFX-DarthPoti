/* EfectotronFX by DarthPoti - perfiles de juego y momentos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Formato del perfil (JSON, tambien al exportar):
 * {"formato":1,"id":"valorant-es","nombre":"Valorant (juego en espanol)",
 *  "ejecutables":["VALORANT-Win64-Shipping.exe"],
 *  "momentos":[{"tipo":"ronda_ganada","recuadro":[x,y,w,h],"umbral":0.75,
 *               "referencias":[{"w":67,"h":22,"rgb":"<base64>"}]}]}
 *
 * Estabilidad: el mutex de la lista solo protege punteros y contadores;
 * con el cogido nunca se llama a OBS (ni logs). */
#include "momentos.h"
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include "atomico.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

const char *const efx_moment_ids[EFX_M_COUNT] = {"muerte", "ronda_ganada", "ronda_perdida", "victoria", "derrota"};
const char *const efx_moment_text[EFX_M_COUNT] = {"Momento.Muerte", "Momento.RondaGanada", "Momento.RondaPerdida",
						  "Momento.Victoria", "Momento.Derrota"};

#define MAX_PROFILES 64

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static struct efx_profile *profiles[MAX_PROFILES];
static size_t nprofiles;
static volatile long version;

static void profile_destroy(struct efx_profile *p)
{
	for (int m = 0; m < p->nmoments; m++)
		for (int r = 0; r < p->moments[m].nrefs; r++)
			efx_ref_free(&p->moments[m].refs[r]);
	bfree(p);
}

void efx_profile_release(struct efx_profile *p)
{
	if (p && efx_atomic_dec_long(&p->refs) == 0)
		profile_destroy(p);
}

static struct efx_profile *addref(struct efx_profile *p)
{
	if (p)
		efx_atomic_inc_long(&p->refs);
	return p;
}

static int kind_from_id(const char *s)
{
	for (int k = 0; s && k < EFX_M_COUNT; k++)
		if (!strcmp(s, efx_moment_ids[k]))
			return k;
	return -1;
}

void efx_profile_make_id(char *out, size_t n, const char *name)
{
	size_t o = 0;
	bool dash = false;
	for (const unsigned char *c = (const unsigned char *)(name ? name : ""); *c && o + 1 < n; c++) {
		if (isalnum(*c)) {
			out[o++] = (char)tolower(*c);
			dash = false;
		} else if (!dash && o > 0) {
			out[o++] = '-';
			dash = true;
		}
	}
	while (o > 0 && out[o - 1] == '-')
		o--;
	if (o == 0 && n > 7) {
		strcpy(out, "perfil");
		return;
	}
	out[o] = 0;
}

/* ---------- JSON <-> perfil ---------- */

static struct efx_profile *profile_from_data(obs_data_t *d, bool user)
{
	struct efx_profile *p = bzalloc(sizeof(*p));
	p->refs = 1;
	p->user = user;
	snprintf(p->name, sizeof(p->name), "%s", obs_data_get_string(d, "nombre"));
	const char *id = obs_data_get_string(d, "id");
	if (id && *id)
		efx_profile_make_id(p->id, sizeof(p->id), id);
	else
		efx_profile_make_id(p->id, sizeof(p->id), p->name);
	if (!p->name[0])
		snprintf(p->name, sizeof(p->name), "%s", p->id);

	obs_data_array_t *ex = obs_data_get_array(d, "ejecutables");
	for (size_t i = 0; ex && i < obs_data_array_count(ex) && p->nexes < EFX_MAX_EXES; i++) {
		obs_data_t *e = obs_data_array_item(ex, i);
		const char *s = obs_data_get_string(e, "value");
		if (s && *s)
			snprintf(p->exes[p->nexes++], 64, "%s", s);
		obs_data_release(e);
	}
	obs_data_array_release(ex);

	obs_data_array_t *ms = obs_data_get_array(d, "momentos");
	for (size_t i = 0; ms && i < obs_data_array_count(ms) && p->nmoments < EFX_M_COUNT; i++) {
		obs_data_t *m = obs_data_array_item(ms, i);
		int kind = kind_from_id(obs_data_get_string(m, "tipo"));
		obs_data_array_t *rc = obs_data_get_array(m, "recuadro");
		obs_data_array_t *rs = obs_data_get_array(m, "referencias");
		if (kind >= 0 && rc && obs_data_array_count(rc) == 4) {
			struct efx_moment_def *md = &p->moments[p->nmoments];
			float v[4];
			for (size_t k = 0; k < 4; k++) {
				obs_data_t *x = obs_data_array_item(rc, k);
				v[k] = (float)obs_data_get_double(x, "value");
				obs_data_release(x);
			}
			md->kind = kind;
			md->rect = (struct efx_rect){v[0], v[1], v[2], v[3]};
			md->threshold = (float)obs_data_get_double(m, "umbral");
			if (md->threshold < 0.3f || md->threshold > 0.99f)
				md->threshold = 0.75f;
			for (size_t r = 0; rs && r < obs_data_array_count(rs) && md->nrefs < EFX_MAX_REFS; r++) {
				obs_data_t *rd = obs_data_array_item(rs, r);
				int w = (int)obs_data_get_int(rd, "w"), h = (int)obs_data_get_int(rd, "h");
				size_t n = 0;
				uint8_t *rgb = efx_b64_decode(obs_data_get_string(rd, "rgb"), &n);
				if (rgb && w > 0 && h > 0 && n == (size_t)w * h * 3 &&
				    efx_ref_init(&md->refs[md->nrefs], w, h, rgb))
					md->nrefs++;
				free(rgb);
				obs_data_release(rd);
			}
			p->nmoments++;
		}
		obs_data_array_release(rc);
		obs_data_array_release(rs);
		obs_data_release(m);
	}
	obs_data_array_release(ms);
	return p;
}

static obs_data_t *profile_to_data(const struct efx_profile *p)
{
	obs_data_t *d = obs_data_create();
	obs_data_set_int(d, "formato", 1);
	obs_data_set_string(d, "id", p->id);
	obs_data_set_string(d, "nombre", p->name);
	obs_data_array_t *ex = obs_data_array_create();
	for (int i = 0; i < p->nexes; i++) {
		obs_data_t *e = obs_data_create();
		obs_data_set_string(e, "value", p->exes[i]);
		obs_data_array_push_back(ex, e);
		obs_data_release(e);
	}
	obs_data_set_array(d, "ejecutables", ex);
	obs_data_array_release(ex);
	obs_data_array_t *ms = obs_data_array_create();
	for (int i = 0; i < p->nmoments; i++) {
		const struct efx_moment_def *md = &p->moments[i];
		obs_data_t *m = obs_data_create();
		obs_data_set_string(m, "tipo", efx_moment_ids[md->kind]);
		obs_data_array_t *rc = obs_data_array_create();
		float v[4] = {md->rect.x, md->rect.y, md->rect.w, md->rect.h};
		for (int k = 0; k < 4; k++) {
			obs_data_t *x = obs_data_create();
			obs_data_set_double(x, "value", v[k]);
			obs_data_array_push_back(rc, x);
			obs_data_release(x);
		}
		obs_data_set_array(m, "recuadro", rc);
		obs_data_array_release(rc);
		obs_data_set_double(m, "umbral", md->threshold);
		obs_data_array_t *rs = obs_data_array_create();
		for (int r = 0; r < md->nrefs; r++) {
			const struct efx_ref *ref = &md->refs[r];
			obs_data_t *rd = obs_data_create();
			obs_data_set_int(rd, "w", ref->w);
			obs_data_set_int(rd, "h", ref->h);
			char *b = efx_b64_encode(ref->rgb, (size_t)ref->w * ref->h * 3);
			obs_data_set_string(rd, "rgb", b ? b : "");
			free(b);
			obs_data_array_push_back(rs, rd);
			obs_data_release(rd);
		}
		obs_data_set_array(m, "referencias", rs);
		obs_data_array_release(rs);
		obs_data_array_push_back(ms, m);
		obs_data_release(m);
	}
	obs_data_set_array(d, "momentos", ms);
	obs_data_array_release(ms);
	return d;
}

static struct efx_profile *profile_clone(const struct efx_profile *src)
{
	struct efx_profile *p = bzalloc(sizeof(*p));
	memcpy(p, src, sizeof(*p));
	p->refs = 1;
	for (int m = 0; m < p->nmoments; m++) {
		struct efx_moment_def *md = &p->moments[m];
		int n = md->nrefs;
		md->nrefs = 0;
		for (int r = 0; r < n; r++) {
			const struct efx_ref *s = &src->moments[m].refs[r];
			if (efx_ref_init(&md->refs[md->nrefs], s->w, s->h, s->rgb))
				md->nrefs++;
		}
	}
	return p;
}

/* ---------- lista ---------- */

static char *user_dir(void)
{
	return obs_module_config_path("perfiles");
}

static char *user_file(const char *id)
{
	struct dstr f = {0};
	dstr_printf(&f, "perfiles/%s.json", id);
	char *path = obs_module_config_path(f.array);
	dstr_free(&f);
	return path;
}

/* mete o sustituye (por id). Se queda con la referencia de p. */
static void list_put(struct efx_profile *p)
{
	struct efx_profile *old = NULL;
	pthread_mutex_lock(&mtx);
	size_t i;
	for (i = 0; i < nprofiles; i++)
		if (!strcmp(profiles[i]->id, p->id))
			break;
	if (i < nprofiles) {
		old = profiles[i];
		profiles[i] = p;
	} else if (nprofiles < MAX_PROFILES) {
		profiles[nprofiles++] = p;
	} else {
		old = p; /* lleno: se descarta */
	}
	efx_atomic_inc_long(&version);
	pthread_mutex_unlock(&mtx);
	efx_profile_release(old);
}

static void load_dir(const char *dir, bool user)
{
	os_dir_t *d = dir ? os_opendir(dir) : NULL;
	if (!d)
		return;
	struct os_dirent *e;
	while ((e = os_readdir(d)) != NULL) {
		if (e->directory)
			continue;
		const char *ext = os_get_path_extension(e->d_name);
		if (!ext || strcmp(ext, ".json") != 0)
			continue;
		struct dstr path = {0};
		dstr_printf(&path, "%s/%s", dir, e->d_name);
		obs_data_t *data = obs_data_create_from_json_file(path.array);
		if (data) {
			struct efx_profile *p = profile_from_data(data, user);
			obs_data_release(data);
			if (p->nmoments > 0 || user) {
				blog(LOG_INFO, "[EfectotronFX] perfil '%s' (%d momentos)%s", p->name, p->nmoments,
				     user ? " del usuario" : "");
				list_put(p);
			} else {
				efx_profile_release(p);
			}
		}
		dstr_free(&path);
	}
	os_closedir(d);
}

void efx_profiles_load(void)
{
	char *builtin = obs_module_file("perfiles");
	load_dir(builtin, false);
	bfree(builtin);
	char *dir = user_dir();
	load_dir(dir, true);
	bfree(dir);
}

void efx_profiles_free(void)
{
	pthread_mutex_lock(&mtx);
	size_t n = nprofiles;
	struct efx_profile *list[MAX_PROFILES];
	memcpy(list, profiles, sizeof(list));
	nprofiles = 0;
	pthread_mutex_unlock(&mtx);
	for (size_t i = 0; i < n; i++)
		efx_profile_release(list[i]);
}

long efx_profiles_version(void)
{
	return efx_atomic_load_long(&version);
}

size_t efx_profiles_get(struct efx_profile ***out)
{
	pthread_mutex_lock(&mtx);
	size_t n = nprofiles;
	struct efx_profile **list = n ? bmalloc(n * sizeof(*list)) : NULL;
	for (size_t i = 0; i < n; i++)
		list[i] = addref(profiles[i]);
	pthread_mutex_unlock(&mtx);
	*out = list;
	return n;
}

void efx_profiles_release(struct efx_profile **list, size_t n)
{
	for (size_t i = 0; i < n; i++)
		efx_profile_release(list[i]);
	bfree(list);
}

struct efx_profile *efx_profile_get(const char *id)
{
	struct efx_profile *p = NULL;
	if (!id || !*id)
		return NULL;
	pthread_mutex_lock(&mtx);
	for (size_t i = 0; i < nprofiles; i++)
		if (!strcmp(profiles[i]->id, id)) {
			p = addref(profiles[i]);
			break;
		}
	pthread_mutex_unlock(&mtx);
	return p;
}

/* ---------- edicion ---------- */

static bool save_user(const struct efx_profile *p)
{
	char *dir = user_dir();
	if (dir)
		os_mkdirs(dir);
	bfree(dir);
	char *path = user_file(p->id);
	obs_data_t *d = profile_to_data(p);
	bool ok = path && obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	if (!ok)
		blog(LOG_WARNING, "[EfectotronFX] no se pudo guardar el perfil en %s", path ? path : "?");
	bfree(path);
	return ok;
}

int efx_profile_add_ref(const char *id, const char *name, const char *exe, int kind, struct efx_rect rect,
			const struct efx_ref *ref)
{
	if (kind < 0 || kind >= EFX_M_COUNT || !ref || !ref->rgb)
		return -1;
	struct efx_profile *cur = efx_profile_get(id);
	if (cur && !cur->user) {
		efx_profile_release(cur);
		return -1; /* los de ejemplo no se tocan */
	}
	struct efx_profile *p;
	if (cur) {
		p = profile_clone(cur);
		efx_profile_release(cur);
	} else {
		p = bzalloc(sizeof(*p));
		p->refs = 1;
		p->user = true;
		snprintf(p->id, sizeof(p->id), "%s", id);
		snprintf(p->name, sizeof(p->name), "%s", name && *name ? name : id);
	}
	if (exe && *exe) {
		p->nexes = 1;
		snprintf(p->exes[0], 64, "%s", exe);
	}
	struct efx_moment_def *md = NULL;
	for (int m = 0; m < p->nmoments; m++)
		if (p->moments[m].kind == kind)
			md = &p->moments[m];
	if (!md) {
		md = &p->moments[p->nmoments++];
		memset(md, 0, sizeof(*md));
		md->kind = kind;
		md->threshold = 0.75f;
	}
	/* recuadro nuevo: las referencias viejas eran de otro sitio */
	if (md->nrefs > 0 && (md->refs[0].w != ref->w || md->refs[0].h != ref->h)) {
		for (int r = 0; r < md->nrefs; r++)
			efx_ref_free(&md->refs[r]);
		md->nrefs = 0;
	}
	md->rect = rect;
	if (md->nrefs == EFX_MAX_REFS) { /* lleno: sale la mas antigua */
		efx_ref_free(&md->refs[0]);
		memmove(&md->refs[0], &md->refs[1], sizeof(md->refs[0]) * (EFX_MAX_REFS - 1));
		md->nrefs--;
	}
	if (!efx_ref_init(&md->refs[md->nrefs], ref->w, ref->h, ref->rgb)) {
		efx_profile_release(p);
		return -1;
	}
	int count = ++md->nrefs;
	save_user(p);
	list_put(p);
	return count;
}

bool efx_profile_clear_moment(const char *id, int kind)
{
	struct efx_profile *cur = efx_profile_get(id);
	if (!cur || !cur->user) {
		efx_profile_release(cur);
		return false;
	}
	struct efx_profile *p = profile_clone(cur);
	efx_profile_release(cur);
	for (int m = 0; m < p->nmoments; m++) {
		if (p->moments[m].kind != kind)
			continue;
		for (int r = 0; r < p->moments[m].nrefs; r++)
			efx_ref_free(&p->moments[m].refs[r]);
		memmove(&p->moments[m], &p->moments[m + 1], sizeof(p->moments[0]) * (size_t)(p->nmoments - m - 1));
		p->nmoments--;
		break;
	}
	save_user(p);
	list_put(p);
	return true;
}

bool efx_profile_delete(const char *id)
{
	struct efx_profile *old = NULL;
	pthread_mutex_lock(&mtx);
	for (size_t i = 0; i < nprofiles; i++) {
		if (!strcmp(profiles[i]->id, id) && profiles[i]->user) {
			old = profiles[i];
			memmove(&profiles[i], &profiles[i + 1], sizeof(profiles[0]) * (nprofiles - i - 1));
			nprofiles--;
			efx_atomic_inc_long(&version);
			break;
		}
	}
	pthread_mutex_unlock(&mtx);
	if (!old)
		return false;
	char *path = user_file(old->id);
	if (path)
		os_unlink(path);
	bfree(path);
	efx_profile_release(old);
	return true;
}

bool efx_profile_export(const char *id, const char *path)
{
	struct efx_profile *p = efx_profile_get(id);
	if (!p || !path || !*path) {
		efx_profile_release(p);
		return false;
	}
	obs_data_t *d = profile_to_data(p);
	bool ok = obs_data_save_json(d, path);
	obs_data_release(d);
	efx_profile_release(p);
	return ok;
}

char *efx_profile_import(const char *path)
{
	obs_data_t *d = path && *path ? obs_data_create_from_json_file(path) : NULL;
	if (!d)
		return NULL;
	struct efx_profile *p = profile_from_data(d, true);
	obs_data_release(d);
	if (p->nmoments == 0) {
		efx_profile_release(p);
		return NULL;
	}
	/* que no pise uno de ejemplo ni otro que ya tenga */
	char base[64];
	snprintf(base, sizeof(base), "%s", p->id);
	for (int n = 2; n < 100; n++) {
		struct efx_profile *other = efx_profile_get(p->id);
		if (!other)
			break;
		bool keep = other->user && !strcmp(other->name, p->name); /* reimportar = actualizar */
		efx_profile_release(other);
		if (keep)
			break;
		snprintf(p->id, sizeof(p->id), "%.56s-%d", base, n);
	}
	char *id = bstrdup(p->id);
	save_user(p);
	list_put(p);
	return id;
}
