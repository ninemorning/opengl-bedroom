#version 330 core
in vec2 ndc;

out vec4 FragColor;

uniform mat4 invVP;
uniform vec3 horizon;
uniform vec3 zenith;
uniform vec3 discDir;
uniform vec3 discColor;
uniform float discCos;
uniform vec3 glowColor;
uniform float glowPow;
uniform vec3 hazeColor;
uniform float moonMode;

void main()
{
    vec4 a = invVP * vec4(ndc, -1.0, 1.0);
    vec4 b = invVP * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(b.xyz / b.w - a.xyz / a.w);
    vec3 sd = normalize(discDir);

    float t = smoothstep(-0.05, 0.6, dir.y);
    vec3 col = mix(horizon, zenith, t);

    float c = dot(dir, sd);
    float side = pow(max(dot(normalize(dir.xz + vec2(1e-4)), normalize(sd.xz + vec2(1e-4))), 0.0), 3.0);
    col += hazeColor * side * (1.0 - smoothstep(0.0, 0.45, dir.y));
    col += glowColor * pow(max(c, 0.0), glowPow);

    float disc = smoothstep(discCos - 0.00015, discCos + 0.00015, c);
    vec3 dc = discColor;
    if (moonMode > 0.5)
    {
        vec3 up = abs(sd.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 u = normalize(cross(up, sd));
        vec3 v = cross(sd, u);
        float r = sqrt(max(1.0 - discCos * discCos, 1e-8));
        vec2 q = vec2(dot(dir, u), dot(dir, v)) / r;
        float maria = 0.0;
        maria += 1.0 - smoothstep(0.0, 0.35, length(q - vec2(-0.3, 0.25)));
        maria += 1.0 - smoothstep(0.0, 0.25, length(q - vec2(0.25, -0.2)));
        maria += 1.0 - smoothstep(0.0, 0.18, length(q - vec2(0.1, 0.45)));
        dc *= (1.0 - 0.22 * clamp(maria, 0.0, 1.0)) * (1.0 - 0.12 * length(q));
    }
    col = mix(col, dc, disc);
    FragColor = vec4(col, 1.0);
}
