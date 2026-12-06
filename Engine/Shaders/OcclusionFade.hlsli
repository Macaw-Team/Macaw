/**
 * @file OcclusionFade.hlsli
 * @brief 카메라와 플레이어 사이를 가리는 메시를 화면 격자 무늬로 비워 반투명처럼 보이게 합니다.
 * @details 지연 렌더러의 G-buffer는 픽셀마다 표면 하나만 담으므로 알파 블렌딩 대신 4x4 Bayer 격자로 픽셀 일부를 버립니다(디더 투명).
 *          남은 픽셀은 평소처럼 조명을 받고, 버린 픽셀 자리에는 뒤쪽 표면(플레이어·바닥)이 그려집니다.
 */

#ifndef MacawOcclusionFadeIncluded
#define MacawOcclusionFadeIncluded

/**
 * @brief 드로마다 렌더러가 묶는 가림 페이드 상수입니다. x는 버릴 픽셀 비율(0이면 불투명, 1이면 전부 버림)입니다.
 * @note 슬롯을 묶지 않은 드로(에디터 미리보기 등)는 0을 읽으므로 그대로 불투명하게 그려집니다.
 */
cbuffer OcclusionFadeConstants : register(b11) {
    float4 OcclusionFade;
};

/**
 * @brief 불투명도에 맞춰 화면 위치의 Bayer 임계값보다 낮은 픽셀을 버립니다.
 * @param PixelPosition SV_POSITION의 화면 픽셀 좌표입니다.
 */
void ApplyOcclusionFade(float2 PixelPosition) {
    const float Opacity = {1.0f - OcclusionFade.x};

    if (Opacity >= 0.999f) {
        return;
    }

    static const float Bayer[16] = {
        0.0f, 8.0f, 2.0f, 10.0f,
        12.0f, 4.0f, 14.0f, 6.0f,
        3.0f, 11.0f, 1.0f, 9.0f,
        15.0f, 7.0f, 13.0f, 5.0f
    };
    const uint2 Cell = {uint2(PixelPosition) & 3u};
    const float Threshold = {(Bayer[Cell.y * 4u + Cell.x] + 0.5f) / 16.0f};

    if (Opacity < Threshold) {
        discard;
    }
}

#endif
