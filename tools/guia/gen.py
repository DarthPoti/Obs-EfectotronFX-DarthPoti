#!/usr/bin/env python3
# EfectotronFX by DarthPoti - imagenes de la guia (HTML -> PNG con render.js)
import os, html, sys
OUT = os.path.dirname(os.path.abspath(__file__))
BG, PANEL, PANEL2, RED, BLUE, LIGHT, GREY = '#11161d', '#1a212b', '#232c38', '#cf4655', '#3e8fd6', '#e6ebf0', '#7d8896'

T = {
 'es': dict(
  tag='Efectos visuales por GPU que entran y salen con suavidad', b1='10 efectos', b2='Stream Deck', b3='Gratis', b4='Win · Mac · Linux',
  news='NOVEDADES', n1='Efectos al ganar o perder rondas', n2='Perfil de Valorant y crea los tuyos', n3='Combos de hasta 3 efectos y favoritos',
  mom='Momentos del juego', vig='Fuente que vigila', jue='Juego', auto='Automático', m1='Ronda ganada', m2='Ronda perdida', m3='Victoria', m4='Derrota', fx1='Filtros de color', fx2='Viñeta', fx3='Holograma', fx4='VHS', vic='VICTORIA', momtxt='Solo mira la imagen',
  srcs='Fuentes', cam='Cámara', ovl='Overlay', game='Juego', filt='Filtros', props='Propiedades', hide='Ocultar',
  vfilt='Filtros de efectos', f1='Corrección de color', f2='Recortar/Rellenar', f3='Máscara de imagen',
  efecto='Efecto', holo='Holograma gama Tron', c1='Parpadeo', c2='Líneas de barrido', c3='Marco HUD', gal='O elígelo en Herramientas › CodePoti › EfectotronFX › Galería',
  ini='Activo al abrir OBS', live='Solo mientras esté en directo', ent='Entrada', sal='Salida', disp='Disparo',
  shot='⚡ Disparo', on='▶ Activar', off='■ Desactivar', t_in='entra', t_on='activo', t_out='sale',
  hk='Atajo', sd='Stream Deck', sdtxt='acción «Tecla de acceso rápido»', hkname='EfectotronFX (Cámara): disparo',
  done='¡LISTO!', more='Pon un efecto distinto en cada fuente',
 ),
 'en': dict(
  tag='GPU visual effects that fade in and out smoothly', b1='10 effects', b2='Stream Deck', b3='Free', b4='Win · Mac · Linux',
  news="WHAT'S NEW", n1='Effects when you win or lose rounds', n2='Valorant profile, and make your own', n3='Combos of up to 3 effects and favorites',
  mom='Game moments', vig='Source to watch', jue='Game', auto='Automatic', m1='Round won', m2='Round lost', m3='Victory', m4='Defeat', fx1='Color filters', fx2='Vignette', fx3='Hologram', fx4='VHS', vic='VICTORY', momtxt='It only looks at the image',
  srcs='Sources', cam='Camera', ovl='Overlay', game='Game', filt='Filters', props='Properties', hide='Hide',
  vfilt='Effect filters', f1='Color Correction', f2='Crop/Pad', f3='Image Mask',
  efecto='Effect', holo='Tron hologram', c1='Flicker', c2='Scanlines', c3='HUD frame', gal='Or pick it in Tools › CodePoti › EfectotronFX › Gallery',
  ini='Active when OBS starts', live='Only while it is live', ent='Fade in', sal='Fade out', disp='Shot',
  shot='⚡ Shot', on='▶ Turn on', off='■ Turn off', t_in='in', t_on='active', t_out='out',
  hk='Hotkey', sd='Stream Deck', sdtxt='“Hotkey” action', hkname='EfectotronFX (Camera): shot',
  done='ALL SET!', more='Put a different effect on each source',
 ),
}

CSS = f'''
@font-face{{font-family:Osw;src:url(TK3_WkUHHAIjg75cFRf3bXL8LICs1xZogUE.ttf)}}
@font-face{{font-family:Mono;src:url(J7aHnp1uDWRBEqV98dVQztYldFc7pA.ttf)}}
*{{box-sizing:border-box;margin:0;padding:0}}
body{{width:560px;height:260px;overflow:hidden;background:{BG};font-family:'DejaVu Sans',sans-serif;color:{LIGHT}}}
#stage{{position:relative;width:560px;height:260px;overflow:hidden;
 background:radial-gradient(ellipse at 80% 0%,#1d2a3a 0%,transparent 60%),radial-gradient(ellipse at 0% 100%,#1a2430 0%,transparent 55%),{BG}}}
.grid{{position:absolute;inset:0;background-image:linear-gradient(#ffffff08 1px,transparent 1px),linear-gradient(90deg,#ffffff08 1px,transparent 1px);background-size:20px 20px}}
.osw{{font-family:Osw;letter-spacing:.5px}}
.mono{{font-family:Mono}}
.win{{position:absolute;background:{PANEL};border:1px solid #2e3947;border-radius:6px;box-shadow:0 10px 30px #0008}}
.wt{{height:22px;background:{PANEL2};border-radius:6px 6px 0 0;font-size:10px;color:#aab4c0;padding:5px 9px;border-bottom:1px solid #2e3947}}
.hl{{outline:2px solid {BLUE};outline-offset:2px;border-radius:4px;box-shadow:0 0 14px {BLUE}99}}
.btn{{display:inline-block;background:#2b3542;border:1px solid #3a4655;border-radius:4px;padding:4px 10px;font-size:10px;color:{LIGHT}}}
.arrow{{position:absolute;color:{BLUE};font-size:26px;font-weight:bold}}
.num{{position:absolute;width:20px;height:20px;border-radius:50%;background:{BLUE};color:#fff;font:bold 11px/20px 'DejaVu Sans';text-align:center;box-shadow:0 2px 8px #0008}}
.box{{position:absolute;border-radius:5px;display:flex;align-items:center;justify-content:center;font:bold 18px Osw}}
.check{{display:inline-block;width:14px;height:14px;border-radius:3px;font-size:11px;line-height:14px;text-align:center;color:#fff}}
'''

def page(body):
    return f'<!DOCTYPE html><html><head><meta charset="utf-8"><style>{CSS}</style></head><body><div id="stage"><div class="grid"></div>{body}</div></body></html>'

def e(s): return html.escape(s)
def wordmark(size):
    return f'<span class="osw" style="font-size:{size}px;font-weight:bold;letter-spacing:2px">EFECTO<span style="color:{BLUE}">TRON</span><span style="color:{RED}">FX</span></span>'
def chk(on=True):
    return f'<span class="check" style="background:{BLUE if on else "#2b3542"};border:1px solid {BLUE if on else "#4a5563"}">{"✓" if on else ""}</span>'
def combo(v, w=170):
    return f'<span class="btn" style="min-width:{w}px;display:inline-flex;justify-content:space-between">{e(v)}<span>▾</span></span>'

def p1(t):
    badges=''.join(f'<span style="border:1px solid #3a4655;background:#1a212bcc;border-radius:12px;padding:4px 10px;font-size:11px;margin:0 4px;">{e(b)}</span>' for b in (t['b1'],t['b2'],t['b3'],t['b4']))
    return page(f'''
<img src="efectotronfx-icono-256.png" style="position:absolute;left:40px;top:34px;height:112px">
<div style="position:absolute;left:166px;top:56px">{wordmark(44)}<div class="mono" style="color:{GREY};font-size:13px;margin-top:2px">BY DARTHPOTI</div></div>
<div style="position:absolute;top:168px;width:100%;text-align:center;font-size:15px">{e(t['tag'])}</div>
<div style="position:absolute;top:204px;width:100%;text-align:center">{badges}</div>''')

def news(t, ver):
    items=''.join(f'<div style="margin:9px 0;font-size:15px"><span style="color:{BLUE};font-weight:bold">✚</span>&nbsp; {e(x)}</div>' for x in (t['n1'],t['n2'],t['n3']))
    return page(f'''
<img src="efectotronfx-icono-256.png" style="position:absolute;left:40px;top:56px;height:148px">
<div style="position:absolute;left:214px;top:40px">
 <div class="osw" style="color:{BLUE};font-size:15px;letter-spacing:3px">{e(t['news'])}</div>
 <div class="osw" style="font-size:52px;line-height:60px;font-weight:bold">v{ver}</div>
 {items}
</div>''')

def p2(t):
    rows=''.join(f'<div style="padding:5px 10px;font-size:11px;{st}">{e(n)}</div>' for n,st in ((t['cam'],f'background:{BLUE}55;font-weight:bold'),(t['ovl'],'color:#aab4c0'),(t['game'],'color:#aab4c0')))
    return page(f'''
<div class="win" style="left:22px;top:30px;width:250px;height:200px">
 <div class="wt">{e(t['srcs'])}</div>
 <div style="padding-top:6px">{rows}</div>
 <div class="win" style="left:118px;top:42px;width:118px;font-size:11px;padding:4px 0">
  <div style="padding:4px 10px;color:#aab4c0">{e(t['hide'])}</div>
  <div style="padding:4px 10px;background:{BLUE};color:#fff">{e(t['filt'])}</div>
  <div style="padding:4px 10px;color:#aab4c0">{e(t['props'])}</div>
 </div>
</div>
<div class="num" style="left:108px;top:58px">1</div>
<div class="arrow" style="left:282px;top:104px">➜</div>
<div class="win" style="left:318px;top:30px;width:222px;height:200px">
 <div class="wt">{e(t['vfilt'])} — {e(t['cam'])}</div>
 <div style="position:absolute;left:10px;bottom:10px"><span class="btn hl" style="font-size:13px;padding:1px 9px">+</span></div>
 <div class="win" style="left:28px;top:70px;width:184px;font-size:10.5px;padding:4px 0">
  <div style="padding:4px 10px;color:#aab4c0">{e(t['f1'])}</div>
  <div style="padding:5px 10px;background:{BLUE};color:#fff;font-weight:bold">EfectotronFX by DarthPoti</div>
  <div style="padding:4px 10px;color:#aab4c0">{e(t['f2'])}</div>
  <div style="padding:4px 10px;color:#aab4c0">{e(t['f3'])}</div>
 </div>
</div>
<div class="num" style="left:362px;top:203px">2</div>
<div class="num" style="left:500px;top:100px">3</div>''')

def slider(pct, val):
    return (f'<div style="display:flex;align-items:center;gap:8px"><div style="width:120px;height:4px;background:#3a4655;border-radius:2px;position:relative">'
            f'<div style="width:{pct}%;height:4px;background:{BLUE};border-radius:2px"></div><div style="position:absolute;left:{pct-2}%;top:-5px;width:14px;height:14px;border-radius:50%;background:{LIGHT}"></div></div>'
            f'<span class="btn">{e(val)}</span></div>')

def row(label, ctl, hl=''):
    return f'<div style="display:flex;align-items:center;margin:9px 0;font-size:11px"><div style="width:120px;text-align:right;color:#aab4c0;padding-right:10px">{e(label)}</div><div class="{hl}">{ctl}</div></div>'

def p3(t):
    return page(f'''
<div class="win" style="left:18px;top:14px;width:524px;height:204px">
 <div class="wt">EfectotronFX by DarthPoti</div>
 <img src="holograma.png" style="position:absolute;left:14px;top:36px;width:200px;height:112px;border-radius:4px;border:1px solid #3a4655">
 <div style="position:absolute;left:226px;top:30px">
  {row(t['efecto'], combo(t['holo'], 150), 'hl')}
  {row(t['c1'], slider(40, '40'))}
  {row(t['c2'], slider(60, '60'))}
  {row(t['c3'], chk(True))}
 </div>
</div>
<div style="position:absolute;left:18px;top:228px;font-size:12px;color:#9fb3c8">✦ {e(t['gal'])}</div>''')

def p4(t):
    return page(f'''
<div class="win" style="left:40px;top:18px;width:480px;height:224px">
 <div class="wt">EfectotronFX by DarthPoti</div>
 <div style="padding:8px 14px">
  <div style="display:flex;gap:8px;align-items:center;font-size:11.5px;margin:8px 0 6px 40px">{chk(True)} {e(t['ini'])}</div>
  <div class="hl" style="display:inline-flex;gap:8px;align-items:center;font-size:11.5px;margin:4px 0 6px 40px;padding:2px 4px">{chk(False)} {e(t['live'])}</div>
  {row(t['ent'], slider(14, '400 ms'))}
  {row(t['sal'], slider(14, '400 ms'))}
  {row(t['disp'], slider(5, '2 s'), 'hl')}
 </div>
</div>''')

def p5(t):
    seg=lambda w,c,l: f'<div style="width:{w}px;height:28px;background:{c};display:flex;align-items:center;justify-content:center;font-size:11px;color:#fff">{e(l)}</div>'
    return page(f'''
<div style="position:absolute;left:40px;top:40px;display:flex;gap:10px">
 <span class="btn hl" style="padding:8px 16px;font-size:13px">{e(t['shot'])}</span>
 <span class="btn" style="padding:8px 16px;font-size:13px">{e(t['on'])}</span>
 <span class="btn" style="padding:8px 16px;font-size:13px">{e(t['off'])}</span>
</div>
<div style="position:absolute;left:40px;top:130px;display:flex;border-radius:5px;overflow:hidden;border:1px solid #3a4655">
 {seg(100, BLUE+'88', t['t_in'])}{seg(280, BLUE, t['t_on'])}{seg(100, BLUE+'88', t['t_out'])}
</div>
<div class="mono" style="position:absolute;left:40px;top:168px;width:480px;display:flex;justify-content:space-between;font-size:11px;color:#9fb3c8"><span>0 s</span><span>2 s</span></div>''')

def p6(t):
    key=lambda k: f'<span class="mono" style="background:#2b3542;border:1px solid #4a5563;border-bottom-width:3px;border-radius:4px;padding:2px 7px;font-size:12px">{k}</span>'
    sd=''.join(f'<div style="width:34px;height:34px;border-radius:6px;background:{"#1f3a57" if i==5 else "#222a35"};border:1px solid {BLUE if i==5 else "#333d4a"};display:flex;align-items:center;justify-content:center;font-size:15px">{"⚡" if i==5 else ""}</div>' for i in range(8))
    return page(f'''
<div class="win" style="left:26px;top:30px;width:250px;height:110px;padding:32px 14px 0">
 <div class="wt" style="position:absolute;left:0;top:0;width:100%">{e(t['hk'])}</div>
 <div style="font-size:11px;color:#aab4c0;margin-bottom:12px">{e(t['hkname'])}</div>
 <div>{key('Ctrl')} + {key('F9')}</div>
</div>
<div class="arrow" style="left:290px;top:70px">➜</div>
<div style="position:absolute;left:330px;top:18px;width:210px;font-size:11px;line-height:14px;color:#aab4c0">{e(t['sd'])}<br>{e(t['sdtxt'])}</div>
<div style="position:absolute;left:330px;top:58px;display:grid;grid-template-columns:repeat(4,34px);gap:6px;padding:8px;background:#0b0f14;border-radius:10px">{sd}</div>''')

def pmom(t):
    rows=''.join(f'<div style="display:flex;align-items:center;gap:8px;margin:5px 0;font-size:11px">{chk(True)}<span style="width:92px">{e(m)}</span>{combo(fx, 108)}</div>' for m,fx in ((t['m1'],t['fx1']),(t['m2'],t['fx2']),(t['m3'],t['fx3']),(t['m4'],t['fx4'])))
    return page(f'''
<div class="win" style="left:18px;top:14px;width:316px;height:232px">
 <div class="wt">🎮 {e(t['mom'])}</div>
 <div style="padding:6px 12px">
  {row(t['vig'], combo(t['game'], 120))}
  <div class="hl" style="display:inline-block">{row(t['jue'], combo(t['auto'], 120))}</div>
  {rows}
 </div>
</div>
<div class="arrow" style="left:344px;top:100px">➜</div>
<div style="position:absolute;left:384px;top:62px;width:160px;height:92px;border-radius:6px;background:linear-gradient(135deg,#0f3a3a,#123f4a);border:1px solid #2e6f6f;display:flex;align-items:center;justify-content:center;box-shadow:0 0 24px #2fd6c066">
 <span class="osw" style="font-size:30px;font-weight:bold;color:#3ff0c8;letter-spacing:1px">{e(t['vic'])}</span></div>
<div style="position:absolute;left:384px;top:166px;width:160px;text-align:center;font-size:11px;color:#9fb3c8">✦ {e(t['momtxt'])}</div>''')

def p7(t):
    return page(f'''
<div style="position:absolute;left:62px;top:50px;width:150px;height:150px;border-radius:50%;border:6px solid {BLUE};display:flex;align-items:center;justify-content:center;box-shadow:0 0 30px {BLUE}66"><span style="font-size:84px;line-height:1">✓</span></div>
<div style="position:absolute;left:250px;top:58px">
 <div class="osw" style="font-size:46px;font-weight:bold;line-height:54px">{e(t['done'])}</div>
 <div style="margin-top:12px;font-size:14px">{e(t['more'])}</div>
 <div class="mono" style="margin-top:22px;font-size:13px;color:#9fb3c8">github.com/DarthPoti/<br>Obs-EfectotronFX-DarthPoti</div>
</div>''')

if __name__ == '__main__':
    ver = sys.argv[1] if len(sys.argv) > 1 else '1.0.0'
    for lang, t in T.items():
        for name, fn in [('paso-1', p1), ('paso-2', p2), ('paso-3', p3), ('paso-4', p4), ('paso-5', p5), ('paso-6', p6), ('paso-7', pmom), ('paso-8', p7)]:
            open(os.path.join(OUT, f'{lang}-{name}.html'), 'w').write(fn(t))
        open(os.path.join(OUT, f'{lang}-novedades.html'), 'w').write(news(t, ver))
    print('ok')
