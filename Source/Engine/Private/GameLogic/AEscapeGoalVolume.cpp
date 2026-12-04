#include "Engine/GameLogic/AEscapeGoalVolume.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UBoxComponent.h"

#include <utility>

namespace Engine {

	AEscapeGoalVolume::AEscapeGoalVolume() = default;

	AEscapeGoalVolume::~AEscapeGoalVolume() = default;

	bool AEscapeGoalVolume::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		std::unique_ptr<Engine::UBoxComponent> TriggerBox{CoreUObject::NewObject<Engine::UBoxComponent>()};
		TriggerBox->SetName("TriggerBox");
		TriggerBox->SetBoxExtent({2.0f, 2.0f, 1.5f});
		TriggerBox->SetGenerateOverlapEvents(true);
		TriggerBox->SetHiddenInGame(true);
		TriggerBox->SetDrawOnlyIfSelected(false);
		TriggerBox->SetShapeColor({1.0f, 0.45f, 0.35f, 1.0f});

		return AddComponent(std::move(TriggerBox));
	}

	void AEscapeGoalVolume::BeginPlay() {
		Engine::AActor::BeginPlay();

		if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
			mOverlapHandle = TriggerBox->GetOnComponentBeginOverlap().AddDynamic(this, &Engine::AEscapeGoalVolume::HandleBeginOverlap);
		}
	}

	void AEscapeGoalVolume::EndPlay() {
		if (mOverlapHandle != 0) {
			if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
				TriggerBox->GetOnComponentBeginOverlap().Remove(mOverlapHandle);
			}

			mOverlapHandle = {};
		}

		Engine::AActor::EndPlay();
	}

	bool AEscapeGoalVolume::IsGoalEnabled() const {
		return mEnabled;
	}

	bool AEscapeGoalVolume::SetGoalEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::UBoxComponent* AEscapeGoalVolume::GetTriggerBox() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UBoxComponent* Box{CoreUObject::Cast<Engine::UBoxComponent>(Component.get())}) {
				return Box;
			}
		}

		return nullptr;
	}

	void AEscapeGoalVolume::HandleBeginOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent*) {
		if (!mEnabled || OtherActor == nullptr || OtherActor == this) {
			return;
		}

		// TODO: 골에 들어왔을 때의 처리(도착 인원 집계, 승리·패배 판정, 레벨 종료, 다음 레벨 이동)는 아직 정하지 않음
	}

}
