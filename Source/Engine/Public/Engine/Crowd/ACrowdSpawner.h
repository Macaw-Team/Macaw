/**
 * @file ACrowdSpawner.h
 * @brief 맵에 배치해 두면 플레이를 시작할 때 군중을 만드는 액터를 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "ACrowdSpawner.generated.h"

namespace Engine {

    class UArrowComponent;
    class UStaticMeshComponent;

    /**
     * @brief 군중 서브시스템에 사람을 더하는 배치용 액터입니다. UE Mass의 AMassSpawner 자리입니다.
     * @details 군중 본체는 월드 서브시스템이고 사람마다 액터가 없습니다. 이 액터는 생성 설정만 들고 있습니다.
     *          맵에 여러 개 둘 수 있고, 모두 한 군중에 사람을 더합니다. 조정 변수(Settings)는 군중을 처음 만든 스포너의 것을 씁니다.
     *          SpawnOnBeginPlay를 끄면 플레이 시작 때 만들지 않고, 게임 로직(C++)이 SpawnCrowd()를 부를 때 만듭니다.
     *          WaitSwitchTag를 적으면 플레이 시작 때 만들지 않고, 같은 SwitchTag의 바닥 스위치(AEscapeSwitch)가 눌릴 때 한 번 만듭니다.
     *          맵의 격자 액터(AEscapeGrid)로 돌고, 사람은 이 액터가 선 칸과 SpawnRadius 안의 같은 높이 칸에 생깁니다.
     *          맵에 격자 액터가 없으면 시작하지 않고 경고를 남깁니다.
     *          처음 진행 방향은 이 액터의 화살표 방향(동서남북 중 가까운 쪽)입니다.
     */
    UCLASS()
    class ACrowdSpawner final : public Engine::AActor {
        GENERATED_BODY()

    public:
        ACrowdSpawner();
        ~ACrowdSpawner() override;

    public:
        bool InitializeDefaultComponents() override;
        void BeginPlay() override;
        void Tick(float DeltaTime) override;

        /**
         * @brief 이 스포너 자리에서 사람 Count명을 군중에 더합니다. 게임 로직 이벤트(스위치, 체크포인트, 스테이지 시작 등)에서 부릅니다.
         * @details 부를 때마다 한 번씩 더합니다. 같은 스포너를 두 번 부르면 두 무리가 생깁니다.
         * @return 요청을 받았으면 true입니다. 플레이 중이 아니거나 격자·바닥 칸이 없으면 false이고 로그에 원인을 남깁니다.
         */
        bool SpawnCrowd();

        /** @brief 스위치를 기다리는 대기 무리를 미리 보여 주는 중이면(ShowWaitingCrowd) true입니다. */
        bool IsHoldingCrowd() const { return mHoldGroup != 0; }

        /** @brief 플레이 시작 때 바로 만드는 스포너인지(SpawnOnBeginPlay이고 스위치를 기다리지 않음) 여부입니다. 앞 스테이지 구출 인원을 더할 스포너를 고를 때 씁니다. */
        bool SpawnsOnBeginPlay() const { return mSpawnOnBeginPlay && mWaitSwitchTag.empty(); }

        /** @brief 스위치가 눌려 풀림 연출 중이고 아직 사람을 내보내지 않았으면 true입니다. */
        bool IsReleasePending() const { return mReleasing && !mCrowdReleased; }

        /**
         * @brief 이 스포너 자리에서 Count명을 바로 걷는 사람으로 더 만듭니다(앞 스테이지에서 구출한 인원 넘겨받기).
         * @return 요청을 받았으면 true입니다.
         */
        bool SpawnExtra(Uint32 Count) { return Count > 0 && SpawnAmount(Count, 0); }

        /**
         * @brief 바닥 스위치가 눌렸을 때 스위치가 부릅니다. 태그가 WaitSwitchTag와 같고 아직 내보내지 않았으면 SpawnCrowd()를 부릅니다.
         * @return 이번 호출로 군중을 내보냈으면 true입니다.
         */
        bool HandleSwitchPressed(const Core::FString& SwitchTag);

        const Core::FString& GetWaitSwitchTag() const;
        bool SetWaitSwitchTag(const Core::FString& Tag);

        Int32 GetCount() const;
        bool SetCount(Int32 Count);

        float GetSpawnRadius() const;
        bool SetSpawnRadius(float Radius);

        /** @brief 디테일 패널에서 고친 조정 변수입니다. 천국 연출처럼 사람을 만들지 않고 값만 빌려 쓰는 곳에서 읽습니다. */
        const Engine::FCrowdSettings& GetSettings() const { return mSettings; }

        /** @brief 진행 방향을 보여 주는 화살표입니다. */
        Engine::UArrowComponent* GetArrowComponent() const;

    private:
        // 플레이 시작 때 바로 만들지. 끄면 게임 로직이 SpawnCrowd()를 부를 때 만듭니다
        UPROPERTY(Edit, Serialize, Category = "Crowd")
        bool mSpawnOnBeginPlay{true};

        // 기다릴 바닥 스위치 태그(AEscapeSwitch의 SwitchTag). 적으면 SpawnOnBeginPlay와 상관없이 그 스위치가 눌릴 때 한 번 만듭니다
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetWaitSwitchTag, Setter = SetWaitSwitchTag)
        Core::FString mWaitSwitchTag{};

        // 만들 인원
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetCount, Setter = SetCount)
        Int32 mCount{500};

        // 사람을 만들 칸을 고르는 수평 반경(m). 0이면 이 액터가 선 칸만 씁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetSpawnRadius, Setter = SetSpawnRadius)
        float mSpawnRadius{2.5f};

        // 걷기·회전·간격·낙하 조정 변수. 플레이를 시작할 때 군중에 넘깁니다
        UPROPERTY(Edit, Serialize, ShowOnlyInnerProperties, Category = "Crowd")
        Engine::FCrowdSettings mSettings{};

        // WaitSwitchTag가 있을 때: 플레이 시작부터 사람을 만들어 제자리에 세워 두고(갇힌 모습), 스위치가 눌리면 풀어 줍니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        bool mShowWaitingCrowd{false};

        // ShowWaitingCrowd일 때 미리 세워 둘 인원. 우리 안이 북적일 만큼만 두고, 나머지(Count - WaitingCount)는 풀릴 때 만듭니다. 0이면 Count 전원
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        Int32 mWaitingCount{0};

        // 스위치로 풀려날 때 하늘에서 빛기둥이 이 스포너 자리에 떨어집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        bool mReleaseBeam{true};

        // 빛기둥 높이(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        float mBeamHeight{40.0f};

        // 빛기둥 굵기(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        float mBeamWidth{1.0f};

        // 빛기둥·땅 섬광 머티리얼(발광)
        UPROPERTY(Edit, Serialize, Category = "Crowd Release", Meta = (AssetType = "Material", EmptyLabel = "Default"))
        Core::FString mBeamMaterialPath{"Materials/BloomTest/M_Emissive_8_0.masset"};

        // 풀려날 때 이름이 CageGate_<WaitSwitchTag>_ 로 시작하는 액터(철창 문)가 이만큼(m) 바닥으로 내려간 뒤 숨고 충돌이 꺼집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        float mGateSinkDepth{4.0f};

        // 철창 문이 내려가는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Release")
        float mGateSinkDuration{0.6f};

        /** @brief 스위치가 눌린 뒤 연출(빛기둥, 철창 문)을 시작합니다. */
        void BeginRelease();
        /** @brief Count명을 만듭니다. HoldGroup이 0이 아니면 풀릴 때까지 제자리에 서 있습니다. */
        bool SpawnAmount(Uint32 Count, Uint32 HoldGroup);
        /** @brief 실제로 사람을 내보냅니다(대기 무리면 풀고, 아니면 만듭니다). */
        void ReleaseCrowdNow();
        /** @brief 연출 한 프레임입니다. */
        void TickRelease(float DeltaTime);
        Engine::UStaticMeshComponent* CreateFxCube(const char* Name);

        struct FCageGate {
            CoreUObject::TObjectRef<Engine::AActor> mActor{};
            FVector mStart{};
        };

        // 스위치로 이미 내보냈는지. 같은 태그 스위치가 여럿이어도 한 번만 내보냅니다
        bool mReleasedBySwitch{};
        Uint32 mHoldGroup{};                ///< 대기 무리 번호. 0이면 미리 만든 사람 없음
        Uint32 mWaitingSpawned{};           ///< 미리 세워 둔 인원
        bool mReleasing{};                  ///< 풀림 연출 중
        bool mCrowdReleased{};              ///< 이번 연출에서 사람을 이미 내보냈는지
        float mReleaseTime{};               ///< 연출 시작 뒤 흐른 시간(초)
        Engine::UStaticMeshComponent* mBeam{};   ///< 빛기둥(실행 중에만 만든 컴포넌트)
        Engine::UStaticMeshComponent* mFlash{};  ///< 땅에 닿을 때 퍼지는 섬광 판
        Core::TArray<FCageGate> mGates{};   ///< 내려갈 철창 문
    };

}
