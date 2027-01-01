# Historial de cambios de EfectotronFX by DarthPoti

## 1.1.0-beta.5 - sin publicar

- **Los efectos de los momentos saltan mucho antes.** El de ronda ganada o perdida sale en cuanto aparece el cartel: antes esperaba 5 segundos por si era la última ronda. Los de victoria y derrota también salen antes, porque la imagen se mira 15 veces por segundo en lugar de 5.
- **Última ronda:** sale el efecto de ronda y, cuando llega el cartel de la partida, el de victoria o derrota lo sustituye, aunque tengas puesto un tiempo mínimo entre efectos. Si prefieres que en la última ronda salga solo el de la partida, sube «Esperar antes del efecto de ronda» a 5 s.
- El detector ya no ve los efectos del propio plugin: un efecto en marcha no le tapa el siguiente cartel.
- Reconocer los carteles gasta bastante menos procesador en cada mirada.
- EfectotronFX avisa a los demás plugins by DarthPoti cuando reconoce un momento (ronda ganada, ronda perdida, victoria, derrota) o lanzas un efecto. DuoQ, el bot de chat, puede comentarlo solo.

## 1.1.0-beta.4 - 2026-12-31

- **Momentos del juego, texto corregido:** el panel y el README decían que es seguro con los antitrampas, y eso no lo podemos garantizar. Ahora dicen solo lo que hace el plugin: mira la imagen y nunca lee la memoria del juego. El funcionamiento no cambia.
- Nombre con los colores de la gama Tron en la portada, el instalador de Windows y la guía.

## 1.1.0-beta.3 - 2026-12-26

- Fuera el momento «te matan»: los momentos son ronda ganada, ronda perdida, victoria y derrota de partida.
- **Ajustes propios en cada momento:** dentro de cada momento salen los ajustes de sus efectos (colores, intensidad...), aparte de los del efecto fijo. Por ejemplo, holograma verde al ganar y rojo al perder. De serie, el holograma sale rojo en ronda perdida y derrota.
- Holograma: nuevo color **Verde**, además de azul, rojo y personalizado.
- **Instalador de Windows preparado para OBS 34:** instala en la carpeta nueva de plugins de OBS, sigue funcionando en OBS 30 a 33, quita la copia antigua y tiene opción para OBS portátil.

## 1.1.0-beta.2 - 2026-12-14

- **Arreglo importante en Windows:** la 1.1.0-beta.1 no cargaba en OBS 33 para Windows (pedía a obs.dll una función que OBS no tiene). Ahora carga. En Mac y Linux no cambia nada.

## 1.1.0-beta.1 - 2026-12-09

Primera versión pública (beta): funciona entera, quedan detalles por pulir. Incluye todo lo de la 1.0.0 (10 efectos por GPU, galería, disparo, atajos y Stream Deck; detalle en el historial completo) y además:

- **Momentos del juego** (opcionales: se activan con su casilla): el filtro vigila la imagen de una fuente (la del juego) y lanza un efecto cuando reconoce un momento: te matan, ronda ganada, ronda perdida, victoria o derrota. Cada momento tiene su casilla, su efecto (o combo) y su duración, y un botón para probarlo. Solo mira la imagen: nunca lee la memoria del juego.
- **Fuente que vigila** y **Juego** en el panel. «Automático» usa el perfil del juego que engancha la Captura de juego o, si no lo sabe (capturadora, captura de pantalla, Mac), prueba con todos.
- Perfil de ejemplo **Valorant** (juego en español): ronda ganada, ronda perdida, victoria y derrota.
- **Crea tus propios momentos** para cualquier juego: recuadro, «📸 Capturar ahora» y «Probar con la imagen de ahora». Los perfiles se **exportan e importan** en un archivo.
- El efecto fijo es opcional: de serie viene **«Ninguno»** y la imagen se ve normal.
- **Combos** de hasta 3 efectos y **★ Favoritos** (combos guardados para todos tus filtros).
- En la última ronda, el efecto de ronda espera (5 s de serie, ajustable) por si llega el cartel de victoria o derrota de la partida: así solo sale el de partida.
- **⏱ Tiempo mínimo entre efectos** (opcional, de 1 s a 10 min): evita efectos dobles o por error, venga el lanzamiento de un atajo, del Stream Deck o de un momento del juego.
- Guía con un paso nuevo sobre los momentos.

## 1.0.0 - no se publicó por separado (va dentro de 1.1.0-beta.1)

Primera versión estable.

- Filtro «EfectotronFX by DarthPoti» para cualquier fuente o escena, con **10 efectos por GPU**: CRT retro, VHS, glitch, cristal esmerilado, holograma gama Tron, visión nocturna, pixelado (cuadrado o hexagonal), filtros de color (cine, frío, cálido, blanco y negro, sepia y gama Tron), cámara térmica y viñeta con aberración.
- Cada efecto tiene pocos controles fáciles y una miniatura en el panel.
- **Galería de efectos** (Herramientas › CodePoti › EfectotronFX) con miniaturas animadas: aplica el efecto a la fuente seleccionada con un clic.
- El efecto entra y sale con una transición suave (tiempos y curva a elegir). El holograma entra con un barrido de luz.
- **Disparo**: entra, dura el tiempo elegido (2 s por defecto, en total) y se va solo.
- Atajos de teclado (disparo, activar, desactivar, alternar), válidos también para Stream Deck.
- Activación automática mientras la fuente está en directo (al cambiar de escena).
- Guía con imágenes en el primer arranque, menú CodePoti, instalador y actualizador comunes de la gama Tron.
- Si un efecto falla, la imagen pasa tal cual: nunca rompe OBS. Apagado no gasta nada.
