#!/usr/bin/env python3
# EfectotronFX by DarthPoti - imagenes del instalador NSIS (mismo diseno que los
# demas plugins by DarthPoti): bienvenida oscura 164x314 y cabecera blanca 150x57.
# Uso: python3 gen.py <carpeta con las fuentes Oswald y Share Tech Mono> <icono 1024 png>
import sys, os
from PIL import Image, ImageDraw, ImageFont
FONTS, ICON = sys.argv[1], sys.argv[2]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'installer')
BG, RED, BLUE, LIGHT, GREY, INK = '#11161d', '#cf4655', '#3e8fd6', '#e6ebf0', '#7d8896', '#1a212b'
OSW = os.path.join(FONTS, 'TK3_WkUHHAIjg75cFRf3bXL8LICs1xZogUE.ttf')
MONO = os.path.join(FONTS, 'J7aHnp1uDWRBEqV98dVQztYldFc7pA.ttf')
S = 4  # se dibuja a 4x y se reduce para que quede suave

def spaced(d, xy, text, font, fill, sp, anchor_center=None):
    w = sum(d.textlength(c, font=font) for c in text) + sp * (len(text) - 1)
    x, y = xy
    if anchor_center is not None:
        x = anchor_center - w / 2
    for c in text:
        d.text((x, y), c, font=font, fill=fill)
        x += d.textlength(c, font=font) + sp
    return w

icon = Image.open(ICON).convert('RGBA')

# bienvenida
W, H = 164 * S, 314 * S
im = Image.new('RGB', (W, H), BG)
ic = icon.resize((118 * S, 118 * S), Image.LANCZOS)
im.paste(ic, ((W - ic.width) // 2, 46 * S), ic)
d = ImageDraw.Draw(im)
spaced(d, (0, 196 * S), 'EFECTOTRONFX', ImageFont.truetype(OSW, 25 * S), LIGHT, 1.5 * S, W / 2)
spaced(d, (0, 232 * S), 'BY DARTHPOTI', ImageFont.truetype(MONO, 9 * S), GREY, 2 * S, W / 2)
d.rectangle([0, H - 8 * S, W // 2, H], fill=RED)
d.rectangle([W // 2, H - 8 * S, W, H], fill=BLUE)
im.resize((164, 314), Image.LANCZOS).save(os.path.join(OUT, 'instalador-bienvenida.bmp'))

# cabecera
W, H = 150 * S, 57 * S
im = Image.new('RGB', (W, H), 'white')
ic = icon.resize((38 * S, 38 * S), Image.LANCZOS)
im.paste(ic, (8 * S, (H - ic.height) // 2), ic)
d = ImageDraw.Draw(im)
spaced(d, (52 * S, 15 * S), 'EFECTOTRONFX', ImageFont.truetype(OSW, 15 * S), INK, 1 * S)
spaced(d, (52 * S, 37 * S), '// OBS PLUGIN · BY DARTHPOTI', ImageFont.truetype(MONO, 4.3 * S), GREY, 0.3 * S)
im.resize((150, 57), Image.LANCZOS).save(os.path.join(OUT, 'instalador-cabecera.bmp'))
print('ok')
