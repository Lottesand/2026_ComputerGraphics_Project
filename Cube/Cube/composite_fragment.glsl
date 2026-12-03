#version 330 core
#include "composite_lib.glsl"
// 기본 합성 셰이더. 방 후처리 셰이더(RoomDef.post)가 없는 방이 쓴다
void main()
{
    compositeMain();
}
