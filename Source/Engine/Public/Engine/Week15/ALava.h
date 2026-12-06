#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"

#include <memory>

#include "ALava.generated.h"

namespace Asset {
	class UMaterial;
}

namespace Engine {

	class AEscapeController;
	class APawn;
	class UParticleSystem;
	class UParticleSystemComponent;
	class UWaveGridComponent;

	// Week15 스테이지에서 아래부터 차오르는 용암 평면
	// 배치한 높이에서 시작해, 시작 지연이 지난 뒤 AStageTimer의 제한 시간이 끝날 때까지 Rise Height만큼 일정하게 올라간다
	// 표면은 출렁이는 격자(UWaveGridComponent)이며, 맵을 덮는 크기는 액터 스케일 대신 Surface 컴포넌트의 Size X/Y로 정한다
	// 맵에 AStageTimer가 없으면 움직이지 않는다
	// 표면 머티리얼은 플레이 중에 Content/Lava의 텍스처로 만든다. 에디터에서는 Surface의 Material 설정이 보인다
	// 플레이 중에는 표면 전체에서 불똥 파티클이 솟아오른다
	// 플레이어의 발이 표면 아래로 내려가면 부활하지 않고 타 죽어 스테이지 실패다(UStageFailSubsystem). 클리어 연출 중에는 판정하지 않는다
	// AEscapeController의 Respawn Z는 올리지 않고 맵 밖 낙하용 원래 값을 둔다(실패 연출 중에는 부활을 끈다)
	// 군중은 발이 표면 아래로 내려가면 용암에 빠져 사라진다(UCrowdSubsystem::SetKillHeight)
	UCLASS()
	class ALava final : public Engine::AActor {
		GENERATED_BODY()

	public:
		ALava();
		~ALava() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void EndPlay() override;
		void Tick(float DeltaTime) override;

		float GetRiseHeight() const;
		bool SetRiseHeight(float Height);

		float GetStartDelaySeconds() const;
		bool SetStartDelaySeconds(float Seconds);

		// 플레이 시작 때 배치된 표면의 월드 Z
		float GetStartZ() const;
		// 현재 용암 표면의 월드 Z
		float GetSurfaceZ() const;
		// 0(시작 높이) ~ 1(끝 높이)
		float GetRiseProgress() const;

		Engine::UWaveGridComponent* GetSurfaceMesh() const;

		// 폰 위치(캡슐 중심)에서 발까지의 거리(m). 캡슐이 없는 폰은 0
		static float GetFootOffset(const Engine::APawn* Pawn);

	private:
		void UpdateSurfaceZ();
		// 용암 머티리얼을 표면에 붙인다
		void UpdateSurfaceMaterial();
		Asset::UMaterial* GetOrCreateMaterial();
		// 불똥 파티클 컴포넌트를 처음 플레이 때 붙인다. 이미 배치된 액터에도 붙도록 기본 컴포넌트가 아니라 런타임에 만든다
		void CreateEmberComponent();
		// 표면 크기나 노브가 바뀌었으면 불똥 파티클 시스템을 다시 만들어 붙인다
		void UpdateEmbers();
		std::unique_ptr<Engine::UParticleSystem> BuildEmberSystem() const;
		// 컨트롤러의 Respawn Z를 원래 값(맵 밖 낙하)으로 둔다. 실패 연출 중에는 부활을 끈다
		void UpdatePlayerRespawnZ();
		// 군중에 용암 표면 높이를 넘긴다. 발이 표면 아래로 내려간 사람은 용암에 빠져 사라진다
		void UpdateCrowdKillHeight();

	private:
		// 제한 시간 동안 올라갈 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Lava", Getter = GetRiseHeight, Setter = SetRiseHeight)
		float mRiseHeight{10.0f};

		// 스테이지 시작 후 용암이 멈춰 있는 시간(초). 제한 시간보다 길면 끝날 때 한 번에 올라간다
		UPROPERTY(Edit, Serialize, Category = "Lava", Getter = GetStartDelaySeconds, Setter = SetStartDelaySeconds)
		float mStartDelaySeconds{};

		// 플레이 시작 때 배치된 높이
		float mStartZ{};
		float mRiseProgress{};

		// 용암이 덮어쓰기 전 컨트롤러에 설정돼 있던 Respawn Z(맵 밖 낙하 높이)
		CoreUObject::TObjectRef<Engine::AEscapeController> mPlayerController{};
		float mOriginalRespawnZ{};

		// Content/Lava의 텍스처로 플레이 중 처음 Tick에 만든다
		std::unique_ptr<Asset::UMaterial> mMaterial{};
		bool mMaterialFailed{};

		CoreUObject::TObjectRef<Engine::UParticleSystemComponent> mEmberComponent{};
		std::unique_ptr<Engine::UParticleSystem> mEmberSystem{};
		// 불똥 시스템을 만들 때 쓴 표면 크기. 달라지면 다시 만든다
		Core::TStaticArray<float, 2> mEmberBuildKey{};
	};

}
