#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aParams;

out float vBright;

uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform float intensity;

void main()
{
    gl_Position = projection * view * vec4(aPos, 1.0);
    gl_PointSize = aParams.x;
    float seed = aParams.y;
    float twinkle = 0.6 + 0.4 * sin(time * (1.5 + fract(seed * 3.7) * 2.5) + seed * 6.2832);
    vBright = twinkle * intensity * (0.4 + 0.6 * fract(seed * 7.3));
}
