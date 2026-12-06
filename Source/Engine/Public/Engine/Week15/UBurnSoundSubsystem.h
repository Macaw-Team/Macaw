#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <random>
#include <vector>

#include "UBurnSoundSubsystem.generated.h"

namespace Engine {

	class UCrowdSubsystem;

	// 사람이 용암에 빠져 타기 시작할 때 나는 소리를 맡는 월드 서브시스템
	// 한 번에 여러 명이 빠지면 같은 소리를 작은 시간차, 음높이 차, 볼륨 차로 여러 겹 쌓아 "우르르 빠지는" 느낌을 낸다
	// 겹치는 개수와 대기열 길이에 상한을 두어 소리가 한꺼번에 커지지 않게 한다
	// 각 겹은 카메라와 빠진 위치의 수평 거리로 작아지고, 화면 좌우 위치에 따라 왼쪽·오른쪽 스피커로 쏠린다
	UCLASS()
	class UBurnSoundSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		UBurnSoundSubsystem();
		~UBurnSoundSubsystem() override;

	public:
		void Tick(float DeltaTime) override;

	private:
		// 재생을 기다리는 소리 한 겹
		struct FPendingLayer {
			float mDelay{};
			float mVolume{};
			float mPitch{1.0f};
			float mPan{};
		};

	private:
		// 새로 빠진 사람들의 위치로 겹을 대기열에 넣는다
		void QueueLayers(const Engine::UCrowdSubsystem& Crowd);
		// 대기 시간이 다 된 겹을 재생한다
		void PlayDueLayers(float DeltaTime);

		float RandomRange(float Minimum, float Maximum);

	private:
		std::vector<FPendingLayer> mPending{};
		std::mt19937 mRandom{std::random_device{}()};
		// 지난 Tick까지 읽은 용암 낙하 이벤트 번호
		Uint32 mSeenBurnSerial{};
		// 첫 Tick에는 번호만 맞추고 소리는 내지 않는다
		bool mSynced{};
	};

}
