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

	private:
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
		// 다른 묶음이 올라와 있으면 먼저 내리고, 다 내려가면 바꿔서 올린다
		void ShowControlsBar(Engine::EControlsPromptSet Set);
		const Engine::UStageClearSubsystem* GetStageClear() const;

	private:
		// 조작법 띠(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UControlsBarWidget> mControlsBar{};
		// 화면 위 명령 목록(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UCommandSelectorWidget> mCommandList{};
		// F7로 명령 목록을 숨겼는지
		bool mCommandListToggledOff{};
		// 클리어 안내로 띠를 다루는 중. 클리어가 취소되면 조작법으로 되돌린 뒤 푼다
		bool mStageClearPrompt{};
		// 레벨 선택 창 때문에 띠를 내렸는지. 창이 닫히면 다시 올린다
		bool mHiddenForLevelSelect{};
		// 일시정지 메뉴(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPauseMenuWidget> mPauseMenu{};
	};
}
