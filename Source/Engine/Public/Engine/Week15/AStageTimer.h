#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"

#include "AStageTimer.generated.h"

namespace Engine {

	class UWorld;

	// Week15 스테이지의 제한 시간을 정하는 액터. 맵마다 하나 배치한다
	// 플레이가 시작되면 바로 시간이 흐르고, 월드가 일시정지되면 함께 멈춘다
	// 종료 처리(UStageClearSubsystem)와 용암 높이 등이 이 액터의 시간을 읽는다
	UCLASS()
	class AStageTimer final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AStageTimer();
		~AStageTimer() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;

		// 월드에 배치된 첫 번째 스테이지 타이머. 없으면 nullptr
		static AStageTimer* FindInWorld(const Engine::UWorld* World);

		float GetTimeLimitSeconds() const;
		bool SetTimeLimitSeconds(float Seconds);

		float GetElapsedSeconds() const;
		float GetRemainingSeconds() const;
		// 0(시작) ~ 1(제한 시간 종료)
		float GetProgress() const;
		bool IsExpired() const;

		// 멈추면 시간이 흐르지 않는다(용암·제한 시간이 함께 멈춘다). 다시 부르면 이어서 흐른다
		void SetPaused(bool Paused);
		bool IsPaused() const;

		// 흐른 시간을 Seconds만큼 앞당긴다. 월드 배속 상한(UWorldSettings TimeDilation 20배)을 넘는 빨리 감기용(UFastForwardSubsystem)
		void AdvanceSeconds(float Seconds);

	private:
		// 제한 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Stage Timer", Getter = GetTimeLimitSeconds, Setter = SetTimeLimitSeconds)
		float mTimeLimitSeconds{120.0f};

		float mElapsedSeconds{};
		bool mPaused{};
	};

}
