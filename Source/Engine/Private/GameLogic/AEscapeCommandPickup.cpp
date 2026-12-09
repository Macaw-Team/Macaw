#include "Engine/GameLogic/AEscapeCommandPickup.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AGameplayHUD.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <cmath>
#include <utility>

namespace Engine {

	namespace {
		// 바닥 원과 빛줄기가 천천히 도는 속도(도/초)
		constexpr float IconSpinDegreesPerSecond{20.0f};

		// 명령별 기본 파티클(Tools/BuildPickupParticle.py). 바닥에 눕는 빛나는 원 + 빛줄기에,
		// 가운데 표시는 격자 명령과 같은 모양(점프 = 점, 높은 점프 = 안쪽 원)이라 무엇을 얻는지 알아봄
		const Core::FString& GetDefaultIconTemplatePath(Engine::EEscapeCommand Command) {
			static const Core::FString Jump{"Particles/Pickup/P_PickupJump.masset"};
			static const Core::FString HighJump{"Particles/Pickup/P_PickupHighJump.masset"};

			return Command == Engine::EEscapeCommand::HighJump ? HighJump : Jump;
		}
	}

	AEscapeCommandPickup::AEscapeCommandPickup() = default;

	AEscapeCommandPickup::~AEscapeCommandPickup() = default;

	bool AEscapeCommandPickup::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 줍기 범위. 캐릭터가 이 안에 있을 때만 F 로 주울 수 있음
		std::unique_ptr<Engine::UBoxComponent> TriggerBox{CoreUObject::NewObject<Engine::UBoxComponent>()};
		TriggerBox->SetName("TriggerBox");
		TriggerBox->SetBoxExtent({1.5f, 1.5f, 1.5f});
		TriggerBox->SetGenerateOverlapEvents(true);
		TriggerBox->SetHiddenInGame(true);
		TriggerBox->SetDrawOnlyIfSelected(false);
		TriggerBox->SetShapeColor({1.0f, 0.85f, 0.30f, 1.0f});
		Engine::UBoxComponent* TriggerBoxPtr{TriggerBox.get()};

		if (!AddComponent(std::move(TriggerBox))) {
			return false;
		}

		std::unique_ptr<Engine::UParticleSystemComponent> Icon{CoreUObject::NewObject<Engine::UParticleSystemComponent>()};
		Icon->SetName("IconParticle");
		Engine::UParticleSystemComponent* IconPtr{Icon.get()};

		if (!AddComponent(std::move(Icon))) {
			return false;
		}

		IconPtr->SetAttachParent(TriggerBoxPtr);
		mIconComponent = IconPtr;
		ApplyIconTemplate();
		ApplyIconTransform();

		return true;
	}

	void AEscapeCommandPickup::BeginPlay() {
		Engine::AActor::BeginPlay();

		mCollected = false;
		mElapsed = 0.0f;
		ApplyIconTemplate();
		ApplyIconTransform();

		if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
			mBeginOverlapHandle = TriggerBox->GetOnComponentBeginOverlap().AddDynamic(this, &Engine::AEscapeCommandPickup::HandleBeginOverlap);
			mEndOverlapHandle = TriggerBox->GetOnComponentEndOverlap().AddDynamic(this, &Engine::AEscapeCommandPickup::HandleEndOverlap);
		}
	}

	void AEscapeCommandPickup::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		mElapsed += DeltaTime;
		ApplyIconTransform();

		// 닿으면 자동으로 줍는다. 겹침 콜백 안에서 파괴하지 않도록 Tick에서 줍는다
		if (Engine::AEscapeCharacter* Character{mOverlappingCharacter.Get()}) {
			Collect(*Character);
		}
	}

	void AEscapeCommandPickup::EndPlay() {
		if (Engine::UBoxComponent* TriggerBox{GetTriggerBox()}) {
			if (mBeginOverlapHandle != 0) {
				TriggerBox->GetOnComponentBeginOverlap().Remove(mBeginOverlapHandle);
			}

			if (mEndOverlapHandle != 0) {
				TriggerBox->GetOnComponentEndOverlap().Remove(mEndOverlapHandle);
			}
		}

		mBeginOverlapHandle = {};
		mEndOverlapHandle = {};

		// 캐릭터가 사라진 아이템을 계속 기억하지 않게 알림
		if (Engine::AEscapeCharacter* Character{mOverlappingCharacter.Get()}) {
			Character->ClearNearbyPickup(this);
		}

		mOverlappingCharacter = nullptr;

		Engine::AActor::EndPlay();
	}

	bool AEscapeCommandPickup::Collect(Engine::AEscapeCharacter& Character) {
		if (!mEnabled || mCollected || IsPendingDestroy() || mCommand == Engine::EEscapeCommand::None) {
			return false;
		}

		mCollected = true;
		Character.UnlockCommand(mCommand);
		Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::PickupCollect, 0.8f);

		// 설명 창은 HUD가 열 수 있을 때 띄운다
		const Engine::UWorld* World{GetWorld()};

		if (auto* Hud{CoreUObject::Cast<Engine::AGameplayHUD>(World != nullptr ? World->GetHUD() : nullptr)}) {
			Hud->NotifyPickupCollected(mCommand);
		}

		Character.ClearNearbyPickup(this);
		mOverlappingCharacter = nullptr;

		// 한 번 주우면 사라짐
		if (Engine::UParticleSystemComponent* Icon{GetIconComponent()}) {
			Icon->SetHiddenInGame(true);
		}

		Destroy();

		return true;
	}

	Engine::EEscapeCommand AEscapeCommandPickup::GetCommand() const {
		return mCommand;
	}

	bool AEscapeCommandPickup::SetCommand(Engine::EEscapeCommand Command) {
		if (Command == Engine::EEscapeCommand::None) {
			return false;
		}

		mCommand = Command;
		ApplyIconTemplate();

		return true;
	}

	const Core::FString& AEscapeCommandPickup::GetIconTemplatePath() const {
		return mIconTemplatePath;
	}

	bool AEscapeCommandPickup::SetIconTemplatePath(const Core::FString& Path) {
		mIconTemplatePath = Path;
		ApplyIconTemplate();

		return true;
	}

	float AEscapeCommandPickup::GetIconHeight() const {
		return mIconHeight;
	}

	bool AEscapeCommandPickup::SetIconHeight(float Height) {
		if (!std::isfinite(Height)) {
			return false;
		}

		mIconHeight = Height;
		ApplyIconTransform();

		return true;
	}

	bool AEscapeCommandPickup::IsPickupEnabled() const {
		return mEnabled;
	}

	bool AEscapeCommandPickup::SetPickupEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::UBoxComponent* AEscapeCommandPickup::GetTriggerBox() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UBoxComponent* Box{CoreUObject::Cast<Engine::UBoxComponent>(Component.get())}) {
				return Box;
			}
		}

		return nullptr;
	}

	Engine::UParticleSystemComponent* AEscapeCommandPickup::GetIconComponent() const {
		return mIconComponent.Get();
	}

	void AEscapeCommandPickup::HandleBeginOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent*) {
		if (!mEnabled || mCollected) {
			return;
		}

		Engine::AEscapeCharacter* Character{CoreUObject::Cast<Engine::AEscapeCharacter>(OtherActor)};

		if (Character == nullptr) {
			return;
		}

		// F 입력 없이 닿으면 Tick에서 줍는다
		mOverlappingCharacter = Character;
	}

	void AEscapeCommandPickup::HandleEndOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent*) {
		Engine::AEscapeCharacter* Character{CoreUObject::Cast<Engine::AEscapeCharacter>(OtherActor)};

		if (Character == nullptr) {
			return;
		}

		Character->ClearNearbyPickup(this);

		if (mOverlappingCharacter.Get() == Character) {
			mOverlappingCharacter = nullptr;
		}
	}

	Core::FString AEscapeCommandPickup::ResolveIconTemplatePath() const {
		return mIconTemplatePath.empty() ? GetDefaultIconTemplatePath(mCommand) : mIconTemplatePath;
	}

	void AEscapeCommandPickup::ApplyIconTemplate() {
		Engine::UParticleSystemComponent* Icon{GetIconComponent()};

		if (Icon == nullptr) {
			return;
		}

		const Core::FString TemplatePath{ResolveIconTemplatePath()};

		if (Icon->GetTemplatePath() != TemplatePath) {
			Icon->SetTemplatePath(TemplatePath);
		}
	}

	void AEscapeCommandPickup::ApplyIconTransform() {
		Engine::UParticleSystemComponent* Icon{GetIconComponent()};

		if (Icon == nullptr) {
			return;
		}

		// 파티클은 로컬 스페이스라 컴포넌트 위치/회전을 그대로 따라감. 바닥 바로 위에 눕혀 천천히 돌림
		const FTransform ActorTransform{GetActorTransform()};
		const float Yaw{std::fmod(mElapsed * IconSpinDegreesPerSecond, 360.0f)};
		const FVector Location{ActorTransform.mLocation + FVector{0.0f, 0.0f, mIconHeight}};

		Icon->SetTransform(FTransform{Location, FQuat{FRotator{0.0f, Yaw, 0.0f}}, FVector{1.0f, 1.0f, 1.0f}});
	}

}
