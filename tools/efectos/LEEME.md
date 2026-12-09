# Efectos y miniaturas (by DarthPoti)

- `gen.py data/effects` crea los `.effect` de todos los efectos menos el CRT (que está escrito a mano) con la cabecera común.
- Miniaturas de la galería (`data/galeria`): se sacan de los shaders de verdad con la prueba de OBS:
  `EFX_MINIATURAS=1 EFX_IMAGEN=prueba-webcam.png xvfb-run -a ./harness efectotronfx.so data capturas`
  y después se juntan en tiras de 24 fotogramas de 192×108 (PNG a 128 colores) y una imagen fija de 320×180.
