#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include "UHeavenTransitionSubsystem.generated.h"

namespace Engine {

	class ACameraActor;
	class AHeavenDirector;
	class UHeavenFadeWidget;
	class UWorld;

	// 마지막 스테이지를 클리어하면 천국 맵으로 넘기는 월드 서브시스템
	// 스포너 Settings의 "Crowd Ascend" > HeavenTransitionEnabled를 켠 맵에서만 동작한다. 다음 맵은 WorldSettings의 DefaultTargetMap이다
	// 1) 클리어(UStageClearSubsystem) 뒤 HeavenDelaySeconds 동안 맵을 보여 준다(출구에 닿은 사람들은 하늘로 솟는다)
	// 2) HeavenFadeSeconds 동안 화면을 흰빛으로 덮는다
	// 3) 흰 화면 뒤에서 남은 게임을 HeavenFinishTimeScale 배속으로 끝까지 돌린다(군중이 다 사라지거나 제한 시간이 끝날 때까지,
	//    실제 시간 HeavenFinishMaxSeconds 안). 그동안 군중은 한 프레임을 여러 조각으로 나눠 같은 빠르기로 걷는다
	// 4) 출구에 도착한 누적 인원을 게임 인스턴스 세션 값(RescuedSessionKey)에 남기고, VIP 기록을 남긴 뒤 천국으로 넘어간다
	// 이 동안 클리어 연출의 계속 진행 입력(스테이지 선택 창)은 막는다
	// 맵 위에 천국(AHeavenDirector의 Start On Stage Clear)을 띄운 맵은 맵을 옮기지 않는다(흰 화면 없음): 클리어 배너를 잠깐 보여 준 뒤
	// 플레이어가 그 자리에서 하늘로 떠오르고 카메라가 따라 오른다(천국이 드러남). 맵이 화면에서 벗어나면 남은 게임을 배속으로 끝내고,
	// 플레이어가 구름 아래에 닿으면 걷던 군중을 치우고 구출 인원으로 천국 연출을 시작한다. 그동안 출구에 닿는 사람들도 하늘로 솟는다
	UCLASS()
	class UHeavenTransitionSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		// 천국 맵(AHeavenDirector)이 읽는 구출 인원 세션 키
		static constexpr const char* RescuedSessionKey{"Week15.HeavenRescued"};

		UHeavenTransitionSubsystem();
		~UHeavenTransitionSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 이 맵이 클리어 뒤 천국으로 넘어가는 맵인지 여부(군중 설정을 켰고 다음 맵이 정해져 있음, 또는 맵 위에 천국을 띄움)
		static bool IsHeavenStage(const Engine::UWorld* World);

		// 천국 전환이 시작됐는지 여부. 시작되면 클리어 연출의 계속 진행 입력을 막는다
		bool IsActive() const;

		// 월드 시간 배율을 이 서브시스템이 정하는 중이면 true와 배율을 돌려준다(UFastForwardSubsystem이 묻는다)
		bool GetTimeScaleOverride(float& OutScale) const;

	private:
		enum class EPhase : Uint8 {
			Idle,
			// 클리어 뒤 맵을 보여 주는 중
			Showing,
			// 카메라가 맵(지옥)을 내려다보다가 하늘로 고개를 드는 중
			Looking,
			// 맵 위 천국: 플레이어가 하늘로 떠오르고 카메라가 따라 오르는 중
			Ascending,
			// 흰 화면으로 덮는 중
			Fading,
			// 흰 화면 뒤에서(맵 위 천국이면 하늘을 보며) 남은 게임을 배속으로 끝내는 중
			Finishing,
			// 맵 위 천국 연출로 넘겼다(맵 이동 없음)
			Heaven,
			// 천국으로 전환을 요청했다
			Leaving
		};

		// 흰 덮개 위젯을 HUD에 띄운다. HUD가 없으면 덮개 없이 진행한다
		void ShowFade();
		void SetFadeAmount(float Amount);
		// 지금 화면 그대로의 자리에 연출 카메라를 세운다. 실패하면 false(고개 들기 없이 바로 흰 화면)
		bool StartLookCamera();
		// 고개 들기 카메라를 단계 시간에 맞춰 옮긴다. Time = 고개 들기를 시작한 뒤 흐른 실제 시간(초)
		void UpdateLookCamera(float Time);
		// 남은 게임을 배속으로 끝내기 시작한다(군중을 한 프레임에 여러 조각으로 나눠 돌린다)
		void StartFastFinish();
		// 남은 게임이 끝났는지 여부
		bool IsFinished() const;
		// 배속 끝내기를 멈추고 구출 인원을 센다. 실제 시간 상한에 걸렸으면 살아 있는 사람도 구출로 친다
		Uint32 FinishCrowd(bool TimedOut);
		// 구출 인원을 남기고 천국으로 넘어간다
		void Leave(bool TimedOut);
		// 맵 위 천국: 걷던 군중을 치우고 구출 인원으로 천국 연출을 시작한다
		void EnterStageHeaven(bool TimedOut);

	private:
		EPhase mPhase{EPhase::Idle};
		// 지금 단계에 들어온 뒤 흐른 실제 시간(초)
		float mPhaseSeconds{};
		float mDelaySeconds{4.0f};
		float mFadeSeconds{1.0f};
		float mFinishScale{30.0f};
		float mFinishMaxSeconds{8.0f};
		Uint32 mFinishMaxSubsteps{30};
		// 고개 들기 설정(시작할 때 군중 설정에서 읽음)
		bool mLookEnabled{true};
		float mLookDownSeconds{2.5f};
		float mLookDownPitch{-50.0f};
		float mLookUpSeconds{3.5f};
		float mLookUpPitch{70.0f};
		float mLookPullBack{15.0f};
		float mLookRise{30.0f};
		// 고개 들기 카메라와 시작 자세
		CoreUObject::TObjectRef<Engine::ACameraActor> mLookCamera{};
		FVector mLookStart{};
		float mLookStartPitch{};
		float mLookYaw{};
		float mLookTime{};
		// 맵 위 천국과, 배속 끝내기를 시작했는지 여부
		CoreUObject::TObjectRef<Engine::AHeavenDirector> mStageHeaven{};
		bool mFastFinish{};
		// HUD가 소유하는 흰 덮개
		CoreUObject::TObjectRef<Engine::UHeavenFadeWidget> mFade{};
	};

}
