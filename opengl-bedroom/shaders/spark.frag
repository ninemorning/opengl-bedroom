#version 330 core
in float vAlpha;

out vec4 FragColor;

uniform float brightness;

void main()
{
    vec2 c = gl_PointCoord * 2.0 - 1.0;
    float d = dot(c, c);
    if (d > 1.0)
        discard;
    float a = (1.0 - d) * vAlpha * brightness;
    FragColor = vec4(vec3(1.0, 0.55, 0.15) * a + vec3(1.0, 0.9, 0.5) * a * a, 1.0);
}
