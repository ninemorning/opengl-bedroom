#version 330 core
layout (location = 0) in vec2 aPos;

out vec2 uv;

uniform vec2 rectPos;
uniform vec2 rectSize;

void main()
{
    uv = aPos;
    gl_Position = vec4(rectPos + aPos * rectSize, 0.0, 1.0);
}
