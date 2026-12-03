/**
 * @file StatCapture.h
 * @brief 통계를 프레임마다 모아 CSV 파일로 저장하는 캡처 세션을 선언합니다.
 * @ingroup Core
 */

#pragma once

#include "Core/Types.h"
#include "Core/Stats.h"

#include <filesystem>

namespace Core {

    /**
     * @brief 통계 캡처 세션의 설정입니다.
     */
    struct FStatCaptureOptions {
        /**
         * @brief 출력 파일 이름의 접두어입니다. 뒤에 날짜와 시각이 붙습니다.
         */
        Core::FString mName{"capture"};

        /**
         * @brief 파일을 저장할 폴더입니다. 없으면 만듭니다.
         */
        std::filesystem::path mDirectory{};

        /**
         * @brief 요약 파일 머리글에 그대로 기록할 설명입니다. 장면, 개체 수, 해상도, VSync 같은 측정 조건을 적습니다.
         */
        Core::FString mNote{};

        /**
         * @brief 기록하지 않고 건너뛸 처음 프레임 수입니다. 로딩과 생성 직후의 스파이크를 제외합니다.
         */
        Uint32 mWarmupFrames{60};

        /**
         * @brief 기록할 프레임 수입니다.
         */
        Uint32 mFrameCount{600};

        /**
         * @brief 기록할 통계 그룹입니다. 비어 있으면 기본 그룹을 쓰고, "all"이 있으면 모든 그룹을 기록합니다.
         */
        Core::TArray<Core::FString> mGroups{};
    };

    /**
     * @brief 프레임별 통계 값을 메모리에 쌓았다가 끝나면 프레임 CSV와 요약 CSV로 저장합니다.
     * @note 값은 FStats가 프레임을 끝낼 때(EndFrame)의 스냅샷을 사용하므로 별도 계측 코드가 필요 없고, 이후 새로 등록한 통계도 다음 캡처부터 자동으로 포함됩니다.
     */
    class FStatCapture {
    private:
        FStatCapture() = default;

        FStatCapture(const Core::FStatCapture& Other) = delete;

        Core::FStatCapture& operator=(const Core::FStatCapture& Other) = delete;

    public:
        /**
         * @brief 프로세스 전체에서 공유하는 캡처 세션을 반환합니다.
         * @return 캡처 세션입니다.
         */
        static Core::FStatCapture& Get();

        /**
         * @brief 새 캡처를 시작합니다. 진행 중인 캡처가 있으면 거부합니다.
         * @param[in] Options 캡처 설정입니다.
         * @param[out] Error 실패 원인입니다.
         * @return 시작했으면 true이며 그렇지 않으면 false입니다.
         */
        bool Start(const Core::FStatCaptureOptions& Options, Core::FString& Error);

        /**
         * @brief 진행 중인 캡처를 저장하지 않고 버립니다.
         * @return 진행 중이던 캡처를 버렸으면 true입니다.
         */
        bool Cancel();

        /**
         * @brief 캡처가 진행 중인지 반환합니다.
         * @return 워밍업 또는 기록 중이면 true입니다.
         */
        bool IsActive() const;

        /**
         * @brief 진행 상황 또는 마지막 캡처의 결과를 한 줄로 설명합니다.
         * @return 상태 문자열입니다.
         */
        Core::FString GetStatus() const;

        /**
         * @brief 한 프레임의 통계가 확정된 뒤 호출합니다. FStats::EndFrame에서만 호출합니다.
         * @param[in] Snapshots 정렬된 통계 스냅샷입니다. 값은 이번 프레임의 값입니다.
         */
        void OnFrameEnd(const Core::TArray<Core::FStatSnapshot>& Snapshots);

    private:
        /**
         * @brief 모아 둔 프레임을 파일로 저장하고 세션을 끝냅니다.
         */
        void Finish();

        /**
         * @brief 기록할 열 하나의 정보입니다.
         */
        struct FColumn {
            Core::FString mGroup{};
            Core::FString mName{};
            Core::EStatUnit mUnit{};
            Index_t mSourceIndex{};
        };

    private:
        Core::FStatCaptureOptions mOptions{};

        Core::TArray<FColumn> mColumns{};

        Core::TArray<Core::TArray<double>> mRows{};

        Uint32 mWarmupRemaining{};

        Core::FString mTimestamp{};

        Core::FString mLastResult{"no capture yet"};

        bool mActive{};
    };
}
