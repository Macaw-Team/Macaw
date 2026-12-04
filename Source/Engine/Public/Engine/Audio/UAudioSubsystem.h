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

	private:
		// miniaudio 타입을 헤더 밖에 숨긴다
		struct FImpl;
		std::unique_ptr<FImpl> mImpl;
	};

}
