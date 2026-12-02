#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aData;

uniform mat4 projection;
uniform mat4 view;
uniform float time;
uniform float baseY;
uniform float height;
uniform float pointScale;

void main()
{
    float y = baseY + mod(aPos.y - time * (6.0 + aData.x * 6.0), height);
    float x = aPos.x + y * 0.08;
    vec4 clip = projection * view * vec4(x, y, aPos.z, 1.0);
    gl_Position = clip;
    gl_PointSize = clamp(pointScale * 0.3 / clip.w, 2.0, 64.0);
}