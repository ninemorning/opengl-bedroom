#version 330 core
in float vAlpha;

out vec4 FragColor;

uniform float brightness;

void main()
{
    if (vAlpha <= 0.0)
        discard;
    FragColor = vec4(vec3(0.65, 0.72, 0.85) * brightness, vAlpha * 0.45);
}
