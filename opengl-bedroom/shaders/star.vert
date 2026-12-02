#version 330 core
layout (location = 0) in vec3 aDir;
layout (location = 1) in vec2 aParams;

out float vBright;

uniform mat4 view;
uniform mat4 projection;
uniform vec3 camPos;
uniform float time;

void main()
{
    gl_Position = projection * view * vec4(camPos + aDir * 150.0, 1.0);
    gl_PointSize = aParams.x;
    float seed = aParams.y;
    float twinkle = 0.6 + 0.4 * sin(time * (1.5 + fract(seed * 3.7) * 2.5) + seed * 6.2832);
    float horizonFade = smoothstep(0.03, 0.2, aDir.y);
    vBright = twinkle * horizonFade * (0.4 + 0.6 * fract(seed * 7.3));
}
