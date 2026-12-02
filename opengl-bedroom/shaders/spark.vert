#version 330 core
layout(location = 0) in vec3 aBase;
layout(location = 1) in vec2 aData;

uniform mat4 projection;
uniform mat4 view;
uniform float time;
uniform float amount;
uniform float rise;
uniform float pointScale;

out float vAlpha;

void main()
{
    float phase = aBase.y;
    float speed = aData.x;
    float seed = aData.y;
    if (seed > amount)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        vAlpha = 0.0;
        return;
    }

    float life = fract(time * speed + phase);
    float y = 0.3 + life * rise;
    float x = aBase.x + sin(time * 3.0 + seed * 40.0) * 0.05 * life;
    float z = aBase.z + cos(time * 2.3 + seed * 25.0) * 0.08 * life;
    vAlpha = (1.0 - life) * smoothstep(0.0, 0.08, life);

    vec4 clip = projection * view * vec4(x, y, z, 1.0);
    gl_Position = clip;
    gl_PointSize = clamp(pointScale * 0.012 / clip.w, 1.0, 6.0);
}
