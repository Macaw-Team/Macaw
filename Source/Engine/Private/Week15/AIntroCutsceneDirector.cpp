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
#include "Engine/Crowd/CrowdTypes.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UCameraShakeModifier.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UCutsceneSubtitleWidget.h"
#include "Engine/Week15/UTutorialRecordSubsystem.h"

#include <algorithm>
#include <cmath>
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

		// 군중이 나오기 시작한 뒤 제자리에 멈추기까지의 시간(초)
		constexpr float CrowdHoldSeconds{4.0f};

		// 군중이 멈춘 뒤 띄우는 대사
		constexpr const char* CrowdSubtitleText{"용암이 차오르고 있어요! 어디로 가야 하죠?"};

		// 플레이어가 조작할 수 있게 된 뒤 군중이 이만큼(초) 서 있으면 어디에 명령을 놓을지 알려 주는 문구
		constexpr float CrowdHintDelaySeconds{5.0f};
		constexpr const char* CrowdHintText{"사람들의 위에 명령을 배치하세요"};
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
		mPlacementDemosReady = false;
		mArrowGhost = Engine::FArrowGhostPreview{};
		mHoldGroup = 0;
		mHoldPending = false;
		mHoldElapsed = 0.0f;
		mSubtitle = {};
		mTimerPausePending = true;
		mHoldHintElapsed = 0.0f;
		mTimerPaused = false;
	}

	void AIntroCutsceneDirector::EndPlay() {
		// 컷씬 도중에 맵을 벗어나도 조작이 잠긴 채 남지 않게 한다
		RestoreInput();
		// 월드가 종료되며 액터를 정리하므로 흐린 화살표는 참조만 비운다
		mArrowGhost.Forget();

		Engine::AActor::EndPlay();
	}

	void AIntroCutsceneDirector::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (GetWorld() == nullptr) {
			return;
		}

		// 플레이어가 군중을 움직이기 전까지 용암이 오르지 않게 타이머를 멈춰 둔다
		if (mTimerPausePending) {
			mTimerPausePending = false;
			SetStageTimerPaused(true);
		}

		// 대기 중인 군중 위에 화살표가 놓이면 풀어 준다
		UpdateCrowdHold(DeltaTime);

		// 안내 창을 띄운 뒤(또는 이미 본 뒤)에는 첫 화살표를 놓을 때까지 흐린 화살표를 미리 보여 준다
		if (mPhase == EPhase::Finished) {
			mArrowGhost.Update(*GetWorld());

			return;
		}

		PreloadPlacementHelp();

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

			// 군중이 멈출 때까지는 컷씬을 이어 간다(시퀀스의 마지막 화면이 유지된다)
			if (SequenceActor != nullptr && mHoldPending) {
				BeginCutscene();

				return;
			}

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

		// 군중이 문을 나선 뒤 잠시 지나면 제자리에 세운다
		mHoldPending = true;
		mHoldElapsed = 0.0f;
	}

	void AIntroCutsceneDirector::UpdateCrowdHold(float DeltaTime) {
		Engine::UWorld* World{GetWorld()};
		Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()};

		if (Crowd == nullptr || (!mHoldPending && mHoldGroup == 0)) {
			return;
		}

		if (mHoldPending) {
			mHoldElapsed += DeltaTime;

			if (mHoldElapsed < CrowdHoldSeconds) {
				return;
			}

			mHoldPending = false;
			const Uint32 HoldGroup{Crowd->AllocateHoldGroup()};

			if (HoldGroup != 0 && Crowd->HoldAllAgents(HoldGroup) > 0) {
				mHoldGroup = HoldGroup;
				if (mCutsceneActive) {
					ShowSubtitle(CrowdSubtitleText);
				}
			} else {
				// 세울 군중이 없으면 기다릴 이유가 없다
				SetStageTimerPaused(false);
			}

			return;
		}

		// 컷씬이 끝나고 안내 창이 닫힌 뒤(월드가 도는 동안)에만 센다
		if (mPhase == EPhase::Finished && mHoldHintElapsed < CrowdHintDelaySeconds) {
			mHoldHintElapsed += DeltaTime;

			if (mHoldHintElapsed >= CrowdHintDelaySeconds) {
				ShowSubtitle(CrowdHintText, false);
			}
		}

		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(World)};

		if (Grid == nullptr || !Grid->HasCells() || Grid->GetCommandCount() <= 0) {
			return;
		}

		// 서 있는 군중이 있는 칸에 명령이 놓이면 풀어 준다
		for (Int32 Z{}; Z < Grid->GetGridDepth(); ++Z) {
			for (Int32 Y{}; Y < Grid->GetGridHeight(); ++Y) {
				for (Int32 X{}; X < Grid->GetGridWidth(); ++X) {
					if (Grid->GetCommand({X, Y, Z}) == Engine::EEscapeCommand::None || Crowd->CountHeldAgentsInCell(mHoldGroup, X, Y, Z) == 0) {
						continue;
					}

					Crowd->ReleaseHoldGroup(mHoldGroup);
					mHoldGroup = 0;

					if (Engine::UCutsceneSubtitleWidget* Subtitle{mSubtitle.Get()}) {
						Subtitle->Hide();
					}

					SetStageTimerPaused(false);

					return;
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

	void AIntroCutsceneDirector::SetStageTimerPaused(bool Paused) {
		if (Paused == mTimerPaused) {
			return;
		}

		if (Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(GetWorld())}) {
			Timer->SetPaused(Paused);
			mTimerPaused = Paused;
		}
	}

	void AIntroCutsceneDirector::ShowSubtitle(const Core::FString& Text, bool Speech) {
		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		auto* Hud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller != nullptr ? Controller->GetHUD() : nullptr)};

		if (Hud == nullptr) {
			return;
		}

		// 컷씬 중에 만들어야 컷씬 중 숨기는 위젯에 들어가지 않는다. 컷씬이 끝난 뒤 만들어도 그대로 보인다
		Engine::UCutsceneSubtitleWidget* Subtitle{mSubtitle.Get()};

		if (Subtitle == nullptr) {
			Subtitle = Hud->CreateAndAddWidget<Engine::UCutsceneSubtitleWidget>();
			mSubtitle = CoreUObject::MakeObjectRef(Subtitle);
		}

		if (Subtitle != nullptr) {
			Subtitle->Show(Text, Speech);
		}
	}

	void AIntroCutsceneDirector::ReturnToPlayerCamera() {
		if (Engine::UCutsceneSubtitleWidget* Subtitle{mSubtitle.Get()}) {
			Subtitle->Hide();
		}

		Engine::APlayerCameraManager* CameraManager{GetWorld()->GetPlayerCameraManager()};
		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (CameraManager == nullptr || Pawn == nullptr || !CameraManager->SetViewTargetWithBlend(Pawn, Core::FTime::FromBase(mReturnBlendSeconds), Engine::EViewTargetBlendFunction::Cubic)) {
			FinishReturn();

			return;
		}

		mPhase = EPhase::Returning;
	}

	void AIntroCutsceneDirector::PreloadPlacementHelp() {
		if (mPlacementDemosReady) {
			return;
		}

		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		const Engine::UTutorialRecordSubsystem* Record{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UTutorialRecordSubsystem>() : nullptr};
		const Engine::APlayerController* Controller{GetWorld()->GetFirstPlayerController()};
		auto* Hud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller != nullptr ? Controller->GetHUD() : nullptr)};

		// 안내를 이미 보였으면 읽을 필요가 없다. HUD는 아직 없을 수 있어 다음 Tick에 다시 찾는다
		if (Record != nullptr && Record->IsCommandPlacementHelpShown()) {
			mPlacementDemosReady = true;

			return;
		}

		if (Hud != nullptr && !Hud->PreloadCommandPlacementHelp()) {
			mPlacementDemosReady = true;
		}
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
