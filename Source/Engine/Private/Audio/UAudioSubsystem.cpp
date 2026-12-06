#include "Engine/Audio/UAudioSubsystem.h"

#include "Asset/FAssetManager.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogAudio, Log, All);

		// Content 기준 경로의 파일을 찾아 Sound를 만든다. 찾지 못하거나 열지 못하면 로그를 남기고 false
		bool InitSound(ma_engine& AudioEngine, const Engine::UGameInstance* GameInstance, const Core::FString& Path, ma_sound* Sound) {
			const auto* World{GameInstance != nullptr ? GameInstance->GetWorld() : nullptr};
			const auto* Assets{World != nullptr ? World->GetAssets() : nullptr};

			if (Assets == nullptr) {
				MACAW_LOG(LogAudio, Warning, "[Audio] No asset manager to resolve '{}'", Path);
				return false;
			}

			Core::FString Error{};
			const auto Resolved{Assets->ResolvePath(Core::FilePath::FromUtf8(Path), Error)};
			std::error_code Missing{};

			if (Resolved.empty() || !std::filesystem::is_regular_file(Resolved, Missing)) {
				MACAW_LOG(LogAudio, Warning, "[Audio] Cannot find sound file '{}' {}", Path, Error);
				return false;
			}

			// 처음 재생할 때 파일 전체를 디코딩한다. 같은 파일을 재생 중인 동안에는 디코딩 결과를 공유한다
			const ma_result Result{ma_sound_init_from_file_w(&AudioEngine, Resolved.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr, Sound)};
			if (Result != MA_SUCCESS) {
				MACAW_LOG(LogAudio, Warning, "[Audio] Failed to open '{}' ({})", Path, ma_result_description(Result));
				return false;
			}

			return true;
		}
	}

	struct UAudioSubsystem::FImpl {
		ma_engine mEngine{};
		bool mEngineReady{};
		// 재생 중인 한 번짜리 소리. 끝나면 Tick에서 정리한다
		std::vector<std::unique_ptr<ma_sound>> mOneShots{};
		// 멈출 때까지 반복하는 소리. 번호로 찾는다
		std::unordered_map<Uint32, std::unique_ptr<ma_sound>> mLoops{};
		Uint32 mNextLoopId{1};
		// 배경 음악의 반복 소리 번호(0이면 없음)와 그 곡의 경로
		Uint32 mMusicLoop{};
		Core::FString mMusicPath{};
	};

	UAudioSubsystem::UAudioSubsystem() = default;

	UAudioSubsystem::~UAudioSubsystem() = default;

	void UAudioSubsystem::Initialize() {
		Engine::UGameInstanceSubsystem::Initialize();

		mImpl = std::make_unique<FImpl>();

		const ma_result Result{ma_engine_init(nullptr, &mImpl->mEngine)};
		if (Result != MA_SUCCESS) {
			MACAW_LOG(LogAudio, Warning, "[Audio] Failed to start the audio device ({}); sounds are disabled", ma_result_description(Result));
			return;
		}

		mImpl->mEngineReady = true;
		ApplyMasterVolume();
	}

	void UAudioSubsystem::Deinitialize() {
		if (mImpl != nullptr) {
			for (auto& Sound : mImpl->mOneShots) {
				ma_sound_uninit(Sound.get());
			}
			mImpl->mOneShots.clear();

			for (auto& [Id, Sound] : mImpl->mLoops) {
				ma_sound_uninit(Sound.get());
			}
			mImpl->mLoops.clear();
			mImpl->mMusicLoop = 0;

			if (mImpl->mEngineReady) {
				ma_engine_uninit(&mImpl->mEngine);
				mImpl->mEngineReady = false;
			}

			mImpl.reset();
		}

		Engine::UGameInstanceSubsystem::Deinitialize();
	}

	void UAudioSubsystem::Tick(float DeltaTime) {
		Engine::UGameInstanceSubsystem::Tick(DeltaTime);

		if (mImpl == nullptr) {
			return;
		}

		std::erase_if(mImpl->mOneShots, [](std::unique_ptr<ma_sound>& Sound) {
			if (!ma_sound_at_end(Sound.get())) {
				return false;
			}

			ma_sound_uninit(Sound.get());
			return true;
		});
	}

	bool UAudioSubsystem::PlaySound2D(const Core::FString& Path, float Volume, float Pitch, float Pan) {
		if (mImpl == nullptr || !mImpl->mEngineReady) {
			return false;
		}

		auto Sound{std::make_unique<ma_sound>()};

		if (!InitSound(mImpl->mEngine, GetGameInstance(), Path, Sound.get())) {
			return false;
		}

		ma_sound_set_volume(Sound.get(), std::clamp(Volume, 0.0f, 1.0f));
		ma_sound_set_pitch(Sound.get(), std::isfinite(Pitch) ? std::clamp(Pitch, 0.1f, 4.0f) : 1.0f);
		ma_sound_set_pan(Sound.get(), std::isfinite(Pan) ? std::clamp(Pan, -1.0f, 1.0f) : 0.0f);

		if (ma_sound_start(Sound.get()) != MA_SUCCESS) {
			ma_sound_uninit(Sound.get());
			return false;
		}

		mImpl->mOneShots.push_back(std::move(Sound));
		return true;
	}

	Uint32 UAudioSubsystem::PlayLoop2D(const Core::FString& Path, float Volume) {
		if (mImpl == nullptr || !mImpl->mEngineReady) {
			return 0;
		}

		auto Sound{std::make_unique<ma_sound>()};

		if (!InitSound(mImpl->mEngine, GetGameInstance(), Path, Sound.get())) {
			return 0;
		}

		ma_sound_set_looping(Sound.get(), MA_TRUE);
		ma_sound_set_volume(Sound.get(), std::clamp(Volume, 0.0f, 1.0f));

		if (ma_sound_start(Sound.get()) != MA_SUCCESS) {
			ma_sound_uninit(Sound.get());
			return 0;
		}

		const Uint32 Id{mImpl->mNextLoopId++};
		mImpl->mLoops.emplace(Id, std::move(Sound));
		return Id;
	}

	void UAudioSubsystem::SetLoopVolume(Uint32 LoopId, float Volume) {
		if (mImpl == nullptr) {
			return;
		}

		if (const auto Found{mImpl->mLoops.find(LoopId)}; Found != mImpl->mLoops.end() && std::isfinite(Volume)) {
			ma_sound_set_volume(Found->second.get(), std::clamp(Volume, 0.0f, 1.0f));
		}
	}

	void UAudioSubsystem::StopLoop(Uint32 LoopId) {
		if (mImpl == nullptr) {
			return;
		}

		if (const auto Found{mImpl->mLoops.find(LoopId)}; Found != mImpl->mLoops.end()) {
			ma_sound_uninit(Found->second.get());
			mImpl->mLoops.erase(Found);
		}
	}

	void UAudioSubsystem::PlayMusic(const Core::FString& Path, float Volume) {
		if (mImpl == nullptr) {
			return;
		}

		if (mImpl->mMusicLoop != 0 && mImpl->mMusicPath == Path && mImpl->mLoops.contains(mImpl->mMusicLoop)) {
			SetLoopVolume(mImpl->mMusicLoop, Volume);
			return;
		}

		StopMusic();
		mImpl->mMusicLoop = PlayLoop2D(Path, Volume);
		mImpl->mMusicPath = mImpl->mMusicLoop != 0 ? Path : Core::FString{};
	}

	void UAudioSubsystem::SetMusicVolume(float Volume) {
		if (mImpl != nullptr) {
			SetLoopVolume(mImpl->mMusicLoop, Volume);
		}
	}

	void UAudioSubsystem::StopMusic() {
		if (mImpl == nullptr) {
			return;
		}

		StopLoop(mImpl->mMusicLoop);
		mImpl->mMusicLoop = 0;
		mImpl->mMusicPath = {};
	}

	void UAudioSubsystem::SetMasterVolume(float Volume) {
		mMasterVolume = std::isfinite(Volume) ? std::clamp(Volume, 0.0f, 1.0f) : mMasterVolume;
		ApplyMasterVolume();
	}

	float UAudioSubsystem::GetMasterVolume() const {
		return mMasterVolume;
	}

	void UAudioSubsystem::SetMuted(bool Muted) {
		mMuted = Muted;
		ApplyMasterVolume();
	}

	bool UAudioSubsystem::IsMuted() const {
		return mMuted;
	}

	void UAudioSubsystem::ApplyMasterVolume() {
		if (mImpl == nullptr || !mImpl->mEngineReady) {
			return;
		}

		ma_engine_set_volume(&mImpl->mEngine, mMuted ? 0.0f : mMasterVolume);
	}

}
