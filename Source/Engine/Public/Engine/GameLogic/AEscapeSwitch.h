#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "AEscapeSwitch.generated.h"

namespace Engine {

	class UStaticMeshComponent;

	// 격자 한 칸에 맞춰 놓는 바닥 스위치. 군중이 RequiredCount 명 이상 그 칸에 올라서면 한 번 눌리고(다시 올라오지 않음)
	// OnSwitchPressed 를 알림. 이때 WaitSwitchTag 가 이 스위치의 SwitchTag 와 같은 군중 스포너들이 군중을 내보냄
	// (어느 스위치를 기다릴지는 스포너 쪽 프로퍼티에서 정함)
	// 에디터에서 옮기면 수평 위치가 격자 칸 중심으로 맞춰짐. 높이는 놓은 그대로(바닥 위에 둠)
	UCLASS()
	class AEscapeSwitch : public Engine::AActor {
		GENERATED_BODY()

	public:
		// 눌린 스위치를 전달
		using FSwitchPressedDelegate = CoreUObject::TDelegate<Engine::AEscapeSwitch*>;

	public:
		AEscapeSwitch();
		~AEscapeSwitch() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 눌림. 이미 눌렸거나 꺼져 있으면 false. 군중 판정 외에 게임 로직에서 직접 눌러도 됨
		bool Press();
		bool IsPressed() const;

		FSwitchPressedDelegate& GetOnSwitchPressed();

		// 스포너의 WaitSwitchTag 와 맞춰 볼 태그
		const Core::FString& GetSwitchTag() const;
		bool SetSwitchTag(const Core::FString& Tag);

		// 월드에 이 태그의 눌린 스위치가 있는지. 태그가 비면 false
		static bool IsTagPressed(const Engine::UWorld* World, const Core::FString& Tag);

		// 스위치가 놓인 격자 칸. 플레이 중 격자가 칸을 만든 뒤에만 true
		bool GetSwitchCell(Engine::FEscapeCellIndex& OutCell) const;

		Int32 GetRequiredCount() const;
		bool SetRequiredCount(Int32 Count);

		const Core::FString& GetFrameMaterialPath() const;
		bool SetFrameMaterialPath(const Core::FString& Path);

		const Core::FString& GetIdleMaterialPath() const;
		bool SetIdleMaterialPath(const Core::FString& Path);

		const Core::FString& GetPressedMaterialPath() const;
		bool SetPressedMaterialPath(const Core::FString& Path);

		float GetPressDuration() const;
		bool SetPressDuration(float Duration);

		bool IsSnapToGrid() const;
		bool SetSnapToGrid(bool Snap);

		bool IsSwitchEnabled() const;
		bool SetSwitchEnabled(bool Enabled);

		Engine::UStaticMeshComponent* GetFrame() const;
		Engine::UStaticMeshComponent* GetButton() const;

	private:
		// 맵을 불러와 월드에 들어왔을 때(에디터 포함)와 옮겼을 때 격자 칸 중심으로 맞춤
		void OnWorldChanged(Engine::UWorld* PreviousWorld) override;
		void OnActorTransformChanged(const FTransform& PreviousTransform) override;

		void SnapToGrid();
		// 격자가 칸을 만들었으면 스위치 칸을 찾아 둠
		bool ResolveCell();
		// 군중 서브시스템에서 스위치 칸 위 인원을 셈
		Uint32 CountCrowdOnSwitch() const;
		// WaitSwitchTag 가 SwitchTag 와 같은 스포너들에게 눌림을 알림
		void ReleaseWaitingSpawners();
		// 버튼을 눌린/올라온 높이로
		void ApplyButtonHeight();
		// 판과 버튼 머티리얼. 버튼은 바닥까지 눌린 뒤(mPressedLook)부터 눌림 색
		void ApplyMaterials();

	private:
		// 스위치 태그(예: "GateA"). 같은 태그를 WaitSwitchTag 에 적은 군중 스포너가 눌릴 때 군중을 내보냄. 비우면 알림만 보냄
		UPROPERTY(Edit, Serialize, Category = "Switch", Getter = GetSwitchTag, Setter = SetSwitchTag)
		Core::FString mSwitchTag{};

		// 눌리는 데 필요한, 칸 위에 동시에 선 군중 수
		UPROPERTY(Edit, Serialize, Category = "Switch", Getter = GetRequiredCount, Setter = SetRequiredCount)
		Int32 mRequiredCount{1};

		// 버튼이 눌려 내려가는 모션 시간(초). 0이면 바로 내려감
		UPROPERTY(Edit, Serialize, Category = "Switch", Getter = GetPressDuration, Setter = SetPressDuration)
		float mPressDuration{0.25f};

		// 바닥 판 머티리얼
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "Material", EmptyLabel = "Default"), Getter = GetFrameMaterialPath, Setter = SetFrameMaterialPath)
		Core::FString mFrameMaterialPath{"Materials/Switch/M_SwitchFrame.masset"};

		// 버튼 머티리얼(안 눌림). 밟아야 할 곳임을 보여 줌
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "Material", EmptyLabel = "Default"), Getter = GetIdleMaterialPath, Setter = SetIdleMaterialPath)
		Core::FString mIdleMaterialPath{"Materials/Switch/M_SwitchIdle.masset"};

		// 버튼 머티리얼(눌림). 버튼이 바닥까지 내려간 순간 바뀜
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "Material", EmptyLabel = "Default"), Getter = GetPressedMaterialPath, Setter = SetPressedMaterialPath)
		Core::FString mPressedMaterialPath{"Materials/Switch/M_SwitchPressed.masset"};

		UPROPERTY(Edit, Serialize, Category = "Switch", Getter = IsSnapToGrid, Setter = SetSnapToGrid)
		bool mSnapToGrid{true};

		UPROPERTY(Edit, Serialize, Category = "Switch", Getter = IsSwitchEnabled, Setter = SetSwitchEnabled)
		bool mEnabled{true};

		UPROPERTY(ReadOnly, Serialize, Category = "Components")
		CoreUObject::TObjectRef<Engine::UStaticMeshComponent> mFrame{};

		UPROPERTY(ReadOnly, Serialize, Category = "Components")
		CoreUObject::TObjectRef<Engine::UStaticMeshComponent> mButton{};

		FSwitchPressedDelegate mOnSwitchPressed{};
		Engine::FEscapeCellIndex mCell{};
		bool mHasCell{};
		bool mPressed{};
		float mPressElapsed{};
		bool mPressedLook{};
		bool mSnapping{};
	};

}
