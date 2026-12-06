#pragma once

#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Component/USceneComponent.h"
#include "USpringArmComponent.generated.h"

namespace Engine {

	class UPrimitiveComponent;

	// 스프링 암이 비워 그리고 있는 가림 메시 하나와 현재 페이드 정도
	struct FSpringArmFadingOccluder {
		CoreUObject::TObjectRef<Engine::UPrimitiveComponent> mComponent{};
		float mFade{};
	};

	// 자식 카메라 등을 일정 거리 뒤에 배치하고 장애물 충돌 시 길이를 조절하는 스프링 암 컴포넌트
	UCLASS()
	class USpringArmComponent : public Engine::USceneComponent {
		GENERATED_BODY()

	public:
		USpringArmComponent();
		~USpringArmComponent() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 현재 암 원점과 회전 및 충돌 길이를 계산해 자식 컴포넌트 변환을 갱신
		void UpdateDesiredArmLocation(float DeltaTime);

		float GetTargetArmLength() const;
		bool SetTargetArmLength(float Length);

		const FVector& GetTargetOffset() const;
		bool SetTargetOffset(const FVector& Offset);

		const FVector& GetSocketOffset() const;
		bool SetSocketOffset(const FVector& Offset);

		bool IsDoCollisionTest() const;
		bool SetDoCollisionTest(bool DoCollisionTest);

		float GetProbeSize() const;
		bool SetProbeSize(float ProbeSize);

		bool ShouldUsePawnControlRotation() const;
		bool SetUsePawnControlRotation(bool UseControlRotation);

		bool IsCameraLagEnabled() const;
		bool SetCameraLagEnabled(bool Enabled);

		float GetCameraLagSpeed() const;
		bool SetCameraLagSpeed(float Speed);

		bool IsCameraRotationLagEnabled() const;
		bool SetCameraRotationLagEnabled(bool Enabled);

		float GetCameraRotationLagSpeed() const;
		bool SetCameraRotationLagSpeed(float Speed);

		float GetInitialPitch() const;
		bool SetInitialPitch(float Pitch);

		float GetMinPitch() const;
		bool SetMinPitch(float Pitch);

		float GetMaxPitch() const;
		bool SetMaxPitch(float Pitch);

		// 피치를 MinPitch~MaxPitch 범위로 자름
		float ClampPitch(float Pitch) const;

		const FRotator& GetControlRotation() const;
		bool SetControlRotation(const FRotator& Rotation);
		void AddControlYawInput(float DeltaDegrees);
		void AddControlPitchInput(float DeltaDegrees);

		float GetCurrentArmLength() const;

		bool IsFadeOccludersEnabled() const;
		bool SetFadeOccludersEnabled(bool Enabled);

		float GetOccluderFade() const;
		bool SetOccluderFade(float Fade);

		// 지난 갱신에서 플레이어와 카메라 사이를 가리는 메시를 찾았는지. 외곽선을 가려졌을 때만 켜는 데 씀
		bool IsTargetOccluded() const;

	private:
		FQuat ResolveDesiredRotation() const;

		// 플레이어(Target)와 카메라 사이를 가리는 스태틱 메시를 찾아 서서히 비워 그리고, 더 이상 가리지 않는 메시는 되돌림
		void UpdateOccluderFade(const FVector& Target, const FVector& CameraLocation, float DeltaTime);

		// 비워 그리던 메시를 모두 바로 불투명으로 되돌림
		void ClearOccluderFade();

	private:
		UPROPERTY(Edit, Serialize, Category = "Camera", Getter = GetTargetArmLength, Setter = SetTargetArmLength)
		float mTargetArmLength{4.0f};

		UPROPERTY(Edit, Serialize, Category = "Camera", Getter = GetTargetOffset, Setter = SetTargetOffset)
		FVector mTargetOffset{0.0f, 0.0f, 0.5f};

		UPROPERTY(Edit, Serialize, Category = "Camera", Getter = GetSocketOffset, Setter = SetSocketOffset)
		FVector mSocketOffset{};

		UPROPERTY(Edit, Serialize, Category = "Camera Collision", Getter = IsDoCollisionTest, Setter = SetDoCollisionTest)
		bool mDoCollisionTest{true};

		UPROPERTY(Edit, Serialize, Category = "Camera Collision", Getter = GetProbeSize, Setter = SetProbeSize)
		float mProbeSize{0.20f};

		UPROPERTY(Edit, Serialize, Category = "Camera Settings", Getter = ShouldUsePawnControlRotation, Setter = SetUsePawnControlRotation)
		bool mUsePawnControlRotation{true};

		// 플레이 시작 시 시점 피치(도). 음수일수록 아래를 내려다봄
		UPROPERTY(Edit, Serialize, Category = "Camera Settings", Getter = GetInitialPitch, Setter = SetInitialPitch)
		float mInitialPitch{-12.0f};

		// 마우스로 위아래를 볼 때 허용하는 피치 범위(도)
		UPROPERTY(Edit, Serialize, Category = "Camera Settings", Getter = GetMinPitch, Setter = SetMinPitch)
		float mMinPitch{-65.0f};

		UPROPERTY(Edit, Serialize, Category = "Camera Settings", Getter = GetMaxPitch, Setter = SetMaxPitch)
		float mMaxPitch{50.0f};

		UPROPERTY(Edit, Serialize, Category = "Lag", Getter = IsCameraLagEnabled, Setter = SetCameraLagEnabled)
		bool mEnableCameraLag{true};

		UPROPERTY(Edit, Serialize, Category = "Lag", Getter = GetCameraLagSpeed, Setter = SetCameraLagSpeed)
		float mCameraLagSpeed{12.0f};

		// 카메라 회전(좌우/상하 시점)이 목표 회전을 늦게 따라가게 함
		UPROPERTY(Edit, Serialize, Category = "Lag", Getter = IsCameraRotationLagEnabled, Setter = SetCameraRotationLagEnabled)
		bool mEnableCameraRotationLag{};

		// 클수록 빨리 따라붙고, 작을수록 회전이 늦게 따라옴
		UPROPERTY(Edit, Serialize, Category = "Lag", Getter = GetCameraRotationLagSpeed, Setter = SetCameraRotationLagSpeed)
		float mCameraRotationLagSpeed{10.0f};

		// 카메라와 플레이어 사이를 가리는 메시를 화면 격자 무늬로 비워 그려 플레이어가 보이게 함(지연 렌더러라 디더 반투명)
		UPROPERTY(Edit, Serialize, Category = "Camera Occlusion", Getter = IsFadeOccludersEnabled, Setter = SetFadeOccludersEnabled)
		bool mFadeOccluders{true};

		// 가리는 메시를 비울 정도. 0이면 그대로, 1이면 완전히 안 보임. 0.65면 픽셀 셋 중 둘쯤 비움
		UPROPERTY(Edit, Serialize, Category = "Camera Occlusion", Getter = GetOccluderFade, Setter = SetOccluderFade)
		float mOccluderFade{0.65f};

		// 지금 비워 그리고 있는 메시와 현재 페이드 정도(런타임 전용). 가리지 않게 되면 0까지 줄어든 뒤 빠짐
		Core::TArray<Engine::FSpringArmFadingOccluder> mFadingOccluders{};

		// 지난 갱신에서 가리는 메시가 하나라도 있었는지(런타임 전용)
		bool mTargetOccluded{};

		FRotator mControlRotation{-12.0f, 0.0f, 0.0f};
		FVector mPreviousArmOrigin{};
		float mCurrentArmLength{4.0f};
		bool mHasPreviousOrigin{};
		FQuat mPreviousRotation{};
		bool mHasPreviousRotation{};
	};

}
