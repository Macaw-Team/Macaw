#include "Engine/Week15/AGameplayHUD.h"

#include "Core/Input.h"
#include "Engine/FWorldContext.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/UCommandSelectorWidget.h"
#include "Engine/Week15/UControlsBarWidget.h"
#include "Engine/Week15/UPauseMenuWidget.h"
#include "Engine/Week15/UStageClearSubsystem.h"

namespace Engine {
	namespace {
		// 일시정지 메뉴를 클리어 배너(900)와 스테이지 클리어의 레벨 선택 오버레이(1000)보다 위에 둔다
		constexpr Int32 PauseMenuZOrder{1100};

		// 화면 전환이 끝난 뒤 명령 목록이 내려오기까지의 시간(초)
		constexpr float CommandListIntroDelaySeconds{0.3f};
		// 명령 목록이 출발한 뒤 조작법 띠가 출발하기까지의 간격(초)
		constexpr float ControlsBarIntroGapSeconds{0.25f};
	}

	AGameplayHUD::AGameplayHUD() {
		// 일시정지 중에도 HUD와 위젯이 돌아야 일시정지 메뉴를 다룰 수 있다
		GetPrimaryActorTick().SetTickEvenWhenPaused(true);
	}

	AGameplayHUD::~AGameplayHUD() = default;

	void AGameplayHUD::BeginPlay() {
		Engine::AGameHUD::BeginPlay();

		if (Engine::UControlsBarWidget* ControlsBar{CreateAndAddWidget<Engine::UControlsBarWidget>()}) {
			ControlsBar->SetIntroDelay(CommandListIntroDelaySeconds + ControlsBarIntroGapSeconds);
			mControlsBar = CoreUObject::MakeObjectRef(ControlsBar);
		}

		if (Engine::UCommandSelectorWidget* CommandList{CreateAndAddWidget<Engine::UCommandSelectorWidget>()}) {
			CommandList->SetIntroDelay(CommandListIntroDelaySeconds);
			mCommandList = CoreUObject::MakeObjectRef(CommandList);
		}

		// 처음에는 숨겨 두고 Esc로 띄운다
		if (Engine::UPauseMenuWidget* PauseMenu{CreateAndAddWidget<Engine::UPauseMenuWidget>(PauseMenuZOrder)}) {
			mPauseMenu = CoreUObject::MakeObjectRef(PauseMenu);
		}
	}

	void AGameplayHUD::Tick(float DeltaTime) {
		Engine::AGameHUD::Tick(DeltaTime);

		HandleCommandListTestInput();
		UpdateStageClearPrompt();
		UpdateLevelSelectPrompt();
		UpdateCommandList();
		HandlePauseInput();
	}

	void AGameplayHUD::UpdateCommandList() {
		Engine::UCommandSelectorWidget* CommandList{mCommandList.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (CommandList == nullptr) {
			return;
		}

		const bool StageClearActive{StageClear != nullptr && StageClear->IsStageClearActive()};
		const bool LevelSelectOpen{PauseMenu != nullptr && PauseMenu->IsLevelSelectOpen()};

		CommandList->SetShouldShow(!mCommandListToggledOff && !StageClearActive && !LevelSelectOpen);
	}

	void AGameplayHUD::UpdateLevelSelectPrompt() {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};

		if (ControlsBar == nullptr) {
			return;
		}

		const bool LevelSelectOpen{PauseMenu != nullptr && PauseMenu->IsLevelSelectOpen()};

		if (LevelSelectOpen && !mHiddenForLevelSelect && ControlsBar->IsShowing()) {
			ControlsBar->SlideOut();
			mHiddenForLevelSelect = true;
		} else if (!LevelSelectOpen && mHiddenForLevelSelect) {
			ControlsBar->SlideIn();
			mHiddenForLevelSelect = false;
		}
	}

	void AGameplayHUD::UpdateStageClearPrompt() {
		const Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};
		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		if (ControlsBar == nullptr || StageClear == nullptr) {
			return;
		}

		if (StageClear->IsStageClearActive()) {
			mStageClearPrompt = true;

			if (StageClear->IsAwaitingContinue()) {
				ShowControlsBar(Engine::EControlsPromptSet::StageClear);
			} else {
				mControlsBar.Get()->SlideOut();
			}
		} else if (mStageClearPrompt) {
			// 클리어 연출을 시작하지 못한 경우
			ShowControlsBar(Engine::EControlsPromptSet::Controls);
			mStageClearPrompt = ControlsBar->GetPromptSet() != Engine::EControlsPromptSet::Controls;
		}
	}

	void AGameplayHUD::ShowControlsBar(Engine::EControlsPromptSet Set) {
		Engine::UControlsBarWidget* ControlsBar{mControlsBar.Get()};

		if (ControlsBar == nullptr) {
			return;
		}

		if (ControlsBar->GetPromptSet() != Set) {
			if (!ControlsBar->IsSlidDown()) {
				ControlsBar->SlideOut();

				return;
			}

			ControlsBar->SetPromptSet(Set);
		}

		ControlsBar->SlideIn();
	}

	const Engine::UStageClearSubsystem* AGameplayHUD::GetStageClear() const {
		const Engine::UWorld* World{GetWorld()};

		return World != nullptr ? World->GetSubsystem<Engine::UStageClearSubsystem>() : nullptr;
	}

	void AGameplayHUD::HandleCommandListTestInput() {
		const Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		const Engine::UStageClearSubsystem* StageClear{GetStageClear()};

		// 클리어 중에는 목록이 숨어 있으므로 토글하지 않는다
		if (StageClear != nullptr && StageClear->IsStageClearActive()) {
			return;
		}

		if ((PauseMenu != nullptr && PauseMenu->IsOpen()) || Input == nullptr || !Input->WasPressed(Core::EKey::F7, Core::EInputRoute::Game)) {
			return;
		}

		mCommandListToggledOff = !mCommandListToggledOff;
	}

	void AGameplayHUD::HandlePauseInput() {
		Engine::UPauseMenuWidget* PauseMenu{mPauseMenu.Get()};
		Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		// Shift를 함께 눌러도 Escape 눌림으로 잡힌다. 에디터 PIE는 Shift+Esc로 정지하지 않으므로 그걸로 시험한다
		if (PauseMenu == nullptr || PauseMenu->IsOpen() || Input == nullptr || !Input->WasPressed(Core::EKey::Escape, Core::EInputRoute::Game)) {
			return;
		}

		// 화면 전환 중에는 띄우지 않는다
		const Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		if (ScreenTransition != nullptr && ScreenTransition->IsTransitioning()) {
			return;
		}

		PauseMenu->Open();
	}
}
