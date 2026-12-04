#pragma once

#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AGameHUD.h"

#include "AGameplayHUD.generated.h"

namespace Engine {
	class UPauseMenuWidget;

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

	private:
		// 일시정지 메뉴(HUD가 소유)
		CoreUObject::TObjectRef<Engine::UPauseMenuWidget> mPauseMenu{};
	};
}
