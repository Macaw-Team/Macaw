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
     * @brief 플레이를 시작하면 군중 서브시스템에 "시작"을 부르는 배치용 액터입니다. UE Mass의 AMassSpawner 자리입니다.
     * @details 군중 본체는 월드 서브시스템이고 사람마다 액터가 없습니다. 이 액터는 시작 설정만 들고 있습니다.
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

        Int32 GetCount() const;
        bool SetCount(Int32 Count);

        float GetSpawnRadius() const;
        bool SetSpawnRadius(float Radius);

        /** @brief 진행 방향을 보여 주는 화살표입니다. */
        Engine::UArrowComponent* GetArrowComponent() const;

    private:
        // 만들 인원
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetCount, Setter = SetCount)
        Int32 mCount{500};

        // 사람을 만들 칸을 고르는 수평 반경(m). 0이면 이 액터가 선 칸만 씁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetSpawnRadius, Setter = SetSpawnRadius)
        float mSpawnRadius{2.5f};

        // 걷기·회전·간격·낙하 조정 변수. 플레이를 시작할 때 군중에 넘깁니다
        UPROPERTY(Edit, Serialize, ShowOnlyInnerProperties, Category = "Crowd")
        Engine::FCrowdSettings mSettings{};
    };

}
