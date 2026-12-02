#version 330 core
in float vAlpha;
out vec4 FragColor;

void main()
{
    float d = length(gl_PointCoord - vec2(0.5));
    float a = smoothstep(0.5, 0.15, d) * 0.9 * vAlpha;
    if (a < 0.01) discard;
    FragColor = vec4(1.0, 1.0, 1.0, a);
}