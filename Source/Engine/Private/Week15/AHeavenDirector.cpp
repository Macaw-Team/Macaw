#include "Engine/Week15/AHeavenDirector.h"

#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ACameraActor.h"
#include "Engine/AHUD.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/Crowd/FCrowdSettings.h"
#include "Engine/ULevel.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/UHeavenFadeWidget.h"
#include "Engine/Week15/UHeavenTransitionSubsystem.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogHeaven, Log, All);

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		constexpr float DegreesPerRadian{180.0f / 3.14159265358979f};
		// 흰 덮개는 다른 HUD 위젯보다 위에 둔다
		constexpr Int32 FadeZOrder{1500};
		// 배경음을 다시 틀 때 앞 소리의 끝과 겹치는 시간(초). 소리 파일은 반복 길이보다 이만큼 길다
		constexpr float AmbientOverlapSeconds{3.0f};
		// 로고 크기를 아직 모를 때 쓰는 높이(m). 160칸 × 0.5 m 로고는 약 32 m다
		constexpr float FallbackLogoHeight{32.0f};

		float SmoothStep(float T) {
			const float X{std::clamp(T, 0.0f, 1.0f)};
			return X * X * (3.0f - 2.0f * X);
		}

		FVector Lerp(const FVector& A, const FVector& B, float T) {
			return {A.x + (B.x - A.x) * T, A.y + (B.y - A.y) * T, A.z + (B.z - A.z) * T};
		}

		// From에서 To를 보는 회전. 전방이 +X다
		FRotator LookAt(const FVector& From, const FVector& To) {
			const float DX{To.x - From.x};
			const float DY{To.y - From.y};
			const float DZ{To.z - From.z};
			const float Horizontal{std::sqrt(DX * DX + DY * DY)};
			return FRotator{std::atan2(DZ, std::max(Horizontal, 0.0001f)) * DegreesPerRadian, std::atan2(DY, DX) * DegreesPerRadian, 0.0f};
		}
	}

	AHeavenDirector::AHeavenDirector() = default;

	AHeavenDirector::~AHeavenDirector() = default;

	bool AHeavenDirector::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 위치만 쓰는 액터: 이 자리가 로고의 기준점(가운데 아래)이다
		std::unique_ptr<Engine::USceneComponent> Root{CoreUObject::NewObject<Engine::USceneComponent>()};
		Root->SetName("Root");

		return AddComponent(std::move(Root));
	}

	void AHeavenDirector::BeginPlay() {
		Engine::AActor::BeginPlay();

		mStarted = false;
		mTime = 0.0f;
		mZoom = 1.0f;
		mZoomTarget = 1.0f;
	}

	void AHeavenDirector::EndPlay() {
		// 일시정지 메뉴로 다른 맵에 가도 조작이 잠긴 채 남지 않게 한다
		Engine::APlayerController* Controller{GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr};

		if (mInputLocked && Controller != nullptr) {
			Controller->SetInputMode(mSavedInputMode);
		}

		mInputLocked = false;

		Engine::AActor::EndPlay();
	}

	void AHeavenDirector::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (GetWorld() == nullptr) {
			return;
		}

		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, 0.1f) : 0.0f};

		if (!mStarted) {
			Begin();
		}

		mTime += Step;

		if (Engine::UHeavenFadeWidget* Fade{mFade.Get()}) {
			Fade->SetAmount(mFadeInSeconds > 0.0f ? 1.0f - mTime / mFadeInSeconds : 0.0f);
		}

		UpdateZoom(Step);
		UpdateCamera(Step);
		UpdateSounds(Step);
	}

	Uint32 AHeavenDirector::ReadRescued() const {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Core::FString Value{};

		if (GameInstance != nullptr && GameInstance->TryGetSessionValue(Engine::UHeavenTransitionSubsystem::RescuedSessionKey, Value) && !Value.empty()) {
			try {
				return static_cast<Uint32>(std::max(0LL, std::stoll(Value)));
			} catch (...) {
			}
		}

		return mPreviewRescued;
	}

	namespace {
		const Engine::ACrowdSpawner* FindLookSpawner(const Engine::UWorld* World) {
			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					if (Actor == nullptr || Actor->IsPendingDestroy()) {
						continue;
					}

					if (const auto* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())}) {
						return Spawner;
					}
				}
			}

			return nullptr;
		}
	}

	void AHeavenDirector::Begin() {
		mStarted = true;
		mAnchor = GetActorTransform().mLocation;

		Engine::UWorld* World{GetWorld()};
		const Uint32 Rescued{ReadRescued()};

		// 다음에 이 맵을 바로 열었을 때 예전 판의 인원을 쓰지 않도록 읽은 뒤 지운다
		if (Engine::UGameInstance* GameInstance{World->GetGameInstance()}) {
			GameInstance->RemoveSessionValue(Engine::UHeavenTransitionSubsystem::RescuedSessionKey);
		}

		// 군중: 걷는 사람 없이 로고만. 무작위 순서로 채우고, 날아가는 동안 빛 꼬리를 남긴다(몸은 사람으로 보이게 살짝만 빛난다)
		if (Engine::UCrowdSubsystem* Crowd{World->GetSubsystem<Engine::UCrowdSubsystem>()}) {
			Engine::FCrowdSettings& Settings{Crowd->GetSettings()};

			// 맵에 둔 스포너(사람은 만들지 않음)의 Settings를 겉모습 기준으로 빌린다: 캐릭터 방향, 로고 칸 수·간격, 사람 크기 등
			if (const Engine::ACrowdSpawner* Look{FindLookSpawner(World)}) {
				Settings = Look->GetSettings();
			}

			Settings.mOrbitShape = Engine::ECrowdOrbitShape::Logo;
			Settings.mLogoRandomOrder = true;
			Settings.mLogoYawDegrees = mLogoYawDegrees;
			Settings.mOrbitLift = mLogoLift;
			Settings.mOrbitFollowSpeed = mFlightFollowSpeed;
			Settings.mOrbitFlightGlow = mFlyerGlow;
			Settings.mOrbitArriveBlendDistance = mFlyerArriveDistance;
			Settings.mAscendColumnHaze = mLightColumnHaze;
			Settings.mAscendColumnMotes = mLightColumnMotes;
			Settings.mOrbitFlightTrail = true;
			Settings.mOrbitMaxMembers = std::max(Settings.mOrbitMaxMembers, Rescued);
			Settings.mShowcaseEnabled = true;

			if (Crowd->StartShowcase(mAnchor)) {
				const FVector Normal{GetLogoNormal()};
				const FVector From{mAnchor.x + Normal.x * mFlyerForward, mAnchor.y + Normal.y * mFlyerForward, mAnchor.z - mFlyerDepth};
				Crowd->QueueShowcaseFlyers(Rescued, From, mFlyerRadius, mFillSeconds);

				// 승천 빛줄기: 사람들이 나타나는 구름 아래부터 광장 높이까지 빛이 내려온다. 로고 앞은 가리지 않게 광장 위 6 m에서 끊는다
				if (mLightColumnHaze > 0 || mLightColumnMotes > 0) {
					const FVector Base{From.x, From.y, From.z - 10.0f};
					Crowd->AddLightColumn(Base, mAnchor.z + 6.0f - Base.z, mLightColumnRadius);
				}
			}
		}

		MACAW_LOG(LogHeaven, Log, "[Heaven] {} rescued people rise to the logo", Rescued);

		Engine::APlayerController* Controller{World->GetFirstPlayerController()};

		// 조작과 게임 HUD를 막는다(Esc 일시정지는 된다)
		if (Controller != nullptr) {
			mSavedInputMode = Controller->GetInputMode();
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
			mInputLocked = true;

			if (auto* GameplayHud{CoreUObject::Cast<Engine::AGameplayHUD>(Controller->GetHUD())}) {
				GameplayHud->SetCutsceneMode(true);
			}
		}

		// 연출 카메라
		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};

		if (Camera != nullptr) {
			mCamera = CoreUObject::MakeObjectRef(Camera);
			UpdateCamera(0.0f);

			if (Engine::APlayerCameraManager* CameraManager{World->GetPlayerCameraManager()}) {
				CameraManager->SetViewTarget(Camera);
			}

			if (Engine::UCameraComponent* Component{Camera->GetCameraComponent()}) {
				World->SetActiveCamera(Component);
			}
		} else {
			MACAW_LOG(LogHeaven, Warning, "[Heaven] Could not spawn the heaven camera");
		}

		// 마지막 스테이지의 흰 화면에서 이어지도록 흰빛으로 덮고 시작해 걷어 낸다
		if (Engine::AHUD* Hud{World->GetHUD()}) {
			std::unique_ptr<Engine::UHeavenFadeWidget> Widget{CoreUObject::NewObject<Engine::UHeavenFadeWidget>()};

			if (Widget != nullptr) {
				Widget->SetAmount(1.0f);
				Engine::UHeavenFadeWidget* RawWidget{Widget.get()};

				if (Hud->AddWidget(std::move(Widget), FadeZOrder)) {
					mFade = CoreUObject::MakeObjectRef(RawWidget);
				}
			}
		}

		PlaySound(mWindSoundPath, mWindVolume);
		PlaySound(mChoirSoundPath, mChoirVolume);
		mAmbientTimer = 0.0f;
	}

	FVector AHeavenDirector::GetLogoNormal() const {
		return {std::cos(mLogoYawDegrees * RadiansPerDegree), std::sin(mLogoYawDegrees * RadiansPerDegree), 0.0f};
	}

	FVector AHeavenDirector::GetLogoCenter() const {
		const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};
		FVector Center{};
		float Width{};
		float Height{};
		bool Logo{};

		if (Crowd != nullptr && Crowd->GetOrbitFocus(Center, Width, Height, Logo)) {
			return Center;
		}

		return {mAnchor.x, mAnchor.y, mAnchor.z + mLogoLift + FallbackLogoHeight * 0.5f};
	}

	void AHeavenDirector::UpdateZoom(float DeltaTime) {
		// 조작을 UI 전용으로 막으므로 게임 경로 휠이 0일 수 있다. 그때는 원본(애플리케이션) 경로 휠을 쓴다
		const Core::FInput* Input{GetWorld()->GetFrameInput()};
		float Wheel{};

		if (Input != nullptr) {
			Wheel = Input->GetMouseWheel(Core::EInputRoute::Game);

			if (Wheel == 0.0f) {
				Wheel = Input->GetMouseWheel(Core::EInputRoute::Application);
			}
		}

		if (Wheel != 0.0f && std::isfinite(Wheel)) {
			const float StepRatio{std::clamp(mZoomStep, 0.01f, 0.9f)};
			const float MinZoom{std::max(std::min(mMinZoom, mMaxZoom), 0.05f)};
			const float MaxZoom{std::max(mMinZoom, mMaxZoom)};
			mZoomTarget = std::clamp(mZoomTarget * std::pow(1.0f - StepRatio, Wheel), MinZoom, MaxZoom);
		}

		mZoom += (mZoomTarget - mZoom) * (1.0f - std::exp(-6.0f * DeltaTime));
	}

	void AHeavenDirector::UpdateCamera(float) {
		Engine::ACameraActor* Camera{mCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		const FVector Normal{GetLogoNormal()};
		const FVector Center{GetLogoCenter()};
		const float Back{mFlyerForward + 30.0f};

		// 1) 구름 아래: 무리가 나타나는 곳 앞에서 위를 올려다본다
		const FVector StartPos{mAnchor.x + Normal.x * Back, mAnchor.y + Normal.y * Back, mAnchor.z + mStartHeight};
		const FVector StartLook{mAnchor.x + Normal.x * mFlyerForward, mAnchor.y + Normal.y * mFlyerForward, mAnchor.z + mStartHeight + 40.0f};
		// 2) 구름을 뚫는 순간: 위의 로고 쪽을 본다
		const FVector CloudPos{StartPos.x, StartPos.y, mAnchor.z + mCloudHeight};
		// 3) 전경: 로고 정면에서 좌우로 천천히 흔들린다. 휠로 거리를 바꾼다
		const float Sway{mTime > mRiseSeconds + mRevealSeconds && mSwayPeriodSeconds > 0.0f ?
			std::sin((mTime - mRiseSeconds - mRevealSeconds) / mSwayPeriodSeconds * 6.28318530717959f) * mSwayDegrees * RadiansPerDegree : 0.0f};
		const float SwayCos{std::cos(Sway)};
		const float SwaySin{std::sin(Sway)};
		const FVector SwayNormal{Normal.x * SwayCos - Normal.y * SwaySin, Normal.x * SwaySin + Normal.y * SwayCos, 0.0f};
		const float Distance{mViewDistance * mZoom};
		const FVector FinalPos{Center.x + SwayNormal.x * Distance, Center.y + SwayNormal.y * Distance, Center.z + mViewHeight * mZoom};

		FVector Position{};
		FVector Look{};

		if (mTime < mRiseSeconds) {
			const float T{SmoothStep(mTime / std::max(mRiseSeconds, 0.01f))};
			Position = Lerp(StartPos, CloudPos, T);
			Look = Lerp(StartLook, Center, T * T);
		} else {
			const float T{SmoothStep((mTime - mRiseSeconds) / std::max(mRevealSeconds, 0.01f))};
			Position = Lerp(CloudPos, FinalPos, T);
			Look = Center;
		}

		FTransform Transform{};
		Transform.mLocation = Position;
		Transform.mRotation = LookAt(Position, Look).Quaternion();
		Camera->SetActorTransform(Transform);
	}

	void AHeavenDirector::UpdateSounds(float DeltaTime) {
		// 배경음: 반복 길이마다 다시 튼다
		mAmbientTimer += DeltaTime;

		if (mAmbientLoopSeconds > AmbientOverlapSeconds && mAmbientTimer >= mAmbientLoopSeconds - AmbientOverlapSeconds) {
			mAmbientTimer = 0.0f;
			PlaySound(mWindSoundPath, mWindVolume);
			PlaySound(mChoirSoundPath, mChoirVolume);
		}

		// 자리에 박힌 사람이 늘었으면 "띵". 많이 몰려도 초당 정해진 횟수까지만 낸다
		const Engine::UCrowdSubsystem* Crowd{GetWorld()->GetSubsystem<Engine::UCrowdSubsystem>()};

		if (Crowd == nullptr) {
			return;
		}

		const float MaxPerSecond{std::max(mDingMaxPerSecond, 0.0f)};
		mDingBudget = std::min(mDingBudget + MaxPerSecond * DeltaTime, std::max(MaxPerSecond * 0.25f, 1.0f));

		const Uint32 Seated{Crowd->GetOrbitSeatedCount()};

		if (Seated > mSeatedSeen && mDingBudget >= 1.0f) {
			mDingBudget -= 1.0f;
			PlaySound(mDingSoundPath, mDingVolume);
		}

		mSeatedSeen = Seated;
	}

	void AHeavenDirector::PlaySound(const Core::FString& Path, float Volume) const {
		const Engine::UGameInstance* GameInstance{GetWorld()->GetGameInstance()};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr && !Path.empty() && Volume > 0.0f) {
			Audio->PlaySound2D(Path, Volume);
		}
	}

}
