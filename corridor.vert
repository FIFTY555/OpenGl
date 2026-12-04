#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in float aType;

uniform mat4 model;
uniform mat4 view;
uniform mat4 proj;
uniform int  uIsObject;
uniform float uObjType;

out vec3 vWorldPos;
out vec3 vNormal;
out float vType;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vWorldPos = vec3(world);
    vNormal = mat3(transpose(inverse(model))) * aNormal;
    vType = (uIsObject == 1) ? uObjType : aType;
    gl_Position = proj * view * world;
}
