#version 330 core
in float vAlpha;
out vec4 FragColor;

void main()
{
    float d = abs(gl_PointCoord.x - 0.5);
    float fy = smoothstep(0.0, 0.3, gl_PointCoord.y) * smoothstep(1.0, 0.7, gl_PointCoord.y);
    float a = smoothstep(0.025, 0.0, d) * 0.5 * fy * vAlpha;
    if (a < 0.01) discard;
    FragColor = vec4(0.7, 0.8, 1.0, a);
}