/*
 * EfectotronFX by DarthPoti - guia de primeros pasos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La primera vez que se abre OBS con EfectotronFX instalado aparece una guia
 * corta, paso a paso, en una ventana propia dentro de OBS (imagenes y
 * botones Atras / Siguiente; guide-qt.cpp). Si esa ventana no se puede
 * abrir se usan las ventanas del propio sistema (Windows, macOS y Linux). Se puede volver a ver en Herramientas > EfectotronFX: guia de uso.
 * Tras cada actualizacion aparece una guia corta con las novedades de la
 * version (que se ha anadido, mejorado o cambiado).
 */
#include <obs-module.h>
#include <stdlib.h>
#include <obs-frontend-api.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <string.h>
#include <stdio.h>
#include "guide.h"
#include "guide-qt.h"
#include "version.h"
#include "galeria.h"

#define GUIDE_STEPS 8
#define GUIDE_URL "https://github.com/DarthPoti/Obs-EfectotronFX-DarthPoti#uso-r%C3%A1pido"

static volatile bool guide_open = false;

/* Muestra un paso. Devuelve true para seguir, false para cerrar la guia. */
#if defined(_WIN32)
#include <windows.h>
static wchar_t *wide(const char *s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
	wchar_t *w = bmalloc(sizeof(wchar_t) * (n > 0 ? n : 1));
	if (n <= 0 || !MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n))
		w[0] = 0;
	return w;
}
static bool show_step(const char *title, const char *text, bool last)
{
	struct dstr t = {0};
	dstr_printf(&t, "%s\n\n%s", text, obs_module_text(last ? "Guia.PieFinal" : "Guia.PieWin"));
	wchar_t *wt = wide(t.array), *wc = wide(title);
	int r = MessageBoxW(NULL, wt, wc,
			    (last ? MB_OK : MB_OKCANCEL) | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
	bfree(wt);
	bfree(wc);
	dstr_free(&t);
	return r == IDOK;
}
#else
#include <sys/wait.h>
#include <unistd.h>
/* ejecuta un programa y devuelve su codigo de salida y lo que escribe */
static int run_capture(char *const argv[], char *out, size_t outsz)
{
	int fd[2];
	if (pipe(fd) != 0)
		return -1;
	pid_t pid = fork();
	if (pid == 0) {
		dup2(fd[1], 1);
		close(fd[0]);
		execvp(argv[0], argv);
		_exit(127);
	}
	close(fd[1]);
	int st = 0;
	if (pid > 0) {
		ssize_t n = read(fd[0], out, outsz - 1);
		out[n > 0 ? n : 0] = 0;
		waitpid(pid, &st, 0);
	}
	close(fd[0]);
	return pid > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static bool show_step(const char *title, const char *text, bool last)
{
	const char *next = obs_module_text("Guia.Siguiente");
	const char *close = obs_module_text(last ? "Guia.Terminar" : "Guia.Cerrar");
	char out[256] = {0};
#ifdef __APPLE__
	struct dstr esc = {0}, script = {0};
	dstr_copy(&esc, text);
	dstr_replace(&esc, "\\", "\\\\");
	dstr_replace(&esc, "\"", "\\\"");
	if (last)
		dstr_printf(&script,
			    "button returned of (display dialog \"%s\" with title \"%s\" buttons {\"%s\"} "
			    "default button 1)",
			    esc.array, title, close);
	else
		dstr_printf(&script,
			    "button returned of (display dialog \"%s\" with title \"%s\" buttons {\"%s\", \"%s\"} "
			    "default button 2 cancel button 1)",
			    esc.array, title, close, next);
	char *argv[] = {"osascript", "-e", script.array, NULL};
	int code = run_capture(argv, out, sizeof(out));
	dstr_free(&esc);
	dstr_free(&script);
	return !last && code == 0 && strstr(out, next) != NULL;
#else
	struct dstr t = {0}, ti = {0}, ok = {0}, no = {0};
	dstr_printf(&t, "--text=%s", text);
	dstr_printf(&ti, "--title=%s", title);
	dstr_printf(&ok, "--ok-label=%s", last ? close : next);
	dstr_printf(&no, "--cancel-label=%s", close);
	char *argv_q[] = {"zenity", "--question", "--no-markup", "--width=460", ti.array, t.array, ok.array, no.array, NULL};
	char *argv_i[] = {"zenity", "--info", "--no-markup", "--width=460", ti.array, t.array, ok.array, NULL};
	int code = run_capture(last ? argv_i : argv_q, out, sizeof(out));
	if (code == 127 || code < 0) {
		/* sin zenity: la guia queda en el registro y en la web */
		blog(LOG_INFO, "[EfectotronFX] %s: %s", title, text);
		code = 0;
	}
	dstr_free(&t);
	dstr_free(&ti);
	dstr_free(&ok);
	dstr_free(&no);
	return !last && code == 0;
#endif
}
#endif

static void *guide_thread(void *param)
{
	bool update = param != NULL;
	os_set_thread_name("efectotronfx-guia");
	if (update) {
		/* guia de actualizacion: novedades + recordatorio de la guia completa */
		struct dstr title = {0}, text = {0};
		dstr_printf(&title, "EfectotronFX by DarthPoti %s - %s", EFECTOTRONFX_VERSION,
			    obs_module_text("Novedades.Titulo"));
		dstr_printf(&text, "%s\n\n%s", obs_module_text("Novedades.Texto"),
			    obs_module_text("Novedades.Pie"));
		show_step(title.array, text.array, true);
		dstr_free(&title);
		dstr_free(&text);
		guide_open = false;
		return NULL;
	}
	for (int i = 1; i <= GUIDE_STEPS; i++) {
		char key[32], tkey[32];
		snprintf(key, sizeof(key), "Guia.%d", i);
		snprintf(tkey, sizeof(tkey), "Guia.Titulo%d", i);
		struct dstr title = {0};
		dstr_printf(&title, "EfectotronFX by DarthPoti (%d/%d) - %s", i, GUIDE_STEPS, obs_module_text(tkey));
		bool go = show_step(title.array, obs_module_text(key), i == GUIDE_STEPS);
		dstr_free(&title);
		if (!go)
			break;
	}
	guide_open = false;
	return NULL;
}

/* ---------- ventana propia dentro de OBS (Qt) ---------- */

#ifdef _WIN32
/* En Windows la ventana y el menu van en efectotronfx-guia.dll (compilada con
 * MSVC como el Qt de OBS); el plugin se compila con MinGW y solo la llama en
 * C. Se carga una vez y no se descarga. */
static HMODULE guide_dll(void)
{
	static HMODULE h = NULL;
	static bool tried = false;
	if (tried)
		return h;
	tried = true;
	char *rel = obs_module_file("efectotronfx-guia.dll");
	/* obs_module_file puede dar una ruta relativa con '/': LoadLibraryExW
	 * con LOAD_WITH_ALTERED_SEARCH_PATH necesita la ruta absoluta con '\\' */
	char *path = rel ? os_get_abs_path_ptr(rel) : NULL;
	if (path) {
		for (char *c = path; *c; c++)
			if (*c == '/')
				*c = '\\';
		wchar_t *w = wide(path);
		h = LoadLibraryExW(w, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
		bfree(w);
		if (!h)
			blog(LOG_WARNING, "[EfectotronFX] no se pudo cargar %s", path);
	}
	bfree(path);
	bfree(rel);
	return h;
}
static void *guide_sym(const char *name)
{
	HMODULE h = guide_dll();
	return h ? (void *)GetProcAddress(h, name) : NULL;
}
static mv_guide_qt_show_fn load_qt_guide(void)
{
	return (mv_guide_qt_show_fn)guide_sym("mv_guide_qt_show");
}
static mv_menu_qt_add_fn load_qt_menu_add(void)
{
	return (mv_menu_qt_add_fn)guide_sym("mv_menu_qt_add");
}
static mv_menu_qt_remove_all_fn load_qt_menu_remove(void)
{
	return (mv_menu_qt_remove_all_fn)guide_sym("mv_menu_qt_remove_all");
}
mv_gallery_qt_show_fn efectotronfx_load_gallery(void)
{
	return (mv_gallery_qt_show_fn)guide_sym("mv_gallery_qt_show");
}
static mv_gallery_qt_close_fn load_gallery_close(void)
{
	return (mv_gallery_qt_close_fn)guide_sym("mv_gallery_qt_close");
}
#elif defined(MV_NO_QT)
static mv_guide_qt_show_fn load_qt_guide(void)
{
	return NULL;
}
static mv_menu_qt_add_fn load_qt_menu_add(void)
{
	return NULL;
}
static mv_menu_qt_remove_all_fn load_qt_menu_remove(void)
{
	return NULL;
}
mv_gallery_qt_show_fn efectotronfx_load_gallery(void)
{
	return NULL;
}
static mv_gallery_qt_close_fn load_gallery_close(void)
{
	return NULL;
}
#else
static mv_guide_qt_show_fn load_qt_guide(void)
{
	return mv_guide_qt_show;
}
static mv_menu_qt_add_fn load_qt_menu_add(void)
{
	return mv_menu_qt_add;
}
static mv_menu_qt_remove_all_fn load_qt_menu_remove(void)
{
	return mv_menu_qt_remove_all;
}
mv_gallery_qt_show_fn efectotronfx_load_gallery(void)
{
	return mv_gallery_qt_show;
}
static mv_gallery_qt_close_fn load_gallery_close(void)
{
	return mv_gallery_qt_close;
}
#endif

static bool qt_menu_used = false;

void efectotronfx_menu_add(const char *key_short, const char *key_full, void (*cb)(void *), void *data)
{
	mv_menu_qt_add_fn add = load_qt_menu_add();
	void *mw = obs_frontend_get_main_window();
	if (add && mw && add(MV_GUIDE_ABI, mw, "EfectotronFX", obs_module_text(key_short), cb, data) == 1) {
		qt_menu_used = true;
		return;
	}
	obs_frontend_add_tools_menu_item(obs_module_text(key_full), cb, data);
}

static char *guide_image(const char *name)
{
	const char *loc = obs_get_locale();
	struct dstr rel = {0};
	dstr_printf(&rel, "guia/%s/%s.png", loc && strncmp(loc, "es", 2) == 0 ? "es" : "en", name);
	char *path = obs_module_file(rel.array);
	dstr_free(&rel);
	return path;
}

/* Arma las paginas y abre la ventana. update: empieza por las novedades de
 * la version y se salta la bienvenida (ya lo tenia instalado). */
static bool show_qt_guide(bool update)
{
	mv_guide_qt_show_fn fn = load_qt_guide();
	void *parent = obs_frontend_get_main_window();
	if (!fn || !parent)
		return false;

	struct mv_guide_page pages[GUIDE_STEPS + 1];
	char *imgs[GUIDE_STEPS + 1] = {0};
	struct dstr chips[GUIDE_STEPS + 1] = {0};
	struct dstr news_title = {0}, news_text = {0}, footer = {0};
	int n = 0;

	if (update) {
		dstr_printf(&news_title, "%s %s", obs_module_text("Novedades.Titulo"), EFECTOTRONFX_VERSION);
		dstr_printf(&news_text, "%s\n\n%s", obs_module_text("Novedades.Texto"),
			    obs_module_text("Novedades.SigueGuia"));
		dstr_copy(&chips[n], obs_module_text("Guia.ChipNovedades"));
		imgs[n] = guide_image("novedades");
		pages[n] = (struct mv_guide_page){chips[n].array, news_title.array, news_text.array, imgs[n]};
		n++;
	}
	for (int i = update ? 2 : 1; i <= GUIDE_STEPS; i++) {
		char key[32], tkey[32], img[16];
		snprintf(key, sizeof(key), "Guia.%d", i);
		snprintf(tkey, sizeof(tkey), "Guia.Titulo%d", i);
		snprintf(img, sizeof(img), "paso-%d", i);
		dstr_printf(&chips[n], obs_module_text("Guia.Chip"), i, GUIDE_STEPS);
		imgs[n] = guide_image(img);
		pages[n] = (struct mv_guide_page){chips[n].array, obs_module_text(tkey), obs_module_text(key),
						  imgs[n]};
		n++;
	}
	dstr_printf(&footer, "EfectotronFX %s by DarthPoti", EFECTOTRONFX_VERSION);
	struct mv_guide_labels labels = {
		obs_module_text("Guia.TituloVentana"), obs_module_text("Guia.Atras"),
		obs_module_text("Guia.Siguiente"),     obs_module_text("Guia.Cerrar"),
		obs_module_text("Guia.Terminar"),      footer.array,
	};
	bool ok = fn(MV_GUIDE_ABI, parent, &labels, pages, n, 0) == 1;

	for (int i = 0; i < n; i++) {
		bfree(imgs[i]);
		dstr_free(&chips[i]);
	}
	dstr_free(&news_title);
	dstr_free(&news_text);
	dstr_free(&footer);
	return ok;
}

/* Desde el hilo de la interfaz (menu o arranque de OBS). Si la ventana Qt
 * no esta disponible, usa las ventanas del sistema de antes. */
static void start_guide(bool update)
{
	if (show_qt_guide(update))
		return;
	if (guide_open)
		return;
	guide_open = true;
	pthread_t th;
	if (pthread_create(&th, NULL, guide_thread, update ? (void *)1 : NULL) == 0)
		pthread_detach(th);
	else
		guide_open = false;
}

static void menu_guide(void *data)
{
	(void)data;
	start_guide(false);
}

static void menu_news(void *data)
{
	(void)data;
	start_guide(true);
}

enum guide_kind { GUIDE_NONE, GUIDE_FULL, GUIDE_UPDATE };

/* Decide que guia toca (primera instalacion, actualizacion o ninguna) y
 * guarda la version vista en la carpeta de ajustes del plugin. */
static enum guide_kind guide_check_and_mark(void)
{
	char *dir = obs_module_config_path("");
	char *path = obs_module_config_path("estado.json");
	enum guide_kind kind = GUIDE_NONE;
	if (dir && path) {
		os_mkdirs(dir);
		obs_data_t *d = obs_data_create_from_json_file(path);
		if (!d)
			d = obs_data_create();
		const char *seen = obs_data_get_string(d, "guia_version");
		if (!*seen && !obs_data_get_bool(d, "guia_vista"))
			kind = GUIDE_FULL; /* primera instalacion */
		else if (strcmp(seen, EFECTOTRONFX_VERSION) != 0)
			kind = GUIDE_UPDATE; /* version nueva (o 0.1.0-beta.2, que solo guardaba guia_vista) */
		if (kind != GUIDE_NONE) {
			obs_data_set_bool(d, "guia_vista", true);
			obs_data_set_string(d, "guia_version", EFECTOTRONFX_VERSION);
			obs_data_save_json_safe(d, path, "tmp", "bak");
		}
		obs_data_release(d);
	}
	bfree(dir);
	bfree(path);
	return kind;
}

static void on_event(enum obs_frontend_event ev, void *data)
{
	(void)data;
	if (ev == OBS_FRONTEND_EVENT_EXIT && qt_menu_used) {
		/* quitar nuestras opciones del menu antes de que se descargue el
		 * plugin: asi Qt nunca llama a codigo que ya no esta */
		mv_gallery_qt_close_fn gc = load_gallery_close();
		if (gc)
			gc();
		mv_menu_qt_remove_all_fn rm = load_qt_menu_remove();
		if (rm)
			rm();
		qt_menu_used = false;
		return;
	}
	if (ev != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	/* solo para pruebas: abre los filtros de una fuente al arrancar */
	const char *test_src = getenv("EFECTOTRONFX_ABRIR_FILTROS");
	if (test_src && *test_src) {
		obs_source_t *s = obs_get_source_by_name(test_src);
		if (s)
			obs_frontend_open_source_filters(s);
		obs_source_release(s);
		return;
	}
	enum guide_kind k = guide_check_and_mark();
	if (k != GUIDE_NONE)
		start_guide(k == GUIDE_UPDATE);
}

void efectotronfx_guide_init(void)
{
	efectotronfx_gallery_menu();
	efectotronfx_menu_add("MenuCP.Guia", "Menu.Guia", menu_guide, NULL);
	efectotronfx_menu_add("MenuCP.Novedades", "Menu.Novedades", menu_news, NULL);
	obs_frontend_add_event_callback(on_event, NULL);
}

void efectotronfx_guide_shutdown(void)
{
	obs_frontend_remove_event_callback(on_event, NULL);
}
