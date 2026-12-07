#version 330 core
#define NUM_LIGHTS 7

in vec3 FragPos;
in vec3 Normal;
in vec2 UV;

out vec4 FragColor;

uniform sampler2D tex;
uniform vec3 lightPos[NUM_LIGHTS];
uniform vec3 lightColor[NUM_LIGHTS];
uniform float lightIntensity[NUM_LIGHTS];
uniform vec3 viewPos;
uniform float ambient;
uniform vec3 emissive;
uniform float alpha;
uniform float exposure;
uniform float furLayer;
uniform float glassMode;
uniform samplerCube shadowMap0;
uniform samplerCube shadowMap1;
uniform float farPlane;

const vec3 shadowOffsets[20] = vec3[](
    vec3(1, 1, 1), vec3(1, -1, 1), vec3(-1, -1, 1), vec3(-1, 1, 1),
    vec3(1, 1, -1), vec3(1, -1, -1), vec3(-1, -1, -1), vec3(-1, 1, -1),
    vec3(1, 1, 0), vec3(1, -1, 0), vec3(-1, -1, 0), vec3(-1, 1, 0),
    vec3(1, 0, 1), vec3(-1, 0, 1), vec3(1, 0, -1), vec3(-1, 0, -1),
    vec3(0, 1, 1), vec3(0, -1, 1), vec3(0, -1, -1), vec3(0, 1, -1)
);

float shadowFactor(samplerCube map, vec3 lp, vec3 n)
{
    vec3 d = FragPos + n * 0.02 - lp;
    float current = length(d);
    if (current > farPlane)
        return 1.0;
    float bias = 0.03 + 0.004 * current;
    float radius = 0.008 + 0.006 * current;
    float lit = 0.0;
    for (int k = 0; k < 20; k++)
    {
        float closest = texture(map, d + shadowOffsets[k] * radius).r * farPlane;
        if (current - bias <= closest)
            lit += 1.0;
    }
    return lit / 20.0;
}

vec3 pointLight(int i, vec3 color, vec3 n, vec3 v)
{
    vec3 l = normalize(lightPos[i] - FragPos);
    vec3 h = normalize(l + v);
    float dist = length(lightPos[i] - FragPos);
    float att = 1.0 / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    vec3 diffuse = max(dot(n, l), 0.0) * color;
    vec3 specular = pow(max(dot(n, h), 0.0), 32.0) * 0.15 * color;
    vec3 result = (diffuse + specular) * lightColor[i] * lightIntensity[i] * att;
    if (lightIntensity[i] > 0.0 && dot(n, l) > 0.0)
    {
        if (i == 0)
            result *= shadowFactor(shadowMap0, lightPos[0], n);
        else if (i == 2)
            result *= shadowFactor(shadowMap1, lightPos[2], n);
    }
    return result;
}

void main()
{
    vec4 texel = texture(tex, UV);
    vec3 color = texel.rgb;
    if (furLayer > 0.0)
    {
        if (texel.a < furLayer)
            discard;
        color *= mix(0.55, 1.0, furLayer);
    }
    else if (glassMode < 0.5 && texel.a < 0.5)
        discard;
    vec3 n = normalize(Normal);
    vec3 v = normalize(viewPos - FragPos);
    vec3 result = ambient * color;
    for (int i = 0; i < NUM_LIGHTS; i++)
        result += pointLight(i, color, n, v);
    result += emissive;
    vec3 mapped = vec3(1.0) - exp(-result * exposure);
    FragColor = vec4(mapped, glassMode > 0.5 ? texel.a * alpha : alpha);
}