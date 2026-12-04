#pragma once

#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AGameHUD.h"

#include "AGameplayHUD.generated.h"

namespace Engine {
	class UCommandSelectorWidget;
	class UControlsBarWidget;
	class UPauseMenuWidget;
	class UStageClearSubsystem;
	enum class EControlsPromptSet : Uint8;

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
		void Tick(float DeltaTime) override;

		// 조작법 띠에 필요한 항목(ControlsKey 비트)만 띄운다. H를 누를 때까지 남으며, 이어서 부르면 항목이 더해진다
		// 이 레벨에서 숨기는 항목은 빠지며, 더해지는 항목이 없으면 아무것도 바꾸지 않는다
		void ShowControlsHint(Uint32 KeyMask);

	private:
		// 도움말 액터에서 이 레벨에서 숨길 항목을 모으고, 시작부터 조작법을 켜는 액터가 있으면 켜며, 아니면 띠를 내린 채 시작한다
		void InitializeControlsHelp();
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
		// 테스트용: F7이 눌리면 위의 명령 목록을 숨기거나 다시 보인다
		void HandleCommandListTestInput();
		// 스테이지 클리어 중, 레벨 선택 창이 떠 있는 동안, F7로 숨긴 동안에는 명령 목록을 올린다
		void UpdateCommandList();
		// 스테이지 클리어 중에는 조작법 띠를 내리고, 계속 진행 입력을 받게 되면 다음 안내로 바꿔 올린다
		void UpdateStageClearPrompt();
		// 일시정지 메뉴의 레벨 선택 창이 떠 있는 동안에는 조작법 띠를 내린다(창이 자기 띠를 올린다)
		void UpdateLevelSelectPrompt();
		// 다른 내용이 올라와 있으면 먼저 내리고, 다 내려가면 바꿔서 올린다. 올리기 시작했으면 true
		// KeyMask는 조작법 묶음에서 보일 항목이며 다른 묶음에는 영향이 없다
		bool ShowControlsBar(Engine::EControlsPromptSet Set, Uint32 KeyMask);
		const Engine::UStageClearSubsystem* GetStageClear() const;

	private:
		// 조작법 띠(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UControlsBarWidget> mControlsBar{};
		// 화면 위 명령 목록(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UCommandSelectorWidget> mCommandList{};
		// F7로 명령 목록을 숨겼는지
		bool mCommandListToggledOff{};
		// 켜 둘 조작법 항목(ControlsKey 비트). 0이면 도움말이 꺼진 상태
		Uint32 mHelpKeys{};
		// 이 레벨의 조작법 띠에서 숨기는 항목(ControlsKey 비트)
		Uint32 mHiddenHelpKeys{};
		// mHelpKeys를 아직 띠에 반영하지 못했는지
		bool mHelpDirty{};
		// 첫 Tick에서 도움말 시작 상태를 정했는지
		bool mHelpInitialized{};
		// 클리어 안내로 띠를 다루는 중. 클리어가 취소되면 도움말 상태로 되돌린다
		bool mStageClearPrompt{};
		// 레벨 선택 창 때문에 띠를 내렸는지. 창이 닫히면 도움말 상태로 되돌린다
		bool mHiddenForLevelSelect{};
		// 일시정지 메뉴(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPauseMenuWidget> mPauseMenu{};
	};
}
