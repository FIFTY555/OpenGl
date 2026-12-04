#version 330 core
in float vType;
in vec3  vWorldPos;

out vec4 FragColor;

uniform vec3  playerPos;
uniform vec3  playerColor;
uniform vec3  itemPos[8];
uniform int   itemCount;
uniform vec3  exitPos;

void main()
{
    if (vType > 1.5) discard;

    vec3 col;
    if (vType < 0.5)
        col = vec3(0.13, 0.13, 0.11);
    else
        col = vec3(0.90, 0.86, 0.42);

    for (int i = 0; i < 8; i++)
    {
        if (i >= itemCount) break;
        vec2 d = vWorldPos.xz - itemPos[i].xz;
        if (dot(d, d) < 1.0) { col = vec3(1.0, 0.75, 0.25); break; }
    }

    vec2 de = vWorldPos.xz - exitPos.xz;
    if (dot(de, de) < 2.2) col = vec3(0.35, 0.95, 0.55);

    vec2 dp = vWorldPos.xz - playerPos.xz;
    if (dot(dp, dp) < 1.1) col = playerColor;

    FragColor = vec4(col, 1.0);
}
