#version 330 core
out vec4 FragColor;

void main()
{
    float d = abs(gl_PointCoord.x - 0.5);
    float a = smoothstep(0.07, 0.0, d) * 0.5;
    if (a < 0.01) discard;
    FragColor = vec4(0.7, 0.8, 1.0, a);
}