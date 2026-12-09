/*
 * EfectotronFX by DarthPoti - efectos visuales por GPU (CRT, glitch, VHS,
 * holograma...) para cualquier fuente, que entran y salen con suavidad.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _WIN32
#define _GNU_SOURCE /* dladdr */
#endif
#include <obs-module.h>
#include <util/dstr.h>
#include <util/platform.h>
#include "version.h"
#include "updater.h"
#include "guide.h"
#include "efectotronfx.h"
#include "momentos.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("efectotronfx", "es-ES")
OBS_MODULE_AUTHOR("DarthPoti")

extern struct obs_source_info efectotronfx_filter_info;

const char *obs_module_name(void)
{
	return "EfectotronFX";
}

const char *obs_module_description(void)
{
	return "EfectotronFX by DarthPoti: efectos visuales por GPU que se activan con una transicion suave";
}

/* Deja el plugin cargado en memoria hasta que se cierre OBS del todo. Si al
 * salir hay una ventana del actualizador abierta o una descarga a medias, su
 * hilo sigue teniendo codigo al que volver y OBS no se cuelga ni se cierra
 * con error. */
static void pin_module(void)
{
#ifdef _WIN32
	HMODULE h = NULL;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
				(LPCWSTR)(void *)pin_module, &h))
		blog(LOG_WARNING, "[EfectotronFX] no se pudo fijar el modulo en memoria");
#else
	Dl_info info;
	if (dladdr((void *)pin_module, &info) && info.dli_fname) {
		if (!dlopen(info.dli_fname, RTLD_NOW | RTLD_NODELETE))
			blog(LOG_WARNING, "[EfectotronFX] no se pudo fijar el modulo en memoria");
	}
#endif
}

/* URL file:/// absoluta de un archivo de data/ (o NULL). En Windows
 * obs_module_file da una ruta RELATIVA ("../../data/...") con '\\' y
 * espacios ("Program Files"): Qt no encuentra la imagen y sale el icono de
 * archivo roto. Hace falta la ruta absoluta, con '/' y lo raro codificado. */
char *efectotronfx_file_url(const char *file)
{
	char *rel = obs_module_file(file);
	char *abs = rel ? os_get_abs_path_ptr(rel) : NULL;
	bfree(rel);
	if (!abs)
		return NULL;
	struct dstr url = {0};
	dstr_copy(&url, "file://");
	if (abs[0] != '/')
		dstr_cat(&url, "/"); /* C:/... -> file:///C:/... */
	for (const unsigned char *c = (const unsigned char *)abs; *c; c++) {
		if (*c == '\\')
			dstr_cat_ch(&url, '/');
		else if (*c <= ' ' || *c >= 0x7f || *c == '%' || *c == '#' || *c == '?' || *c == '"' ||
			 *c == '\'' || *c == '<' || *c == '>')
			dstr_catf(&url, "%%%02X", *c);
		else
			dstr_cat_ch(&url, (char)*c);
	}
	bfree(abs);
	return url.array;
}

/* Texto de ayuda del filtro con el logo de EfectotronFX delante. */
void efectotronfx_add_info(obs_properties_t *props, const char *name, const char *text)
{
	char *url = efectotronfx_file_url("logo-efectotronfx.png");
	if (!url) {
		obs_properties_add_text(props, name, text, OBS_TEXT_INFO);
		return;
	}
	struct dstr s = {0};
	dstr_printf(&s,
		    "<table><tr><td><img src=\"%s\" width=\"48\" "
		    "height=\"48\"></td><td style=\"padding-left:10px;"
		    "vertical-align:middle\">%s</td></tr></table>",
		    url, text);
	obs_properties_add_text(props, name, s.array, OBS_TEXT_INFO);
	dstr_free(&s);
	bfree(url);
}

bool obs_module_load(void)
{
	pin_module();
	efx_profiles_load();
	obs_register_source(&efectotronfx_filter_info);
	blog(LOG_INFO, "[EfectotronFX] by DarthPoti, version %s cargado", EFECTOTRONFX_VERSION);
	return true;
}

void obs_module_post_load(void)
{
	efectotronfx_guide_init();
	efectotronfx_updater_init();
}

void obs_module_unload(void)
{
	efectotronfx_guide_shutdown();
	efectotronfx_updater_shutdown();
	efx_profiles_free();
}
