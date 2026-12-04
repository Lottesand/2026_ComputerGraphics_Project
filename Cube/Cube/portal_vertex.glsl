#version 330 core
// 포털 막: 원판(diskMesh, 반지름 1, +Z 향함)을 그대로 띄운다. 무늬는 원판 좌표로 셰이더가 만든다
layout (location = 0) in vec3 vPos;
uniform mat4 mvp;
out vec2 lp;
void main()
{
    lp = vPos.xy;
    gl_Position = mvp * vec4(vPos, 1.0);
}
