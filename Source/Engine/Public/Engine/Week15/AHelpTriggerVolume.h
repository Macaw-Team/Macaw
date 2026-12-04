#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "Engine/Component/UPrimitiveComponent.h"

#include "AHelpTriggerVolume.generated.h"

namespace Engine {

	class UBoxComponent;

	// Week15 조작법 도움말을 띄우는 트리거 볼륨
	// 플레이어가 처음 들어오면 체크한 항목만 AGameplayHUD의 조작법 띠에 띄운다
	// Show All On Level Start를 켜면 레벨 시작부터 전체 조작법이 켜진다(볼륨 위치와 무관)
	// Hidden In This Level에서 체크한 항목은 이 레벨의 조작법 띠에 나오지 않는다(볼륨 위치와 무관, 여러 볼륨의 체크는 합친다)
	UCLASS()
	class AHelpTriggerVolume final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AHelpTriggerVolume();
		~AHelpTriggerVolume() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void EndPlay() override;

		bool IsShownOnLevelStart() const;
		bool SetShownOnLevelStart(bool Shown);

		bool IsMoveShown() const;
		bool SetMoveShown(bool Shown);

		bool IsJumpShown() const;
		bool SetJumpShown(bool Shown);

		bool IsSprintShown() const;
		bool SetSprintShown(bool Shown);

		bool IsPlaceCommandShown() const;
		bool SetPlaceCommandShown(bool Shown);

		bool IsChangeCommandShown() const;
		bool SetChangeCommandShown(bool Shown);

		bool IsMoveCameraShown() const;
		bool SetMoveCameraShown(bool Shown);

		bool IsMoveHiddenInLevel() const;
		bool SetMoveHiddenInLevel(bool Hidden);

		bool IsJumpHiddenInLevel() const;
		bool SetJumpHiddenInLevel(bool Hidden);

		bool IsSprintHiddenInLevel() const;
		bool SetSprintHiddenInLevel(bool Hidden);

		bool IsPlaceCommandHiddenInLevel() const;
		bool SetPlaceCommandHiddenInLevel(bool Hidden);

		bool IsChangeCommandHiddenInLevel() const;
		bool SetChangeCommandHiddenInLevel(bool Hidden);

		bool IsMoveCameraHiddenInLevel() const;
		bool SetMoveCameraHiddenInLevel(bool Hidden);

		// 이 레벨에서 숨기도록 체크한 항목의 ControlsKey 비트
		Uint32 GetHiddenKeyMask() const;

		Engine::UBoxComponent* GetTriggerBox() const;

	private:
		// 체크한 항목의 ControlsKey 비트
		Uint32 GetKeyMask() const;
		void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);

	private:
		UPROPERTY(Edit, Serialize, Category = "Help", Getter = IsShownOnLevelStart, Setter = SetShownOnLevelStart)
		bool mShowAllOnLevelStart{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsMoveShown, Setter = SetMoveShown)
		bool mShowMove{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsJumpShown, Setter = SetJumpShown)
		bool mShowJump{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsSprintShown, Setter = SetSprintShown)
		bool mShowSprint{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsPlaceCommandShown, Setter = SetPlaceCommandShown)
		bool mShowPlaceCommand{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsChangeCommandShown, Setter = SetChangeCommandShown)
		bool mShowChangeCommand{};

		UPROPERTY(Edit, Serialize, Category = "Help Keys", Getter = IsMoveCameraShown, Setter = SetMoveCameraShown)
		bool mShowMoveCamera{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsMoveHiddenInLevel, Setter = SetMoveHiddenInLevel)
		bool mHideMove{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsJumpHiddenInLevel, Setter = SetJumpHiddenInLevel)
		bool mHideJump{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsSprintHiddenInLevel, Setter = SetSprintHiddenInLevel)
		bool mHideSprint{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsPlaceCommandHiddenInLevel, Setter = SetPlaceCommandHiddenInLevel)
		bool mHidePlaceCommand{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsChangeCommandHiddenInLevel, Setter = SetChangeCommandHiddenInLevel)
		bool mHideChangeCommand{};

		UPROPERTY(Edit, Serialize, Category = "Hidden In This Level", Getter = IsMoveCameraHiddenInLevel, Setter = SetMoveCameraHiddenInLevel)
		bool mHideMoveCamera{};

		CoreUObject::FDelegateHandle mOverlapHandle{};
		// 이번 플레이에서 이미 띄웠는지. H로 끈 뒤 다시 들어와도 또 띄우지 않는다
		bool mTriggered{};
	};

}
