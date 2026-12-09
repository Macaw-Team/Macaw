#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include "UStageClearSubsystem.generated.h"

namespace Engine {

	class ACameraActor;
	struct FCrowdSettings;
	class AStageClearCameraArea;
	class ULevelSelectOverlayWidget;
	class UStageClearBannerWidget;
	class UWorld;

	// 스테이지 클리어 연출을 진행하는 월드 서브시스템
	// 플레이어가 골(AEscapeGoalVolume)에 들어가면 시작한다. 제한 시간이 남아 있으면 용암이 다 차오를 때까지
	// 월드를 빠르게 돌리고(UFastForwardSubsystem), 그동안은 계속 진행 입력을 받지 않는다
	// 맵에 AStageTimer가 있으면 골에 들어갈 때만 시작한다. 골에 못 들어간 채 제한 시간이 끝나면 실패(UStageFailSubsystem)이고 클리어 연출은 하지 않는다
	// 타이머가 없는 맵은 군중(UCrowdSubsystem)이 한 명이라도 골에 도착하면 시작한다
	// 종료 조건(12/7): 스테이지가 끝날 때(용암이 다 차오름, 또는 맵에 걷는 군중이 한 명도 안 남음) 구출이 0명이면 클리어가 아니라 실패(UStageFailSubsystem)다
	// 스위치를 밟을 수 있는(우리에 갇히지 않은) 군중이 한 명도 안 남으면 용암을 기다리지 않고 바로 끝낸다: 구출이 있으면 클리어, 없으면 실패
	// 스테이지마다 구출·추락 인원을 게임 인스턴스 세션 값에 남긴다. 다음 스테이지는 앞 스테이지 구출 인원만큼 첫 스포너에 사람을 더하고,
	// 추락 수(UCrowdCounterWidget)는 앞 스테이지들의 합(GetCarriedFell)을 이어서 센다
	// 남긴 값은 그 스테이지의 최근 클리어 기록이라 스테이지 선택 화면(GetStageRecord)도 보여 준다. 앞 스테이지를 다시 해 기록이 바뀌면 뒤 스테이지 기록은 지운다
	// 카메라가 맵 전체를 비추는 궤도로 블렌드한 뒤 맵 중심을 보며 공전하고(AStageClearCameraArea가 있는 맵은 그 영역 안에서 돈다),
	// 좌클릭·스페이스·엔터를 누르면 스테이지 선택 오버레이를 띄운다.
	// 스테이지 선택과 전환은 오버레이(ULevelSelectOverlayWidget)가 맡는다. 메인 메뉴에서는 클리어 연출을 하지 않는다.
	// 다음 스테이지는 WorldSettings의 DefaultTargetMap이며, 오버레이를 띄우지 못하면 곧바로 그곳으로 간다
	UCLASS()
	class UStageClearSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		UStageClearSubsystem();
		~UStageClearSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 제한 시간이 남은 채 클리어해 용암이 다 차오르기를 기다리는 중인지 여부
		bool IsAwaitingLava() const;

		// 용암을 기다리는 동안 마지막으로 진전이 있은 뒤(대기 시작 또는 마지막 탈출) 흐른 실제 시간(초). 기다리는 중이 아니면 0
		// UFastForwardSubsystem이 이 시간이 길어지면(끼인 사람, 같은 길을 계속 도는 사람) 배속을 올린다. 사람이 계속 탈출하는 동안은 올리지 않는다
		float GetAwaitingLavaSeconds() const;

		// 클리어 연출을 시작한다. 실제 시작은 다음 서브시스템 Tick에서 이뤄지므로 콜백에서 불러도 된다
		// 이미 연출 중이거나 실행 중인 게임 월드가 아니면 false
		bool StartStageClear();

		// 클리어 연출이 시작됐는지 여부
		bool IsStageClearActive() const;

		// 카메라 블렌드가 끝나 계속 진행 입력(좌클릭 등)을 기다리는 중인지 여부
		bool IsAwaitingContinue() const;

		// 띄운 배너가 있으면 사라지게 한다(스테이지 위 천국 연출이 시작할 때도 부른다)
		void DismissBanner();

		// 앞 스테이지들(목록에서 지금 판보다 앞)에서 추락·용암으로 잃은 인원의 합
		static Uint32 GetCarriedFell(const Engine::UWorld* World);

		// LevelIndex번째 스테이지의 최근 클리어 기록(구출, 추락). 기록이 없으면 false
		static bool GetStageRecord(const Engine::UWorld* World, Int32 LevelIndex, Uint32& OutRescued, Uint32& OutFell);

		// 구출 0명으로 실패시킨다. 클리어 연출 중이면 배너를 거두고 계속 진행 입력을 막는다(천국 연출도 부른다). 실패를 시작했으면 true
		bool FailNoRescue();

	private:
		enum class EPhase : Uint8 {
			Idle,
			// 요청을 받았고 다음 Tick에 카메라를 준비한다
			Requested,
			// 궤도 카메라로 블렌드하는 중
			Blending,
			// 공전하며 입력을 기다리는 중
			WaitingForInput,
			// 스테이지 선택 오버레이에서 고르는 중
			SelectingStage,
			// 다음 스테이지로 전환을 요청했다
			Leaving
		};

		// 골 진입 말고 클리어로 치는 조건: 타이머가 없는 맵에서 군중 도착. 타이머가 있는 맵은 없음(제한 시간 종료는 실패)
		bool IsClearConditionMet() const;
		// 골에 도착한 군중이 한 명이라도 있는지 여부
		bool HasCrowdArrived() const;
		// 스위치를 밟을 수 있는(갇히지 않은) 군중도, 생길 군중도, 풀려나는 중인 우리도 없는지. 군중이 한 번도 안 나온 맵(이벤트 스폰 전)은 false
		bool IsCrowdExhausted() const;
		// 첫 Tick에 한 번: 바로 앞 스테이지 구출 인원만큼 첫 스포너에 사람을 더한다
		void ApplyCarriedCrowd();
		// 클리어 연출 중 이번 판의 구출·추락 인원을 세션 값에 남긴다(바뀌었을 때만 쓴다). 실패한 판은 남기지 않는다
		// 남긴 값이 전과 달라지면 뒤 스테이지들의 기록을 지운다(앞 스테이지를 다시 해 결과가 바뀜)
		void UpdateRescuedRecord();
		// 플레이어 폰의 위치가 켜져 있는 골 볼륨 안에 있는지 여부
		bool IsPlayerInGoal() const;
		// 클리어한 이번 판의 VIP 결과를 스테이지 선택 메뉴가 볼 기록에 남긴다
		void CommitVipRecord() const;
		// 조작을 막고 궤도 카메라를 만들어 블렌드를 시작한다
		bool BeginOrbit();
		// 스태틱 메시 바운드를 합쳐 공전 중심과 반지름을 구한다
		bool ComputeMapBounds(FVector& OutCenter, float& OutRadius) const;
		// 현재 공전 각도로 궤도 카메라를 옮긴다
		void UpdateOrbitCamera();
		// 군중의 인간 구·로고가 켜져 있으면 그 가운데·크기와 군중 설정을 돌려준다. 없으면 false이고 원래대로 맵을 본다
		bool GetCrowdFocus(FVector& OutCenter, float& OutWidth, float& OutHeight, bool& OutLogo, const Engine::FCrowdSettings*& OutSettings) const;
		// 인간 구·로고를 보는 자리로 궤도 카메라를 옮긴다. 구·로고가 없으면 false
		bool UpdateCrowdCamera();
		// 휠 입력으로 클리어 카메라 거리 비율을 바꾼다. 모든 맵(구·로고, 카메라 영역, 맵 전체 공전)에 같이 쓴다
		void UpdateCrowdZoom(float DeltaTime);
		// 우클릭 드래그로 궤도 카메라를 수동으로 돌린다(방위·높이각). 조작 중에는 자동 공전을 멈추고, 입력이 끊기면 일정 시간 뒤 재개한다
		void UpdateManualOrbit(float DeltaTime);
		// 자유카메라로 넘어가는 이동 키(WASD/QE)를 이번 프레임에 새로 눌렀는지 여부
		bool WasFreeMoveKeyDown() const;
		// 지금 카메라 자리·방향에서 자유카메라를 시작한다
		void EnterFreeCamera();
		// 자유카메라: 우클릭 드래그로 시선, WASD 이동, Q/E 하강·상승, Shift 가속, 휠 앞뒤 이동, R로 공전 복귀
		void UpdateFreeCamera(float DeltaTime);
		// 이번 프레임에 계속 진행 입력이 들어왔는지 여부
		bool WasContinuePressed() const;
		// "STAGE COMPLETED" 배너를 HUD에 띄운다. HUD가 없으면 배너 없이 연출만 진행한다
		void ShowBanner();
		// 스테이지 선택 오버레이를 HUD에 띄운다. 실패하면 false
		bool OpenStageSelect();
		// 오버레이를 띄우지 못했을 때 TargetScenePath로 곧바로 전환을 요청한다
		void LeaveStage(const Core::FString& TargetScenePath);
		// 만든 궤도 카메라를 지우고 상태를 초기화한다
		void Reset();

	private:
		EPhase mPhase{EPhase::Idle};
		// 클리어 조건으로 클리어를 이미 요청했다. 조건은 되돌아가지 않으므로 연출 시작에 실패해도 다시 요청하지 않는다
		bool mClearConditionHandled{};
		// 골 진입으로 클리어를 이미 요청했다. 연출 시작에 실패해도 매 Tick 다시 요청하지 않는다
		bool mGoalHandled{};
		// 제한 시간이 끝나기를 기다리는 중. VIP 기록은 끝난 뒤에 남긴다
		bool mAwaitingLava{};
		// 군중이 다 사라진 것을 이미 처리했다
		bool mExhaustHandled{};
		// 용암을 기다리며 마지막 진전(대기 시작 또는 탈출) 뒤 흐른 실제 시간(초)
		float mAwaitingLavaSeconds{};
		// 지난 Tick의 탈출 인원. 늘어나면 mAwaitingLavaSeconds를 0으로 되돌린다
		Uint32 mAwaitingArrivedCount{};
		// 구출 0명으로 실패시켰다. 계속 진행 입력을 받지 않는다
		bool mNoRescueFailed{};
		// 아직 구출이 없어 "STAGE COMPLETED" 배너를 첫 구출 때까지 미뤘다
		bool mBannerPending{};
		// 이번 판에 세션 값으로 남긴 구출·추락 인원(아직 안 남겼으면 ~0)과, 첫 Tick 처리(메뉴 정리·인원 넘겨받기)를 했는지 여부
		Uint32 mRecordedRescued{~0u};
		Uint32 mRecordedFell{~0u};
		bool mRecordChecked{};
		CoreUObject::TObjectRef<Engine::ACameraActor> mOrbitCamera{};
		// HUD가 소유하는 스테이지 선택 오버레이
		CoreUObject::TObjectRef<Engine::ULevelSelectOverlayWidget> mStageSelect{};
		// HUD가 소유하는 클리어 배너
		CoreUObject::TObjectRef<Engine::UStageClearBannerWidget> mBanner{};
		// 맵에 지정한 공전 영역(레벨이 소유). 없으면 맵 전체 크기에 맞춰 돈다
		CoreUObject::TObjectRef<Engine::AStageClearCameraArea> mCameraArea{};
		FVector mOrbitCenter{};
		// 바운딩 구가 시야에 들어오는 카메라 거리(여유 배율 적용 전)
		float mFitDistance{};
		// 현재 공전 방위각(도)
		float mOrbitYawDegrees{};
		// 궤도 카메라 시야각(도). 인간 구·로고가 화면에 꽉 차는 거리를 구할 때 쓴다
		float mFieldOfViewDegrees{60.0f};
		// 클리어 카메라 거리 비율(원래 거리 = 1)과 휠로 정한 목표 비율. 모든 맵에서 쓴다
		float mCrowdZoom{1.0f};
		float mCrowdZoomTarget{1.0f};
		// 수동 조작으로 자동 공전 위에 더한 방위(도)·높이각(도). 자동 공전이 재개돼도 그대로 둔다
		float mManualYawDegrees{};
		float mManualElevationDegrees{};
		// 마지막 수동 조작 뒤 지난 시간(초). 시작할 때는 바로 공전하도록 충분히 크게 둔다
		float mManualIdleSeconds{1.0e9f};
		// 자유카메라 상태: 켜져 있으면 공전 대신 mFree*로 카메라를 둔다
		bool mFreeCamera{};
		FVector mFreeLocation{};
		float mFreeYawDegrees{};
		float mFreePitchDegrees{};
	};

}
