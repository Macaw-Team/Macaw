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
	// Popup On Level Start를 켜면 레벨이 시작될 때 바로 띄운다(볼륨에 들어갈 필요 없음)
	// Popup Help의 Body를 채우면 처음 들어올 때 게임을 멈추고 튜토리얼 명령 도움말과 같은 창에 제목·설명·GIF를 띄운다(게임 실행 동안 한 번)
	UCLASS()
	class AHelpTriggerVolume final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AHelpTriggerVolume();
		~AHelpTriggerVolume() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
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

		const Core::FString& GetPopupTitle() const;
		bool SetPopupTitle(const Core::FString& Title);

		const Core::FString& GetPopupBody() const;
		bool SetPopupBody(const Core::FString& Body);

		const Core::FString& GetPopupDemoPath() const;
		bool SetPopupDemoPath(const Core::FString& Path);

		bool IsPopupOnLevelStart() const;
		bool SetPopupOnLevelStart(bool OnStart);

		// 이 레벨에서 숨기도록 체크한 항목의 ControlsKey 비트
		Uint32 GetHiddenKeyMask() const;

		Engine::UBoxComponent* GetTriggerBox() const;

	private:
		// 체크한 항목의 ControlsKey 비트
		Uint32 GetKeyMask() const;
		void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);
		// 팝업 도움말을 띄운다. 다른 창·화면 전환 중이라 못 띄웠으면 false(Tick에서 다시 시도)
		bool TryOpenPopup();
		// 게임 실행 동안 한 번만 띄우도록 기록할 이름
		Core::FString GetPopupKey() const;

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

		// 도움말 창 제목
		UPROPERTY(Edit, Serialize, Category = "Popup Help", Getter = GetPopupTitle, Setter = SetPopupTitle)
		Core::FString mPopupTitle{};

		// 도움말 창 설명. 비우면 팝업을 띄우지 않는다
		UPROPERTY(Edit, Serialize, Category = "Popup Help", Getter = GetPopupBody, Setter = SetPopupBody)
		Core::FString mPopupBody{};

		// 설명 위에 반복 재생할 GIF(콘텐츠 루트 기준, 예: UI/Demos/demo_jump.gif). 비우거나 파일이 없으면 GIF 없이 띄운다
		UPROPERTY(Edit, Serialize, Category = "Popup Help", Getter = GetPopupDemoPath, Setter = SetPopupDemoPath)
		Core::FString mPopupDemoPath{};

		// 켜면 플레이어가 볼륨에 들어가지 않아도 레벨이 시작될 때 팝업을 띄운다(볼륨 위치와 무관). 다른 창이 떠 있으면 닫힌 뒤 띄운다
		UPROPERTY(Edit, Serialize, Category = "Popup Help", Getter = IsPopupOnLevelStart, Setter = SetPopupOnLevelStart)
		bool mPopupOnLevelStart{};

		CoreUObject::FDelegateHandle mOverlapHandle{};
		// 플레이어가 들어왔지만 아직 팝업을 못 띄웠는지
		bool mPopupPending{};
		// GIF를 미리 읽도록 HUD에 맡겼는지. HUD가 BeginPlay 뒤에 생길 수 있어 Tick에서 맡긴다
		bool mDemoPreloaded{};
		bool mPopupDone{};
		// 이번 플레이에서 이미 띄웠는지. H로 끈 뒤 다시 들어와도 또 띄우지 않는다
		bool mTriggered{};
	};

}
