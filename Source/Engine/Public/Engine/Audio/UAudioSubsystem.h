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
		// Pitch는 재생 속도 배율로, 1이면 원래 음높이다. 높이면 소리가 높고 짧아진다(0.1~4로 잘라 넣는다)
		// Pan은 좌우 위치로 -1(왼쪽 끝)~1(오른쪽 끝), 0이면 가운데다
		// 오디오 장치가 없거나 파일을 열지 못하면 false
		bool PlaySound2D(const Core::FString& Path, float Volume = 1.0f, float Pitch = 1.0f, float Pan = 0.0f);

		// Content 기준 경로의 소리를 멈출 때까지 반복 재생하고 그 반복 소리의 번호를 돌려준다. Volume은 0~1
		// 오디오 장치가 없거나 파일을 열지 못하면 0. 월드가 바뀌어도 멈추지 않으므로 쓰는 쪽이 StopLoop로 멈춘다
		Uint32 PlayLoop2D(const Core::FString& Path, float Volume = 1.0f);

		// 반복 소리의 볼륨을 바꾼다(0~1). 없는 번호면 아무것도 하지 않는다
		void SetLoopVolume(Uint32 LoopId, float Volume);

		// 반복 소리를 멈추고 정리한다. 없는 번호(0 포함)면 아무것도 하지 않는다
		void StopLoop(Uint32 LoopId);

		// 배경 음악 하나를 반복 재생한다. 같은 곡이 이미 나오고 있으면 처음부터 다시 틀지 않고 볼륨만 바꾼다
		// 다른 곡이 나오고 있으면 그 곡을 멈추고 바꾼다. 월드가 바뀌어도 이어지므로 스테이지를 넘어가도 끊기지 않는다
		void PlayMusic(const Core::FString& Path, float Volume = 1.0f);
		// 지금 배경 음악의 볼륨을 바꾼다(0~1). 나오는 곡이 없으면 아무것도 하지 않는다
		void SetMusicVolume(float Volume);
		void StopMusic();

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
