#version 150

#pragma optimize(on)

// http://www.gamedev.net/community/forums/topic.asp?topic_id=463075&PageSize=25&WhichPage=4
// by ArKano22

uniform sampler2D map_albedo; // 0
uniform sampler2D map_normal; // 1
uniform sampler2D map_depth;  // was: 3, now: 2
uniform sampler2D map_aux;    // was: 2, now: 3
uniform sampler2D map_noise;  // 4

uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform mat4 inverseProjectionViewMatrix;

uniform float contextWidth;
uniform float contextHeight;
uniform float contextX;
uniform float contextY;

uniform vec2 cameraClip;
uniform vec2 uvScale; // resolución dinámica: la parte de los buffers que se dibujó (1,1 = entera)

const int SSAO_kernelSize = 32; // don't make larger than this: 32 is hardcoded in source, so no more samplePos positions exist
//uniform int SSAO_kernelSize; // won't work until glsl 4.3 or so.
uniform vec3 SSAO_kernel[SSAO_kernelSize];
uniform int SSAO_samples; // 0 = SSAO desactivado (calidad baja)

out vec4 stdout0;
out vec4 stdout1;

// For all settings: 1.0 = 100% 0.5=50% 1.5 = 150% etc
vec3 ContrastSaturationBrightness(vec3 color, float brt, float con, float sat) {
  // Increase or decrease theese values to adjust r, g and b color channels separately
  const float AvgLumR = 0.0;
  const float AvgLumG = 0.0;
  const float AvgLumB = 0.0;

  const vec3 LumCoeff = vec3(0.2125, 0.7154, 0.0721);

  vec3 AvgLumin = vec3(AvgLumR, AvgLumG, AvgLumB);
  vec3 brtColor = color * brt;
  vec3 intensity = vec3(dot(brtColor, LumCoeff));
  vec3 satColor = mix(intensity, brtColor, sat);
  vec3 conColor = mix(AvgLumin, satColor, con);

  return conColor;
}

vec3 GetWorldPosition(vec2 texCoord, float depth) {
  vec4 projectedPos = vec4(texCoord.x * 2.0 - 1.0, texCoord.y * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0f);
  vec4 worldPosition = inverseProjectionViewMatrix * projectedPos;
  worldPosition.xyz /= worldPosition.w;
  return worldPosition.xyz;
}

void main(void) {

  vec2 texCoord = gl_FragCoord.xy;
  texCoord.x -= contextX;
  texCoord.y -= contextY;
  texCoord.x /= contextWidth;
  texCoord.y /= contextHeight;

  vec2 uv = texCoord * uvScale; // texCoord (0..1) sirve para reconstruir la posición; uv para leer los buffers
  float depth = texture2D(map_depth, uv).x;

  vec3 worldPosition = GetWorldPosition(texCoord, depth);

  vec3 base = texture2D(map_albedo, uv).xyz;

  // luz de cielo: lo que mira arriba recibe el cielo (azulado) y lo que mira abajo el rebote del pasto, más tenue;
  // a media altura queda como antes (0.15 con tinte azul). Le da volumen a lo que está a la sombra.
  vec3 normal = texture2D(map_normal, uv).xyz;
  float up = clamp(normal.z * 0.5 + 0.5, 0.0, 1.0);
  vec3 ambient = mix(vec3(0.11, 0.12, 0.12), vec3(0.16, 0.18, 0.22), up);
  vec3 baseDesaturated = vec3((base.r + base.g + base.b) / 3.0);
  base = mix(baseDesaturated, base, 0.45) * ambient; // antes 0.3: las sombras conservan algo más de color

  // screen space ambient occlusion
  // normal-oriented hemisphere method, (c) john chapman
  // http://john-chapman-graphics.blogspot.nl/2013/01/ssao-tutorial.html

  vec2 noiseScale = vec2(contextWidth / 4.0f, contextHeight / 4.0f);
  float SSAO_radius = 0.18f;//0.12f;

  float SSAO = 1.0;
  if (SSAO_samples > 0 && depth < 0.999) { // el cielo no tiene oclusión: se ahorra todo el bucle
  SSAO = 0.0;

  vec3 viewPosition = vec3(viewMatrix * vec4(worldPosition, 1.0f));
  vec3 viewNormal = vec3(viewMatrix * vec4(normal, 0.0f));

  vec3 randomVec = -texture2D(map_noise, texCoord * noiseScale).xyz * 2.0f - 1.0f;
  vec3 tangent = normalize(randomVec - viewNormal * dot(randomVec, viewNormal));
  vec3 bitangent = cross(viewNormal, tangent);
  mat3 tbn = mat3(tangent, bitangent, viewNormal);

  for (int i = 0; i < SSAO_samples; ++i) { // las primeras muestras del kernel ya están bien repartidas (best-candidate)

    // get samplePos position in viewspace coords
    vec3 samplePos = tbn * SSAO_kernel[i];
    samplePos = viewPosition + samplePos * SSAO_radius;
    // samplePos.z darkens in the distance
    //test += samplePos / (SSAO_kernelSize * 1.0f);

    // samplePos position to projection space
    vec4 offset = projectionMatrix * vec4(samplePos, 1.0f);
    offset.xy /= offset.w;
    offset.xy = offset.xy * 0.5f + 0.5f;

    float sampleDepth = texture(map_depth, offset.xy * uvScale).x;
    // convert from non-linear [0..1] to linear [near .. far]
    sampleDepth = cameraClip.y / (sampleDepth - cameraClip.x);

    // falloff after radius
    //float rangeCheckFalloff = abs(-viewPosition.z - sampleDepth) < SSAO_radius ? 1.0f : 0.0f;
    float rangeCheckFalloff = clamp((SSAO_radius - abs(-viewPosition.z - sampleDepth) * 0.5f) / SSAO_radius, 0.0f, 1.0f); // gradual falloff version. * 0.4f == don't fall off all too gracefully; pow would be better (but slower!)
    // if actual fragment's depth is behind samplePos position, do not count
    float rangeCheckInside = sampleDepth < -samplePos.z ? 1.0f : 0.0f;

    SSAO += rangeCheckFalloff * rangeCheckInside;
  }
  SSAO /= float(SSAO_samples);
  SSAO = 1.0f - SSAO;
  //SSAO = SSAO * 2.0f - 1.0f; // exaggerate effect
  SSAO = SSAO * 1.5f - 0.5f; // exaggerate effect
  //SSAO *= SSAO; // exaggerate effect
  SSAO = clamp(SSAO, 0.0f, 1.0f);
  }
  //SSAO = 1; //disable


  // self-illumination

  vec4 aux = texture2D(map_aux, uv);
  float self_illumination = aux.w;

  vec3 fragColor = vec3(clamp(base * (1.0 + self_illumination), 0.0, 1.0));

  //stdout0 = vec4(vec3(depth / 2.0f), 1.0);
  stdout0 = vec4(fragColor * SSAO, 1.0);
  stdout1.r = 0.0; // el antialiasing ahora es FXAA en postprocess.frag (GetEdge leía 18 texeles por píxel)
  stdout1.g = SSAO;
}
