#version 330 core
in vec2 uv;

out vec4 FragColor;

uniform sampler2D tex;
uniform float opacity;

void main()
{
    vec4 c = texture(tex, uv);
    FragColor = vec4(c.rgb, c.a * opacity);
}
