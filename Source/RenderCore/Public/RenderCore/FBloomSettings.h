/**
 * @file FBloomSettings.h
 * @brief 모든 뷰가 공유하는 블룸 렌더링 옵션을 정의합니다.
 * @ingroup RenderCore
 */

#pragma once

#include "Core/Math/FVector4.h"

namespace RenderCore {

    /**
     * @brief 모든 뷰가 공유하는 블룸 렌더링 옵션입니다.
     * @ingroup RenderCore
     */
    struct FBloomSettings {
    public:
        /**
         * @brief 이 선형 밝기(RGB 최댓값)를 넘는 빛을 블룸의 광원으로 추출합니다.
         */
        float mThreshold{2.0f};

        /**
         * @brief 임계값 양옆으로 이 폭만큼의 구간을 2차 곡선으로 부드럽게 잇습니다. 0이면 꺾인 곡선입니다.
         */
        float mKnee{0.5f};

        /**
         * @brief 장면에 더하는 블룸의 세기입니다. 1이면 블러 확인 보기와 같은 밝기이고 0이면 블룸을 계산하지 않습니다.
         */
        float mIntensity{0.5f};

        /**
         * @brief 장면에 더하는 블룸에 곱하는 선형 RGB 색입니다. W는 사용하지 않습니다.
         */
        FVector4 mTint{1.0f, 1.0f, 1.0f, 1.0f};
    };

}
