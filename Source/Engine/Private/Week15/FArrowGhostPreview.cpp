#include "Engine/Week15/FArrowGhostPreview.h"

#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AParticleSystemActor.h"
#include "Engine/APlayerController.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/GameLogic/EEscapeDirection.h"
#include "Engine/UWorld.h"

#include <cmath>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogArrowGhost, Log, All);

		// P_Arrow의 투명도만 낮춘 파티클
		constexpr const char* GhostTemplatePath{"Particles/Arrow/P_ArrowGhost.masset"};

		constexpr float DegreesToRadians{3.14159265358979323846f / 180.0f};
	}

	FArrowGhostPreview::FArrowGhostPreview() = default;

	FArrowGhostPreview::~FArrowGhostPreview() = default;

	void FArrowGhostPreview::Update(Engine::UWorld& World) {
		if (mFinished) {
			return;
		}

		const Engine::APlayerController* Controller{World.GetFirstPlayerController()};
		auto* Character{CoreUObject::Cast<Engine::AEscapeCharacter>(Controller != nullptr ? Controller->GetPawn() : nullptr)};
		Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(&World)};

		if (Character == nullptr || Grid == nullptr || !Grid->HasCells()) {
			Hide();

			return;
		}

		// 처음 본 명령 수를 기억해 두고, 그보다 늘면 첫 화살표가 놓인 것이다
		if (!mInitialCountCaptured) {
			mInitialCommandCount = Grid->GetCommandCount();
			mInitialCountCaptured = true;
		}

		if (Grid->GetCommandCount() > mInitialCommandCount) {
			Destroy(World);

			return;
		}

		// 안내하는 명령은 방향 전환뿐이다. 다른 명령을 고르고 있으면 숨긴다
		if (Character->IsPlacingArrow() || Character->IsLavaDying() || Character->GetSelectedCommand() != Engine::EEscapeCommand::Turn) {
			Hide();

			return;
		}

		FVector Foot{Character->GetActorLocation()};

		if (const Engine::UCapsuleComponent* Capsule{Character->GetCapsuleComponent()}) {
			Foot.z -= Capsule->GetScaledCapsuleHalfHeight().GetBase();
		}

		Engine::FEscapeCellIndex Cell{};

		if (!Grid->FindBestCell(Foot, Character->GetMaxArrowPlaceDistance(), Cell) || Grid->GetCommand(Cell) != Engine::EEscapeCommand::None || !Grid->CanPlaceCommand(Cell)) {
			Hide();

			return;
		}

		Engine::UParticleSystemComponent* Component{AcquireComponent(World)};

		if (Component == nullptr) {
			return;
		}

		// 방향 없이 클릭을 떼면 카메라 정면 방향으로 놓이므로 같은 방향을 보인다
		const Engine::USpringArmComponent* Boom{Character->GetCameraBoom()};
		const float CameraYaw{Boom != nullptr ? Boom->GetControlRotation().yaw : FRotator{Character->GetActorTransform().mRotation}.yaw};
		const float Radians{CameraYaw * DegreesToRadians};
		Engine::EEscapeDirection Direction{Engine::EscapeDirection::FromVector(FVector{std::cos(Radians), std::sin(Radians), 0.0f})};

		if (Direction == Engine::EEscapeDirection::None) {
			Direction = Engine::EEscapeDirection::North;
		}

		// 놓인 화살표와 같은 높이와 방향으로 놓는다
		const FVector Location{Grid->GetCellCenter(Cell) + FVector{0.0f, 0.0f, Grid->GetArrowHeightOffset()}};
		const FRotator Rotation{0.0f, Engine::EscapeDirection::ToYaw(Direction), 0.0f};
		Component->SetTransform(FTransform{Location, FQuat{Rotation}, FVector{1.0f, 1.0f, 1.0f}});

		Show(*Component);
	}

	void FArrowGhostPreview::Destroy(Engine::UWorld& World) {
		mFinished = true;
		mShown = false;

		if (Engine::AActor* Actor{mActor.Get()}; Actor != nullptr && !Actor->IsPendingDestroy()) {
			World.DestroyActor(mActor);
		}

		mActor = {};
	}

	void FArrowGhostPreview::Forget() {
		mActor = {};
		mShown = false;
	}

	bool FArrowGhostPreview::IsFinished() const {
		return mFinished;
	}

	Engine::UParticleSystemComponent* FArrowGhostPreview::AcquireComponent(Engine::UWorld& World) {
		if (auto* Existing{CoreUObject::Cast<Engine::AParticleSystemActor>(mActor.Get())}; Existing != nullptr && !Existing->IsPendingDestroy()) {
			return Existing->GetParticleSystemComponent();
		}

		if (mSpawnFailed) {
			return nullptr;
		}

		auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(World.SpawnActor(Engine::AParticleSystemActor::StaticClass()))};
		Engine::UParticleSystemComponent* Component{Actor != nullptr ? Actor->GetParticleSystemComponent() : nullptr};

		if (Component == nullptr) {
			mSpawnFailed = true;
			MACAW_LOG(LogArrowGhost, Warning, "[ArrowGhost] Cannot spawn the ghost arrow particle actor");

			return nullptr;
		}

		Actor->SetName("ArrowGhost");
		Component->SetTemplatePath(GhostTemplatePath);

		if (Component->GetTemplate() == nullptr) {
			mSpawnFailed = true;
			MACAW_LOG(LogArrowGhost, Warning, "[ArrowGhost] Cannot load the particle '{}'", GhostTemplatePath);
			World.DestroyActor(CoreUObject::MakeObjectRef<Engine::AActor>(Actor));

			return nullptr;
		}

		mActor = CoreUObject::MakeObjectRef<Engine::AActor>(Actor);

		// 처음에는 숨긴 채로 둔다. 놓을 칸을 찾으면 Show가 켠다
		Component->DeactivateSystem();
		Component->ResetParticles();
		Component->SetHiddenInGame(true);
		mShown = false;

		return Component;
	}

	void FArrowGhostPreview::Show(Engine::UParticleSystemComponent& Component) {
		if (mShown) {
			return;
		}

		Component.SetHiddenInGame(false);
		Component.ActivateSystem(true);
		mShown = true;
	}

	void FArrowGhostPreview::Hide() {
		if (!mShown) {
			return;
		}

		mShown = false;

		auto* Actor{CoreUObject::Cast<Engine::AParticleSystemActor>(mActor.Get())};
		Engine::UParticleSystemComponent* Component{Actor != nullptr && !Actor->IsPendingDestroy() ? Actor->GetParticleSystemComponent() : nullptr};

		if (Component == nullptr) {
			return;
		}

		Component->DeactivateSystem();
		Component->ResetParticles();
		Component->SetHiddenInGame(true);
	}

}
