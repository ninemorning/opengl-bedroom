#version 330 core
in vec4 FragPos;
in vec2 gUV;

uniform sampler2D tex;
uniform vec3 lightPos;
uniform float farPlane;

void main()
{
    if (texture(tex, gUV).a < 0.5)
        discard;
    gl_FragDepth = length(FragPos.xyz - lightPos) / farPlane;
}
