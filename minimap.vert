#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in float aType;

uniform mat4 model;
uniform mat4 view;
uniform mat4 proj;

out float vType;
out vec3  vWorldPos;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vWorldPos = vec3(world);
    vType = aType;
    gl_Position = proj * view * world;
}
