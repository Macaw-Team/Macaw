/**
 * @file ACrowdSpawner.h
 * @brief 맵에 배치해 두면 플레이를 시작할 때 군중을 만드는 액터를 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "ACrowdSpawner.generated.h"

namespace Engine {

    class UArrowComponent;

    /**
     * @brief 플레이를 시작하면 군중 서브시스템에 "시작"을 부르는 배치용 액터입니다. UE Mass의 AMassSpawner 자리입니다.
     * @details 군중 본체는 월드 서브시스템이고 사람마다 액터가 없습니다. 이 액터는 시작 설정만 들고 있습니다.
     *          사람은 격자 데이터의 시작 칸(S)에 생기고, 처음 진행 방향은 이 액터의 화살표 방향(동서남북 중 가까운 쪽)입니다.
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

        const Core::FString& GetGridPath() const;
        bool SetGridPath(const Core::FString& Path);

        const Core::FString& GetTestCommands() const;
        bool SetTestCommands(const Core::FString& Commands);

        /** @brief 진행 방향을 보여 주는 화살표입니다. */
        Engine::UArrowComponent* GetArrowComponent() const;

    private:
        // 만들 인원
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetCount, Setter = SetCount)
        Int32 mCount{500};

        // 프로젝트 Content 폴더 기준 격자 데이터 경로
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetGridPath, Setter = SetGridPath)
        Core::FString mGridPath{"Maps/Escape.grid.json"};

        // 시작할 때 칸에 놓을 시험용 명령. "x y 방향"을 ;로 구분합니다. 예: 11 7 w; 12 7 w (방향: n, e, s, w, none)
        UPROPERTY(Edit, Serialize, Category = "Crowd", Getter = GetTestCommands, Setter = SetTestCommands)
        Core::FString mTestCommands{};
    };

}
