// 허브 열차 모델(외부 에셋, assets/train). 모델에는 불빛이 없으므로 실내등·전조등·후미등·행선판은 여기서 덧붙인다
#include "cube.h"

bool useTrainModel = true;              // Shift + 3 으로 예전 상자 열차와 비교
static Model* trainModel = nullptr;

void createTrainModel() {
    trainModel = loadModel("assets/train/", "train_car", true);
    if (!trainModel) std::cerr << "열차 모델을 읽지 못해 상자 열차로 그립니다 (assets/train)\n";
}

bool trainModelOn() { return useTrainModel && trainModel; }

// 객차 한 칸. C = carWorld (x = 진행 방향). 모델은 빨간 후미등이 +X 쪽이라 뒤로 돌려 그린다
void drawTrainCar(const glm::mat4& C, bool first, bool last) {
    Material skin = modelMaterial(glm::vec3(1.25f));        // 어두운 텍스처 밝기 보정
    Material cabin{ glm::vec3(1.0f, 0.8f, 0.52f), 0.0f, 1.0f, 1.8f, PAT_CABIN };
    Material head{ glm::vec3(1.0f, 0.95f, 0.82f), 0.0f, 1.0f, 7.0f, 0 };
    Material tail{ glm::vec3(1.0f, 0.1f, 0.06f), 0.0f, 1.0f, 6.0f, 0 };
    Material sign{ glm::vec3(1.0f, 0.6f, 0.15f), 0.0f, 1.0f, 2.6f, 0 };
    drawModel(trainModel, C * glm::rotate(glm::mat4(1.0f), PI, glm::vec3(0, 1, 0)), skin);
    if (shadowPass) return;
    // 실내등: 창문이 뚫려 있어 벽 바로 안쪽의 빛나는 상자가 창으로만 보인다
    drawMesh(cubeMesh, C * TRS({ 0, 0.48f, 0 }, { 6.3f, 0.9f, 2.14f }), cabin);
    for (int e = -1; e <= 1; e += 2) {
        if (!(e > 0 ? first : last)) continue;
        drawPart(C * TRS({ e * 3.33f, 1.03f, 0 }, { 0.04f, 0.15f, 0.84f }), sign);
        for (int s = -1; s <= 1; s += 2)
            drawPart(C * TRS({ e * 3.44f, -0.405f, s * 0.79f }, { 0.05f, 0.11f, 0.3f }), e > 0 ? head : tail);
    }
}
