#pragma once

#include "Core/Math/FVector2.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UScreenTransitionSubsystem.generated.h"

namespace Engine {

	struct FWidgetDrawList;

	// 레벨 전환 동안 화면을 가리는 와이프 연출을 관리하는 서브시스템
	// 게임 인스턴스 수명 동안 유지되므로 월드가 바뀌어도 연출이 끊기지 않는다
	UCLASS()
	class UScreenTransitionSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UScreenTransitionSubsystem();
		~UScreenTransitionSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;
		void OnWorldChanged(Engine::UWorld* PreviousWorld, Engine::UWorld* NextWorld) override;

		// 화면을 왼쪽부터 검은색으로 덮은 뒤 레벨 전환을 요청하고, 새 레벨이 시작되면 같은 방향으로 걷어낸다
		// 이미 연출 중이거나 현재 월드가 없으면 false
		bool StartWipeTransition(const Engine::FLevelTransitionRequest& Request);

		// 덮기부터 걷어내기까지 연출이 진행 중인지 여부
		bool IsTransitioning() const;

		// 와이프 영역을 최상단 ZOrder로 드로우 리스트에 수집
		void CollectTransitionDrawCommands(Engine::FWidgetDrawList& OutDrawList, const FVector2& ViewportSize) const;

	private:
		enum class EPhase : Uint8 {
			Idle,
			// 왼쪽부터 화면을 덮는 중
			Covering,
			// 화면을 다 덮고 새 월드를 기다리는 중
			WaitingForWorld,
			// 왼쪽부터 화면을 드러내는 중
			Revealing
		};

		void BeginPhase(EPhase Phase);
		// 덮기를 마친 시점에 보관한 요청으로 레벨 전환을 요청
		void RequestPendingTransition();

	private:
		EPhase mPhase{EPhase::Idle};
		// 현재 단계의 진행값(0~1)
		float mProgress{};
		// 새 월드를 기다린 틱 수
		Uint32 mWaitTicks{};
		Engine::FLevelTransitionRequest mPendingRequest{};
	};

}
