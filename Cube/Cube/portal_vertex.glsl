#version 330 core
// 포털 (합성 뒤 화면 위): 막 원판(diskMesh, 반지름 1, +Z 향함) 또는 고리(토러스)
layout (location = 0) in vec3 vPos;
layout (location = 1) in vec3 vNormal;
uniform mat4 mvp;
uniform mat4 model;
out vec2 lp;        // 원판 좌표 (무늬)
out vec3 wPos;
out vec3 wNormal;
void main()
{
    lp = vPos.xy;
    wPos = vec3(model * vec4(vPos, 1.0));
    wNormal = mat3(model) * vNormal;     // 균일 크기라 그대로 써도 된다
    gl_Position = mvp * vec4(vPos, 1.0);
}
