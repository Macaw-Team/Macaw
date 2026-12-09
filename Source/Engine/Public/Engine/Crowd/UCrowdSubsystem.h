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
        bool AddSpawn(const FVector& SpawnLocation, float SpawnRadius, Uint32 Count, Engine::ECrowdHeading Heading, Core::FString& Message, Uint32 Tag = 0, Uint32 HoldGroup = 0);

        /** @brief 대기 무리에 붙일 새 번호(0이 아님)입니다. AddSpawn의 HoldGroup으로 넘기면 그 사람들은 ReleaseHoldGroup까지 제자리에 섭니다. */
        Uint32 AllocateHoldGroup();

        /** @brief 대기 무리를 풀어 걷게 합니다. @return 풀어 준 인원(아직 생기지 않은 인원 포함)입니다. */
        Uint32 ReleaseHoldGroup(Uint32 HoldGroup);

        /** @brief 지금 걷고 있는 사람과 아직 생성 대기 중인 인원을 모두 HoldGroup 대기 무리로 묶어 제자리에 세웁니다. 이미 대기 무리이거나 표식이 붙은 사람은 뺍니다. ReleaseHoldGroup으로 풀 수 있습니다. @return 묶은 인원입니다. */
        Uint32 HoldAllAgents(Uint32 HoldGroup);

        /** @brief 격자 칸(X, Y, 층 Z)에 서 있는 HoldGroup 대기 무리의 인원입니다. 대기 무리는 CountAgentsInCell에 세지 않으므로 따로 묻습니다. */
        Uint32 CountHeldAgentsInCell(Uint32 HoldGroup, Int32 CellX, Int32 CellY, Int32 CellZ) const;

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

        /**
         * @brief 걷는 군중 없이 인간 로고·구만 보여 주는 연출을 시작합니다(천국 맵). 격자 액터가 없어도 됩니다.
         * @details 모양과 자세는 GetSettings()의 "Crowd Orbit" 값을 씁니다. 부르는 쪽이 먼저 설정을 맞춥니다.
         * @param[in] Anchor 모양의 기준점입니다. 로고는 맨 아래 줄 가운데가 이보다 mOrbitLift 위에 놓입니다.
         * @return 플레이 중인 월드가 아니면 false입니다.
         */
        bool StartShowcase(const FVector& Anchor);

        /**
         * @brief 연출 중에 Count명을 Duration초 동안 고르게 내보내 로고·구 자리로 날아가게 합니다.
         * @param[in] From 사람들이 나타나는 원의 가운데(월드)입니다.
         * @param[in] Radius 그 원의 반경(m)입니다.
         */
        void QueueShowcaseFlyers(Uint32 Count, const FVector& From, float Radius, float Duration);

        /** @brief 아직 내보내지 않은 연출 인원입니다. */
        Uint32 GetPendingShowcaseFlyers() const;

        /** @brief 로고·구에 들어 있는 인원입니다. */
        Uint32 GetOrbitCount() const;

        /** @brief 로고·구 자리에 박힌 누적 인원입니다. 늘어난 만큼 "자리에 박힘" 소리를 냅니다. */
        Uint32 GetOrbitSeatedCount() const;

        /** @brief 출구에 도착해 하늘로 솟은 누적 인원입니다. */
        Uint32 GetAscendTotal() const;

        /** @brief 아직 생기지 않은 인원(스포너 요청의 남은 수)입니다. */
        Uint32 GetPendingSpawnCount() const;

        /** @brief 우리에 갇히지 않은 인원과 갇히지 않은 채 생길 인원의 합입니다. 0이면 바닥 스위치를 밟을 사람이 없습니다. */
        Uint32 GetFreeCrowdCount() const;

        /**
         * @brief 한 프레임에 군중을 나눠 돌리는 최대 횟수입니다. 1이면 예전처럼 한 번(최대 0.05초)만 돌립니다.
         * @details 천국 전환(UHeavenTransitionSubsystem)이 흰 화면 뒤에서 남은 게임을 배속으로 끝낼 때 올립니다.
         */
        void SetSubstepLimit(Uint32 Limit);

        /**
         * @brief 배속 따라잡기: 군중 시간을 받은 DeltaTime의 Scale배로 흘리고, 한 프레임을 최소 Substeps번까지 나눠 돌립니다.
         * @details 월드 배속 상한(20배)을 넘는 용암 대기 배속(UFastForwardSubsystem)에서 군중이 용암보다 느려지지 않게 씁니다.
         *          SetSubstepLimit과 따로 들고 있다가 둘 중 큰 값으로 나눠 돌리므로 천국 전환의 설정을 덮어쓰지 않습니다. Scale 1, Substeps 1이면 끕니다.
         */
        void SetCatchUp(float Scale, Uint32 Substeps);

        /** @brief 하늘에서 내려오는 빛줄기(빛 안개 + 금빛 알갱이)를 Base 위에 둡니다. 군중을 멈출 때까지 계속 뿌립니다. */
        void AddLightColumn(const FVector& Base, float Height, float Radius);
         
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
        Uint32 mNextHoldGroup{1};                                       ///< AllocateHoldGroup()이 다음에 줄 번호
        Uint32 mSubstepLimit{1};                                        ///< SetSubstepLimit()으로 받은 나눠 돌리기 횟수
        Uint32 mCatchUpSubsteps{1};                                     ///< SetCatchUp()으로 받은 나눠 돌리기 횟수
        float mCatchUpScale{1.0f};                                      ///< SetCatchUp()으로 받은 군중 시간 배율
    };

}
