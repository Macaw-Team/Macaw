#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TDelegate.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "AEscapeCommandPickup.generated.h"

namespace Engine {

	class AEscapeCharacter;
	class UBoxComponent;
	class UParticleSystemComponent;
	class UPrimitiveComponent;

	// 맵에 놓는 명령 루트 아이템. 플레이어가 트리거 안에서 F 를 누르면 명령(점프, 높은 점프 …)을 얻고 사라짐.
	// Turn 은 처음부터 가진 명령이라 루트 아이템으로 둘 필요가 없음
	UCLASS()
	class AEscapeCommandPickup : public Engine::AActor {
		GENERATED_BODY()

	public:
		AEscapeCommandPickup();
		~AEscapeCommandPickup() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 캐릭터에게 명령을 주고 사라짐. 이미 주웠거나 꺼져 있으면 false
		bool Collect(Engine::AEscapeCharacter& Character);

		Engine::EEscapeCommand GetCommand() const;
		bool SetCommand(Engine::EEscapeCommand Command);

		const Core::FString& GetIconTemplatePath() const;
		bool SetIconTemplatePath(const Core::FString& Path);

		float GetIconHeight() const;
		bool SetIconHeight(float Height);

		bool IsPickupEnabled() const;
		bool SetPickupEnabled(bool Enabled);

		Engine::UBoxComponent* GetTriggerBox() const;
		Engine::UParticleSystemComponent* GetIconComponent() const;

	private:
		void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);
		void HandleEndOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);

		// 아이콘 파티클 템플릿: 지정한 경로가 없으면 명령에 맞는 기본 루트 파티클
		Core::FString ResolveIconTemplatePath() const;
		void ApplyIconTemplate();
		// 액터 위 IconHeight 에 눕혀 천천히 도는 아이콘 위치
		void ApplyIconTransform();

	private:
		// 주우면 얻는 명령. Turn 은 기본 보유라 보통 Jump / HighJump
		UPROPERTY(Edit, Serialize, Category = "Pickup", Getter = GetCommand, Setter = SetCommand)
		Engine::EEscapeCommand mCommand{Engine::EEscapeCommand::Jump};

		// 아이콘 파티클. 비우면 명령의 기본 파티클(Particles/Pickup/P_Pickup*)
		UPROPERTY(Edit, Serialize, Category = "Pickup", Meta = (AssetType = "ParticleSystem", EmptyLabel = "Command Default"), Getter = GetIconTemplatePath, Setter = SetIconTemplatePath)
		Core::FString mIconTemplatePath{};

		// 아이콘(바닥 원)이 액터 위치에서 뜨는 높이(m). 액터를 바닥에 두면 바닥과 겹쳐 깜빡이지 않을 만큼만 띄움
		UPROPERTY(Edit, Serialize, Category = "Pickup", Getter = GetIconHeight, Setter = SetIconHeight)
		float mIconHeight{0.05f};

		UPROPERTY(Edit, Serialize, Category = "Pickup", Getter = IsPickupEnabled, Setter = SetPickupEnabled)
		bool mEnabled{true};

		UPROPERTY(ReadOnly, Serialize, Category = "Components")
		CoreUObject::TObjectRef<Engine::UParticleSystemComponent> mIconComponent{};

		CoreUObject::FDelegateHandle mBeginOverlapHandle{};
		CoreUObject::FDelegateHandle mEndOverlapHandle{};
		CoreUObject::TObjectRef<Engine::AEscapeCharacter> mOverlappingCharacter{};
		float mElapsed{};
		bool mCollected{};
	};

}
