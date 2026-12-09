/*
 * EfectotronFX by DarthPoti - galeria de efectos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Herramientas > CodePoti > EfectotronFX > Galeria de efectos: una ventana con
 * las miniaturas animadas. Al aplicar, el efecto se pone en la fuente
 * seleccionada (o en la escena entera si no hay ninguna) y se abre su
 * ventana de filtros para ajustarlo. Todo en el hilo de la interfaz.
 */
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/dstr.h>
#include <string.h>
#include "efectotronfx.h"
#include "galeria.h"
#include "guide.h"
#include "version.h"

static struct dstr g_msg;

struct find_sel {
	obs_source_t *src;
};

static bool find_selected(obs_scene_t *scene, obs_sceneitem_t *item, void *param)
{
	struct find_sel *f = param;
	(void)scene;
	if (f->src)
		return false;
	if (obs_sceneitem_selected(item)) {
		f->src = obs_sceneitem_get_source(item);
		return false;
	}
	if (obs_sceneitem_is_group(item))
		obs_sceneitem_group_enum_items(item, find_selected, f);
	return !f->src;
}

struct find_ours {
	obs_source_t *filter;
};

static void find_our_filter(obs_source_t *parent, obs_source_t *child, void *param)
{
	struct find_ours *f = param;
	(void)parent;
	const char *id = obs_source_get_unversioned_id(child);
	if (!f->filter && id && strcmp(id, EFECTOTRONFX_FILTER_ID) == 0)
		f->filter = child;
}

static const char *apply_effect(void *data, int effect)
{
	(void)data;
	obs_source_t *scene_src = obs_frontend_preview_program_mode_active()
					  ? obs_frontend_get_current_preview_scene()
					  : obs_frontend_get_current_scene();
	if (!scene_src)
		return obs_module_text("Galeria.SinEscena");
	struct find_sel sel = {NULL};
	obs_scene_t *scene = obs_scene_from_source(scene_src);
	if (scene)
		obs_scene_enum_items(scene, find_selected, &sel);
	obs_source_t *target = sel.src ? sel.src : scene_src;

	struct find_ours ours = {NULL};
	obs_source_enum_filters(target, find_our_filter, &ours);
	obs_data_t *s = obs_data_create();
	obs_data_set_int(s, "efecto", effect);
	if (ours.filter) {
		obs_source_update(ours.filter, s);
	} else {
		struct dstr name = {0};
		dstr_copy(&name, "EfectotronFX");
		for (int n = 2; n < 100; n++) {
			obs_source_t *dup = obs_source_get_filter_by_name(target, name.array);
			if (!dup)
				break;
			obs_source_release(dup);
			dstr_printf(&name, "EfectotronFX %d", n);
		}
		obs_source_t *f = obs_source_create(EFECTOTRONFX_FILTER_ID, name.array, s, NULL);
		if (f) {
			obs_source_filter_add(target, f);
			obs_source_release(f);
		}
		dstr_free(&name);
	}
	obs_data_release(s);

	dstr_printf(&g_msg, obs_module_text(sel.src ? "Galeria.Aplicado" : "Galeria.AplicadoEscena"),
		    obs_module_text(efx_effects[effect].name_key), obs_source_get_name(target));
	obs_frontend_open_source_filters(target);
	obs_source_release(scene_src);
	return g_msg.array;
}

static void open_gallery(void *data)
{
	(void)data;
	mv_gallery_qt_show_fn show = efectotronfx_load_gallery();
	if (!show)
		return;
	struct mv_gallery_item items[EFX_COUNT];
	char *strips[EFX_COUNT];
	for (int i = 0; i < EFX_COUNT; i++) {
		char rel[64];
		snprintf(rel, sizeof(rel), "galeria/%s-tira.png", efx_effects[i].id);
		strips[i] = obs_module_file(rel);
		items[i] = (struct mv_gallery_item){i, obs_module_text(efx_effects[i].name_key), strips[i]};
	}
	struct dstr footer = {0};
	dstr_printf(&footer, "EfectotronFX %s by DarthPoti", EFECTOTRONFX_VERSION);
	struct mv_gallery_labels labels = {obs_module_text("Galeria.Titulo"), obs_module_text("Galeria.Ayuda"),
					   obs_module_text("Galeria.Aplicar"), obs_module_text("Galeria.Cerrar"),
					   footer.array};
	show(MV_GUIDE_ABI, obs_frontend_get_main_window(), &labels, items, EFX_COUNT, apply_effect, NULL);
	dstr_free(&footer);
	for (int i = 0; i < EFX_COUNT; i++)
		bfree(strips[i]);
}

void efectotronfx_gallery_menu(void)
{
	if (efectotronfx_load_gallery())
		efectotronfx_menu_add("MenuCP.Galeria", "Menu.Galeria", open_gallery, NULL);
}
