#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aUV;

out vec2 vUV;

uniform mat4 model;
uniform vec2 uvScale;
uniform vec2 uvOffset;

void main()
{
    vUV = aUV * uvScale + uvOffset;
    gl_Position = model * vec4(aPos, 1.0);
}
