#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/ACharacter.h"
#include "ATestCharacter.generated.h"

namespace Engine {

	// 스켈레탈 메시, 애님 그래프, 스프링 암 카메라가 기본 연결된 테스트 플레이어 캐릭터
	UCLASS()
	class ATestCharacter : public Engine::ACharacter {
		GENERATED_BODY()

	public:
		ATestCharacter();
		~ATestCharacter() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void Input(const Core::FInput& Input, float DeltaTime) override;
		void EndPlay() override;

		const Core::FString& GetDefaultMeshPath() const;
		bool SetDefaultMeshPath(const Core::FString& Path);

		const Core::FString& GetDefaultSkeletonPath() const;
		bool SetDefaultSkeletonPath(const Core::FString& Path);

		const Core::FString& GetDefaultAnimGraphPath() const;
		bool SetDefaultAnimGraphPath(const Core::FString& Path);

		float GetJogSpeed() const;
		bool SetJogSpeed(float Speed);

		float GetSprintSpeed() const;
		bool SetSprintSpeed(float Speed);

		float GetCrouchSpeed() const;
		bool SetCrouchSpeed(float Speed);

		float GetLookSensitivity() const;
		bool SetLookSensitivity(float Sensitivity);

		bool ShouldAutoActivateCamera() const;
		bool SetAutoActivateCamera(bool AutoActivate);

	protected:
		// 이번 입력 프레임의 최대 걷기 속도. 기본은 웅크리기 > Shift(Sprint) > Jog 순으로 고른다
		// 파생 캐릭터가 이동 속도 규칙을 바꾸려면 재정의한다
		virtual float ResolveMaxWalkSpeed(bool Crouching, bool SprintPressed) const;

	private:
		void ApplyDefaultCharacterAssets();
		void UpdateAnimationParameters();

	private:
		UPROPERTY(Edit, Serialize, Category = "Character Assets", Meta = (AssetType = "SkeletalMesh"), Getter = GetDefaultMeshPath, Setter = SetDefaultMeshPath)
		Core::FString mDefaultMeshPath{"Characters/UAL1_Standard/UAL1_Standard.masset"};

		UPROPERTY(Edit, Serialize, Category = "Character Assets", Meta = (AssetType = "Skeleton"), Getter = GetDefaultSkeletonPath, Setter = SetDefaultSkeletonPath)
		Core::FString mDefaultSkeletonPath{"Characters/UAL1_Standard/UAL1_Standard_Skeleton.masset"};

		UPROPERTY(Edit, Serialize, Category = "Character Assets", Meta = (AssetType = "AnimGraph"), Getter = GetDefaultAnimGraphPath, Setter = SetDefaultAnimGraphPath)
		Core::FString mDefaultAnimGraphPath{"Animation/AG_ThirdPerson.masset"};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetJogSpeed, Setter = SetJogSpeed)
		float mJogSpeed{3.5f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetSprintSpeed, Setter = SetSprintSpeed)
		float mSprintSpeed{6.0f};

		UPROPERTY(Edit, Serialize, Category = "Character Movement", Getter = GetCrouchSpeed, Setter = SetCrouchSpeed)
		float mCrouchSpeed{1.5f};

		UPROPERTY(Edit, Serialize, Category = "Camera", Getter = GetLookSensitivity, Setter = SetLookSensitivity)
		float mLookSensitivity{0.18f};

		UPROPERTY(Edit, Serialize, Category = "Camera", Getter = ShouldAutoActivateCamera, Setter = SetAutoActivateCamera)
		bool mAutoActivateCamera{true};

		bool mCrouching{};
		bool mDancing{};
		// 웅크리기 전 CameraBoom TargetOffset 높이(런타임 전용)
		float mStandingCameraTargetHeight{0.5f};
		bool mCameraCrouchApplied{};
	};

}
