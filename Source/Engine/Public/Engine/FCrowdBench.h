/**
 * @file FCrowdBench.h
 * @brief 군중 렌더링 측정용 더미 액터를 격자로 배치하고 제거합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Engine {
    class UWorld;

    /**
     * @brief 측정용 액터의 종류와 애니메이션 상태입니다.
     */
    enum class ECrowdBenchMode : Uint8 {
        /**
         * @brief UAL1 스켈레탈 메시가 Walk 루프를 재생합니다. 개체마다 재생 속도를 조금씩 달리합니다.
         */
        Walk,

        /**
         * @brief UAL1 스켈레탈 메시가 기준 포즈로 서 있습니다. 애니메이션 평가와 포즈 갱신이 일어나지 않습니다.
         */
        Still,

        /**
         * @brief 기본 구 메시 액터입니다. 개체당 컴포넌트·프록시·드로우 오버헤드와 자동 인스턴싱의 기준입니다.
         */
        Primitive,

        /**
         * @brief 같은 격자·간격에 BAT 인스턴싱으로 걷기 인스턴스를 배치합니다. 액터를 만들지 않습니다.
         */
        Bat
    };

    /**
     * @brief 군중 측정용 액터를 만들고 지우는 정적 보조 함수 모음입니다.
     * @note 플레이 중인 월드(PIE 또는 게임)에서만 동작합니다. 편집 월드에서는 애니메이션이 진행되지 않고 장면 파일에 저장될 수 있어 거부합니다.
     */
    class FCrowdBench {
    public:
        /**
         * @brief 한 번에 만들 수 있는 최대 개체 수입니다.
         */
        static constexpr Uint32 MaxCount{5000};

        /**
         * @brief 이 접두사로 시작하는 이름의 액터를 측정용 액터로 취급합니다.
         */
        static constexpr const char* ActorPrefix{"CrowdBench_"};

        /**
         * @brief 기존 측정용 액터를 지우고 새로 격자 배치합니다.
         * @param[in] World 플레이 중인 대상 월드입니다.
         * @param[in] Count 만들 개체 수입니다. 1 이상 MaxCount 이하입니다.
         * @param[in] Mode 액터 종류와 애니메이션 상태입니다.
         * @param[in] Spacing 격자 간격(미터)입니다. 0.2 이상 20 이하입니다.
         * @param[in] GroundZ 개체를 놓을 바닥 높이입니다.
         * @param[out] Message 결과 요약 또는 실패 원인입니다.
         * @return 하나 이상 만들었으면 true이며 그렇지 않으면 false입니다.
         * @note 격자는 활성 카메라 앞쪽에 놓입니다. 측정 중에는 카메라가 움직이지 않게 입력을 두지 않습니다.
         */
        static bool Spawn(Engine::UWorld& World, Uint32 Count, Engine::ECrowdBenchMode Mode, float Spacing, float GroundZ, Core::FString& Message);

        /**
         * @brief 측정용 액터를 모두 지웁니다.
         * @param[in] World 대상 월드입니다.
         * @return 지우기를 요청한 액터 수입니다.
         */
        static Uint32 Clear(Engine::UWorld& World);

        /**
         * @brief 월드에 있는 측정용 액터 수를 셉니다. 삭제 대기 중인 액터는 제외합니다.
         * @param[in] World 대상 월드입니다.
         * @return 측정용 액터 수입니다.
         */
        static Uint32 Count(const Engine::UWorld& World);

        /**
         * @brief 모드 이름 문자열을 해석합니다.
         * @param[in] Text walk, still, prim 중 하나입니다.
         * @param[out] Mode 해석한 모드입니다.
         * @return 해석에 성공하면 true이며 그렇지 않으면 false입니다.
         */
        static bool ParseMode(std::string_view Text, Engine::ECrowdBenchMode& Mode);
    };
}
