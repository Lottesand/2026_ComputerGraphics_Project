// 미리 컴파일된 헤더: 무거운 외부 헤더(GLEW, GLFW, glm, 표준 라이브러리)를 한 번만 컴파일해 둔다.
// 모든 .cpp 앞에 자동으로 붙는다 (Cube.vcxproj 의 ForcedIncludeFiles). 우리 헤더(cube.h)는 넣지 않는다 (고칠 때마다 PCH 를 다시 만들게 되므로)
#pragma once
#include <GL/glew.h>
#include <GL/glfw3.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>
#include <gl/glm/gtc/quaternion.hpp>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <algorithm>
#include <random>
#include <thread>
#include <numeric>
#include <cstdint>
#include <cstddef>
