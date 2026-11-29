#version 330 core
#include "scene_lib.glsl"
// 26번 방 전용 장면 셰이더 (방에 들어갈 때 이 프로그램으로 바뀐다)
// sceneMain() 이 기본 재질·조명·방 스타일을 계산해 outColor / outNormal 에 쓴다.
// 그 뒤에 outColor 를 덧칠하거나, sceneMain() 대신 main 을 통째로 새로 써도 된다. 쓸 수 있는 입력은 scene_lib.glsl 맨 위
void main()
{
    sceneMain();
}
