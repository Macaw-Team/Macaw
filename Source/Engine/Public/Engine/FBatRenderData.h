/**
 * @file FBatRenderData.h
 * @brief 본 행렬 텍스처(BAT)로 그리는 인스턴스 목록입니다. 군중에 한정되지 않는 입력 형식입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FBox.h"
#include "Core/Math/FMatrix.h"
#include "Core/Types.h"

namespace Engine {

    /**
     * @brief BAT 인스턴스 하나입니다. 어느 행을 읽을지는 CPU가 계산해서 넘깁니다.
     */
    struct FBatInstance {
    public:
        /**
         * @brief 메시 로컬 좌표를 월드로 옮기는 행렬입니다.
         */
        FMatrix mWorld{};

        /**
         * @brief 월드 행렬의 역행렬이며 법선 변환에 사용합니다.
         */
        FMatrix mWorldInverse{};

        /**
         * @brief 월드 공간 경계 상자이며 컬링에 사용합니다.
         */
        FBox mBounds{};

        /**
         * @brief 보간의 앞쪽 BAT 텍스처 행입니다.
         */
        Uint32 mRowA{};

        /**
         * @brief 보간의 뒤쪽 BAT 텍스처 행입니다. 반복 클립의 끝에서는 클립의 첫 행입니다.
         */
        Uint32 mRowB{};

        /**
         * @brief 두 행 사이의 보간 비율(0..1)입니다.
         */
        float mFrac{};

        /**
         * @brief 크로스페이드 중인 이전 클립의 앞쪽 BAT 텍스처 행입니다. mBlend가 0이면 쓰지 않습니다.
         */
        Uint32 mPrevRowA{};

        /**
         * @brief 크로스페이드 중인 이전 클립의 뒤쪽 BAT 텍스처 행입니다.
         */
        Uint32 mPrevRowB{};

        /**
         * @brief 이전 클립의 두 행 사이 보간 비율(0..1)입니다.
         */
        float mPrevFrac{};

        /**
         * @brief 이전 클립이 포즈에 섞이는 비중(0..1)입니다. 0이면 현재 클립만 그리고 셰이더가 이전 클립의 텍셀을 읽지 않습니다.
         */
        float mBlend{};

        /**
         * @brief 타들어 간 정도(0..1)입니다. 0이면 원래 색이고, 셰이더가 주황→빨강→검정으로 물들입니다. 용암에 빠진 군중이 씁니다.
         */
        float mBurn{};
    };

    /**
     * @brief 한 배치(메시, 머티리얼, BAT 조합)가 이번 프레임에 그릴 인스턴스들입니다.
     */
    struct FBatRenderData {
    public:
        Core::TArray<Engine::FBatInstance> mInstances{};
    };

}
