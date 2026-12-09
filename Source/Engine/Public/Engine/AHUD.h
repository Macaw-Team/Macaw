#pragma once

#include "Core/Math/FVector2.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"

#include <memory>

#include "AHUD.generated.h"

namespace Engine {

	class APlayerController;
	class UUserWidget;
	struct FWidgetDrawList;

	// 월드 단위 인게임 HUD 위젯을 소유하고 그리기 커맨드를 수집하는 액터
	// 위젯은 세로 ReferenceViewportHeight 기준의 논리 픽셀로 배치하며, 그릴 때와 포인터 입력을 받을 때
	// 실제 뷰포트 높이에 맞춰 같은 배율로 변환한다(가로 폭은 화면 비율에 따라 달라진다)
	// 사용자 UI 크기(UUISettingsSubsystem)가 있으면 그 배율도 함께 곱한다
	UCLASS()
	class AHUD : public Engine::AActor {
		GENERATED_BODY()

	public:
		AHUD();
		~AHUD() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		Engine::APlayerController* GetOwningPlayerController() const;
		void SetOwningPlayerController(Engine::APlayerController* Controller);

		bool IsHUDVisible() const;
		bool SetHUDVisible(bool Visible);

		// 위젯 소유권을 등록하고 뷰포트 표시 계층에 추가
		bool AddWidget(std::unique_ptr<Engine::UUserWidget> Widget, Int32 ZOrder = 0);
		Engine::UUserWidget* AddWidgetFromAsset(const Core::FString& AssetPath, Int32 ZOrder = 0);
		bool RemoveWidget(Engine::UUserWidget* Widget);
		void ClearWidgets();

		const Core::TArray<std::unique_ptr<Engine::UUserWidget>>& GetWidgets() const;

		// 위젯 배치 기준이 되는 뷰포트 높이(논리 픽셀)
		static constexpr float ReferenceViewportHeight{1440.0f};

		// 실제 뷰포트 픽셀 / 논리 픽셀 배율(해상도 배율 × 사용자 UI 크기). 뷰포트가 비어 있으면 1
		float GetUIScale(const FVector2& ViewportSize) const;

		// 현재 HUD에 등록된 가시 위젯을 드로우 리스트에 수집
		virtual void CollectHUDDrawCommands(Engine::FWidgetDrawList& OutDrawList, const FVector2& ViewportSize) const;

		// 포인터 이동 및 클릭 입력을 활성 위젯에 전달
		virtual bool HandlePointerMove(const FVector2& PointerPosition, const FVector2& ViewportSize);
		virtual bool HandlePointerDown(const FVector2& PointerPosition, const FVector2& ViewportSize);
		virtual bool HandlePointerUp(const FVector2& PointerPosition, const FVector2& ViewportSize);

	private:
		UPROPERTY(Edit, Serialize, Category = "HUD", Getter = IsHUDVisible, Setter = SetHUDVisible)
		bool mShowHUD{true};

		CoreUObject::TObjectRef<Engine::APlayerController> mPlayerOwner{};
		Core::TArray<std::unique_ptr<Engine::UUserWidget>> mWidgets{};
	};

}
