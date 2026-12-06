#pragma once

#include "Core/Math/FVector.h"
#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <random>

#include "UStageFailSubsystem.generated.h"

namespace Asset {
	class UMaterial;
}

namespace Engine {

	class AActor;
	class ACameraActor;
	class AEscapeCharacter;
	class UParticleSystemComponent;
	class UStageFailedWidget;
	class UWorld;

	// 스테이지 실패 연출을 진행하는 월드 서브시스템
	// 맵에 AStageTimer가 있고, 제한 시간이 끝날 때까지(용암이 끝 높이까지 다 차오를 때까지) 플레이어가 골에 들어가지 못했으면 실패다
	// 그 전이라도 플레이어 발이 용암(ALava) 표면 아래로 내려가면(용암에 떨어지면) 곧바로 실패다. 클리어 연출 중에는 둘 다 판정하지 않는다
	// 실패하면 조작을 막고 플레이어를 그 자리에서 태운다: 강아지 Fall 클립으로 버둥거리며 몸 색이 주황 → 빨강 → 검정으로 바뀌고,
	// 아래로 가라앉으며 군중이 용암에 빠질 때와 같은 파티클(P_LavaBurn: 연기·불꽃·불씨·떠오르는 불똥)이 몸에서 피어오른다
	// 다 타면 "FAILED / 실패" 화면(UStageFailedWidget)을 띄우고, RETRY(또는 R·Enter·Space)를 누르면 같은 스테이지를 처음부터 다시 연다
	// 맵에 용암(ALava)이 없으면 태우지 않고 바로 실패 화면을 띄운다. 메인 메뉴와 타이머 없는 맵에서는 실패하지 않는다
	UCLASS()
	class UStageFailSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		UStageFailSubsystem();
		~UStageFailSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 실패 연출이 시작됐는지 여부(타는 중, 실패 화면, 다시 여는 중 모두 true)
		bool IsStageFailed() const;

		// 실패 화면이 떠서 다시 하기를 받을 수 있는지 여부
		bool IsAwaitingRetry() const;

		// 실패 연출을 시작한다. 이미 실패했거나, 클리어 연출 중이거나, 실행 중인 스테이지가 아니면 false
		bool StartStageFail();

		// 지금 스테이지를 처음부터 다시 연다. 실패 화면이 떠 있을 때만 받는다. 전환을 시작하면 true
		bool RetryStage();

		// 지금 월드의 장면 경로(콘텐츠 루트 기준). 레벨 전환으로 들어온 판은 전환 때 남긴 경로를,
		// 에디터에서 바로 Play한 판은 Week15 스테이지 목록(다음 맵 기준)에서 찾는다. 모르면 빈 문자열
		static Core::FString ResolveCurrentScenePath(const Engine::UWorld* World);

	private:
		enum class EPhase : Uint8 {
			Idle,
			// 플레이어가 타며 가라앉는 중
			Burning,
			// 실패 화면을 띄우고 다시 하기를 기다리는 중
			AwaitingRetry,
			// 다시 하기 전환을 요청했다
			Leaving
		};

		// 메시 슬롯 머티리얼 하나와 태우기 전 색. 에셋 매니저가 가진 공유 머티리얼을 직접 바꾸므로 끝나면 되돌린다
		struct FBurnedMaterial {
			CoreUObject::TObjectRef<Asset::UMaterial> mMaterial{};
			FVector4 mBaseColor{};
			FVector4 mEmissiveColor{};
		};

		// 실패 조건: 타이머가 있는 스테이지에서 클리어하지 못한 채 제한 시간이 끝났다
		bool IsFailConditionMet() const;
		// 플레이어 발이 용암 표면 아래에 있는지(용암에 떨어졌는지) 여부
		bool IsPlayerInLava() const;
		// 플레이어를 멈추고 카메라를 떼어 내고 타기 시작한다. 태울 플레이어가 없으면 false
		bool BeginPlayerBurn();
		// 플레이어를 따라가던 카메라를 그 자리에 고정한 카메라로 바꾼다(가라앉는 몸을 따라 땅속으로 들어가지 않게)
		void DetachCamera();
		// 타는 동안 색·가라앉기·파티클·카메라를 갱신한다
		void UpdateBurn(float Step);
		// 0(시작) ~ 1(다 탐) 진행값에 맞는 색을 슬롯 머티리얼에 넣는다
		void ApplyBurnColor(float Alpha);
		// 바꾼 머티리얼 색을 원래대로 되돌린다
		void RestoreMaterials();
		// 파티클 컴포넌트가 없으면 액터를 만들어 P_LavaBurn을 건다. 실패하면 nullptr
		Engine::UParticleSystemComponent* EnsureEffect();
		// Emitter번째 에미터에 Count개를 몸 안 무작위 자리에 뿌린다
		void EmitOnBody(Engine::UParticleSystemComponent& Effect, Index_t Emitter, Uint32 Count, float SinkDepth);
		// 실패 화면을 HUD에 띄운다
		void ShowFailedScreen();
		// 이번 프레임에 다시 하기 키(R·Enter·Space)가 눌렸는지 여부
		bool WasRetryKeyPressed() const;

	private:
		EPhase mPhase{EPhase::Idle};
		// 실패 조건으로 이미 실패를 요청했다. 시작에 실패해도 매 Tick 다시 요청하지 않는다
		bool mFailHandled{};
		// 실패 연출이 시작된 뒤 흐른 시간(초, 배속과 무관한 실제 시간)
		float mElapsed{};

		CoreUObject::TObjectRef<Engine::AEscapeCharacter> mPlayer{};
		// 타기 시작한 순간의 플레이어 위치(캡슐 중심)와 몸 크기(m)
		FVector mBurnStartLocation{};
		float mBodyHalfHeight{0.9f};
		float mBodyRadius{0.4f};
		// 불을 피우는 가장 낮은 높이. 발 높이와 용암 표면 위 중 높은 쪽이라 물결에 가려지지 않는다
		float mEmitFloorZ{};
		Core::TArray<FBurnedMaterial> mBurnedMaterials{};

		// 플레이어 대신 화면을 잡는 고정 카메라와 그 시작 위치, 다가갈 목표 위치
		CoreUObject::TObjectRef<Engine::ACameraActor> mDeathCamera{};
		FVector mCameraStart{};
		FVector mCameraFocus{};

		// 불꽃·연기 파티클 액터(AParticleSystemActor)
		CoreUObject::TObjectRef<Engine::AActor> mEffectActor{};
		bool mEffectFailed{};
		// 다음 불꽃·연기·불씨·불똥까지 남은 시간(초)
		float mFlameTimer{};
		float mSmokeTimer{};
		float mSparkTimer{};
		float mRisingTimer{};
		std::minstd_rand mRandom{0x5EEDu};

		// HUD가 소유하는 실패 화면
		CoreUObject::TObjectRef<Engine::UStageFailedWidget> mWidget{};
	};

}
