#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/ATestCharacter.h"
#include "AEscapeCharacter.generated.h"

namespace Engine {

	// 군중 탈출 게임의 플레이어 캐릭터. 높은 곳에서 넓게 내려다보는 카메라와 빠른 이동을 사용
	UCLASS()
	class AEscapeCharacter : public Engine::ATestCharacter {
		GENERATED_BODY()

	public:
		AEscapeCharacter();
		~AEscapeCharacter() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Input(const Core::FInput& Input, float DeltaTime) override;

		float GetCameraPitch() const;
		bool SetCameraPitch(float Pitch);

		float GetMinCameraPitch() const;
		bool SetMinCameraPitch(float Pitch);

		float GetMaxCameraPitch() const;
		bool SetMaxCameraPitch(float Pitch);

		float GetCameraFieldOfView() const;
		bool SetCameraFieldOfView(float FieldOfViewDegrees);

		float GetTurnRate() const;
		bool SetTurnRate(float RateDegreesPerSecond);

		float GetAcceleration() const;
		bool SetAcceleration(float Acceleration);

	private:
		void ApplyEscapeMovementSettings();
		void ApplyEscapeCameraSettings();
		void ClampCameraPitch();

	private:
		// 카메라가 내려다보는 기본 각도(음수일수록 아래를 봄)
		UPROPERTY(Edit, Serialize, Category = "Escape Camera", Getter = GetCameraPitch, Setter = SetCameraPitch)
		float mCameraPitch{-50.0f};

		UPROPERTY(Edit, Serialize, Category = "Escape Camera", Getter = GetMinCameraPitch, Setter = SetMinCameraPitch)
		float mMinCameraPitch{-65.0f};

		UPROPERTY(Edit, Serialize, Category = "Escape Camera", Getter = GetMaxCameraPitch, Setter = SetMaxCameraPitch)
		float mMaxCameraPitch{-30.0f};

		// 수직 시야각(도)
		UPROPERTY(Edit, Serialize, Category = "Escape Camera", Getter = GetCameraFieldOfView, Setter = SetCameraFieldOfView)
		float mCameraFieldOfView{60.0f};

		UPROPERTY(Edit, Serialize, Category = "Escape Movement", Getter = GetTurnRate, Setter = SetTurnRate)
		float mTurnRate{900.0f};

		UPROPERTY(Edit, Serialize, Category = "Escape Movement", Getter = GetAcceleration, Setter = SetAcceleration)
		float mAcceleration{60.0f};
	};

}
