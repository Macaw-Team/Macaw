#include "Engine/AHUD.h"
#include "Core/FilePath.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/APlayerController.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/FWidgetDrawList.h"
#include "Engine/UI/UUISettingsSubsystem.h"
#include "Engine/UI/UUserWidget.h"
#include "Engine/UI/UWidgetAsset.h"
#include "Engine/UI/WidgetAssets.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <utility>

namespace Engine {

	AHUD::AHUD() = default;

	AHUD::~AHUD() {
		ClearWidgets();
	}

	void AHUD::BeginPlay() {
		Engine::AActor::BeginPlay();
	}

	void AHUD::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		for (const auto& Widget : mWidgets) {
			if (Widget != nullptr && Widget->IsRendered()) {
				Widget->NativeTick(DeltaTime);
			}
		}
	}

	void AHUD::EndPlay() {
		ClearWidgets();
		mPlayerOwner = {};
		Engine::AActor::EndPlay();
	}

	Engine::APlayerController* AHUD::GetOwningPlayerController() const {
		Engine::APlayerController* Controller{CoreUObject::Cast<Engine::APlayerController>(mPlayerOwner.Get())};

		return Controller != nullptr && !Controller->IsPendingDestroy() ? Controller : nullptr;
	}

	void AHUD::SetOwningPlayerController(Engine::APlayerController* Controller) {
		mPlayerOwner = Controller;
	}

	bool AHUD::IsHUDVisible() const {
		return mShowHUD;
	}

	bool AHUD::SetHUDVisible(bool Visible) {
		mShowHUD = Visible;

		return true;
	}

	bool AHUD::AddWidget(std::unique_ptr<Engine::UUserWidget> Widget, Int32 ZOrder) {
		if (Widget == nullptr) {
			return false;
		}

		Engine::UUserWidget* RawWidget{Widget.get()};
		RawWidget->SetOuter(this);
		RawWidget->SetZOrder(ZOrder);
		RawWidget->SetOwningHUD(this);
		RawWidget->NativeConstruct();
		mWidgets.push_back(std::move(Widget));

		std::stable_sort(mWidgets.begin(), mWidgets.end(), [](const std::unique_ptr<Engine::UUserWidget>& Left, const std::unique_ptr<Engine::UUserWidget>& Right) {
			const Int32 LeftZ{Left != nullptr ? Left->GetZOrder() : 0};
			const Int32 RightZ{Right != nullptr ? Right->GetZOrder() : 0};

			return LeftZ < RightZ;
		});

		return true;
	}

	Engine::UUserWidget* AHUD::AddWidgetFromAsset(const Core::FString& AssetPath, Int32 ZOrder) {
		Engine::UWorld* World{GetWorld()};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr || AssetPath.empty()) {
			return nullptr;
		}

		Core::FString Error{};
		const Engine::UWidgetAsset* Asset{Engine::LoadWidgetAsset(*Assets, Core::FilePath::FromUtf8(AssetPath), Error)};

		if (Asset == nullptr) {
			return nullptr;
		}

		std::unique_ptr<Engine::UUserWidget> Instance{Asset->CreateUserWidget(Assets)};

		if (Instance == nullptr) {
			return nullptr;
		}

		Engine::UUserWidget* RawInstance{Instance.get()};

		return AddWidget(std::move(Instance), ZOrder) ? RawInstance : nullptr;
	}

	bool AHUD::RemoveWidget(Engine::UUserWidget* Widget) {
		if (Widget == nullptr) {
			return false;
		}

		for (Core::TArray<std::unique_ptr<Engine::UUserWidget>>::iterator It{mWidgets.begin()}; It != mWidgets.end(); ++It) {
			if (It->get() == Widget) {
				(*It)->NativeDestruct();
				(*It)->SetOwningHUD(nullptr);
				mWidgets.erase(It);

				return true;
			}
		}

		return false;
	}

	void AHUD::ClearWidgets() {
		for (const auto& Widget : mWidgets) {
			if (Widget != nullptr) {
				Widget->NativeDestruct();
				Widget->SetOwningHUD(nullptr);
			}
		}

		mWidgets.clear();
	}

	const Core::TArray<std::unique_ptr<Engine::UUserWidget>>& AHUD::GetWidgets() const {
		return mWidgets;
	}

	float AHUD::GetUIScale(const FVector2& ViewportSize) const {
		if (ViewportSize.y <= 0.0f) {
			return 1.0f;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UUISettingsSubsystem* Settings{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UUISettingsSubsystem>() : nullptr};
		const float UserScale{Settings != nullptr ? Settings->GetUserUIScale() : 1.0f};

		return ViewportSize.y / ReferenceViewportHeight * UserScale;
	}

	void AHUD::CollectHUDDrawCommands(Engine::FWidgetDrawList& OutDrawList, const FVector2& ViewportSize) const {
		if (!mShowHUD || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return;
		}

		// 위젯은 논리 뷰포트에 배치하고, 모은 명령만 실제 픽셀로 키운다
		const float Scale{GetUIScale(ViewportSize)};
		const Engine::FWidgetRect FullViewport{0.0f, 0.0f, ViewportSize.x / Scale, ViewportSize.y / Scale};
		const Index_t FirstCommand{OutDrawList.GetCommandCount()};

		for (const auto& Widget : mWidgets) {
			if (Widget != nullptr && Widget->IsRendered()) {
				Widget->CollectDrawCommands(FullViewport, 1.0f, 0, OutDrawList);
			}
		}

		OutDrawList.ScaleCommands(FirstCommand, Scale);
	}

	bool AHUD::HandlePointerMove(const FVector2& PointerPosition, const FVector2& ViewportSize) {
		if (!mShowHUD || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return false;
		}

		// 그릴 때와 같은 논리 좌표계로 포인터를 옮긴다
		const float Scale{GetUIScale(ViewportSize)};
		const Engine::FWidgetRect FullViewport{0.0f, 0.0f, ViewportSize.x / Scale, ViewportSize.y / Scale};
		const FVector2 LogicalPointer{PointerPosition.x / Scale, PointerPosition.y / Scale};
		bool Handled{};

		for (Index_t Index{mWidgets.size()}; Index > 0; --Index) {
			Engine::UUserWidget* Widget{mWidgets[Index - 1].get()};

			if (Widget != nullptr && Widget->IsRendered() && Widget->HandlePointerMove(FullViewport, LogicalPointer)) {
				Handled = true;
			}
		}

		return Handled;
	}

	bool AHUD::HandlePointerDown(const FVector2& PointerPosition, const FVector2& ViewportSize) {
		if (!mShowHUD || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return false;
		}

		// 그릴 때와 같은 논리 좌표계로 포인터를 옮긴다
		const float Scale{GetUIScale(ViewportSize)};
		const Engine::FWidgetRect FullViewport{0.0f, 0.0f, ViewportSize.x / Scale, ViewportSize.y / Scale};
		const FVector2 LogicalPointer{PointerPosition.x / Scale, PointerPosition.y / Scale};

		for (Index_t Index{mWidgets.size()}; Index > 0; --Index) {
			Engine::UUserWidget* Widget{mWidgets[Index - 1].get()};

			if (Widget != nullptr && Widget->IsHitTestable() && Widget->HandlePointerDown(FullViewport, LogicalPointer)) {
				return true;
			}
		}

		return false;
	}

	bool AHUD::HandlePointerUp(const FVector2& PointerPosition, const FVector2& ViewportSize) {
		if (!mShowHUD || ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f) {
			return false;
		}

		// 그릴 때와 같은 논리 좌표계로 포인터를 옮긴다
		const float Scale{GetUIScale(ViewportSize)};
		const Engine::FWidgetRect FullViewport{0.0f, 0.0f, ViewportSize.x / Scale, ViewportSize.y / Scale};
		const FVector2 LogicalPointer{PointerPosition.x / Scale, PointerPosition.y / Scale};
		bool Handled{};

		for (Index_t Index{mWidgets.size()}; Index > 0; --Index) {
			Engine::UUserWidget* Widget{mWidgets[Index - 1].get()};

			if (Widget != nullptr && Widget->IsRendered() && Widget->HandlePointerUp(FullViewport, LogicalPointer)) {
				Handled = true;
			}
		}

		return Handled;
	}

}
