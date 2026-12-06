// BAT 배치: 본 입력과 인스턴스 입력을 함께 쓰고, 본 팔레트 대신 인스턴스가 고른 BAT 두 행을 보간합니다.
#define MacawSkinned 1
#define MacawInstanced 1
#include "Skinning.hlsl"
#include "MeshVertex.hlsli"

/**
 * @brief 타들어 간 정도(0..1)에 따라 몸 색에 곱할 색입니다. 원래 색 → 달아오른 주황 → 빨강 → 숯 검정 순서입니다.
 * @param[in] Burn 이 정점이 타들어 간 정도입니다. 0이면 흰색(원래 색)입니다.
 */
float3 BurnTint(float Burn) {
    const float3 Hot = {1.9f, 0.75f, 0.28f};
    const float3 Red = {0.95f, 0.1f, 0.03f};
    const float3 Char = {0.045f, 0.035f, 0.03f};

    float3 Tint = lerp(float3(1.0f, 1.0f, 1.0f), Hot, saturate(Burn / 0.25f));
    Tint = lerp(Tint, Red, saturate((Burn - 0.25f) / 0.3f));
    Tint = lerp(Tint, Char, saturate((Burn - 0.55f) / 0.35f));

    return Tint;
}

FPixelInput VertexMain(FMeshVertexInput Input) {
    SkinVertexBat(Input.mPosition, Input.mNormal, Input.mTangent, Input.mBoneIndices, Input.mBoneWeights, Input.mBat, Input.mBatPrev);

    FPixelInput Output = BuildPixelInput(Input);

    // 인스턴스의 네 번째 BAT 값은 타들어 간 정도입니다(용암에 빠진 군중만 0보다 큼).
    // 발 쪽이 먼저 타도록 발(인스턴스 원점)에서 잰 높이만큼 조금 늦춥니다. 1이면 키와 상관없이 다 탑니다.
    if (Input.mBat.w > 0.0f) {
        const float Height = {saturate((Output.mWorldPosition.z - Input.mWorld3.z) / 1.7f)};
        const float Burn = {saturate(Input.mBat.w * 1.25f - Height * 0.25f)};
        Output.mColor.rgb *= BurnTint(Burn);
    } else if (Input.mBat.w < 0.0f) {
        // 음수는 흰빛 세기입니다(하늘로 솟는 군중, 천국 로고로 날아가는 군중). 원래 색을 밝은 흰 금빛 쪽으로 섞습니다.
        const float3 Glow = {3.2f, 3.0f, 2.5f};
        Output.mColor.rgb = lerp(Output.mColor.rgb, Glow, saturate(-Input.mBat.w));
    }

    return Output;
}
