#!/usr/bin/env python3
# EfectotronFX by DarthPoti - genera data/effects/*.effect con la cabecera comun
import sys, os
OUT = sys.argv[1]
HEAD = '''// EfectotronFX by DarthPoti - efecto "{name}"
// Copyright (C) 2026 DarthPoti
// SPDX-License-Identifier: GPL-3.0-or-later
// Escrito desde cero para EfectotronFX. {desc}
// Comunes: nivel (0..1) mezcla original y efecto; tiempo en s; tam = px.
// Controles: {ctrl}

uniform float4x4 ViewProj;
uniform texture2d image;
uniform float2 tam;
uniform float nivel;
uniform float tiempo;
uniform float p0;
uniform float p1;
uniform float p2;
uniform float p3;
uniform float3 colA;
uniform float3 colB;
{extra_uniforms}
sampler_state textureSampler {{
	Filter   = Linear;
	AddressU = Clamp;
	AddressV = Clamp;
}};

sampler_state borderSampler {{
	Filter   = Linear;
	AddressU = Border;
	AddressV = Border;
	BorderColor = 00000000;
}};

struct VertData {{
	float4 pos : POSITION;
	float2 uv  : TEXCOORD0;
}};

VertData VSDefault(VertData v_in)
{{
	VertData vert_out;
	vert_out.pos = mul(float4(v_in.pos.xyz, 1.0), ViewProj);
	vert_out.uv  = v_in.uv;
	return vert_out;
}}

float hash1(float n)
{{
	return frac(sin(n * 127.1) * 43758.5453);
}}

float hash2(float2 p)
{{
	return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);
}}

float luma(float3 c)
{{
	return dot(c, float3(0.299, 0.587, 0.114));
}}

'''
TAIL = '''
// OBS mezcla el resultado con alfa premultiplicado (ONE, INVSRCALPHA)
float4 PSMain(VertData v_in) : TARGET
{
	float4 c = PSEfecto(v_in);
	return float4(c.rgb * c.a, c.a);
}

technique Draw
{
	pass
	{
		vertex_shader = VSDefault(v_in);
		pixel_shader  = PSMain(v_in);
	}
}
'''
E = {}

E['vhs'] = dict(name='VHS', desc='Cinta de video gastada: temblor horizontal, color corrido, ruido y banda de tracking.',
 ctrl='p0 = desgaste, p1 = temblor, p2 = color', body='''
float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float t = tiempo;
	// temblor: ondulacion lenta + saltos por linea
	float fila = floor(uv.y * tam.y / 2.0);
	float onda = sin(uv.y * 9.0 + t * 1.7) * 0.0025 + sin(uv.y * 41.0 - t * 5.3) * 0.0012;
	float salto = (hash2(float2(fila, floor(t * 24.0))) - 0.5) * 0.0018;
	float2 p = uv + float2((onda + salto) * p1 * 2.0, 0.0);
	// banda de tracking que baja despacio
	float yb = frac(t * 0.11);
	float banda = saturate(1.0 - abs(uv.y - yb) * 28.0);
	p.x += banda * 0.02 * p0 * (hash2(float2(fila, t)) - 0.3);
	// color corrido (croma desplazado a la derecha)
	float d = (1.5 + 5.0 * p2) / tam.x;
	float y = luma(image.Sample(textureSampler, p).rgb);
	float3 cr = image.Sample(textureSampler, p + float2(d, 0.0)).rgb;
	float3 cl = image.Sample(textureSampler, p - float2(d * 0.5, 0.0)).rgb;
	float3 croma = (cr + cl) * 0.5 - luma((cr + cl) * 0.5);
	float3 col = y + croma * (1.0 + 0.6 * p2);
	col = lerp(col, col * float3(1.05, 0.98, 0.92), p2);
	// ruido y nieve
	float n = hash2(uv * tam + frac(t * 7.0) * 113.0);
	col += (n - 0.5) * 0.18 * p0;
	col += banda * p0 * 0.35 * step(0.7, n);
	// lineas de video y suavizado general
	col *= 1.0 - 0.08 * (0.5 + 0.5 * sin(uv.y * tam.y * 3.14159));
	col = lerp(col, col * 0.92 + 0.04, p0 * 0.5);
	float4 fx = float4(saturate(col), image.Sample(textureSampler, p).a);
	return lerp(orig, fx, nivel);
}
''')

E['glitch'] = dict(name='Glitch', desc='Cortes digitales: bloques desplazados, separacion RGB y lineas rotas.',
 ctrl='p0 = intensidad, p1 = frecuencia, p2 = color', body='''
float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float ranura = floor(tiempo * (4.0 + 20.0 * p1));
	float activo = step(1.0 - (0.25 + 0.7 * p1), hash1(ranura));
	// bloques: bandas horizontales que se desplazan
	float bandas = 8.0 + floor(hash1(ranura * 3.1) * 24.0);
	float b = floor(uv.y * bandas);
	float mover = step(0.6, hash2(float2(b, ranura))) * activo;
	float dx = (hash2(float2(b * 1.7, ranura + 4.0)) - 0.5) * 0.15 * p0 * mover;
	// microcortes finos
	float fino = step(0.985, hash2(float2(floor(uv.y * tam.y / 3.0), ranura))) * activo;
	dx += (hash1(ranura + uv.y) - 0.5) * 0.05 * p0 * fino;
	float2 p = float2(uv.x + dx, uv.y);
	// separacion RGB
	float s = (2.0 + 18.0 * p2 * (0.3 + activo)) / tam.x;
	float4 g = image.Sample(borderSampler, p);
	float r = image.Sample(borderSampler, p + float2(s, 0.0)).r;
	float bl = image.Sample(borderSampler, p - float2(s, 0.0)).b;
	float a = max(g.a, max(image.Sample(borderSampler, p + float2(s, 0.0)).a, image.Sample(borderSampler, p - float2(s, 0.0)).a));
	float3 col = float3(r, g.g, bl);
	// bloques de color invertido de vez en cuando
	float inv = step(0.93, hash2(float2(b, ranura + 9.0))) * activo * p0;
	col = lerp(col, 1.0 - col, inv);
	float4 fx = float4(col, a);
	return lerp(orig, fx, nivel);
}
''')

E['cristal'] = dict(name='Cristal esmerilado', desc='Desenfoque granulado como un cristal de ducha, con tinte y brillo.',
 ctrl='p0 = desenfoque, p1 = tinte (fuerza), p2 = brillo; colA = color del tinte', body='''
float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float radio = (2.0 + 40.0 * p0) * (tam.y / 1080.0);
	float2 px = 1.0 / tam;
	float4 acc = float4(0.0, 0.0, 0.0, 0.0);
	float ang0 = hash2(uv * tam) * 6.2831853;
	// 16 muestras en espiral con giro al azar por pixel: grano de cristal
	for (int i = 0; i < 16; i++) {
		float fi = float(i);
		float r = sqrt((fi + 0.5) / 16.0) * radio;
		float a = ang0 + fi * 2.39996;
		acc += image.Sample(textureSampler, uv + float2(cos(a), sin(a)) * r * px);
	}
	acc /= 16.0;
	float3 col = acc.rgb;
	col = lerp(col, col * colA + colA * 0.08, p1 * 0.6);
	col = col * (0.85 + 0.5 * p2) + 0.06 * p2;
	float4 fx = float4(saturate(col), acc.a);
	return lerp(orig, fx, nivel);
}
''')

E['holograma'] = dict(name='Holograma gama Tron', desc='Diseno de Patricia (holograma.frag), traducido a libobs.',
 ctrl='p0 = parpadeo, p1 = lineas, p2 = marco (0/1), p3 = modo (0 transformar, 1 materializar); colA = base, colB = brillo',
 extra='uniform texture2d marco;\n', body='''
float4 holo(float2 p, float2 uv0, float extra)
{
	float esc = tam.y / 1080.0;
	float2 px = 1.0 / tam;
	float ranura = floor(tiempo * 8.0);
	float hayGlitch = step(1.0 - (0.10 + 0.25 * p0 + extra), hash1(ranura));
	float banda = floor(p.y * 24.0);
	float corte = step(0.80, hash1(banda + ranura * 31.0)) * hayGlitch;
	p.x += (hash1(banda * 7.0 + ranura) - 0.5) * 0.035 * corte * (0.4 + p0);
	float yb = 1.0 - frac(tiempo / 3.2);
	float db = (p.y - yb) / 0.035;
	float barrido = exp(-db * db);
	p.x += barrido * 0.004;
	float2 ca = float2(2.0 * esc * px.x * (1.0 + 2.0 * hayGlitch), 0.0);
	float4 cG = image.Sample(textureSampler, p);
	float r = image.Sample(textureSampler, p + ca).r;
	float b = image.Sample(textureSampler, p - ca).b;
	float3 rgb = float3(r, cG.g, b);
	float a = cG.a;
	float l = luma(rgb);
	float2 o = 1.5 * esc * px;
	float4 sx1 = image.Sample(textureSampler, p + float2(o.x, 0.0));
	float4 sx2 = image.Sample(textureSampler, p - float2(o.x, 0.0));
	float4 sy1 = image.Sample(textureSampler, p + float2(0.0, o.y));
	float4 sy2 = image.Sample(textureSampler, p - float2(0.0, o.y));
	float lx = luma(sx1.rgb) * sx1.a - luma(sx2.rgb) * sx2.a;
	float ly = luma(sy1.rgb) * sy1.a - luma(sy2.rgb) * sy2.a;
	float borde = saturate(length(float2(lx, ly)) * 2.2);
	float3 col = lerp(colA * 0.30, colB, smoothstep(0.04, 0.95, l));
	col += colB * borde * 1.3;
	float yref = p.y * 1080.0 - tiempo * 24.0;
	float lin = 0.5 + 0.5 * sin(6.2831853 * yref / 4.0);
	col *= 1.0 - (0.10 + 0.45 * p1) * lin;
	col *= 1.0 - 0.08 * p1 * (0.5 + 0.5 * sin(6.2831853 * (p.y * 1080.0 + tiempo * 60.0) / 120.0));
	col += colB * barrido * 0.45;
	float f = 1.0 - p0 * 0.14 * hash1(floor(tiempo * 14.0));
	f *= 1.0 - (0.45 + 0.25 * p0) * step(1.0 - (0.015 + 0.05 * p0 + extra), hash1(floor(tiempo * 16.0) + 3.7));
	col += (hash2(p * tam + frac(tiempo) * 91.0) - 0.5) * 0.05;
	float alfa = a * saturate(0.22 + l * 0.95 + borde) * 0.88 * f;
	float4 m = marco.Sample(textureSampler, uv0);
	float am = m.a * p2 * 0.85 * f;
	col = lerp(col, colB * 1.1, am);
	alfa = max(alfa, am);
	return float4(col * f, alfa);
}

float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float ys = lerp(-0.04, 1.04, nivel);
	float dentro = 1.0 - smoothstep(ys - 0.004, ys + 0.004, uv.y);
	float extra = 0.35 * (1.0 - smoothstep(0.0, 0.6, nivel)) * step(0.001, nivel);
	float4 h = holo(uv, uv, extra);
	float filo = exp(-abs(uv.y - ys) / 0.006) * step(0.001, nivel) * step(nivel, 0.999);
	float4 fuera = lerp(orig, float4(0.0, 0.0, 0.0, 0.0), p3);
	float4 res = lerp(fuera, h, dentro);
	res.rgb += colB * filo * 1.2;
	res.a = max(res.a, filo * 0.9);
	return res;
}
''')

E['nocturna'] = dict(name='Vision nocturna', desc='Gafas de vision nocturna: verde fosforo, grano y vineta circular.',
 ctrl='p0 = verde (intensidad), p1 = grano, p2 = vineta', body='''
float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float l = luma(orig.rgb);
	l = saturate(pow(l, 0.75) * 1.35 + 0.04);
	float3 verde = float3(0.18, 1.0, 0.32);
	float3 col = lerp(float3(l, l, l), l * verde, 0.4 + 0.6 * p0);
	float n = hash2(floor(uv * tam / 1.5) + frac(tiempo * 23.0) * 71.0);
	col += (n - 0.5) * 0.35 * p1 * verde;
	col *= 1.0 - 0.06 * (0.5 + 0.5 * sin(uv.y * tam.y * 1.5 + tiempo * 40.0));
	float2 d = (uv - 0.5) * float2(tam.x / tam.y, 1.0);
	float vin = 1.0 - smoothstep(0.35, 0.35 + 0.6 * (1.0 - p2) + 0.05, length(d) * (0.6 + 0.9 * p2));
	col *= lerp(1.0, vin, 0.4 + 0.6 * p2);
	col *= 1.0 + 0.03 * sin(tiempo * 31.0);
	float4 fx = float4(saturate(col), orig.a);
	return lerp(orig, fx, nivel);
}
''')

E['pixelado'] = dict(name='Pixelado', desc='Mosaico de pixeles cuadrados o hexagonales.',
 ctrl='p0 = tamano del pixel, p1 = forma (0 cuadrado, 1 hexagono)', body='''
float2 hexcentro(float2 q, float s)
{
	// rejilla hexagonal (filas desplazadas): centro de la celda mas cercana
	float2 r = float2(1.0, 1.7320508) * s;
	float2 h = r * 0.5;
	float2 a = (floor(q / r) + 0.5) * r;
	float2 b = (floor((q - h) / r) + 0.5) * r + h;
	float2 da = q - a;
	float2 dbb = q - b;
	return dot(da, da) < dot(dbb, dbb) ? a : b;
}

float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float s = (4.0 + 60.0 * p0 * p0) * (tam.y / 1080.0);
	// el mosaico crece con la transicion (de nitido a pixelado)
	s = max(1.0, lerp(1.0, s, nivel));
	float2 q = uv * tam;
	float2 c;
	if (p1 > 0.5)
		c = hexcentro(q, s);
	else
		c = (floor(q / s) + 0.5) * s;
	float4 fx = image.Sample(textureSampler, c / tam);
	return lerp(orig, fx, saturate(nivel * 4.0));
}
''')

E['color'] = dict(name='Filtros de color', desc='Looks de color: cine, frio, calido, blanco y negro, sepia y gama Tron.',
 ctrl='p0 = intensidad, p1 = preset (0 cine, 1 frio, 2 calido, 3 b/n, 4 sepia, 5 Tron)', body='''
float3 look(float3 c, float pr)
{
	float l = luma(c);
	if (pr < 0.5) {
		// cine: sombras verdeazuladas, luces calidas, mas contraste
		float3 s = lerp(float3(0.0, 0.10, 0.14), float3(1.0, 0.92, 0.80), smoothstep(0.0, 1.0, l));
		float3 k = saturate((c - 0.5) * 1.15 + 0.5);
		return lerp(k, k * s * 1.25, 0.55);
	}
	if (pr < 1.5)
		return saturate(c * float3(0.88, 1.0, 1.18) + float3(0.0, 0.02, 0.05));
	if (pr < 2.5)
		return saturate(c * float3(1.15, 1.02, 0.84) + float3(0.04, 0.01, 0.0));
	if (pr < 3.5) {
		float g = saturate((l - 0.5) * 1.2 + 0.5);
		return float3(g, g, g);
	}
	if (pr < 4.5)
		return saturate(float3(l * 1.07 + 0.05, l * 0.88 + 0.03, l * 0.66));
	// gama Tron: duotono rojo/azul electricos apagados
	float3 rojo = float3(0.81, 0.27, 0.33);
	float3 azul = float3(0.24, 0.56, 0.84);
	float3 d = lerp(float3(0.04, 0.05, 0.08), lerp(rojo, azul, smoothstep(0.25, 0.85, l)), smoothstep(0.02, 0.6, l));
	return saturate(d + smoothstep(0.85, 1.0, l) * 0.6);
}

float4 PSMain(VertData v_in) : TARGET
{
	float4 orig = image.Sample(textureSampler, v_in.uv);
	float3 col = lerp(orig.rgb, look(orig.rgb, p1), p0);
	return lerp(orig, float4(col, orig.a), nivel);
}
''')

E['termica'] = dict(name='Camara termica', desc='Vision de calor: la luminosidad se pasa a una paleta termica.',
 ctrl='p0 = paleta (0 hierro, 1 arcoiris, 2 blanco caliente), p1 = contraste', body='''
float3 hierro(float t)
{
	float3 a = float3(0.02, 0.0, 0.12);
	float3 b = float3(0.45, 0.0, 0.55);
	float3 c = float3(0.95, 0.25, 0.10);
	float3 d = float3(1.0, 0.85, 0.15);
	float3 e = float3(1.0, 1.0, 0.95);
	if (t < 0.25) return lerp(a, b, t / 0.25);
	if (t < 0.5) return lerp(b, c, (t - 0.25) / 0.25);
	if (t < 0.75) return lerp(c, d, (t - 0.5) / 0.25);
	return lerp(d, e, (t - 0.75) / 0.25);
}

float3 arcoiris(float t)
{
	return saturate(float3(1.5 - abs(t * 4.0 - 3.0), 1.5 - abs(t * 4.0 - 2.0), 1.5 - abs(t * 4.0 - 1.0)));
}

float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	// un poco de suavizado: el calor no tiene bordes nitidos
	float2 o = 2.0 / tam;
	float l = (luma(orig.rgb) * 2.0 + luma(image.Sample(textureSampler, uv + float2(o.x, 0.0)).rgb) +
		   luma(image.Sample(textureSampler, uv - float2(o.x, 0.0)).rgb) +
		   luma(image.Sample(textureSampler, uv + float2(0.0, o.y)).rgb) +
		   luma(image.Sample(textureSampler, uv - float2(0.0, o.y)).rgb)) / 6.0;
	l = saturate((l - 0.5) * (0.8 + 1.6 * p1) + 0.5);
	float3 col;
	if (p0 < 0.5)
		col = hierro(l);
	else if (p0 < 1.5)
		col = arcoiris(l);
	else
		col = float3(l, l, l);
	float4 fx = float4(col, orig.a);
	return lerp(orig, fx, nivel);
}
''')

E['vineta'] = dict(name='Vineta y aberracion', desc='Bordes oscurecidos (o de color) y separacion de color de lente.',
 ctrl='p0 = fuerza de la vineta, p1 = aberracion; colA = color de la vineta', body='''
float4 PSMain(VertData v_in) : TARGET
{
	float2 uv = v_in.uv;
	float4 orig = image.Sample(textureSampler, uv);
	float2 d = uv - 0.5;
	float2 sep = d * (12.0 * p1) / tam.x * (tam.x / 1920.0) * 4.0;
	float4 g = image.Sample(textureSampler, uv);
	float r = image.Sample(textureSampler, uv - sep).r;
	float b = image.Sample(textureSampler, uv + sep).b;
	float3 col = float3(r, g.g, b);
	float dist = length(d * float2(tam.x / tam.y, 1.0)) / 0.9;
	float v = smoothstep(0.85 - 0.55 * p0, 1.2 - 0.3 * p0, dist) * (0.35 + 0.65 * p0);
	col = lerp(col, colA, saturate(v));
	float4 fx = float4(col, g.a);
	return lerp(orig, fx, nivel);
}
''')

for k, e in E.items():
    with open(os.path.join(OUT, k + '.effect'), 'w') as f:
        f.write(HEAD.format(name=e['name'], desc=e['desc'], ctrl=e['ctrl'], extra_uniforms=e.get('extra', '')))
        f.write(e['body'].replace('float4 PSMain(VertData v_in) : TARGET', 'float4 PSEfecto(VertData v_in)'))
        f.write(TAIL)
print('ok', len(E))
