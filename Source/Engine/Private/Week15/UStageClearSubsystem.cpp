#include "Engine/Week15/UStageClearSubsystem.h"

#include "Core/Input.h"
#include "Core/Log/Log.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ACameraActor.h"
#include "Engine/APawn.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/EPlayerInputMode.h"
#include "Engine/EViewTargetBlendFunction.h"
#include "Engine/FWorldContext.h"
#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/UWorldSettings.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/AHUD.h"
#include "Engine/Week15/AMainMenuGameMode.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UFastForwardSubsystem.h"
#include "Engine/Week15/ULevelSelectOverlayWidget.h"
#include "Engine/Week15/AStageClearCameraArea.h"
#include "Engine/Week15/UStageClearBannerWidget.h"
#include "Engine/Week15/UVipRecordSubsystem.h"
#include "Engine/Week15/Week15Levels.h"
#include "CoreUObject/Reflection/NewObject.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogStageClear, Log, All);

		// 플레이어 시점에서 궤도 카메라로 블렌드하는 시간(초)
		constexpr float BlendSeconds{1.5f};
		// 공전 속도(도/초)
		constexpr float OrbitDegreesPerSecond{30.0f};
		// 수평면에서 내려다보는 각도(도)
		constexpr float ElevationDegrees{35.0f};
		// 맵 바운딩 구가 화면에 딱 맞는 거리에 곱하는 배율
		constexpr float DistanceScale{0.5f};

		constexpr float RadiansPerDegree{3.14159265358979f / 180.0f};
		// 플레이어 카메라를 얻지 못했을 때 쓰는 수직 시야각(도)
		constexpr float FallbackFieldOfViewDegrees{60.0f};
		// 너무 작은 맵에서도 카메라가 중심에 붙지 않도록 하는 최소 반지름
		constexpr float MinimumRadius{1.0f};
		// 스테이지 선택 오버레이를 다른 HUD 위젯보다 위에 둔다
		constexpr Int32 StageSelectZOrder{1000};
		// 클리어 배너는 다른 HUD 위젯보다 위, 스테이지 선택 오버레이보다 아래에 둔다
		constexpr Int32 BannerZOrder{900};
	}

	UStageClearSubsystem::UStageClearSubsystem() = default;

	UStageClearSubsystem::~UStageClearSubsystem() = default;

	void UStageClearSubsystem::Deinitialize() {
		// 월드가 종료되며 액터를 정리하므로 참조만 비운다
		mPhase = EPhase::Idle;
		mClearConditionHandled = false;
		mGoalHandled = false;
		mAwaitingLava = false;
		mOrbitCamera = {};
		mCameraArea = {};
		mStageSelect = {};
		mBanner = {};

		Engine::UWorldSubsystem::Deinitialize();
	}

	void UStageClearSubsystem::Tick(float DeltaTime) {
		Engine::UWorldSubsystem::Tick(DeltaTime);

		// 배속 중에도 공전은 원래 속도로 돈다
		const Engine::UWorld* TickWorld{GetWorld()};
		const Engine::UFastForwardSubsystem* FastForward{TickWorld != nullptr ? TickWorld->GetSubsystem<Engine::UFastForwardSubsystem>() : nullptr};
		const float TimeScale{FastForward != nullptr ? FastForward->GetScale() : 1.0f};
		const float Step{std::isfinite(DeltaTime) ? std::max(DeltaTime, 0.0f) / TimeScale : 0.0f};

		// TEMP: 골까지 가지 않고 클리어 연출을 확인하는 F9 트리거. 테스트가 끝나면 지운다
		if (mPhase == EPhase::Idle) {
			const Engine::UWorld* World{GetWorld()};
			const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

			// EKey에 F9가 없어 Win32 가상 키 코드(VK_F9)를 그대로 쓴다
			if (Input != nullptr && Input->WasPressed(static_cast<Core::EKey>(0x78), Core::EInputRoute::Game)) {
				StartStageClear();
			}
		}

		if (mAwaitingLava) {
			const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(GetWorld())};

			if (Timer == nullptr || Timer->IsExpired()) {
				mAwaitingLava = false;
				CommitVipRecord();
			}
		}

		if (mPhase == EPhase::Idle && !mGoalHandled && IsPlayerInGoal()) {
			mGoalHandled = StartStageClear();
		}

		if (mPhase == EPhase::Idle && !mClearConditionHandled && IsClearConditionMet()) {
			mClearConditionHandled = StartStageClear();
		}

		switch (mPhase) {
			case EPhase::Idle:
			case EPhase::Leaving:
				break;

			case EPhase::Requested:
				if (!BeginOrbit()) {
					Reset();
				}
				break;

			case EPhase::Blending:
			case EPhase::WaitingForInput:
			case EPhase::SelectingStage: {
				// 오버레이 뒤에서도 공전을 계속해 흐린 배경이 천천히 움직이게 한다
				mOrbitYawDegrees = std::fmod(mOrbitYawDegrees + OrbitDegreesPerSecond * Step, 360.0f);
				UpdateOrbitCamera();

				if (mPhase == EPhase::Blending) {
					const Engine::UWorld* World{GetWorld()};
					const Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

					if (CameraManager == nullptr || !CameraManager->IsBlending()) {
						mPhase = EPhase::WaitingForInput;
					}
				} else if (mPhase == EPhase::WaitingForInput && !mAwaitingLava) {
					if (WasContinuePressed()) {
						DismissBanner();

						if (OpenStageSelect()) {
							mPhase = EPhase::SelectingStage;
						} else {
							const Engine::UWorld* World{GetWorld()};
							const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};
							LeaveStage(WorldSettings != nullptr ? WorldSettings->GetDefaultTargetMap() : Core::FString{});
						}
					}
				}
				// SelectingStage에서는 오버레이가 직접 입력을 받아 스테이지를 옮긴다
				break;
			}
		}
	}

	bool UStageClearSubsystem::StartStageClear() {
		const Engine::UWorld* World{GetWorld()};

		if (mPhase != EPhase::Idle || World == nullptr || World->GetPlayState() != Engine::EWorldPlayState::Playing) {
			return false;
		}

		// 메인 메뉴는 스테이지가 아니므로 클리어 연출을 하지 않는다
		if (CoreUObject::Cast<Engine::AMainMenuGameMode>(World->GetAuthGameMode()) != nullptr) {
			return false;
		}

		mPhase = EPhase::Requested;

		const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)};
		mAwaitingLava = Timer != nullptr && !Timer->IsExpired();

		// 용암이 차오르는 동안에도 VIP 결과가 바뀌므로, 기다리는 경우에는 다 차오른 뒤에 남긴다
		if (!mAwaitingLava) {
			CommitVipRecord();
		}

		return true;
	}

	bool UStageClearSubsystem::IsStageClearActive() const {
		return mPhase != EPhase::Idle;
	}

	bool UStageClearSubsystem::IsAwaitingContinue() const {
		return mPhase == EPhase::WaitingForInput && !mAwaitingLava;
	}

	bool UStageClearSubsystem::IsAwaitingLava() const {
		return mAwaitingLava;
	}

	bool UStageClearSubsystem::IsPlayerInGoal() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerController* Controller{World != nullptr ? World->GetFirstPlayerController() : nullptr};
		const Engine::APawn* Pawn{Controller != nullptr ? Controller->GetPawn() : nullptr};

		if (Pawn == nullptr) {
			return false;
		}

		const FVector Location{Pawn->GetActorTransform().mLocation};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::AEscapeGoalVolume* Goal{CoreUObject::Cast<Engine::AEscapeGoalVolume>(Actor.get())};

				if (Goal == nullptr || Goal->IsPendingDestroy() || !Goal->IsGoalEnabled()) {
					continue;
				}

				const Engine::UBoxComponent* TriggerBox{Goal->GetTriggerBox()};

				if (TriggerBox == nullptr) {
					continue;
				}

				const FBox Bounds{TriggerBox->GetWorldBounds()};

				if (Location.x >= Bounds.mMinimum.x && Location.x <= Bounds.mMaximum.x &&
					Location.y >= Bounds.mMinimum.y && Location.y <= Bounds.mMaximum.y &&
					Location.z >= Bounds.mMinimum.z && Location.z <= Bounds.mMaximum.z) {
					return true;
				}
			}
		}

		return false;
	}

	void UStageClearSubsystem::CommitVipRecord() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

		if (Engine::UVipRecordSubsystem* Records{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UVipRecordSubsystem>() : nullptr}) {
			Records->CommitRun(World);
		}
	}

	bool UStageClearSubsystem::IsClearConditionMet() const {
		// 타이머가 있는 맵은 군중이 도착해도 끝나지 않고 제한 시간까지 계속한다
		if (const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(GetWorld())}) {
			return Timer->IsExpired();
		}

		return HasCrowdArrived();
	}

	bool UStageClearSubsystem::HasCrowdArrived() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		return Crowd != nullptr && Crowd->GetArrivedCount() > 0;
	}

	bool UStageClearSubsystem::BeginOrbit() {
		Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return false;
		}

		Engine::APlayerCameraManager* CameraManager{World->GetPlayerCameraManager()};

		if (CameraManager == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No player camera manager; cannot start the clear camera");
			return false;
		}

		float Radius{};
		Engine::AStageClearCameraArea* Area{Engine::AStageClearCameraArea::FindInWorld(World)};
		mCameraArea = CoreUObject::MakeObjectRef(Area);

		// 영역을 지정한 맵은 그 안에서 돌므로 맵 전체 크기를 구하지 않는다
		if (Area == nullptr && !ComputeMapBounds(mOrbitCenter, Radius)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No visible static mesh found; cannot frame the map");
			return false;
		}

		Engine::ACameraActor* Camera{CoreUObject::Cast<Engine::ACameraActor>(World->SpawnActor(Engine::ACameraActor::StaticClass()))};
		Engine::UCameraComponent* CameraComponent{Camera != nullptr ? Camera->GetCameraComponent() : nullptr};

		if (CameraComponent == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not spawn the orbit camera");
			return false;
		}

		mOrbitCamera = CoreUObject::MakeObjectRef(Camera);

		// 블렌드 중 시야각이 바뀌지 않도록 플레이어 카메라의 시야각을 그대로 쓴다
		float FieldOfViewDegrees{FallbackFieldOfViewDegrees};

		if (CameraManager->HasCameraCache()) {
			FieldOfViewDegrees = Core::Math::ToDegrees(CameraManager->GetFieldOfView());
			CameraComponent->SetFieldOfView(CameraManager->GetFieldOfView());
		}

		// 바운딩 구가 수직 시야각 안에 들어오는 거리. 가로 시야각은 보통 더 넓으므로 세로 기준으로 맞춘다
		const float HalfFieldOfView{std::clamp(FieldOfViewDegrees, 1.0f, 179.0f) * 0.5f * RadiansPerDegree};
		mFitDistance = std::max(Radius, MinimumRadius) / std::sin(HalfFieldOfView);

		// 플레이어가 보던 방향의 뒤쪽에서 공전을 시작해 블렌드가 자연스럽게 이어지게 한다
		const FRotator ViewRotation{CameraManager->GetCameraRotation()};
		mOrbitYawDegrees = std::fmod(ViewRotation.yaw + 180.0f, 360.0f);
		UpdateOrbitCamera();

		// 블렌드 시간은 월드 시간으로 흐르므로, 배속할 때는 그만큼 늘려 원래 속도로 보이게 한다
		const float BlendWorldSeconds{mAwaitingLava ? BlendSeconds * Engine::UFastForwardSubsystem::LavaRushScale : BlendSeconds};

		if (!CameraManager->SetViewTargetWithBlend(Camera, Core::FTime::FromBase(BlendWorldSeconds), Engine::EViewTargetBlendFunction::Cubic)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not blend to the orbit camera");
			return false;
		}

		// 캐릭터 조작을 막는다. 다음 스테이지는 새 컨트롤러로 시작하므로 되돌리지 않는다
		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetInputMode(Engine::EPlayerInputMode::UIOnly);
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};

		if (WorldSettings == nullptr || WorldSettings->GetDefaultTargetMap().empty()) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] WorldSettings has no DefaultTargetMap; input will not leave this stage");
		}

		ShowBanner();

		mPhase = EPhase::Blending;

		return true;
	}

	bool UStageClearSubsystem::ComputeMapBounds(FVector& OutCenter, float& OutRadius) const {
		const Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return false;
		}

		constexpr float Infinity{std::numeric_limits<float>::infinity()};
		FVector Minimum{Infinity, Infinity, Infinity};
		FVector Maximum{-Infinity, -Infinity, -Infinity};
		bool Found{};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					const Engine::UStaticMeshComponent* Mesh{CoreUObject::Cast<Engine::UStaticMeshComponent>(Component.get())};

					if (Mesh == nullptr || Mesh->IsHiddenInGame()) {
						continue;
					}

					const FBox Bounds{Mesh->GetWorldBounds()};

					if (!std::isfinite(Bounds.mMinimum.x) || !std::isfinite(Bounds.mMinimum.y) || !std::isfinite(Bounds.mMinimum.z) ||
						!std::isfinite(Bounds.mMaximum.x) || !std::isfinite(Bounds.mMaximum.y) || !std::isfinite(Bounds.mMaximum.z)) {
						continue;
					}

					Minimum = {std::min(Minimum.x, Bounds.mMinimum.x), std::min(Minimum.y, Bounds.mMinimum.y), std::min(Minimum.z, Bounds.mMinimum.z)};
					Maximum = {std::max(Maximum.x, Bounds.mMaximum.x), std::max(Maximum.y, Bounds.mMaximum.y), std::max(Maximum.z, Bounds.mMaximum.z)};
					Found = true;
				}
			}
		}

		if (!Found) {
			return false;
		}

		OutCenter = {(Minimum.x + Maximum.x) * 0.5f, (Minimum.y + Maximum.y) * 0.5f, (Minimum.z + Maximum.z) * 0.5f};

		const float HalfX{(Maximum.x - Minimum.x) * 0.5f};
		const float HalfY{(Maximum.y - Minimum.y) * 0.5f};
		const float HalfZ{(Maximum.z - Minimum.z) * 0.5f};
		OutRadius = std::sqrt(HalfX * HalfX + HalfY * HalfY + HalfZ * HalfZ);

		return true;
	}

	void UStageClearSubsystem::UpdateOrbitCamera() {
		Engine::ACameraActor* Camera{mOrbitCamera.Get()};

		if (Camera == nullptr || Camera->IsPendingDestroy()) {
			return;
		}

		if (const Engine::AStageClearCameraArea* Area{mCameraArea.Get()}) {
			FVector Location{};
			FRotator Rotation{};

			if (Area->GetCameraPose(mOrbitYawDegrees, Location, Rotation)) {
				FTransform AreaPose{};
				AreaPose.mLocation = Location;
				AreaPose.mRotation = Rotation.Quaternion();
				Camera->SetActorTransform(AreaPose);
			}

			return;
		}

		const float Distance{mFitDistance * DistanceScale};
		const float Elevation{ElevationDegrees * RadiansPerDegree};
		const float Yaw{mOrbitYawDegrees * RadiansPerDegree};

		// 중심에서 공전 방위각 방향으로 물러나 Elevation만큼 올라간 위치
		const FVector Offset{
			Distance * std::cos(Elevation) * std::cos(Yaw),
			Distance * std::cos(Elevation) * std::sin(Yaw),
			Distance * std::sin(Elevation)
		};

		FTransform Transform{};
		Transform.mLocation = {mOrbitCenter.x + Offset.x, mOrbitCenter.y + Offset.y, mOrbitCenter.z + Offset.z};
		// 전방이 +X인 회전에서 중심을 향하도록 방위는 반대쪽, 피치는 아래로 둔다
		Transform.mRotation = FRotator{-ElevationDegrees, mOrbitYawDegrees + 180.0f, 0.0f}.Quaternion();

		Camera->SetActorTransform(Transform);
	}

	bool UStageClearSubsystem::WasContinuePressed() const {
		const Engine::UWorld* World{GetWorld()};
		const Core::FInput* Input{World != nullptr ? World->GetFrameInput() : nullptr};

		if (Input == nullptr) {
			return false;
		}

		return Input->WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::Space, Core::EInputRoute::Game) ||
			Input->WasPressed(Core::EKey::Enter, Core::EInputRoute::Game);
	}

	void UStageClearSubsystem::ShowBanner() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		if (Hud == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No HUD; skipping the stage clear banner");
			return;
		}

		std::unique_ptr<Engine::UStageClearBannerWidget> Widget{CoreUObject::NewObject<Engine::UStageClearBannerWidget>()};

		if (Widget == nullptr) {
			return;
		}

		Engine::UStageClearBannerWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), BannerZOrder)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not add the stage clear banner to the HUD");
			return;
		}

		mBanner = CoreUObject::MakeObjectRef(RawWidget);
	}

	void UStageClearSubsystem::DismissBanner() {
		if (Engine::UStageClearBannerWidget* Banner{mBanner.Get()}) {
			Banner->Dismiss();
		}
	}

	bool UStageClearSubsystem::OpenStageSelect() {
		Engine::UWorld* World{GetWorld()};
		Engine::AHUD* Hud{World != nullptr ? World->GetHUD() : nullptr};

		if (Hud == nullptr) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No HUD; skipping the stage select overlay");
			return false;
		}

		std::unique_ptr<Engine::ULevelSelectOverlayWidget> Widget{CoreUObject::NewObject<Engine::ULevelSelectOverlayWidget>()};

		if (Widget == nullptr) {
			return false;
		}

		const Engine::UWorldSettings* WorldSettings{World->GetWorldSettings()};
		Widget->SetNextLevelIndex(WorldSettings != nullptr ? Engine::Week15::FindLevelIndex(WorldSettings->GetDefaultTargetMap()) : -1);

		// 위에 일시정지 메뉴가 떠 있는 동안에는 키 입력을 받지 않는다
		Widget->SetIgnoreInputWhilePaused(true);

		Engine::ULevelSelectOverlayWidget* RawWidget{Widget.get()};

		if (!Hud->AddWidget(std::move(Widget), StageSelectZOrder)) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Could not add the stage select overlay to the HUD");
			return false;
		}

		mStageSelect = CoreUObject::MakeObjectRef(RawWidget);

		// 오버레이를 마우스로 고를 수 있게 커서를 보인다. 다음 스테이지는 새 컨트롤러로 시작하므로 되돌리지 않는다
		if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}) {
			Controller->SetShowMouseCursor(true);
		}

		return true;
	}

	void UStageClearSubsystem::LeaveStage(const Core::FString& TargetScenePath) {
		Engine::UWorld* World{GetWorld()};
		const Engine::UWorldSettings* WorldSettings{World != nullptr ? World->GetWorldSettings() : nullptr};

		if (WorldSettings == nullptr || TargetScenePath.empty()) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] No target stage; staying on this stage");
			return;
		}

		Engine::FLevelTransitionRequest Request{};
		Request.mMode = WorldSettings->GetDefaultTransitionMode();
		Request.mTargetScenePath = TargetScenePath;

		Engine::UGameInstance* GameInstance{World->GetGameInstance()};
		Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		bool Accepted{};

		if (ScreenTransition != nullptr) {
			Accepted = ScreenTransition->StartWipeTransition(Request);
		} else {
			Accepted = World->RequestLevelTransitionWithConfig(Request);
		}

		if (!Accepted) {
			MACAW_LOG(LogStageClear, Warning, "[StageClear] Transition to '{}' was rejected", Request.mTargetScenePath);
			return;
		}

		mPhase = EPhase::Leaving;
	}

	void UStageClearSubsystem::Reset() {
		if (Engine::ACameraActor* Camera{mOrbitCamera.Get()}) {
			Camera->Destroy();
		}

		mOrbitCamera = {};
		mCameraArea = {};
		mAwaitingLava = false;
		mPhase = EPhase::Idle;
	}

}
