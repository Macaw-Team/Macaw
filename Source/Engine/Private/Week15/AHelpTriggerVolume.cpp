#include "Engine/Week15/AHelpTriggerVolume.h"

#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/APawn.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/UControlsBarWidget.h"

#include <utility>

namespace Engine {

	AHelpTriggerVolume::AHelpTriggerVolume() = default;

	AHelpTriggerVolume::~AHelpTriggerVolume() = default;

	bool AHelpTriggerVolume::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		std::unique_ptr<Engine::UBoxComponent> TriggerBox{CoreUObject::NewObject<Engine::UBoxComponent>()};
		TriggerBox->SetName("TriggerBox");
		TriggerBox->SetBoxExtent({2.0f, 2.0f, 2.0f});
		TriggerBox->SetGenerateOverlapEvents(true);
		TriggerBox->SetHiddenInGame(true);
		TriggerBox->SetDrawOnlyIfSelected(false);
		TriggerBox->SetShapeColor({1.0f, 0.85f, 0.2f, 1.0f});

		return AddComponent(std::move(TriggerBox));
	}

	void AHelpTriggerVolume::BeginPlay() {
		Engine::AActor::BeginPlay();
		mTriggered = false;

		if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
			mOverlapHandle = TriggerBox->GetOnComponentBeginOverlap().AddDynamic(this, &Engine::AHelpTriggerVolume::HandleBeginOverlap);
		}
	}

	void AHelpTriggerVolume::EndPlay() {
		if (mOverlapHandle != 0) {
			if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
				TriggerBox->GetOnComponentBeginOverlap().Remove(mOverlapHandle);
			}

			mOverlapHandle = {};
		}

		Engine::AActor::EndPlay();
	}

	bool AHelpTriggerVolume::IsShownOnLevelStart() const {
		return mShowAllOnLevelStart;
	}

	bool AHelpTriggerVolume::SetShownOnLevelStart(bool Shown) {
		mShowAllOnLevelStart = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsMoveShown() const {
		return mShowMove;
	}

	bool AHelpTriggerVolume::SetMoveShown(bool Shown) {
		mShowMove = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsJumpShown() const {
		return mShowJump;
	}

	bool AHelpTriggerVolume::SetJumpShown(bool Shown) {
		mShowJump = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsSprintShown() const {
		return mShowSprint;
	}

	bool AHelpTriggerVolume::SetSprintShown(bool Shown) {
		mShowSprint = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsPlaceCommandShown() const {
		return mShowPlaceCommand;
	}

	bool AHelpTriggerVolume::SetPlaceCommandShown(bool Shown) {
		mShowPlaceCommand = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsChangeCommandShown() const {
		return mShowChangeCommand;
	}

	bool AHelpTriggerVolume::SetChangeCommandShown(bool Shown) {
		mShowChangeCommand = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsMoveCameraShown() const {
		return mShowMoveCamera;
	}

	bool AHelpTriggerVolume::SetMoveCameraShown(bool Shown) {
		mShowMoveCamera = Shown;

		return true;
	}

	bool AHelpTriggerVolume::IsMoveHiddenInLevel() const {
		return mHideMove;
	}

	bool AHelpTriggerVolume::SetMoveHiddenInLevel(bool Hidden) {
		mHideMove = Hidden;

		return true;
	}

	bool AHelpTriggerVolume::IsJumpHiddenInLevel() const {
		return mHideJump;
	}

	bool AHelpTriggerVolume::SetJumpHiddenInLevel(bool Hidden) {
		mHideJump = Hidden;

		return true;
	}

	bool AHelpTriggerVolume::IsSprintHiddenInLevel() const {
		return mHideSprint;
	}

	bool AHelpTriggerVolume::SetSprintHiddenInLevel(bool Hidden) {
		mHideSprint = Hidden;

		return true;
	}

	bool AHelpTriggerVolume::IsPlaceCommandHiddenInLevel() const {
		return mHidePlaceCommand;
	}

	bool AHelpTriggerVolume::SetPlaceCommandHiddenInLevel(bool Hidden) {
		mHidePlaceCommand = Hidden;

		return true;
	}

	bool AHelpTriggerVolume::IsChangeCommandHiddenInLevel() const {
		return mHideChangeCommand;
	}

	bool AHelpTriggerVolume::SetChangeCommandHiddenInLevel(bool Hidden) {
		mHideChangeCommand = Hidden;

		return true;
	}

	bool AHelpTriggerVolume::IsMoveCameraHiddenInLevel() const {
		return mHideMoveCamera;
	}

	bool AHelpTriggerVolume::SetMoveCameraHiddenInLevel(bool Hidden) {
		mHideMoveCamera = Hidden;

		return true;
	}

	Uint32 AHelpTriggerVolume::GetHiddenKeyMask() const {
		Uint32 Mask{};
		Mask |= mHideMove ? Engine::ControlsKey::Move : 0u;
		Mask |= mHideJump ? Engine::ControlsKey::Jump : 0u;
		// Sprint 항목은 배속(Shift)으로 바뀌었다. 맵에 저장된 값을 지키려고 프로퍼티 이름은 그대로 둔다
		Mask |= mHideSprint ? Engine::ControlsKey::FastForward : 0u;
		Mask |= mHidePlaceCommand ? Engine::ControlsKey::PlaceCommand : 0u;
		Mask |= mHideChangeCommand ? Engine::ControlsKey::ChangeCommand : 0u;
		Mask |= mHideMoveCamera ? Engine::ControlsKey::MoveCamera : 0u;

		return Mask;
	}

	Engine::UBoxComponent* AHelpTriggerVolume::GetTriggerBox() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UBoxComponent* Box{CoreUObject::Cast<Engine::UBoxComponent>(Component.get())}) {
				return Box;
			}
		}

		return nullptr;
	}

	Uint32 AHelpTriggerVolume::GetKeyMask() const {
		Uint32 Mask{};
		Mask |= mShowMove ? Engine::ControlsKey::Move : 0u;
		Mask |= mShowJump ? Engine::ControlsKey::Jump : 0u;
		Mask |= mShowSprint ? Engine::ControlsKey::FastForward : 0u;
		Mask |= mShowPlaceCommand ? Engine::ControlsKey::PlaceCommand : 0u;
		Mask |= mShowChangeCommand ? Engine::ControlsKey::ChangeCommand : 0u;
		Mask |= mShowMoveCamera ? Engine::ControlsKey::MoveCamera : 0u;

		return Mask;
	}

	void AHelpTriggerVolume::HandleBeginOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent*) {
		if (mTriggered || OtherActor == nullptr || GetKeyMask() == 0) {
			return;
		}

		Engine::UWorld* World{GetWorld()};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};

		// 플레이어가 빙의한 폰만 반응한다
		if (Controller == nullptr || Controller->GetPawn() != OtherActor) {
			return;
		}

		if (Engine::AGameplayHUD* Hud{CoreUObject::Cast<Engine::AGameplayHUD>(World->GetHUD())}) {
			Hud->ShowControlsHint(GetKeyMask());
			mTriggered = true;
		}
	}

}
