#pragma once

#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AGameHUD.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/Week15/FStageOrbitCamera.h"
#include "Engine/UI/ESlateVisibility.h"

#include "AGameplayHUD.generated.h"

namespace Engine {
	class AActor;
	class AEscapeCommandPickup;
	class AEscapeSwitch;
	class UCommandSelectorWidget;
	class UCrowdCounterWidget;
	class UFallDirectionWidget;
	class UVipStatusWidget;
	class UControlsBarWidget;
	class UFastForwardIndicatorWidget;
	class UPauseMenuWidget;
	class UPickupHelpOverlayWidget;
	class UPlayerLivesWidget;
	class UStageClearSubsystem;
	class ULavaGaugeWidget;
	class UUserWidget;
	class ALava;
	class AEscapeConveyor;
	class UAudioSubsystem;
	class UCrowdSubsystem;
	class AEscapeGoalVolume;
	enum class EControlsPromptSet : Uint8;
	enum class EEscapeCommand : Uint8;

	// Week15 게임 플레이 중 화면 아래 조작법 띠 등 인게임 위젯을 띄우는 HUD
	// Esc(또는 Shift+Esc)로 일시정지 메뉴를 띄운다. 일시정지 중에도 Tick이 돌아 위젯이 입력을 받는다
	UCLASS()
	class AGameplayHUD : public Engine::AGameHUD {
		GENERATED_BODY()

	public:
		AGameplayHUD();
		~AGameplayHUD() override;

	public:
		void BeginPlay() override;
		void EndPlay() override;
		void Tick(float DeltaTime) override;

		// 조작법 띠에 필요한 항목(ControlsKey 비트)만 띄운다. H를 누를 때까지 남으며, 이어서 부르면 항목이 더해진다
		// 이 레벨에서 숨기는 항목은 빠지며, 더해지는 항목이 없으면 아무것도 바꾸지 않는다
		void ShowControlsHint(Uint32 KeyMask);

		// 게임을 멈추고 명령 배치 안내 창을 띄운다. 일시정지 메뉴·다른 도움말·화면 전환·스테이지 클리어 중이면 false
		bool OpenCommandPlacementHelp();

		// 게임을 멈추고 받은 제목·설명·GIF(콘텐츠 루트 기준, 비우면 없음)로 도움말 창을 띄운다. 열 수 없는 때는 OpenCommandPlacementHelp와 같다
		bool OpenCustomHelp(const Core::FString& Title, const Core::FString& Body, const Core::FString& DemoPath);
		// OpenCustomHelp에 쓸 GIF를 미리 읽기 시작한다. 도움말 창이 아직 없으면 false
		bool PreloadCustomHelpDemo(const Core::FString& DemoPath);

		// 루트 아이템을 주웠음을 알린다. 열 수 있을 때(다른 창·화면 전환이 없을 때) 그 명령의 도움말 창을 띄운다
		void NotifyPickupCollected(Engine::EEscapeCommand Command);

		// 명령 배치 안내의 데모 GIF를 미리 읽는다. 끝날 때까지 매 프레임 부르며, 아직 읽는 중이면 true
		bool PreloadCommandPlacementHelp();

		// 컷씬 중에는 지금 있는 위젯을 일시정지 메뉴만 남기고 숨기며 HUD 갱신을 멈춘다. 끄면 숨기기 전 상태로 되돌린다
		// 켠 뒤에 추가한 위젯은 숨기지 않는다
		void SetCutsceneMode(bool Active);
		bool IsCutsceneMode() const;

	private:
		// 스테이지 시작 연출: 월드를 멈추고 스테이지 전체를 공전하며 비추다 좌클릭을 받으면 플레이어 카메라로 돌아가 게임을 시작한다
		// 컷씬 디렉터가 있는 맵과 메인 메뉴는 건너뛴다. 연출 중이면 true
		bool UpdateIntroTour(float DeltaTime);
		// 연출을 시작할 수 있으면 공전 카메라로 바꾸고 월드를 멈춘다. 건너뛰어야 하면 false
		bool BeginIntroTour(Engine::UWorld& World);
		// 시작 연출이 진행 중인지 여부(공전 중이거나 돌아오는 중)
		bool IsIntroTourActive() const;
		// 카메라와 입력, 월드 정지를 원래대로 돌리고 게임을 시작한다
		void FinishIntroTour(Engine::UWorld& World);
		// 도움말 액터에서 이 레벨에서 숨길 항목을 모으고, 시작부터 조작법을 켜는 액터가 있으면 켜며, 아니면 띠를 내린 채 시작한다
		void InitializeControlsHelp();
		// 루트 아이템의 줍기 범위에 들어오면 켜져 있던 도움말을 끄고 줍기 안내를 올리며, 벗어나거나 주우면 내린다
		void UpdatePickupPrompt();
		// 플레이어 캐릭터가 줍기 범위 안에 있는 루트 아이템. 없으면 nullptr
		Engine::AEscapeCommandPickup* GetPickupInRange() const;
		// NotifyPickupCollected로 받은 명령의 도움말 창을 띄운다. 지금 못 열면 다음 Tick에 다시 시도한다
		void HandlePickupCollected();
		bool IsPickupHelpOpen() const;
		// 루트 아이템 도움말 창이 닫히면 예약해 둔 조작법 항목을 띄운다. 이 레벨에서 숨기던 항목이면 숨김을 푼다
		void ShowKeysAfterPickupHelp();
		// 점프 도움말이 닫힌 뒤 명령 전환 도움말 창을 띄운다
		void OpenCommandSwitchHelp();
		// 그렇게 띄운 항목은 플레이어가 Q나 E를 누르고 잠시 뒤에 내린다
		void UpdateCommandSwitchHint(float DeltaTime);
		// 이번 실행에서 처음으로 플레이어가 안 눌린 구출 발판(AEscapeSwitch) 가까이 가면 게임을 멈추고 구출 발판 안내(GIF)를 띄운다
		void UpdateRescueSwitchHelp();
		// H가 눌리면 띠가 켜져 있을 때는 끄고, 꺼져 있을 때는 이 레벨의 조작법을 모두 켠다
		void HandleHelpInput();
		// 바뀐 조작법 상태를 띠에 반영한다. 화면 전환, 클리어, 레벨 선택 중에는 미룬다
		void UpdateControlsHelp();
		// H 안내를 보일 수 있는 상황인지 띠에 알린다
		void UpdateHelpHint();
		// 이 레벨의 조작법 띠에 나올 수 있는 항목(ControlsKey 비트)
		Uint32 GetAvailableHelpKeys() const;
		bool IsScreenTransitioning() const;
		// 메뉴가 닫혀 있을 때 Esc가 눌리면 일시정지 메뉴를 띄운다. 열린 메뉴의 Esc는 메뉴가 처리한다
		void HandlePauseInput();
		// 스테이지 클리어 중과 레벨 선택 창이 떠 있는 동안에는 명령 목록을 올린다
		void UpdateCommandList();
		// 스테이지 클리어 중과 레벨 선택 창이 떠 있는 동안에는 구출/추락 카운터와 추락 방향 표시를 숨긴다
		void UpdateCrowdCounter();
		// 스테이지 클리어 중에는 조작법 띠를 내리고, 계속 진행 입력을 받게 되면 다음 안내로 바꿔 올린다
		void UpdateStageClearPrompt();
		// 일시정지 메뉴의 레벨 선택 창이 떠 있는 동안에는 조작법 띠를 내린다(창이 자기 띠를 올린다)
		void UpdateLevelSelectPrompt();
		// 다른 내용이 올라와 있으면 먼저 내리고, 다 내려가면 바꿔서 올린다. 올리기 시작했으면 true
		// KeyMask는 조작법 묶음에서 보일 항목이며 다른 묶음에는 영향이 없다
		bool ShowControlsBar(Engine::EControlsPromptSet Set, Uint32 KeyMask);
		const Engine::UStageClearSubsystem* GetStageClear() const;
		// 클리어나 실패 연출이 시작돼 스테이지가 끝났는지. 끝나면 군중 발소리와 환경음을 줄여 끈다
		bool IsStageOver() const;
		// 레벨에 ALava와 골이 있으면 용암 바를 띄운다. 둘 중 하나가 없거나 스테이지 클리어 중이면 숨긴다
		void UpdateLavaGauge();
		// 배속(UFastForwardSubsystem) 중이면 빨리감기 아이콘을 띄운다
		void UpdateFastForwardIndicator();
		// 출구 도착 폭죽은 스테이지에서 처음 도착할 때 한 번만 낸다
		// 추락·용암은 끊기지 않는 치익 반복음으로, 빠지는 사람이 생기면 커졌다가 없으면 천천히 잦아든다. 스테이지 클리어 중에는 내지 않는다
		void UpdateCrowdSounds(float DeltaTime);
		// 플레이어 둘레에서 걷는 사람이 가깝고 많을수록 군중 발소리 반복음을 크게 튼다. 일시정지 중에는 줄여 끈다
		void UpdateCrowdWalkSound(float DeltaTime);
		// 클리어 연출 중에도 낸다(실패 연출 중에는 내지 않는다)
		// 사람이 탈출할 때마다 종소리를 낸다. 이번 스테이지 인원 중 탈출한 비율이 높을수록 음높이가 5음 음계를 따라 올라간다
		// 한꺼번에 많이 들어와도 EscapePingInterval 마다 한 번만 낸다. Muted면 소리 없이 인원만 따라간다
		void UpdateEscapePing(const Engine::UCrowdSubsystem& Crowd, bool Muted, float DeltaTime);
		// 환경음과 배경 음악. 용암은 플레이어가 표면에 가까울수록, 컨베이어는 움직이는 판에 가까울수록 크게 튼다
		// 스테이지 음악은 컷씬 중에는 줄여 끄고, 스테이지를 넘어가도 끊지 않는다(UAudioSubsystem::PlayMusic)
		void UpdateAmbientSounds(float DeltaTime);

	private:
		// 컷씬 동안 숨긴 위젯과 숨기기 전의 표시 상태
		struct FHiddenWidget {
			CoreUObject::TObjectRef<Engine::UUserWidget> mWidget{};
			Engine::ESlateVisibility mVisibility{};
		};

		enum class EIntroPhase : Uint8 {
			// 첫 Tick에 시작 여부를 정한다
			Pending,
			// 공전하며 좌클릭을 기다린다
			Orbiting,
			// 플레이어 카메라로 블렌드해 돌아가는 중
			Returning,
			Done
		};

		EIntroPhase mIntroPhase{EIntroPhase::Pending};
		Engine::FStageOrbitCamera mIntroOrbit{};
		// 연출 전의 뷰 타깃(레벨이 소유)과 입력 모드
		CoreUObject::TObjectRef<Engine::AActor> mIntroReturnTarget{};
		Engine::EPlayerInputMode mIntroInputMode{};

		bool mCutsceneMode{};
		Core::TArray<FHiddenWidget> mCutsceneHidden{};
		// 처음 Tick에 군중의 현재 누적 값을 받아 두었는지. 받기 전에는 소리를 내지 않는다
		bool mCrowdSoundsSynced{};
		// 이 스테이지에서 처음 출구에 도착한 폭죽 소리를 냈는지(이미 도착한 사람이 있었으면 내지 않은 채로 true)
		bool mFirstRescueHandled{};
		// 이 스테이지에서 클리어 불꽃놀이를 냈는지
		bool mStageClearSoundPlayed{};
		// 탈출 종소리: 마지막으로 본 탈출 인원과, 다음 종소리를 낼 수 있을 때까지 남은 시간(초)
		Uint32 mLastArrivedCount{};
		float mEscapePingCooldown{};
		// 추락·용암 치익 반복음: 마지막으로 본 추락+용암 번호, 반복음 번호(0이면 아직 틀지 않음),
		// 남은 크기(사람이 빠지면 1이 되고 시간이 지나며 0으로 줄어듦), 지금 볼륨
		Uint32 mLastSizzleSerial{};
		Uint32 mSizzleLoop{};
		float mSizzleLevel{};
		float mSizzleVolume{};
		// 군중 발소리 반복음 번호(UAudioSubsystem). 0이면 아직 틀지 않음
		Uint32 mCrowdWalkLoop{};
		// 지금 반복음 볼륨. 목표 볼륨을 향해 부드럽게 따라간다
		float mCrowdWalkVolume{};
		// 환경음을 낼 용암과 컨베이어(레벨이 소유). 레벨의 액터가 모두 준비된 첫 Tick에 한 번 찾는다
		bool mAmbientSearched{};
		CoreUObject::TObjectRef<Engine::ALava> mAmbientLava{};
		Core::TArray<CoreUObject::TObjectRef<Engine::AEscapeConveyor>> mAmbientConveyors{};
		// 용암·컨베이어 반복음 번호(0이면 아직 틀지 않음)와 지금 볼륨
		Uint32 mLavaLoop{};
		float mLavaVolume{};
		Uint32 mConveyorLoop{};
		float mConveyorVolume{};
		// 반복음을 들고 있는 오디오 서브시스템. 장면이 바뀔 때는 월드가 게임 인스턴스와 먼저 끊긴 뒤 EndPlay가 불려
		// GetWorld()로는 찾을 수 없으므로 BeginPlay에서 받아 두었다가 EndPlay에서 반복음을 멈추는 데 쓴다
		CoreUObject::TObjectRef<Engine::UAudioSubsystem> mLoopAudio{};
		// 지금 스테이지 음악 볼륨. 음수면 아직 정하지 않음(첫 Tick에 목표 볼륨으로 바로 맞춰, 이어지던 음악이 줄었다 커지지 않게 함)
		float mMusicVolume{-1.0f};
		// 조작법 띠(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UControlsBarWidget> mControlsBar{};
		// 화면 위 명령 목록(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UCommandSelectorWidget> mCommandList{};
		// 화면 왼쪽 위 구출/추락 카운터(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UCrowdCounterWidget> mCrowdCounter{};
		// 구출/추락 카운터 오른쪽 남은 목숨 아이콘(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPlayerLivesWidget> mPlayerLives{};
		// 화면 밖 추락 방향 표시(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UFallDirectionWidget> mFallDirection{};
		// 화면 아래 가운데 이번 스테이지 VIP 목록
		CoreUObject::TObjectRef<Engine::UVipStatusWidget> mVipStatus{};
		// 켜 둘 조작법 항목(ControlsKey 비트). 0이면 도움말이 꺼진 상태
		Uint32 mHelpKeys{};
		// 이 레벨의 조작법 띠에서 숨기는 항목(ControlsKey 비트)
		Uint32 mHiddenHelpKeys{};
		// 줍기 안내를 띄우는 중. 이동안에는 조작법 대신 줍기 안내가 띠에 보이고 H는 듣지 않는다
		bool mPickupPrompt{};
		// 지난 Tick에 줍기 범위 안에 있던 루트 아이템(레벨이 소유)
		CoreUObject::TObjectRef<Engine::AEscapeCommandPickup> mTrackedPickup{};
		// 그 아이템이 주는 명령. 아이템이 사라진 뒤에도 알 수 있게 따로 둔다
		Engine::EEscapeCommand mTrackedCommand{};
		// 주웠지만 도움말 창을 아직 못 띄운 명령. None이면 없음
		Engine::EEscapeCommand mPendingPickupHelp{Engine::EEscapeCommand::None};
		// 루트 아이템 도움말 창이 닫힌 뒤에 띄울 조작법 항목(ControlsKey 비트)
		Uint32 mKeysAfterPickupHelp{};
		// 점프 도움말이 닫히면 명령 전환(QE) 도움말을 이어서 띄운다
		bool mCommandSwitchHelpPending{};
		// Q나 E를 누른 뒤 내릴 조작법 항목(ControlsKey 비트). 0이면 내릴 것이 없다
		Uint32 mAutoHideKeys{};
		// Q나 E를 눌러 내리기까지 시간을 재는 중인지와 남은 시간(초)
		bool mAutoHideCounting{};
		float mAutoHideRemaining{};
		// 루트 아이템을 주웠을 때 띄우는 도움말 창(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPickupHelpOverlayWidget> mPickupHelp{};
		// 첫 Tick에 찾은 구출 발판(레벨이 소유). 안내를 띄웠거나 발판이 없으면 mRescueSwitchHelpDone
		Core::TArray<CoreUObject::TObjectRef<Engine::AEscapeSwitch>> mRescueSwitches{};
		bool mRescueSwitchesSearched{};
		bool mRescueSwitchHelpDone{};
		// mHelpKeys나 mPickupPrompt를 아직 띠에 반영하지 못했는지
		bool mHelpDirty{};
		// 첫 Tick에서 도움말 시작 상태를 정했는지
		bool mHelpInitialized{};
		// 클리어 안내로 띠를 다루는 중. 클리어가 취소되면 도움말 상태로 되돌린다
		bool mStageClearPrompt{};
		// 레벨 선택 창 때문에 띠를 내렸는지. 창이 닫히면 도움말 상태로 되돌린다
		bool mHiddenForLevelSelect{};
		// 일시정지 메뉴(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPauseMenuWidget> mPauseMenu{};
		// 화면 오른쪽 용암 바(HUD가 소유)
		CoreUObject::TObjectRef<Engine::ULavaGaugeWidget> mLavaGauge{};
		// 첫 Tick에 찾은 용암과 골(레벨이 소유)
		CoreUObject::TObjectRef<Engine::ALava> mLava{};
		CoreUObject::TObjectRef<Engine::AEscapeGoalVolume> mGoal{};
		bool mLavaGaugeSearched{};
		// 조작법 띠 위 빨리감기 아이콘(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UFastForwardIndicatorWidget> mFastForwardIndicator{};
	};
}
