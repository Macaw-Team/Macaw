#include "Engine/GameLogic/AEscapeCheckpoint.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/APawn.h"
#include "Engine/Component/UArrowComponent.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/GameLogic/AEscapeController.h"
#include "Engine/UWorld.h"

#include <cmath>
#include <utility>

namespace Engine {

	AEscapeCheckpoint::AEscapeCheckpoint() = default;

	AEscapeCheckpoint::~AEscapeCheckpoint() = default;

	bool AEscapeCheckpoint::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		std::unique_ptr<Engine::UBoxComponent> TriggerBox{CoreUObject::NewObject<Engine::UBoxComponent>()};
		TriggerBox->SetName("TriggerBox");
		TriggerBox->SetBoxExtent({2.0f, 2.0f, 2.0f});
		TriggerBox->SetGenerateOverlapEvents(true);
		TriggerBox->SetHiddenInGame(true);
		TriggerBox->SetDrawOnlyIfSelected(false);
		TriggerBox->SetShapeColor({0.30f, 1.0f, 0.55f, 1.0f});
		Engine::UBoxComponent* TriggerBoxPtr{TriggerBox.get()};

		if (!AddComponent(std::move(TriggerBox))) {
			return false;
		}

		// 부활 시 바라볼 방향 표시
		std::unique_ptr<Engine::UArrowComponent> Arrow{CoreUObject::NewObject<Engine::UArrowComponent>()};
		Arrow->SetName("ArrowComponent");
		Arrow->SetArrowLength(1.5f);
		Arrow->SetArrowHeadSize(0.35f);
		Arrow->SetHiddenInGame(true);
		Arrow->SetShapeColor({0.30f, 1.0f, 0.55f, 1.0f});
		Engine::UArrowComponent* ArrowPtr{Arrow.get()};

		if (!AddComponent(std::move(Arrow))) {
			return false;
		}

		ArrowPtr->SetAttachParent(TriggerBoxPtr);
		mArrowComponent = ArrowPtr;

		return true;
	}

	void AEscapeCheckpoint::BeginPlay() {
		Engine::AActor::BeginPlay();

		if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
			mOverlapHandle = TriggerBox->GetOnComponentBeginOverlap().AddDynamic(this, &Engine::AEscapeCheckpoint::HandleBeginOverlap);
		}
	}

	void AEscapeCheckpoint::EndPlay() {
		if (mOverlapHandle != 0) {
			if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
				TriggerBox->GetOnComponentBeginOverlap().Remove(mOverlapHandle);
			}

			mOverlapHandle = {};
		}

		Engine::AActor::EndPlay();
	}

	FTransform AEscapeCheckpoint::GetRespawnTransform() const {
		const FTransform& ActorTransform{GetActorTransform()};

		// 체크포인트가 기울어져 있어도 캐릭터는 똑바로 서도록 Yaw만 사용
		const float Yaw{FRotator{ActorTransform.mRotation}.yaw};

		return FTransform{ActorTransform.mLocation + FVector{0.0f, 0.0f, mSpawnZOffset}, FQuat{FRotator{0.0f, Yaw, 0.0f}}, FVector{1.0f, 1.0f, 1.0f}};
	}

	Int32 AEscapeCheckpoint::GetOrder() const {
		return mOrder;
	}

	bool AEscapeCheckpoint::SetOrder(Int32 Order) {
		mOrder = Order;

		return true;
	}

	float AEscapeCheckpoint::GetSpawnZOffset() const {
		return mSpawnZOffset;
	}

	bool AEscapeCheckpoint::SetSpawnZOffset(float Offset) {
		if (!std::isfinite(Offset)) {
			return false;
		}

		mSpawnZOffset = Offset;

		return true;
	}

	bool AEscapeCheckpoint::IsCheckpointEnabled() const {
		return mEnabled;
	}

	bool AEscapeCheckpoint::SetCheckpointEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::UBoxComponent* AEscapeCheckpoint::GetTriggerBox() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UBoxComponent* Box{CoreUObject::Cast<Engine::UBoxComponent>(Component.get())}) {
				return Box;
			}
		}

		return nullptr;
	}

	Engine::UArrowComponent* AEscapeCheckpoint::GetArrowComponent() const {
		return mArrowComponent.Get();
	}

	void AEscapeCheckpoint::HandleBeginOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent*) {
		if (!mEnabled || OtherActor == nullptr) {
			return;
		}

		Engine::UWorld* World{GetWorld()};

		if (World == nullptr) {
			return;
		}

		// 플레이어가 빙의한 폰이 들어왔을 때만 그 컨트롤러에 체크포인트를 알림
		Engine::AEscapeController* Controller{CoreUObject::Cast<Engine::AEscapeController>(World->GetFirstPlayerController())};

		if (Controller == nullptr || Controller->GetPawn() != OtherActor) {
			return;
		}

		Controller->ActivateCheckpoint(this);
	}

}
