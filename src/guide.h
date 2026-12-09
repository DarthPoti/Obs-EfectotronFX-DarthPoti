/* EfectotronFX by DarthPoti - guia de primeros pasos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
void efectotronfx_guide_init(void);
void efectotronfx_guide_shutdown(void);
/* Anade una opcion al menu Herramientas > CodePoti > EfectotronFX (compartido con
 * los demas plugins by DarthPoti). Si no se puede, la pone en Herramientas
 * con el texto largo. Las claves son de los archivos de idioma. */
void efectotronfx_menu_add(const char *key_short, const char *key_full, void (*cb)(void *), void *data);
