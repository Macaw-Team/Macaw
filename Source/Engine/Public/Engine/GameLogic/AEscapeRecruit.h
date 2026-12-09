#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Types.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "AEscapeRecruit.generated.h"

namespace Engine {

	class USkeletalMeshComponent;

	// 맵의 격자 칸에 미리 세워 두는 합류 인원(VIP). 서서 기다리다가 군중이 그 칸을 지나가면
	// 그 사람들과 같은 방향으로 걷는 군중 한 명이 되어 따라감.
	// 합류한 사람은 군중 시뮬레이션이 움직이지만(표식이 붙어 BAT 군중 그리기에서 빠짐) 이 액터가 매 프레임 그 위치로 옮겨 가 자기 모델로 그림.
	// 그래서 군중 안에서도 VIP 모델로 보이고, 그 사람이 출구에 도착하거나 떨어져 사라지면 이 액터도 사라짐
	// 에디터에서 옮기면 수평 위치가 격자 칸 중심으로 맞춰짐. 높이는 놓은 그대로(바닥 위에 둠). 기다리는 동안 바라볼 방향은 액터 회전
	// 격자는 이 액터를 지형으로 읽지 않음(사람 모델의 머리가 바닥으로 잡히지 않게)
	// VipSlot을 0 이상으로 매기면 이 스테이지의 그 순번 VIP로 기록됨(구출/추락). 스테이지 선택 메뉴가 그 기록을 보여 줌
	UCLASS()
	class AEscapeRecruit : public Engine::AActor {
		GENERATED_BODY()

	public:
		// 합류했을 때, 그리고 합류한 사람이 군중에서 사라졌을 때(출구 도착 또는 낙하) 그 액터를 전달
		using FRecruitDelegate = CoreUObject::TDelegate<Engine::AEscapeRecruit*>;

	public:
		AEscapeRecruit();
		~AEscapeRecruit() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 군중에 합류해 Heading 방향으로 걷기 시작함. 이미 합류했거나 꺼져 있거나 군중이 받지 못하면 false
		bool Join(Engine::ECrowdHeading Heading);
		bool HasJoined() const;

		// 군중에서 이 VIP 를 찾는 표식 번호. 합류 전에는 0
		Uint32 GetAgentTag() const;

		// 군중에서 사라진 결과(출구 도착/추락). 아직 사라지지 않았으면 None
		Engine::ECrowdTagOutcome GetOutcome() const;

		Int32 GetVipSlot() const;
		bool SetVipSlot(Int32 Slot);

		FRecruitDelegate& GetOnRecruitJoined();
		FRecruitDelegate& GetOnRecruitLeft();

		const Core::FString& GetMeshPath() const;
		bool SetMeshPath(const Core::FString& Path);

		const Core::FString& GetSkeletonPath() const;
		bool SetSkeletonPath(const Core::FString& Path);

		const Core::FString& GetIdleAnimationPath() const;
		bool SetIdleAnimationPath(const Core::FString& Path);

		const Core::FString& GetWalkAnimationPath() const;
		bool SetWalkAnimationPath(const Core::FString& Path);

		const Core::FString& GetMaterialPath() const;
		bool SetMaterialPath(const Core::FString& Path);

		bool IsSnapToGrid() const;
		bool SetSnapToGrid(bool Snap);

		bool IsRecruitEnabled() const;
		bool SetRecruitEnabled(bool Enabled);

		const FRotator& GetMeshRotation() const;
		bool SetMeshRotation(const FRotator& Rotation);

		Engine::USkeletalMeshComponent* GetMesh() const;

	private:
		// 맵을 불러와 월드에 들어왔을 때(에디터 포함)와 옮겼을 때 격자 칸 중심으로 맞춤
		void OnWorldChanged(Engine::UWorld* PreviousWorld) override;
		void OnActorTransformChanged(const FTransform& PreviousTransform) override;

		void SnapToGrid();
		// 지금 바라보는 방향(Yaw)은 두고 Pitch·Roll(과 Yaw 보정)을 MeshRotation 으로 맞춤
		void ApplyMeshRotation();
		// 바라보는 방향 Yaw(도)에 MeshRotation 을 더한 액터 회전
		FQuat MakeActorRotation(float FacingYawDegrees) const;
		// 격자가 칸을 만들었으면 서 있는 칸을 찾아 둠
		bool ResolveCell();
		void ApplyMeshAssets();
		// 합류한 사람을 따라 위치·방향·동작을 맞춤. 그 사람이 사라졌으면 false
		bool FollowAgent();
		// 걷기/서기 동작으로 바꿈. 같은 동작이면 그대로 둠(처음부터 다시 재생하지 않게)
		void PlayMotion(bool Walking);
		// 순번이 있으면 이번 판 상태(구출/추락)를 VIP 기록(UVipRecordSubsystem)에 알림
		void ReportVipStatus(Engine::EVipStatus Status) const;

	private:
		UPROPERTY(Edit, Serialize, Category = "Recruit", Getter = IsSnapToGrid, Setter = SetSnapToGrid)
		bool mSnapToGrid{true};

		UPROPERTY(Edit, Serialize, Category = "Recruit", Getter = IsRecruitEnabled, Setter = SetRecruitEnabled)
		bool mEnabled{true};

		// 이 스테이지의 몇 번째 VIP 인지(0부터). 스테이지 목록(Week15Levels)의 VIP 이름 순서와 맞춤. -1이면 기록하지 않음
		UPROPERTY(Edit, Serialize, Category = "Recruit", Getter = GetVipSlot, Setter = SetVipSlot)
		Int32 mVipSlot{-1};

		// 기다리는 동안의 모습. 군중과 같은 사람 메시를 써서 합류할 때 어색하지 않게 함
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "SkeletalMesh"), Getter = GetMeshPath, Setter = SetMeshPath)
		Core::FString mMeshPath{"Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants.masset"};

		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "Skeleton"), Getter = GetSkeletonPath, Setter = SetSkeletonPath)
		Core::FString mSkeletonPath{"Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants_Skeleton.masset"};

		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "AnimSequence"), Getter = GetIdleAnimationPath, Setter = SetIdleAnimationPath)
		Core::FString mIdleAnimationPath{"Characters/SK_AdultMale_Regular_Pants/Animations/SK_AdultMale_Regular_Pants_Anim_Idle.masset"};

		// 합류해 걷는 동안의 동작
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "AnimSequence"), Getter = GetWalkAnimationPath, Setter = SetWalkAnimationPath)
		Core::FString mWalkAnimationPath{"Characters/SK_AdultMale_Regular_Pants/Animations/SK_AdultMale_Regular_Pants_Anim_Walk.masset"};

		// 전체를 덮는 머티리얼. 비우면 메시에 들어 있는 머티리얼
		UPROPERTY(Edit, Serialize, Category = "Look", Meta = (AssetType = "Material", EmptyLabel = "Mesh Default"), Getter = GetMaterialPath, Setter = SetMaterialPath)
		Core::FString mMaterialPath{};

		// 모델이 눕거나 옆을 보고 임포트됐을 때 바로 세우는 보정 회전(도). 예: 옆으로 누운 모델이면 Roll -90
		// Pitch·Roll 은 그대로 적용하고 Yaw 는 바라보는 방향에 더함. 기다리는 동안과 군중을 따라 걸을 때 모두 적용
		// 액터 회전의 Pitch·Roll 은 이 값으로 덮어쓰므로, 에디터에서는 액터 회전 대신 이 값을 바꿈
		UPROPERTY(Edit, Serialize, Category = "Look", Getter = GetMeshRotation, Setter = SetMeshRotation)
		FRotator mMeshRotation{};

		UPROPERTY(ReadOnly, Serialize, Category = "Components")
		CoreUObject::TObjectRef<Engine::USkeletalMeshComponent> mMesh{};

		FRecruitDelegate mOnRecruitJoined{};
		FRecruitDelegate mOnRecruitLeft{};
		Engine::FEscapeCellIndex mCell{};
		Uint32 mAgentTag{};
		Engine::ECrowdTagOutcome mOutcome{Engine::ECrowdTagOutcome::None};
		bool mHasCell{};
		bool mJoined{};
		// 합류한 사람을 한 번이라도 찾았는지. 생성 대기 중과 사라진 뒤를 가름
		bool mAgentFound{};
		bool mWalkingMotion{};
		bool mSnapping{};
	};

}
