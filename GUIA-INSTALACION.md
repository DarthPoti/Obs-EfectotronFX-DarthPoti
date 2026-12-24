# Guía de instalación de EfectotronFX by DarthPoti

Necesitas OBS Studio 30 o superior. Cierra OBS antes de instalar.

## Windows 10/11

1. Descarga `EfectotronFX-X.Y.Z-windows-x64-instalador.exe` desde Releases.
2. Ábrelo. Si Windows avisa de que el archivo no está firmado, pulsa «Más información» › «Ejecutar de todas formas».
3. El instalador encuentra la carpeta de OBS solo. Si OBS está abierto, te pedirá que lo cierres.
4. Abre OBS. En Herramientas › CodePoti › EfectotronFX verás la guía, las novedades y «Buscar actualizaciones».

**A mano (zip):** copia el contenido de `obs-plugins` y `data` del zip dentro de la carpeta de OBS (normalmente `C:\Program Files\obs-studio`). Vale hasta OBS 33; para OBS 34 usa el instalador, que ya instala en la carpeta nueva.

**Desinstalar:** Configuración de Windows › Aplicaciones › «EfectotronFX by DarthPoti».

## macOS 11 o superior

1. Descarga `EfectotronFX-X.Y.Z-macos.zip` y descomprímelo (doble clic).
2. Doble clic en `instalar.command`.
3. Abre OBS.

Se instala en `~/Library/Application Support/obs-studio/plugins/efectotronfx.plugin`.

### Si macOS dice que no puede abrirlo o te ofrece «Trasladar a la papelera»

Es normal: EfectotronFX no está firmado con una cuenta de desarrollador de Apple (cuesta 99 $/año) y macOS bloquea por defecto todo lo descargado de internet que no lo esté. **No lo mandes a la papelera**: pulsa **Hecho** (o **Cancelar**) y elige una de estas dos opciones.

**Opción A (sin Terminal):**
1. Abre **Ajustes del Sistema › Privacidad y seguridad**.
2. Baja hasta el apartado **Seguridad**. Verás un aviso: *«Se ha bloqueado el uso de "instalar.command"…»*. Pulsa **Abrir igualmente** y confirma con tu contraseña o Touch ID.
3. Vuelve a hacer doble clic en `instalar.command` y, si pregunta, pulsa **Abrir**.

(En macOS 14 o anterior también vale: clic derecho sobre `instalar.command` › **Abrir** › **Abrir**.)

**Opción B (Terminal, un solo comando):**
1. Abre **Terminal** (Aplicaciones › Utilidades).
2. Escribe `xattr -dr com.apple.quarantine ` (con un espacio al final), arrastra la carpeta descomprimida `EfectotronFX-X.Y.Z-macos` a la ventana de Terminal y pulsa Intro.
3. Ya puedes hacer doble clic en `instalar.command`.

**Instalación a mano (si prefieres no usar el script):** en Finder, menú **Ir › Ir a la carpeta…**, pega `~/Library/Application Support/obs-studio/plugins` (crea la carpeta `plugins` si no existe) y copia dentro `efectotronfx.plugin`. Después ejecuta en Terminal `xattr -dr com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/efectotronfx.plugin` para que OBS pueda cargarlo.

## Linux x86_64

```bash
tar xzf EfectotronFX-X.Y.Z-linux-x86_64.tar.gz
cd EfectotronFX-X.Y.Z-linux-x86_64
./instalar.sh
```

Se instala en `~/.config/obs-studio/plugins/efectotronfx`. Para OBS instalado con Flatpak, copia la carpeta `efectotronfx` a `~/.var/app/com.obsproject.Studio/config/obs-studio/plugins/`.

## Primer uso

La primera vez que abras OBS aparecerá una guía de 8 pasos. Puedes volver a verla en Herramientas › CodePoti › EfectotronFX › Guía de uso.

1. Clic derecho en la fuente (o la escena) › Filtros › + › **EfectotronFX by DarthPoti**.
2. Elige el **efecto** y ajusta sus tres controles.
3. Pruébalo con **⚡ Disparo** (entra, dura 2 s y se va solo).
4. Pon atajos en Ajustes › Atajos de teclado › «EfectotronFX» para usarlo en directo o con el Stream Deck.

## Problemas frecuentes

- **No aparece el filtro:** comprueba que la versión de OBS es 30 o superior y que copiaste las dos carpetas (`obs-plugins` y `data`).
- **No se ve el efecto:** mira que esté activo (▶ Activar) y, si marcaste «solo en directo», que la escena esté en directo.
- **El efecto sale de golpe al apagar el ojo:** es normal; el ojo lo apaga del todo. Para que salga suave, usa «■ Desactivar» o su atajo.
- **La imagen sale sin efecto y en el registro pone «no se pudo cargar»:** reinstala el plugin (falta un archivo de efectos). OBS sigue funcionando con normalidad.
