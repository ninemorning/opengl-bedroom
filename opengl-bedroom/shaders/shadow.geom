#version 330 core
layout (triangles) in;
layout (triangle_strip, max_vertices = 18) out;

in vec2 vUV[];

out vec4 FragPos;
out vec2 gUV;

uniform mat4 shadowMatrices[6];

void main()
{
    for (int face = 0; face < 6; ++face)
    {
        gl_Layer = face;
        for (int i = 0; i < 3; ++i)
        {
            FragPos = gl_in[i].gl_Position;
            gUV = vUV[i];
            gl_Position = shadowMatrices[face] * FragPos;
            EmitVertex();
        }
        EndPrimitive();
    }
}
