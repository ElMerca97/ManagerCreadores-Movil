#version 150

#pragma optimize(on)

uniform sampler2D map_albedo; // 0
uniform sampler2D map_normal; // 1
uniform sampler2D map_depth;  // was: 3, now: 2
//uniform sampler2D map_aux;    // was: 2, now: 3 (disabled though)
uniform sampler2DShadow map_shadow; // was: 7, now: 3

//uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform mat4 inverseProjectionViewMatrix;
uniform mat4 lightViewProjectionMatrix;

uniform float contextWidth;
uniform vec2 uvScale; // resolución dinámica: la parte de los buffers que se dibujó (1,1 = entera)
uniform float contextHeight;
uniform float contextX;
uniform float contextY;

//uniform vec2 cameraClip;

uniform bool has_shadow;
uniform int blob_count;  // sombras de contacto sin mapa de sombras: (x, y, altura); altura > 1 = persona, si no la pelota
uniform vec3 blobs[40]; // z: altura de la persona (> 0) o -altura de la pelota sobre el césped
uniform int shadow_samples; // 9 = suave, 1 = calidad baja

uniform vec3 cameraPosition;
uniform vec3 lightPosition;
uniform vec3 lightColor;
uniform float lightRadius;

out vec4 stdout0;
out vec4 stdout1;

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
  float depth = texture2D(map_depth, uv).x; // non-linear (0 .. 1)

  vec3 worldPosition = GetWorldPosition(texCoord, depth);

  // convert from non-linear to linear
  //float fragDepth = cameraClip.y / (depth - cameraClip.x);

  float dist = distance(lightPosition, worldPosition.xyz);
  // discard is sometimes slower than not discarding. so don't do this. if (dist > radius) discard;

  vec3 lightDir = normalize(lightPosition - worldPosition.xyz);

  vec4 normalshine = texture2D(map_normal, uv);
  vec3 normal = normalize(normalshine.xyz);

  float nDotLD = dot(lightDir, normal);
  //if (nDotLD < 0.0f) discard;

  // scattering emulation ;)
  float scatter_nDotLD = nDotLD * 0.5f + 0.5f;
  scatter_nDotLD = pow(scatter_nDotLD, 1.7f); // more 'normalish' curve on < 90 deg, but keep some for nuance on the back of objects
  nDotLD = max(nDotLD, 0.0f);

  // combine
  float resulting_nDotLD = nDotLD * 0.6f + scatter_nDotLD * 0.4f;

  // photoshop's 'curves' in a sinewave fashion
  //nDotLD = nDotLD * 0.2 + (-cos(nDotLD * 3.14159265) * 0.5 + 0.5) * 0.8;

  float shininess = normalshine.w;

  // linear
  float falloff = max(0.0, lightRadius - dist) / lightRadius;
  // exp
  falloff = falloff * falloff;
  // la luz se suma (blend One, One): fuera de su radio aporta 0, y el cielo lo repinta postprocess.frag (depth > 0.999).
  // Saltear esos píxeles da la misma imagen sin leer el mapa de sombras.
  if (falloff <= 0.0 || depth > 0.999) discard;
  // (above calculation is highly incorrect but gives a nice mix between exp and linear. see
  // http://tomdalling.com/blog/modern-opengl/07-more-lighting-ambient-specular-attenuation-gamma/ for more info about the correct methods
  // (basically: "1.0 / (1.0 + x ^ 2)" )

  float brightness = 2.0f;//1.5f;
  vec3 lighted = resulting_nDotLD * falloff * lightColor * brightness;

  // should be camerapos, why isn't it? vec3(inverse(viewMatrix)[3])

  vec3 eyeToFrag = worldPosition.xyz - cameraPosition;
  vec3 refl = reflect(normalize(eyeToFrag), normal);

  vec4 base = texture2D(map_albedo, uv);

  float spec = base.w;
  vec3 specularColor = lightColor;// * 0.2f + base.rgb * 0.8f;
  vec3 specular = pow(max(0.0f, dot(refl, lightDir)), shininess * 128.0f) * spec * falloff * specularColor;

  float shaded = 1.0;
  if (has_shadow) {

    const int poisson_size = 9;
    vec2 poisson[poisson_size];
    // poisson[0] = vec2( 0.326, -0.406);
    // poisson[1] = vec2(-0.840, -0.074);
    // poisson[2] = vec2( 0.396,  0.457);

    poisson[0] = vec2( 0.500,  0.500);
    poisson[1] = vec2(-0.500,  0.500);
    poisson[2] = vec2( 0.500, -0.500);
    poisson[3] = vec2(-0.500, -0.500);

    poisson[4] = vec2( 1.000,  0.000);
    poisson[5] = vec2( 0.000,  1.000);
    poisson[6] = vec2(-1.000,  0.000);
    poisson[7] = vec2( 0.000, -1.000);

    poisson[8] = vec2( 0.000,  0.000);

    float offset = -0.0002f;
    vec4 projectedFrag = lightViewProjectionMatrix * vec4(worldPosition, 1.0f);
    int samples = clamp(shadow_samples, 1, poisson_size);
    for (int i = poisson_size - samples; i < poisson_size; i++) {
      float lightOccluderDist = textureProj(map_shadow, projectedFrag + (vec4(poisson[i], 0, 0) / 1500.0f) + vec4(0, 0, offset, 0));
      shaded -= (1.0f - lightOccluderDist) * (1.0f / float(samples));//0.25f;
    }

    // nice debug
    //shaded = pow(texture2D(map_depth, texCoord * 1.1f + vec2(0.05, 0.05)).r, 3.0f) * 3.0f - 0.6f;

    // how 'seriously' do we take shadows? various options below
    //shaded *= 0.25;
    //shaded += 0.75;
    //shaded *= 0.4;
    //shaded += 0.6;
    //shaded *= 0.5;
    //shaded += 0.5;
    shaded *= 0.75;
    shaded += 0.25;
  } else if (blob_count > 0 && worldPosition.z < 0.35) {
    // sombra de cada jugador: una cápsula en el piso desde los pies hacia el lado contrario a la luz, tan larga como la
    // sombra de 1,8 m de alto con esta luz; la de la pelota es un punto corrido según su altura. Bordes suaves.
    vec2 L = lightPosition.xy - worldPosition.xy;
    vec2 away = -L / max(lightPosition.z - worldPosition.z, 1.0);
    float occl = 0.0;
    for (int i = 0; i < blob_count; i++) {
      vec2 d = worldPosition.xy - blobs[i].xy;
      float h = abs(blobs[i].z);
      bool person = blobs[i].z > 0.0;
      if (!person && h > 12.0) continue; // pelota muy alta: no se ve su sombra
      if (person && dot(d, d) > 16.0) continue;
      vec2 a = person ? vec2(0.0) : away * h;
      vec2 seg = person ? away * h * 0.9 : vec2(0.0);
      float t = person ? clamp(dot(d - a, seg) / max(dot(seg, seg), 0.0001), 0.0, 1.0) : 0.0;
      float r = person ? mix(0.32, 0.16, t) : 0.12 + h * 0.03;
      float dist = length(d - a - seg * t);
      float o = (1.0 - smoothstep(r * 0.35, r, dist)) * (person ? mix(1.0, 0.55, t) : 0.9 - h * 0.06);
      occl = max(occl, o);
    }
    shaded = 1.0 - occl * 0.7;
  }

  vec3 fragColor = (base.rgb * lighted + specular) * shaded;

  // debug stuff
  //stdout0 = vec4(worldPosition.x * 0.01f + 0.05f, worldPosition.y * 0.01f + 0.05f, worldPosition.z * 0.01f, 0.0f);
  //stdout0 = vec4(worldPosition.xyz, 0.0f);
  //stdout0 = vec4(worldPosition.x * 0.005f, worldPosition.y * 0.005f, worldPosition.z * 0.05f - 5.0f, 0.0f);
  //gl_FragData[0] = vec4(vec3(fragDepth * 0.0025f), 0); //vec4(clamp(fragColor * brightness, 0.0, 1.0), 0.0) + vec4(lightColor.r, lightColor.g, lightColor.b, 0.0) * 0.1f;
  // position debug vec4(0.5 - base.r * 0.5, 0.5 - base.g * 0.5, 0.5 - base.b * 0.5, 0.0f);
  //gl_FragData[0] = vec4(vec3(inverseProjectionViewMatrix[3]) * 0.02f + 0.2f, 0.0f);
  stdout0 = vec4(fragColor, 0.0f);
  stdout1 = vec4(0);
}
