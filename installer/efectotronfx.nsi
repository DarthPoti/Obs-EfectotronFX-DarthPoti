; EfectotronFX by DarthPoti - instalador para Windows (NSIS) con la plantilla común CodePoti
; Copyright (C) 2026 DarthPoti
; SPDX-License-Identifier: GPL-3.0-or-later
;
; makensis -DVERSION=x.y.z -DPKG=<carpeta del paquete> -DOUTFILE=<exe> efectotronfx.nsi
; Instala en la carpeta nueva de OBS (C:\ProgramData\obs-studio\plugins\efectotronfx), válida en OBS 34;
; con OBS 30-32 deja además la copia que esas versiones buscan. Ver codepoti-instalador.nsh.

!define CP_ID     "efectotronfx"
!define CP_NOMBRE "EfectotronFX"
!define CP_FRASE  "el plugin de OBS de efectos visuales que entran y salen con suavidad (CRT, glitch, VHS, holograma...)"

!include "${__FILEDIR__}\codepoti-instalador.nsh"
