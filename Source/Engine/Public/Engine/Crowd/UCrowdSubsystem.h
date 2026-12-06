/**
 * @file UCrowdSubsystem.h
 * @brief 월드마다 군중 하나를 소유하고 매 프레임 돌리는 월드 서브시스템을 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <memory>

#include "UCrowdSubsystem.generated.h"

namespace Engine {

    class AEscapeGrid;
    class FCrowdSimulation;
    struct FCrowdSettings;
    struct FEscapeCellIndex;
    struct FEscapeGridCell;

    /**
     * @brief 월드의 군중을 소유하는 서브시스템입니다. 사람마다 액터를 두지 않고 배열 하나로 모두 돌립니다.
     * @details 맵에 배치한 ACrowdSpawner가 플레이 시작 때 Start()를 부르면 맵의 격자 액터(AEscapeGrid)로 사람을 만듭니다.
     *          명령은 플레이어가 격자에 놓은 것을 그대로 읽습니다.
     */
    UCLASS()
    class UCrowdSubsystem final : public Engine::UWorldSubsystem {
        GENERATED_BODY()

    public:
        UCrowdSubsystem();
        ~UCrowdSubsystem() override;

    public:
        void Deinitialize() override;
        void Tick(float DeltaTime) override;

        /**
         * @brief 맵의 격자 액터(AEscapeGrid)로 군중에 사람을 더합니다. 군중이 없으면 먼저 만듭니다.
         * @details 이미 돌고 있는 군중은 지우지 않습니다. 스포너가 여럿이면 스포너마다 불러 모두 한 군중에 넣습니다.
         *          격자가 칸을 만든 뒤 첫 Tick부터 사람을 만듭니다. 명령은 플레이어가 격자에 놓은 것을 그대로 읽습니다.
         *          골 볼륨(AEscapeGoalVolume) 안의 칸에 들어선 사람은 도착으로 셉니다.
         * @param[in] SpawnLocation 스포너 위치입니다. 이 칸과 반경 안의 같은 높이 칸에서 사람이 생깁니다.
         * @param[in] SpawnRadius 생성 칸을 고르는 수평 반경(m)입니다.
         * @param[in] Count 만들 인원입니다.
         * @param[in] Heading 처음 진행 방향입니다.
         * @param[out] Message 결과 요약 또는 실패 원인입니다.
         * @param[in] Tag 만든 사람에게 붙일 표식입니다. 0이면 일반 사람이고, 0이 아니면 BAT로 그리지 않아 액터가 따로 그립니다(AllocateAgentTag로 받음).
         * @return 요청을 받았으면 true입니다. 플레이 중(Starting 또는 Playing)인 게임·PIE 월드가 아니거나 생성 칸이 없으면 false입니다.
         */
        bool AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message, Uint32 Tag = 0);

        /** @brief 사람 하나에 붙일 새 표식 번호(0이 아님)입니다. 액터가 따로 그리는 사람(VIP 합류 인원)에 씁니다. */
        Uint32 AllocateAgentTag();

        /** @brief 표식이 붙은 사람의 지금 모습입니다. 도착·낙하로 사라졌거나 아직 생기지 않았으면 false입니다. */
        bool FindTaggedAgent(Uint32 Tag, Engine::FCrowdAgentSnapshot& OutAgent) const;

        /** @brief 표식을 붙일 사람이 아직 생성 대기 중이면 true입니다. */
        bool IsTagPending(Uint32 Tag) const;

        /** @brief 군중과 박스를 모두 지웁니다. */
        void Stop();

        /** @brief 군중이 돌고 있으면 true입니다. */
        bool IsRunning() const;

        /** @brief 지금 인원입니다. */
        Uint32 GetAgentCount() const;

        /** @brief 격자 칸(X, Y, 층 Z) 위에 서 있는 인원입니다. 바닥 스위치(AEscapeSwitch) 판정에 씁니다. */
        Uint32 CountAgentsInCell(Int32 CellX, Int32 CellY, Int32 CellZ) const;

        /** @brief 격자 칸(X, Y, 층 Z)을 지나는 사람의 진행 방향입니다. 아무도 없으면 false입니다. 합류 인원(AEscapeRecruit) 판정에 씁니다. */
        bool FindHeadingInCell(Int32 CellX, Int32 CellY, Int32 CellZ, Engine::ECrowdHeading& OutHeading) const;

        /** @brief 출구에 도착한 누적 인원입니다. */
        Uint32 GetArrivedCount() const;

        /** @brief 떨어진 누적 인원입니다. */
        Uint32 GetFellCount() const;

        /**
         * @brief 마지막 군중 Tick에 떨어져 죽은 사람들이 떨어지기 시작한 위치입니다(발 위치, 월드 좌표). 아래층에 착지한 사람은 들어가지 않습니다.
         * @details 다음 Tick에 비워지므로, 같은 목록을 두 번 읽지 않으려면 GetFallEventSerial()이 바뀌었을 때만 읽습니다.
         */
        const Core::TArray<FVector>& GetRecentFallLocations() const;

        /** @brief 떨어져 죽은 사람이 있었던 군중 Tick마다 1씩 늘어나는 번호입니다. 처음은 0입니다. */
        Uint32 GetFallEventSerial() const;

        /**
         * @brief 표식이 붙은 사람이 군중에서 사라진 결과(출구 도착/추락)입니다.
         * @details 아직 군중에 있거나, 생성 대기 중이거나, 그런 표식이 없으면 None입니다. 군중을 지우면(Stop) 기록도 사라집니다.
         */
        Engine::ECrowdTagOutcome FindTagOutcome(Uint32 Tag) const;

        /** @brief 용암에 빠진 누적 인원입니다. */
        Uint32 GetBurnedCount() const;

        /** @brief 용암에 빠지기 시작한 사람이 있었던 군중 Tick마다 1씩 늘어나는 번호입니다. 처음은 0입니다. */
        Uint32 GetBurnEventSerial() const;

        /**
         * @brief Location 둘레에서 걷는 사람들의 발소리 크기입니다. 효과음 볼륨에 씁니다.
         * @details Radius 안에서 걷기·계단 상태인 사람마다 (1 - 거리 / Radius)²를 더합니다. 가까운 사람일수록, 많을수록 커집니다.
         * @param[in] Location 듣는 위치(월드 좌표)입니다.
         * @param[in] Radius 들리는 거리(m)입니다. 0 이하이면 0을 돌려줍니다.
         */
        float MeasureWalkingLoudness(const FVector& Location, float Radius) const;

        /**
         * @brief 마지막 군중 Tick에 용암에 빠져 타기 시작한 사람들의 위치입니다(용암 표면, 월드 좌표).
         * @details 다음 Tick에 비워지므로, 같은 목록을 두 번 읽지 않으려면 GetBurnEventSerial()이 바뀌었을 때만 읽습니다.
         */
        const Core::TArray<FVector>& GetRecentBurnLocations() const;

        /** @brief 용암에 빠진 사람이 있었던 군중 Tick마다 1씩 늘어나는 번호입니다. 처음은 0입니다. */
        Uint32 GetBurnEventSerial() const;

        /**
         * @brief 용암 표면 높이를 넘깁니다. 발이 이보다 낮은 사람은 용암에 빠진 것으로 지웁니다. ALava가 매 프레임 부릅니다.
         * @param[in] Height 용암 표면의 월드 Z입니다. 용암이 사라지면 -무한대를 넘겨 끕니다.
         */
        void SetKillHeight(float Height);

        /** @brief 조정 변수입니다. 돌고 있는 중에도 바꿀 수 있습니다. */
        Engine::FCrowdSettings& GetSettings();
        const Engine::FCrowdSettings& GetSettings() const;

        /**
         * @brief 클리어 카메라가 볼 인간 구·로고의 가운데(월드)와 너비·높이(m)입니다. UStageClearSubsystem이 매 프레임 묻습니다.
         * @return 군중 설정에서 OrbitEnabled와 ShowcaseEnabled가 켜져 있고 구·로고에 한 명이라도 있으면 true입니다. 아니면 클리어 카메라는 원래대로 맵을 봅니다.
         */
        bool GetOrbitFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo) const;

        /** @brief 인원과 단계별 시간을 한 줄로 돌려줍니다. */
        Core::FString DescribeStatus() const;
         
    private:
        /**
         * @brief 격자의 칸 정보 변경 알림을 구독합니다. 이미 그 격자를 구독 중이면 아무것도 하지 않습니다.
         * @param[in] Grid 구독할 격자입니다. nullptr이면 구독만 풉니다.
         */
        void BindCellInfoChanged(Engine::AEscapeGrid* Grid);

        /**
         * @brief 격자의 칸 정보가 바뀌었을 때 불립니다. 그 칸에 이미 들어와 있는 사람이 다음 Tick에 바뀐 정보를 다시 받게 합니다.
         */
        void HandleCellInfoChanged(Engine::AEscapeGrid* Grid, const Engine::FEscapeCellIndex& Cell, const Engine::FEscapeGridCell& Data);

    private:
        std::unique_ptr<Engine::FCrowdSimulation> mSimulation; ///< 군중 본체. 헤더를 가볍게 하려고 앞 선언으로 둡니다
        CoreUObject::TObjectRef<Engine::AEscapeGrid> mBoundGrid{};      ///< 칸 정보 변경을 구독 중인 격자. 지워지면 비어 보입니다
        CoreUObject::FDelegateHandle mCellInfoChangedHandle{};          ///< 그 구독의 핸들
        Uint32 mFallEventSerial{};                                      ///< GetFallEventSerial()이 돌려주는 번호
        Uint32 mBurnEventSerial{};                                      ///< GetBurnEventSerial()이 돌려주는 번호
        Uint32 mNextAgentTag{1};                                        ///< AllocateAgentTag()가 다음에 줄 번호
        Uint32 mBurnEventSerial{};                                      ///< GetBurnEventSerial()이 돌려주는 번호
    };

}
