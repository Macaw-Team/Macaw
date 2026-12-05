#include "Engine/Week15/AIntroCutsceneDirector.h"

#include "Asset/Sequence/ULevelSequence.h"
#include "Core/Input.h"
#include "Core/Literals/UnitLiterals.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ALevelSequenceActor.h"
#include "Engine/APawn.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UCameraShakeModifier.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/UTutorialRecordSubsystem.h"

#include <limits>

namespace Engine {

	namespace {
		// 문이 열려 부딪힐 때의 카메라 위치 흔들림(m)
		constexpr float ShakeLocation{1.5f};
		// 회전 흔들림(도)
		constexpr float ShakeRotation{2.2f};
		// 흔들림 길이(초)
		constexpr float ShakeDurationSeconds{0.65f};
		// 닫힌 문이 덜컹거리는 소리 크기
		constexpr float ThudVolume{0.7f};
		// 문이 부딪히는 소리 크기
		constexpr float SlamVolume{1.2f};

		// 카메라 흔들림의 빠르기
		constexpr float ShakeFrequencyHertz{18.0f};
	}

	AIntroCutsceneDirector::AIntroCutsceneDirector() = default;

	AIntroCutsceneDirector::~AIntroCutsceneDirector() = default;

	void AIntroCutsceneDirector::BeginPlay() {
		Engine::AActor::BeginPlay();

		mSequenceActor = {};
		mPhase = EPhase::Playing;
		mCrowdSpawned = false;
		mShaken = false;
		mThudCount = 0;
		mCutsceneActive = false;
	}

	void AIntroCutsceneDirector::EndPlay() {
		// 컷씬 도중에 맵을 벗어나도 조작이 잠긴 채 남지 않게 한다
		RestoreInput();

		Engine::AActor::EndPlay();
	}

	void AIntroCutsceneDirector::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (mPhase == EPhase::Finished || GetWorld() == nullptr) {
			return;
		}

		if (mPhase == EPhase::WaitingForHelp) {
			UpdatePlacementHelp(DeltaTime);

			return;
		}

		if (mCutsceneActive && IsSkipPressed()) {
			Skip();

			return;
		}

		if (mPhase == EPhase::Returning) {
			const Engine::APlayerCameraManager* CameraManager{GetWorld()->GetPlayerCameraManager()};

			if (CameraManager == nullptr || !CameraManager->IsBlending()) {
				FinishReturn();
			}

			return;
		}

		auto* SequenceActor{CoreUObject::Cast<Engine::ALevelSequenceActor>(mSequenceActor.Get())};

		if (SequenceActor == nullptr) {
			SequenceActor = FindSequenceActor();
			mSequenceActor = SequenceActor;
		}

		// 재생할 시퀀스가 없거나 재생하지 못했으면 컷씬 없이 바로 게임을 시작한다
		if (SequenceActor == nullptr || SequenceActor->GetPlayer().GetState() == Engine::ESequencePlayState::Stopped) {
			SpawnCrowds();
			ReturnToPlayerCamera();

			return;
		}

		BeginCutscene();

		const double Seconds{SequenceActor->GetPlayer().GetTick() / Asset::ULevelSequence::TicksPerSecond};

		if (Seconds >= mCrowdSpawnSeconds) {
			SpawnCrowds();
		}

		if ((mThudCount == 0 && Seconds >= mFirstThudSeconds) || (mThudCount == 1 && Seconds >= mSecondThudSeconds)) {
			++mThudCount;
			PlaySound(mThudSoundPath, ThudVolume);
		}

		if (!mShaken && Seconds >= mDoorSlamSeconds) {
			mShaken = true;
			ShakeCamera();
			PlaySound(mSlamSoundPath, SlamVolume);
		}
	}

	void AIntroCutsceneDirector::PlaySound(const Core::FString& Path, float Volume) const {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr && !Path.empty()) {
			Audio->PlaySound2D(Path, Volume);
		}
	}

	Engine::ALevelSequenceActor* AIntroCutsceneDirector::FindSequenceActor() const {
		for (const Engine::ULevel* Level : GetWorld()->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				if (auto* SequenceActor{CoreUObject::Cast<Engine::ALevelSequenceActor>(Actor.get())}) {
					return SequenceActor;
				}
			}
		}

		return nullptr;
	}

	void AIntroCutsceneDirector::SpawnCrowds() {
		if (mCrowdSpawned) {
			return;
		}

		mCrowdSpawned = true;

		for (const Engine::ULevel* Level : GetWorld()->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				auto* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())};

				if (Spawner != nullptr && Spawner->GetWaitSwitchTag().empty()) {
					Spawner->SpawnCrowd();
				}
			}
		}
	}

	void AIntroCutsceneDirector::ShakeCamera() {
		using namespace Core::Literals;

		Engine::APlayerCameraManager* CameraManager{GetWorld()->GetPlayerCameraManager()};
		Engine::UCameraShakeModifier* Shake{CameraManager != nullptr ? CameraManager->GetCameraShakeModifier() : nullptr};

		if (Shake == nullptr) {
			return;
		}

		const float Location{ShakeLocation};
		const float Rotation{ShakeRotation};
		const Core::FTime Duration{Core::FTime::FromBase(ShakeDurationSeconds)};

		// 처음에 가장 세게 흔들리고 길이 전체에 걸쳐 잦아든다
		Shake->StartShake(Duration, ShakeFrequencyHertz * 1_Hz, FVector{Location, Location, Location}, FVector{Rotation, Rotation, Rotation * 0.5f}, 0_deg, 0_s, Duration);
	}

	void AIntroCutsceneDirector::ReturnToPlayerCamera() {
		Engine::APlayerCameraManager* CameraManager{GetWorld()->GetPlayerCameraManager()};
		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (CameraManager == nullptr || Pawn == nullptr || !CameraManager->SetViewTargetWithBlend(Pawn, Core::FTime::FromBase(mReturnBlendSeconds), Engine::EViewTargetBlendFunction::Cubic)) {
			FinishReturn();

			return;
		}

		mPhase = EPhase::Returning;
	}

	void AIntroCutsceneDirector::UpdatePlacementHelp(float DeltaTime) {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Engine::UTutorialRecordSubsystem* Record{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>() : nullptr};

		if (Record != nullptr && Record->IsCommandPlacementHelpShown()) {
			mPhase = EPhase::Finished;

			return;
		}

		mPlacementHelpWaited += DeltaTime;

		if (mPlacementHelpWaited < mPlacementHelpDelaySeconds) {
			return;
		}

		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		auto* Hud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller != nullptr ? Controller->GetHUD() : nullptr)};

		// 게임 HUD가 없는 맵에는 띄울 곳이 없다
		if (Hud == nullptr) {
			mPhase = EPhase::Finished;

			return;
		}

		if (!Hud->OpenCommandPlacementHelp()) {
			return;
		}

		if (Record != nullptr) {
			Record->MarkCommandPlacementHelpShown();
		}

		mPhase = EPhase::Finished;
	}

	void AIntroCutsceneDirector::BeginCutscene() {
		if (mCutsceneActive) {
			return;
		}

		Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};

		if (Controller == nullptr) {
			return;
		}

		mCutsceneActive = true;
		mSavedInputMode = Controller->GetInputMode();
		Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);

		if (auto* GameplayHud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller->GetHUD())}) {
			GameplayHud->SetCutsceneMode(true);
		}
	}

	void AIntroCutsceneDirector::EndCutscene() {
		if (!mCutsceneActive) {
			return;
		}

		RestoreInput();

		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};

		if (auto* GameplayHud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller != nullptr ? Controller->GetHUD() : nullptr)}) {
			GameplayHud->SetCutsceneMode(false);
		}

		mCutsceneActive = false;
	}

	void AIntroCutsceneDirector::RestoreInput() {
		Engine::APlayerController* Controller{GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr};

		if (mCutsceneActive && Controller != nullptr) {
			Controller->SetInputMode(mSavedInputMode);
		}
	}

	bool AIntroCutsceneDirector::IsSkipPressed() const {
		const Core::FInput* Input{GetWorld()->GetFrameInput()};

		return Input != nullptr && (Input->WasPressed(Core::EKey::Space, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::Enter, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game));
	}

	void AIntroCutsceneDirector::Skip() {
		if (auto* SequenceActor{CoreUObject::Cast<Engine::ALevelSequenceActor>(mSequenceActor.Get())}) {
			Engine::FSequencePlayer& Player{SequenceActor->GetPlayer()};

			if (Player.GetState() != Engine::ESequencePlayState::Stopped) {
				// 끝 시간으로 제한되므로 문이 열리고 빛이 켜진 마지막 상태가 적용된다
				Player.Seek(std::numeric_limits<double>::max());
				Player.Stop();
			}
		}

		SpawnCrowds();
		mShaken = true;

		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Engine::APlayerCameraManager* CameraManager{GetWorld()->GetPlayerCameraManager()}) {
			if (Engine::UCameraShakeModifier* Shake{CameraManager->GetCameraShakeModifier()}) {
				Shake->StopAllShakes(true);
			}

			if (Pawn != nullptr) {
				CameraManager->SetViewTarget(Pawn);
			}
		}

		FinishReturn();
	}

	void AIntroCutsceneDirector::FinishReturn() {
		mPhase = EPhase::WaitingForHelp;
		mPlacementHelpWaited = 0.0f;
		EndCutscene();

		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Pawn == nullptr) {
			return;
		}

		// 컷씬 카메라가 월드의 활성 카메라로 남지 않도록 플레이어 카메라로 바꾼다
		for (const auto& Component : Pawn->GetComponents()) {
			if (auto* Camera{CoreUObject::Cast<Engine::UCameraComponent>(Component.get())}) {
				GetWorld()->SetActiveCamera(Camera);

				return;
			}
		}
	}

}
