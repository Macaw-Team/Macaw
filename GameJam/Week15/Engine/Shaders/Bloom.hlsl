/**
 * @file Bloom.hlsl
 * @brief HDR 장면 컬러에서 블룸의 광원이 될 밝은 영역을 추출하고, 축소·확대하며 번지게 하는 셰이더입니다.
 */

/**
 * @brief FPostProcessConstants의 b0 중 블룸이 사용하는 부분입니다. X는 임계값 T, Y는 소프트 니 폭 K입니다.
 */
cbuffer PostProcessConstants : register(b0) {
    float4 BloomParameters : packoffset(c16);
};

/**
 * @brief 추출에서는 안개와 DOF까지 합성한 선형 HDR 장면 컬러, 축소·확대에서는 입력 블룸 레벨입니다.
 */
Texture2D<float4> SceneColor : register(t0);

/**
 * @brief 선형 필터·Clamp 샘플러입니다.
 */
SamplerState LinearClamp : register(s0);

/**
 * @brief 절반 해상도 타깃에 그리면서 원본 2x2 텍셀을 평균해 읽고, 임계값을 넘는 빛만 남깁니다.
 * @details 밝기 b는 RGB 최댓값입니다. b가 T - K 이하면 0, T + K 이상이면 b - T이고 그 사이는 2차 곡선입니다.
 *          RGB에 같은 비율을 곱하므로 색조는 유지됩니다.
 * @param[in] Position 화면 픽셀 위치입니다.
 * @param[in] UV 장면 텍스처 좌표입니다. 절반 해상도 픽셀 중심은 원본 텍셀 네 개의 모서리에 놓입니다.
 * @return 추출한 선형 HDR RGB와 불투명 알파입니다.
 */
float4 BrightPassMain(float4 Position : SV_POSITION, float2 UV : TEXCOORD0) : SV_TARGET {
    const float3 Color = {max(SceneColor.SampleLevel(LinearClamp, UV, 0.0f).rgb, 0.0f)};
    const float Threshold = {BloomParameters.x};
    const float Knee = {BloomParameters.y};

    const float Brightness = {max(Color.r, max(Color.g, Color.b))};
    float Soft = {clamp(Brightness - Threshold + Knee, 0.0f, 2.0f * Knee)};
    Soft = Soft * Soft / max(4.0f * Knee, 0.0001f);

    const float Contribution = {max(Soft, Brightness - Threshold) / max(Brightness, 0.0001f)};

    return float4(Color * max(Contribution, 0.0f), 1.0f);
}

/** @brief 입력 텍스처의 텍셀 하나에 해당하는 UV 크기입니다. */
float2 GetSourceTexelSize() {
    float Width;
    float Height;
    SceneColor.GetDimensions(Width, Height);

    return 1.0f / float2(Width, Height);
}

/** @brief UV에서 입력 텍셀 단위의 Offset만큼 떨어진 곳을 선형 필터로 읽습니다. */
float3 SampleOffset(float2 UV, float2 Texel, float X, float Y) {
    return SceneColor.SampleLevel(LinearClamp, UV + float2(X, Y) * Texel, 0.0f).rgb;
}

/**
 * @brief 13탭 필터로 입력을 절반 크기로 줄입니다.
 * @details 표본 하나가 선형 필터로 2x2 평균이며 전체는 6x6 텍셀을 덮습니다. 중앙 박스(J K L M)에 0.5,
 *          서로 겹치는 네 모서리 박스에 0.125씩 주므로 가중치 합은 1입니다.
 * @code
 *  A   B   C
 *    J   K
 *  D   E   F
 *    L   M
 *  G   H   I
 * @endcode
 */
float4 DownsampleMain(float4 Position : SV_POSITION, float2 UV : TEXCOORD0) : SV_TARGET {
    const float2 Texel = {GetSourceTexelSize()};

    const float3 A = {SampleOffset(UV, Texel, -2.0f, -2.0f)};
    const float3 B = {SampleOffset(UV, Texel, 0.0f, -2.0f)};
    const float3 C = {SampleOffset(UV, Texel, 2.0f, -2.0f)};
    const float3 D = {SampleOffset(UV, Texel, -2.0f, 0.0f)};
    const float3 E = {SampleOffset(UV, Texel, 0.0f, 0.0f)};
    const float3 F = {SampleOffset(UV, Texel, 2.0f, 0.0f)};
    const float3 G = {SampleOffset(UV, Texel, -2.0f, 2.0f)};
    const float3 H = {SampleOffset(UV, Texel, 0.0f, 2.0f)};
    const float3 I = {SampleOffset(UV, Texel, 2.0f, 2.0f)};
    const float3 J = {SampleOffset(UV, Texel, -1.0f, -1.0f)};
    const float3 K = {SampleOffset(UV, Texel, 1.0f, -1.0f)};
    const float3 L = {SampleOffset(UV, Texel, -1.0f, 1.0f)};
    const float3 M = {SampleOffset(UV, Texel, 1.0f, 1.0f)};

    // 네 모서리 박스의 평균을 표본별 가중치로 정리했습니다. 모서리는 박스 1개, 변은 2개, 중심은 4개에 속합니다.
    float3 Color = {(J + K + L + M) * (0.5f / 4.0f)};
    Color += (A + C + G + I) * (0.125f / 4.0f);
    Color += (B + D + F + H) * (0.25f / 4.0f);
    Color += E * (0.5f / 4.0f);

    return float4(Color, 1.0f);
}

/**
 * @brief 아래(더 작은) 레벨을 3x3 텐트 필터로 키웁니다. 가산 블렌딩으로 그려 위 레벨에 더합니다.
 * @details 가중치는 (1 2 1 / 2 4 2 / 1 2 1) / 16이며 표본 간격은 입력 텍셀 하나입니다.
 */
float4 UpsampleMain(float4 Position : SV_POSITION, float2 UV : TEXCOORD0) : SV_TARGET {
    const float2 Texel = {GetSourceTexelSize()};

    float3 Color = {SampleOffset(UV, Texel, 0.0f, 0.0f) * 4.0f};
    Color += (SampleOffset(UV, Texel, -1.0f, 0.0f) + SampleOffset(UV, Texel, 1.0f, 0.0f) + SampleOffset(UV, Texel, 0.0f, -1.0f) + SampleOffset(UV, Texel, 0.0f, 1.0f)) * 2.0f;
    Color += SampleOffset(UV, Texel, -1.0f, -1.0f) + SampleOffset(UV, Texel, 1.0f, -1.0f) + SampleOffset(UV, Texel, -1.0f, 1.0f) + SampleOffset(UV, Texel, 1.0f, 1.0f);

    return float4(Color / 16.0f, 1.0f);
}
