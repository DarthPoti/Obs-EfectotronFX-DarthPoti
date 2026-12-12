<p align="center"><img src="assets/efectotronfx-portada-fondo-oscuro-1280x640.png" alt="EfectotronFX by DarthPoti" width="720"></p>
# EfectotronFX by DarthPoti

**Efectos visuales para OBS Studio que entran y salen con suavidad.** CRT retro, glitch, VHS, holograma, visión nocturna... en cualquier fuente (cámara, juego o la escena entera), con pocos controles fáciles y lanzados con un atajo, un botón del Stream Deck o al cambiar de escena.

Gratis y de código abierto: una alternativa gratuita a StreamFX y a los packs de shaders de pago. Windows, macOS y Linux. Autor: **DarthPoti**.

## Características

- Filtro **«EfectotronFX by DarthPoti»** para cualquier fuente o escena, con **10 efectos**: CRT retro, VHS, glitch, cristal esmerilado, holograma gama Tron, visión nocturna, pixelado, filtros de color, cámara térmica y viñeta con aberración.
- **Galería** con miniaturas animadas en Herramientas › CodePoti › EfectotronFX: un clic y el efecto se pone en la fuente seleccionada.
- Efectos por **GPU**: no gastan nada mientras están apagados.
- Solo **tres controles claros** por efecto, sin parámetros técnicos.
- **Transición suave** de entrada y salida, con tiempos y curva a elegir.
- **Disparo**: el efecto entra, dura el tiempo elegido (2 s por defecto, en total) y se va solo.
- **Atajos de teclado** y **Stream Deck** (disparo, activar, desactivar, alternar).
- **Solo en directo**: se activa al pasar a directo la escena con esa fuente.
- **Momentos del juego**: el efecto salta solo al ganar o perder una ronda o la partida. Mira la imagen de la fuente del juego 5 veces por segundo; **nunca lee la memoria del juego**, así que es seguro con los antitrampas.
- Perfil de ejemplo de **Valorant** (juego en español) y asistente para **crear perfiles de cualquier juego**, que se exportan e importan.
- **Combos** de hasta 3 efectos y **★ Favoritos**.
- Si un efecto falla, la imagen pasa tal cual: **nunca rompe OBS**.

## Instalación

Descarga el paquete de tu sistema desde [Releases](https://github.com/DarthPoti/Obs-EfectotronFX-DarthPoti/releases) y sigue [GUIA-INSTALACION.md](GUIA-INSTALACION.md). En Windows, el instalador va dentro de un .zip.

## Uso rápido

1. En **Fuentes**, haz clic derecho sobre la fuente (o la escena) › **Filtros**.
2. Pulsa **+** › **EfectotronFX by DarthPoti**.
3. Elige el **efecto** y ajusta sus tres controles.
4. En **Cuándo se ve**, elige si está activo desde el principio o solo en directo, y los tiempos de entrada, salida y disparo.
5. Pruébalo con **⚡ Disparo**, **▶ Activar** y **■ Desactivar**.

## Momentos del juego

1. Pon el filtro en la fuente del juego (o en la cámara, y elige el juego en **Fuente que vigila**).
2. En **Juego** elige el tuyo o deja **Automático**.
3. En cada momento (ronda ganada, ronda perdida, victoria, derrota) marca la casilla, elige el efecto o combo y la duración. Debajo salen los ajustes de esos efectos solo para ese momento (por ejemplo, holograma verde al ganar y rojo al perder). Pulsa **▶ Probar este momento** para verlo.

Para otro juego o idioma: **Crea tus propios momentos** › nombre del juego › momento › ajusta el recuadro sobre un texto que solo salga en ese momento › **📸 Capturar ahora** (2 o 3 veces en partidas distintas). Comparte tu perfil con **Exportar** y **Importar**.

## Stream Deck y atajos

En **Ajustes › Atajos de teclado**, busca «EfectotronFX» y pon una tecla a disparo, activar, desactivar o alternar. En el Stream Deck, asigna esa tecla a un botón con la acción «Tecla de acceso rápido». El ojo del filtro lo enciende o apaga del todo; al encenderlo, el efecto entra con su transición.

## Compilar

Linux: `scripts/build-linux.sh` (necesita libobs-dev, libcurl y qt6-base-dev). Windows y macOS: mira `.github/workflows/release.yml`. Pruebas con OBS real: `tests/obs_harness.c` (xvfb).

## Uso de IA (transparencia)

EfectotronFX lo desarrolla DarthPoti con ayuda de inteligencia artificial (Claude, de Anthropic) para escribir y revisar el código. Todos los shaders están escritos desde cero para este proyecto; no copia código de otros plugins. Cada versión se prueba con OBS real antes de publicarse.

## Licencia

GPL-3.0-or-later. © 2026 DarthPoti.
