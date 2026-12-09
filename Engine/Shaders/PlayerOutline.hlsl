/**
 * @file PlayerOutline.hlsl
 * @brief 플레이어 깊이와 장면 깊이로 외곽선과 가려진 부분 실루엣을 최종 화면에 섞습니다. FPlayerOutlinePass와 짝입니다.
 */

/**
 * @brief 외곽선 색, 가려진 실루엣 색, 두께와 깊이 여유입니다.
 */
cbuffer OutlineConstants : register(b0) {
    float4 OutlineColor;
    float4 OccludedColor;
    /** x는 외곽선 두께(픽셀), y는 가려짐 판정 깊이 여유입니다. */
    float4 OutlineParameters;
};

/** @brief 플레이어만 그린 깊이입니다. 1이면 플레이어가 없는 픽셀입니다. */
Texture2D<float> PlayerDepth : register(t0);

/** @brief 불투명 패스가 남긴 장면 깊이입니다. */
Texture2D<float> SceneDepth : register(t1);

float4 VertexMain(uint VertexId : SV_VertexID) : SV_POSITION {
    const float2 UV = {float2((VertexId << 1) & 2, VertexId & 2)};

    return float4(UV * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
}

bool IsPlayer(int2 Pixel, int2 Size) {
    return PlayerDepth.Load(int3(clamp(Pixel, int2(0, 0), Size - 1), 0)) < 1.0f;
}

float4 PixelMain(float4 Position : SV_POSITION) : SV_TARGET {
    uint Width;
    uint Height;
    PlayerDepth.GetDimensions(Width, Height);

    const int2 Size = {int2(Width, Height)};
    const int2 Pixel = {int2(Position.xy)};
    const float Player = {PlayerDepth.Load(int3(Pixel, 0))};

    // 플레이어 모양 안쪽: 장면에서 더 가까운 표면이 있으면(벽 뒤) 반투명 실루엣, 아니면 그대로 둠
    if (Player < 1.0f) {
        const float Scene = {SceneDepth.Load(int3(Pixel, 0))};

        return Scene < Player - OutlineParameters.y ? OccludedColor : float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    // 플레이어 모양 바깥: 두께 안쪽 원 위 16점 중 하나라도 플레이어면 외곽선. 가장 가까운 거리로 가장자리를 부드럽게 함
    const float Radius = {OutlineParameters.x};
    float Nearest = {Radius + 1.0f};

    [unroll]
    for (int Ring = 1; Ring <= 2; ++Ring) {
        const float Distance = {Radius * Ring * 0.5f};

        [unroll]
        for (int Step = 0; Step < 8; ++Step) {
            const float Angle = {Step * 0.785398163f + Ring * 0.392699082f};
            const int2 Offset = {int2(round(float2(cos(Angle), sin(Angle)) * Distance))};

            if (IsPlayer(Pixel + Offset, Size)) {
                Nearest = min(Nearest, Distance);
            }
        }
    }

    if (Nearest > Radius) {
        return float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    const float Alpha = {OutlineColor.a * saturate(1.25f - Nearest / max(Radius, 1.0f) * 0.5f)};

    return float4(OutlineColor.rgb, Alpha);
}
