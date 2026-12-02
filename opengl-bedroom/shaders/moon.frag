#version 330 core
in vec2 UV;

out vec4 FragColor;

uniform float intensity;

void main()
{
    vec2 p = (UV - vec2(0.5)) * 2.0;
    float d = length(p);
    float r = 0.3;
    float core = 1.0 - smoothstep(r - 0.02, r, d);
    vec2 q = p / r;
    float maria = 0.0;
    maria += 1.0 - smoothstep(0.0, 0.35, length(q - vec2(-0.3, 0.25)));
    maria += 1.0 - smoothstep(0.0, 0.25, length(q - vec2(0.25, -0.2)));
    maria += 1.0 - smoothstep(0.0, 0.18, length(q - vec2(0.1, 0.45)));
    float shade = (1.0 - 0.25 * clamp(maria, 0.0, 1.0)) * (1.0 - 0.15 * d / r);
    float glow = pow(max(1.0 - d, 0.0), 3.0) * 0.35;
    vec3 col = vec3(0.92, 0.94, 1.0) * core * shade + vec3(0.55, 0.65, 0.9) * glow;
    FragColor = vec4(col * intensity, 1.0);
}
