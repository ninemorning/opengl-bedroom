#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aData;

uniform mat4 projection;
uniform mat4 view;
uniform float time;
uniform float fall;
uniform vec2 windOffset;
uniform float density;
uniform float sizeScale;
uniform float baseY;
uniform float height;
uniform float pointScale;
uniform vec3 camPos;

out float vAlpha;

void main()
{
    float pick = fract(aData.y * 13.7 + aData.x * 7.1);
    if (pick > density)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        vAlpha = 0.0;
        return;
    }

    float speed = aData.x * 1.2;
    float y = baseY + mod(aPos.y - fall * speed, height);
    float drift = 0.6 + 0.4 * aData.x;
    float x = aPos.x + sin(time * 0.6 + aData.y) * 0.4 + windOffset.x * drift;
    float z = aPos.z + cos(time * 0.5 + aData.y) * 0.4 + windOffset.y * drift;
    x = camPos.x + mod(x - camPos.x + 20.0, 40.0) - 20.0;
    z = camPos.z + mod(z - camPos.z + 20.0, 40.0) - 20.0;

    if (x > -3.9 && x < 3.9 && z > -3.1 && z < 3.1 && y < 3.4)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        vAlpha = 0.0;
        return;
    }

    float dist = length(vec2(x - camPos.x, z - camPos.z));
    vAlpha = 1.0 - smoothstep(14.0, 20.0, dist);

    vec4 clip = projection * view * vec4(x, y, z, 1.0);
    gl_Position = clip;
    gl_PointSize = clamp(pointScale * 0.05 * sizeScale / clip.w, 1.5, 24.0);
}
