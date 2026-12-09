/* EfectotronFX by DarthPoti - galeria de efectos (ventana con miniaturas)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "guide-qt.h"
/* anade "Galeria de efectos" al menu Herramientas > CodePoti > EfectotronFX */
void efectotronfx_gallery_menu(void);
/* funcion de la ventana Qt (guide.c: en Windows sale de la DLL) */
mv_gallery_qt_show_fn efectotronfx_load_gallery(void);
