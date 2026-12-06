/**
 * @file ACrowdSpawner.h
 * @brief 맵에 배치해 두면 플레이를 시작할 때 군중을 만드는 액터를 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "ACrowdSpawner.generated.h"

namespace Engine {

    class UArrowComponent;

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

        /**
         * @brief 이 스포너 자리에서 사람 Count명을 군중에 더합니다. 게임 로직 이벤트(스위치, 체크포인트, 스테이지 시작 등)에서 부릅니다.
         * @details 부를 때마다 한 번씩 더합니다. 같은 스포너를 두 번 부르면 두 무리가 생깁니다.
         * @return 요청을 받았으면 true입니다. 플레이 중이 아니거나 격자·바닥 칸이 없으면 false이고 로그에 원인을 남깁니다.
         */
        bool SpawnCrowd();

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

        // 스위치로 이미 내보냈는지. 같은 태그 스위치가 여럿이어도 한 번만 내보냅니다
        bool mReleasedBySwitch{};
    };

}
