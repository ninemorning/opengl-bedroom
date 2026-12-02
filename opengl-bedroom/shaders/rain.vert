#version 330 core
layout (location = 0) in vec3 aStart;
layout (location = 1) in vec3 aParams;

out float vAlpha;

uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform float height;
uniform float density;
uniform float streak;
uniform vec2 wind;

void main()
{
    float speed = aParams.x;
    float phase = aParams.y;
    float tail = aParams.z;
    float y = mod(aStart.y - speed * time, height);
    float fallen = (height - y) / speed;
    vec3 head = vec3(aStart.x + wind.x * fallen, y, aStart.z + wind.y * fallen);
    vec3 vel = vec3(wind.x, -speed, wind.y);
    vec3 pos = head - vel * streak * tail;
    gl_Position = projection * view * vec4(pos, 1.0);
    bool overHouse = abs(head.x) < 3.65 && abs(head.z) < 2.9;
    float floorY = overHouse ? 3.0 : 0.0;
    float visible = step(fract(phase * 13.7), density);
    vAlpha = clamp((head.y - floorY) / 0.3, 0.0, 1.0) * visible * (1.0 - 0.8 * tail);
}
