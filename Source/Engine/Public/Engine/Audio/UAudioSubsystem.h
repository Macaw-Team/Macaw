#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include <memory>

#include "UAudioSubsystem.generated.h"

namespace Engine {

	// miniaudio로 효과음과 배경 음악을 재생하는 서브시스템
	// 게임 인스턴스 수명 동안 유지되므로 월드가 바뀌어도 재생이 끊기지 않는다
	UCLASS()
	class UAudioSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UAudioSubsystem();
		~UAudioSubsystem() override;

	public:
		void Initialize() override;
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// Content 기준 경로의 소리를 한 번 재생한다. Volume은 0~1
		// 오디오 장치가 없거나 파일을 열지 못하면 false
		bool PlaySound2D(const Core::FString& Path, float Volume = 1.0f);

		// 모든 소리에 곱해지는 마스터 볼륨(0~1). 범위를 벗어나면 잘라 넣는다
		void SetMasterVolume(float Volume);
		float GetMasterVolume() const;

		// 음소거. 켜도 마스터 볼륨 값은 유지되어 끄면 그 값으로 돌아간다
		void SetMuted(bool Muted);
		bool IsMuted() const;

	private:
		// 마스터 볼륨과 음소거 상태를 오디오 엔진에 반영한다
		void ApplyMasterVolume();

	private:
		// miniaudio 타입을 헤더 밖에 숨긴다
		struct FImpl;
		std::unique_ptr<FImpl> mImpl;

		// 오디오 장치가 없어도 설정 값은 유지한다
		float mMasterVolume{1.0f};
		bool mMuted{};
	};

}
