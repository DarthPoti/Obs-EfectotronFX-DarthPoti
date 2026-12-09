#!/usr/bin/env python3
# EfectotronFX by DarthPoti - imagenes de la guia (HTML -> PNG con render.js)
import os, html, sys
OUT = os.path.dirname(os.path.abspath(__file__))
BG, PANEL, PANEL2, RED, BLUE, LIGHT, GREY = '#11161d', '#1a212b', '#232c38', '#cf4655', '#3e8fd6', '#e6ebf0', '#7d8896'

T = {
 'es': dict(
  tag='Mueve fuentes y grupos de A a B con animación suave', b1='Fuentes y grupos', b2='Stream Deck', b3='Gratis', b4='Win · Mac · Linux',
  news='NOVEDADES', n1='Logo en el panel del filtro', n2='Instalador con diseño nuevo', n3='Tus ajustes se mantienen',
  srcs='Fuentes', cam='Cámara', ovl='Overlay', game='Juego', filt='Filtros', props='Propiedades', hide='Ocultar',
  vfilt='Filtros de efectos', f1='Corrección de color', f2='Recortar/Rellenar', f3='Máscara de imagen',
  canvas='Lienzo', capA='Capturar posición A', capB='Capturar posición B',
  preset='Preset', pval='Al centro y más grande', resize='Cambiar el tamaño en los presets', apply='Aplicar preset',
  dur='Duración', curve='Curva', smooth='Suave (recomendada)', anim='Animar también el tamaño', bg='Desenfocar', bgv='Todo lo que hay detrás', btype='Tipo', gauss='Gaussiano',
  eyeon='Encendido = B', eyeoff='Apagado = A', hk='Atajo', sd='Stream Deck', ws='obs-websocket', goB='▶ Ir a B', backA='◀ Volver a A',
  done='¡LISTO!', more='Combina varios filtros a tu gusto',
 ),
 'en': dict(
  tag='Moves sources and groups from A to B with smooth animation', b1='Sources & groups', b2='Stream Deck', b3='Free', b4='Win · Mac · Linux',
  news="WHAT'S NEW", n1='Logo in the filter panel', n2='Installer with a new look', n3='Your settings are kept',
  srcs='Sources', cam='Camera', ovl='Overlay', game='Game', filt='Filters', props='Properties', hide='Hide',
  vfilt='Effect filters', f1='Color Correction', f2='Crop/Pad', f3='Image Mask',
  canvas='Canvas', capA='Capture position A', capB='Capture position B',
  preset='Preset', pval='Center and bigger', resize='Change size in presets', apply='Apply preset',
  dur='Duration', curve='Curve', smooth='Smooth (recommended)', anim='Animate size too', bg='Blur', bgv='Everything behind it', btype='Type', gauss='Gaussian',
  eyeon='On = B', eyeoff='Off = A', hk='Hotkey', sd='Stream Deck', ws='obs-websocket', goB='▶ Go to B', backA='◀ Back to A',
  done='ALL SET!', more='Combine several filters as you like',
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
    return f'<span class="osw" style="font-size:{size}px;font-weight:bold;letter-spacing:2px">MOVE<span style="color:{BLUE}">TRON</span></span>'
def chk(on=True):
    return f'<span class="check" style="background:{BLUE if on else "#2b3542"};border:1px solid {BLUE if on else "#4a5563"}">{"✓" if on else ""}</span>'
def combo(v, w=170):
    return f'<span class="btn" style="min-width:{w}px;display:inline-flex;justify-content:space-between">{e(v)}<span>▾</span></span>'

def p1(t):
    badges=''.join(f'<span style="border:1px solid #3a4655;background:#1a212bcc;border-radius:12px;padding:4px 10px;font-size:11px;margin:0 4px;">{e(b)}</span>' for b in (t['b1'],t['b2'],t['b3'],t['b4']))
    return page(f'''
<img src="efectotronfx-icono-256.png" style="position:absolute;left:96px;top:34px;height:112px">
<div style="position:absolute;left:226px;top:52px">{wordmark(54)}<div class="mono" style="color:{GREY};font-size:13px;margin-top:2px">BY DARTHPOTI</div></div>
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

def canvas(inner, left=24, top=26, w=300, h=170):
    return f'''<div class="win" style="left:{left}px;top:{top}px;width:{w}px;height:{h+22}px">
 <div class="wt">{{c}}</div>
 <div style="position:absolute;left:0;top:22px;width:{w-2}px;height:{h-2}px;background:linear-gradient(135deg,#202c3b,#151b23);overflow:hidden;border-radius:0 0 6px 6px">{inner}</div>
</div>'''

def p3(t):
    cv=canvas(f'<div class="box" style="left:16px;top:96px;width:84px;height:56px;background:{BLUE}44;border:2px solid {BLUE}">A</div>').replace('{c}',e(t['canvas']))
    return page(cv+f'''
<div style="position:absolute;left:346px;top:92px"><span class="btn hl" style="padding:8px 14px;font-size:12px">📍 {e(t['capA'])}</span></div>''')

def p4(t):
    inner=(f'<div class="box" style="left:16px;top:96px;width:84px;height:56px;border:2px dashed #7d8896;color:#7d8896">A</div>'
           f'<div class="box" style="left:96px;top:30px;width:126px;height:84px;background:{BLUE}44;border:2px solid {BLUE}">B</div>'
           f'<div style="position:absolute;left:84px;top:84px;color:{BLUE};font-size:30px;transform:rotate(-35deg)">➜</div>')
    cv=canvas(inner, w=270).replace('{c}',e(t['canvas']))
    return page(cv+f'''
<div style="position:absolute;left:310px;top:30px"><span class="btn hl" style="padding:6px 12px;font-size:11.5px">📍 {e(t['capB'])}</span></div>
<div class="win" style="left:306px;top:84px;width:236px;height:150px;padding:28px 12px 0">
 <div class="wt" style="position:absolute;left:0;top:0;width:100%">{e(t['preset'])}</div>
 <div style="font-size:11px">{combo(t['pval'],206)}</div>
 <div class="hl" style="margin-top:12px;font-size:10.5px;display:flex;align-items:center;gap:7px;padding:3px 4px">{chk(False)} {e(t['resize'])}</div>
 <div style="margin-top:12px"><span class="btn">{e(t['apply'])}</span></div>
</div>''')

def p5(t):
    row=lambda label,ctl,hl='': f'<div style="display:flex;align-items:center;margin:10px 0;font-size:11.5px"><div style="width:150px;text-align:right;color:#aab4c0;padding-right:12px">{e(label)}</div><div class="{hl}">{ctl}</div></div>'
    slider=f'<div style="display:flex;align-items:center;gap:8px"><div style="width:150px;height:4px;background:#3a4655;border-radius:2px;position:relative"><div style="width:16%;height:4px;background:{BLUE};border-radius:2px"></div><div style="position:absolute;left:15%;top:-5px;width:14px;height:14px;border-radius:50%;background:{LIGHT}"></div></div><span class="btn">800 ms</span></div>'
    return page(f'''
<div class="win" style="left:40px;top:16px;width:480px;height:228px">
 <div class="wt">EfectotronFX by DarthPoti</div>
 <div style="padding:6px 14px">
  {row(t['dur'],slider,'hl')}
  {row(t['curve'],combo(t['smooth']),'hl')}
  {row(t['anim'],chk(True))}
  {row(t['bg'],combo(t['bgv']))}
  {row(t['btype'],combo(t['gauss']))}
 </div>
</div>''')

def p6(t):
    key=lambda k: f'<span class="mono" style="background:#2b3542;border:1px solid #4a5563;border-bottom-width:3px;border-radius:4px;padding:2px 7px;font-size:12px">{k}</span>'
    sd=''.join(f'<div style="width:34px;height:34px;border-radius:6px;background:{"#1f3a57" if i==4 else "#222a35"};border:1px solid {BLUE if i==4 else "#333d4a"};display:flex;align-items:center;justify-content:center;font-size:15px">{"⇄" if i==4 else ""}</div>' for i in range(8))
    return page(f'''
<div class="win" style="left:26px;top:24px;width:230px;height:120px;padding:32px 14px 0">
 <div class="wt" style="position:absolute;left:0;top:0;width:100%">{e(t['filt'])}</div>
 <div style="display:flex;align-items:center;gap:10px;font-size:12px;margin-bottom:12px"><span style="font-size:18px">👁</span> {e(t['eyeon'])}</div>
 <div style="display:flex;align-items:center;gap:10px;font-size:12px;color:#7d8896"><span style="font-size:18px;opacity:.4">👁</span> {e(t['eyeoff'])}</div>
</div>
<div style="position:absolute;left:26px;top:166px;display:flex;gap:8px"><span class="btn hl" style="padding:6px 12px;font-size:12px">{e(t['goB'])}</span><span class="btn" style="padding:6px 12px;font-size:12px">{e(t['backA'])}</span></div>
<div style="position:absolute;left:290px;top:30px;font-size:11px;color:#aab4c0">{e(t['hk'])}</div>
<div style="position:absolute;left:290px;top:50px">{key('Ctrl')} + {key('F8')}</div>
<div style="position:absolute;left:290px;top:92px;font-size:11px;color:#aab4c0">{e(t['sd'])}</div>
<div style="position:absolute;left:290px;top:110px;display:grid;grid-template-columns:repeat(4,34px);gap:6px;padding:8px;background:#0b0f14;border-radius:10px">{sd}</div>
<div class="mono" style="position:absolute;left:290px;top:212px;font-size:12px;color:#9fb3c8">+ {e(t['ws'])}</div>''')

def p7(t):
    return page(f'''
<div style="position:absolute;left:62px;top:50px;width:150px;height:150px;border-radius:50%;border:6px solid {BLUE};display:flex;align-items:center;justify-content:center;box-shadow:0 0 30px {BLUE}66"><span style="font-size:84px;line-height:1">✓</span></div>
<div style="position:absolute;left:250px;top:58px">
 <div class="osw" style="font-size:46px;font-weight:bold;line-height:54px">{e(t['done'])}</div>
 <div style="margin-top:12px;font-size:14px">{e(t['more'])}</div>
 <div class="mono" style="margin-top:22px;font-size:13px;color:#9fb3c8">github.com/DarthPoti/<br>Obs-EfectotronFX-DarthPoti</div>
</div>''')

if __name__ == '__main__':
    ver = sys.argv[1] if len(sys.argv) > 1 else '1.2.1'
    for lang, t in T.items():
        for name, fn in [('paso-1', p1), ('paso-2', p2), ('paso-3', p3), ('paso-4', p4), ('paso-5', p5), ('paso-6', p6), ('paso-7', p7)]:
            open(os.path.join(OUT, f'{lang}-{name}.html'), 'w').write(fn(t))
        open(os.path.join(OUT, f'{lang}-novedades.html'), 'w').write(news(t, ver))
    print('ok')
