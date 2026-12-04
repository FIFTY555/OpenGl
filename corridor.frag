#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in float vType;

out vec4 FragColor;

uniform vec3  camPos;
uniform vec3  lightPos[17];
uniform float lightFlicker[17];
uniform vec3  lightColor;

uniform float fogStart;
uniform float fogEnd;
uniform vec3  fogColor;

uniform float timeSeed;

float hash21(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

void main()
{
    vec3 N = normalize(vNormal);
    vec3 albedo = vec3(0.5);
    vec3 emissive = vec3(0.0);
    float wet = 0.0;

    float wallCoord = vWorldPos.x * 0.9 + vWorldPos.z * 0.9;

    if (vType < 0.5)
    {
        float big  = valueNoise(vWorldPos.xz * 0.35);
        float fine = valueNoise(vWorldPos.xz * 9.0);
        albedo = vec3(0.200, 0.230, 0.245) + vec3(0.040) * big + vec3(0.022) * fine;

        float puddle = valueNoise(vWorldPos.xz * 0.55);
        puddle = smoothstep(0.50, 0.78, puddle);
        albedo = mix(albedo, vec3(0.075, 0.095, 0.110), puddle);
        wet = puddle;
    }
    else if (vType < 1.5)
    {
        float stripes = 0.5 + 0.5 * sin(wallCoord * 9.0);
        vec3 paper = vec3(0.60, 0.66, 0.70);
        albedo = mix(paper * 0.78, paper, stripes);

        float stain = valueNoise(vec2(wallCoord * 0.45, vWorldPos.y * 0.5));
        stain = smoothstep(0.55, 0.95, stain);
        albedo = mix(albedo, vec3(0.22, 0.26, 0.27), stain * 0.7);

        if (vWorldPos.y < 0.9)
        {
            albedo *= 0.72;
        }
    }
    else if (vType < 2.5)
    {
        vec2 g = abs(fract(vWorldPos.xz / 1.25) - 0.5);
        float tile = smoothstep(0.44, 0.50, max(g.x, g.y));
        albedo = mix(vec3(0.42, 0.46, 0.49), vec3(0.15, 0.17, 0.19), tile);
        float dirt = valueNoise(vWorldPos.xz * 1.4);
        albedo *= 0.80 + 0.20 * dirt;
    }
    else if (vType < 3.5)
    {
        albedo = vec3(1.00, 0.80, 0.38);
        emissive = vec3(1.00, 0.72, 0.24) * 0.90;
    }
    else if (vType < 4.5)
    {
        albedo = vec3(0.020, 0.022, 0.026);
    }
    else if (vType < 5.5)
    {
        albedo = vec3(0.30, 0.95, 0.62);
        emissive = vec3(0.06, 0.45, 0.22);
    }
    else if (vType < 6.5)
    {
        albedo = vec3(0.82, 0.90, 0.98);
        emissive = vec3(0.62, 0.76, 0.92);
    }
    else
    {
        albedo = vec3(0.50, 0.68, 0.80);
        emissive = vec3(0.22, 0.32, 0.40);
    }

    vec3 V = normalize(camPos - vWorldPos);
    vec3 lit = vec3(0.0);

    for (int i = 0; i < 17; i++)
    {
        vec3 L = lightPos[i] - vWorldPos;
        float dist = length(L);
        vec3 Ln = L / max(dist, 0.001);
        float diff = max(dot(N, Ln), 0.0);
        vec3 Hv = normalize(Ln + V);
        float spec = pow(max(dot(N, Hv), 0.0), 48.0);
        float atten = 1.0 / (1.0 + 0.06 * dist + 0.008 * dist * dist);
        lit += lightColor * lightFlicker[i] * atten * (diff * 0.95 + spec * 3.2 * wet + wet * 1.05);
    }

    lit += vec3(0.045, 0.055, 0.066);

    vec3 col = albedo * lit + emissive;

    float d = length(camPos - vWorldPos);
    float fogFactor = clamp((fogEnd - d) / (fogEnd - fogStart), 0.0, 1.0);
    fogFactor = pow(fogFactor, 1.35);
    col = mix(fogColor, col, fogFactor);

    FragColor = vec4(col, 1.0);
}


