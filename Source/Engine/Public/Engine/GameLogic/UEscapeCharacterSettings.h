#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/UObject.h"

#include "UEscapeCharacterSettings.generated.h"

namespace Engine {

	// 모든 레벨의 Escape 캐릭터가 공유하는 이동·점프 설정 에셋. 캐릭터의 SettingsAsset 이 이 에셋을 가리키면 시작할 때 이 값으로 덮어씀
	UCLASS()
	class UEscapeCharacterSettings final : public CoreUObject::UObject {
		GENERATED_BODY()

	public:
		UEscapeCharacterSettings();
		~UEscapeCharacterSettings() override;

	public:
		// 달리기 최대 속도(m/s). 캐릭터 MaxWalkSpeed 와 지상 최대 속도에 쓰임
		UPROPERTY(Edit, Serialize, Category = "Movement")
		float mRunSpeed{17.0f};

		// 입력 방향으로 속도를 올리는 가속도(m/s^2)
		UPROPERTY(Edit, Serialize, Category = "Movement")
		float mMaxAcceleration{60.0f};

		// 입력이 없거나 반대일 때 속도를 줄이는 감속도(m/s^2). 클수록 덜 미끄러짐
		UPROPERTY(Edit, Serialize, Category = "Movement")
		float mBrakingDeceleration{120.0f};

		// 이동 방향으로 몸을 돌리는 속도(도/초)
		UPROPERTY(Edit, Serialize, Category = "Movement")
		float mRotationRateYaw{900.0f};

		// 땅 점프의 위 방향 속도(m/s). 점프 높이 = 속도^2 / (2 * 중력)
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mJumpZVelocity{18.0f};

		// 월드 중력에 곱하는 배율
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mGravityScale{4.5f};

		// 하강 중에만 중력에 곱함. 키우면 하강이 빨라져 점프가 묵직해짐
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mFallGravityMultiplier{1.8f};

		// 공중에서 입력으로 방향을 바꾸는 정도(0~1)
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mAirControl{0.6f};

		// 공중 최대 수평 속도 = RunSpeed * 이 값. 낮추면 점프 거리가 줄어듦
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mAirSpeedScale{0.75f};

		// 땅을 떠난 뒤까지 합친 최대 점프 횟수. 2면 2단 점프
		UPROPERTY(Edit, Serialize, Category = "Jump")
		Uint32 mMaxJumpCount{2};

		// 공중 점프(2단 점프)의 위 방향 속도(m/s). 0 이하면 땅 점프 속도와 같음
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mAirJumpZVelocity{0.0f};

		// 공중 점프 순간 수평 속도에 곱함. 1 이면 그대로, 0 이면 수직으로만 뜀
		UPROPERTY(Edit, Serialize, Category = "Jump")
		float mAirJumpHorizontalScale{1.0f};

		// 발판을 걸어서 벗어난 뒤에도 이 시간(초) 안에 Space 를 누르면 땅 점프(첫 점프)로 침. 0 이면 끔
		UPROPERTY(Edit, Serialize, Category = "Jump Feel")
		float mCoyoteTime{0.1f};

		// 점프할 수 없을 때 누른 Space 를 이 시간(초) 동안 기억했다가 착지하면 바로 점프. 0 이면 끔
		UPROPERTY(Edit, Serialize, Category = "Jump Feel")
		float mJumpBufferTime{0.12f};

		// 상승 중에 Space 를 떼면 위 속도에 곱함. 1 이면 끔, 0.5 면 짧게 누를 때 낮게 뜀
		UPROPERTY(Edit, Serialize, Category = "Jump Feel")
		float mJumpCutMultiplier{1.0f};
	};

}
