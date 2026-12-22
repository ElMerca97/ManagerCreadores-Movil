#version 150

#pragma optimize(on)

uniform sampler2D map_accumulation; // 0
uniform sampler2D map_modifier;     // 1
uniform sampler2D map_depth;        // 2

uniform float contextWidth;
uniform float contextHeight;
uniform float contextX;
uniform float contextY;

uniform float night; // 1 = partido de noche (cinemática): cielo oscuro y destellos en forma de estrella sobre los focos
uniform float natural; // 1 = video con imagen natural: poco contraste extra, sin tinte, viñeta y halo mínimos
uniform int ssaoOn;     // 0 = calidad sin SSAO: su blur no hace falta
uniform vec2 uvScale;   // resolución dinámica: la parte de los buffers que se dibujó (1,1 = entera)

out vec4 stdout;

// http://mouaif.wordpress.com/2009/01/05/photoshop-math-with-glsl-shaders/

#define GammaCorrection(color, gamma) pow(color, 1.0 / gamma)

// For all settings: 1.0 = 100% 0.5=50% 1.5 = 150%
vec3 ContrastSaturationBrightness(vec3 color, float brt, float con, float sat) {
  const vec3 LumCoeff = vec3(0.2125, 0.7154, 0.0721);
  // Increase or decrease these values to adjust r, g and b color channels seperately
  vec3 AvgLumin = vec3(0.5, 0.5, 0.5);
  vec3 brtColor = color * brt;
  vec3 intensity = vec3(dot(brtColor, LumCoeff));
  vec3 satColor = mix(intensity, brtColor, sat);
  vec3 conColor = mix(AvgLumin, satColor, con);

  return conColor;
}

vec3 AlternateContrast(vec3 color, float bias) {
  return color * (1.0f - bias) + (-cos(clamp(color, 0.0f, 1.0f) * 3.14159265f) * 0.5f + 0.5f) * bias;
}

vec3 Compress(vec3 color, float startThreshold, float endThreshold) {
  float range = endThreshold - startThreshold;
  float compressedRange = 1.0f - startThreshold;
  for (int c = 0; c < 3; c++) {
    if (color[c] > startThreshold) {
      color[c] = (color[c] - startThreshold) / range; // 0 to 1
      color[c] = pow(color[c], 0.5f);
      color[c] = startThreshold + color[c] * compressedRange;
    }
  }
  return color;
}


// FXAA (Timothy Lottes, NVIDIA): suaviza los bordes mirando el contraste de la imagen ya iluminada.
// Reemplaza al detector de bordes viejo (18 lecturas por píxel en ambient + 4 acá) y suaviza también líneas y camisetas.
float Luma(vec3 c) { return sqrt(dot(min(c, vec3(1.0)), vec3(0.299, 0.587, 0.114))); } // aprox. perceptual: la acumulación es lineal
// las 4 lecturas diagonales las hace main(): sirven también para el enfoque
vec3 FXAA(vec2 uv, vec3 rgbM, vec3 rgbNW, vec3 rgbNE, vec3 rgbSW, vec3 rgbSE, vec2 px) {
  float lumaNW = Luma(rgbNW);
  float lumaNE = Luma(rgbNE);
  float lumaSW = Luma(rgbSW);
  float lumaSE = Luma(rgbSE);
  float lumaM = Luma(rgbM);
  float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
  float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
  if (lumaMax - lumaMin < max(0.0312, lumaMax * 0.125)) return rgbM; // sin borde: la mayoría de los píxeles sale acá

  vec2 dir = vec2(-((lumaNW + lumaNE) - (lumaSW + lumaSE)), (lumaNW + lumaSW) - (lumaNE + lumaSE));
  float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.25 * (1.0 / 8.0), 1.0 / 128.0);
  float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
  dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * px;

  vec3 rgbA = 0.5 * (texture(map_accumulation, uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(map_accumulation, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
  vec3 rgbB = rgbA * 0.5 + 0.25 * (texture(map_accumulation, uv - dir * 0.5).rgb + texture(map_accumulation, uv + dir * 0.5).rgb);
  float lumaB = Luma(rgbB);
  return (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
}

vec3 Hot(vec3 c) { return vec3(max(min(c.r, min(c.g, c.b)) - 0.93, 0.0) * 10.0); }

void main(void) {
  vec2 texCoord = gl_FragCoord.xy;
  texCoord.x -= contextX;
  texCoord.y -= contextY;
  texCoord.x /= contextWidth;
  texCoord.y /= contextHeight;

  vec2 px = 1.0 / vec2(textureSize(map_accumulation, 0)); // tamaño de texel real (con renderScale != 1 no es el de la ventana)
  vec2 uv = min(texCoord * uvScale, uvScale - px); // sin pasarse del borde de lo dibujado (lo de afuera es basura de otro cuadro)
  vec4 accum = texture2D(map_accumulation, uv);
  vec3 base = accum.rgb;

  vec3 rgbNW = texture(map_accumulation, uv + vec2(-0.5, -0.5) * px).rgb; // cada lectura entre 4 texeles ya promedia 2x2
  vec3 rgbNE = texture(map_accumulation, uv + vec2( 0.5, -0.5) * px).rgb;
  vec3 rgbSW = texture(map_accumulation, uv + vec2(-0.5,  0.5) * px).rgb;
  vec3 rgbSE = texture(map_accumulation, uv + vec2( 0.5,  0.5) * px).rgb;
  vec3 blur = 0.25 * (rgbNW + rgbNE + rgbSW + rgbSE);
  if (contextWidth * px.x / uvScale.x < 0.9) {
    // supersampling (Ultra 4K): cada píxel de pantalla junta varios del 3D; el promedio ya deja los bordes limpios, sin FXAA ni enfoque
    base = blur;
  } else {
    base = FXAA(uv, base, rgbNW, rgbNE, rgbSW, rgbSE, px);
    // enfoque (máscara de desenfoque): devuelve la nitidez que se come el FXAA. El desenfoque es el 3x3 que dan las 4 diagonales
    // (antes 4 lecturas más en cruz); 0.8 en vez de 0.5 porque este núcleo incluye el centro
    base = max(base + (accum.rgb - blur) * 0.8, vec3(0.0));
  }


  // SSAO blur

  // promedio 4x4 (el tamaño del ruido del SSAO) con 4 lecturas: la textura es lineal y cada lectura entre 4 texeles ya promedia 2x2
  vec2 texelSize = 1.0f / vec2(textureSize(map_modifier, 0));
  float SSAO = 1.0f;
  if (ssaoOn != 0) SSAO = 0.25f * (texture(map_modifier, uv + vec2(-1.5f, -1.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2( 0.5f, -1.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2(-1.5f,  0.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2( 0.5f,  0.5f) * texelSize).g);
  //SSAO = clamp(SSAO * 3.0f - 2.0f, 0.0f, 1.0f);

  //vec3 fragColor = vec3(SSAO);
  vec3 fragColor = base * SSAO;


  float depth = texture2D(map_depth, uv).x;

  // ManagerCreadores: cielo celeste en degradé (antes era un gris blanco parejo).
  // Colores lineales: la salida pasa a sRGB sola (GL_FRAMEBUFFER_SRGB).
  vec3 horizonColor = mix(vec3(0.60, 0.74, 0.91), vec3(0.045, 0.06, 0.12), night);
  vec3 zenithColor = mix(vec3(0.10, 0.27, 0.72), vec3(0.004, 0.007, 0.022), night);

  // sin niebla ni brillo difuso alrededor de lo claro: la imagen queda nítida

  // de noche: destello en estrella (largo en horizontal, corto en vertical) sobre lo que brilla mucho, como los focos
  if (night > 0.0) {
    vec3 flare = vec3(0.0);
    for (int i = 1; i <= 4; i++) {
      float d = float(i) * 9.0;
      float w = 1.0 - float(i) * 0.2;
      flare += (Hot(texture2D(map_accumulation, uv + vec2(d / contextWidth, 0) * uvScale).rgb) +
                Hot(texture2D(map_accumulation, uv - vec2(d / contextWidth, 0) * uvScale).rgb)) * w;
      if (i <= 2) flare += (Hot(texture2D(map_accumulation, uv + vec2(0, d / contextHeight) * uvScale).rgb) +
                            Hot(texture2D(map_accumulation, uv - vec2(0, d / contextHeight) * uvScale).rgb)) * w;
    }
    fragColor += flare * vec3(0.8, 0.9, 1.0) * 0.12 * night;
  }

  if (depth > 0.999f) fragColor = mix(horizonColor, zenithColor, smoothstep(0.35f, 1.0f, texCoord.y)); // cielo

  float brightness = 1.0f;
  float contrastBias = mix(0.35f, 0.1f, natural); // 0 == normal .. 1 == 'fake hdri'
  float saturation = mix(1.12f, 1.0f, natural) * mix(0.4f + SSAO * 0.6f, 0.75f + SSAO * 0.25f, natural); // SSAO shadows are less saturated

  // now happens automagically because of glEnable(GL_FRAMEBUFFER_SRGB)
/*
  fragColor.r = GammaCorrection(fragColor.r, gamma);
  fragColor.g = GammaCorrection(fragColor.g, gamma);
  fragColor.b = GammaCorrection(fragColor.b, gamma);
*/

  fragColor = ContrastSaturationBrightness(fragColor, brightness, 1.0f, saturation);
  fragColor = AlternateContrast(fragColor, contrastBias);
  fragColor *= mix(mix(vec3(1.03f, 1.0f, 0.95f), vec3(0.97f, 1.0f, 1.04f), night), vec3(1.0f), natural); // un toque cálido, de tarde de sol
  fragColor = clamp(fragColor, 0.0, 1.0);

  //gl_FragColor = vec4(fragColor, 0);
  //fragColor = vec3(0, 0.5, 1.0);
  stdout = vec4(fragColor, 0);
}
