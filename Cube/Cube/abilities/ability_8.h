// 능력 8 프로존: 테스트(tests.cpp)가 얼음 길·물 게이지를 들여다보려고 여는 헤더
#pragma once
#include "../cube.h"

int frozoneIceNodes();          // 지금 살아 있는 얼음 길 마디 수 (모든 획 합)
float frozoneWater();           // 물 게이지 0~100
bool frozoneRiding();           // 얼음 길에 붙어 타는 중인지
glm::vec3 frozoneIcePoint(int node, glm::vec3* normal, glm::vec3* tangent);   // 마지막 획의 node 번째 마디 (윗면 가운데)
