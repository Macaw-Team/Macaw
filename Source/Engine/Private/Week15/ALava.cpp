#include "Engine/Week15/ALava.h"

#include "Asset/FAssetManager.h"
#include "Asset/UMaterial.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ACharacter.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/Curves/FFloatCurveKey.h"
#include "Engine/GameLogic/AEscapeController.h"
#include "Engine/Particles/Module/UParticleModuleAcceleration.h"
#include "Engine/Particles/Module/UParticleModuleColorOverLife.h"
#include "Engine/Particles/Module/UParticleModuleLifetime.h"
#include "Engine/Particles/Module/UParticleModuleLocation.h"
#include "Engine/Particles/Module/UParticleModuleRequired.h"
#include "Engine/Particles/Module/UParticleModuleSize.h"
#include "Engine/Particles/Module/UParticleModuleSizeMultiplyLife.h"
#include "Engine/Particles/Module/UParticleModuleSpawn.h"
#include "Engine/Particles/Module/UParticleModuleVelocity.h"
#include "Engine/Particles/UParticleEmitter.h"
#include "Engine/Particles/UParticleLODLevel.h"
#include "Engine/Particles/UParticleSystem.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UStageClearSubsystem.h"
#include "Engine/Week15/UStageFailSubsystem.h"
#include "Engine/Week15/UWaveGridComponent.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogLava, Log, All);

		// 용암 표면 텍스처(ambientCG Lava004, CC0). 뒤에 _Color/_Emission/_NormalDX.jpg가 붙는다
		const Core::FString LavaTexturePrefix{"Lava/Lava004/Lava004"};

		// 발광 텍스처에 곱하는 세기. 0이면 발광 없이 맵의 조명만 받고, 1보다 크면 블룸으로 번진다
		constexpr float LavaEmissiveStrength{0.0f};

		// 불똥이 표면 1m²당 1초에 생기는 수
		constexpr float EmberRate{0.05f};
		// 불똥이 솟는 평균 속도(m/초)
		constexpr float EmberRiseSpeed{2.5f};
		// 불똥의 평균 크기(m)
		constexpr float EmberSize{0.15f};
		// 불똥 색에 곱하는 밝기. 1보다 크면 블룸으로 번진다
		constexpr float EmberBrightness{4.0f};
		// 불똥의 평균 수명(초)
		constexpr float EmberLifetime{1.4f};

		// 평균값에 곱해 불똥마다 다르게 뽑는 범위(최소 배율, 최대 배율)
		const FVector2 EmberLifetimeSpread{0.7f, 1.3f};
		const FVector2 EmberSizeSpread{0.6f, 1.4f};
		const FVector2 EmberRiseSpread{0.6f, 1.6f};
		// 생기는 높이 범위(m). 물결 마루 근처에서 생기게 한다
		const FVector2 EmberSpawnHeight{0.1f, 0.4f};
		// 옆으로 흩어지는 최대 속도(m/초)
		constexpr float EmberSideSpeed{0.4f};
		// 솟은 뒤 느려지게 하는 아래 방향 가속(m/초²)
		constexpr float EmberGravity{1.0f};
		// 수명 끝의 크기 배율
		constexpr float EmberEndSizeScale{0.3f};
		// 막 튀어나온 불똥과 식은 불똥의 색(밝기 1 기준)
		const FVector EmberHotColor{1.0f, 0.45f, 0.1f};
		const FVector EmberCoolColor{0.35f, 0.04f, 0.01f};

		// 튀는 불똥이 표면 1m²당 1초에 생기는 수
		constexpr float SparkRate{0.01f};
		// 튀는 불똥이 튀어오르는 평균 속도(m/초)
		constexpr float SparkLaunchSpeed{10.0f};
		// 튀는 불똥을 끌어내리는 중력(m/초²)
		constexpr float SparkGravity{20.0f};
		// 튀는 불똥의 평균 크기(m)
		constexpr float SparkSize{0.07f};
		// 튀는 불똥 색에 곱하는 밝기
		constexpr float SparkBrightness{8.0f};

		// 튀어오르는 속도에 곱해 불똥마다 다르게 뽑는 범위
		const FVector2 SparkLaunchSpread{0.75f, 1.25f};
		const FVector2 SparkSizeSpread{0.7f, 1.3f};
		// 옆으로 흩어지는 최대 속도(m/초). 포물선을 그리며 떨어지게 한다
		constexpr float SparkSideSpeed{1.2f};
		// 떨어지는 동안 줄어드는 크기 배율
		constexpr float SparkEndSizeScale{0.6f};
		// 막 튄 불똥과 떨어지는 불똥의 색(밝기 1 기준). 떠오르는 불똥보다 노랗다
		const FVector SparkHotColor{1.0f, 0.7f, 0.25f};
		const FVector SparkCoolColor{1.0f, 0.3f, 0.05f};

		Engine::FFloatCurveKey MakeCurveKey(float Time, float Value) {
			Engine::FFloatCurveKey Key{};
			Key.mTime = Time;
			Key.mValue = Value;

			return Key;
		}

		// 표면 전체에서 무작위로 생기는 불똥 에미터 하나의 설정
		struct FEmberEmitterDesc {
			const char* Name{};
			// 표면 전체에서 1초에 생기는 수
			float Rate{};
			FVector2 Lifetime{};
			FVector2 Size{};
			// 위 방향 시작 속도 범위(m/초)
			FVector2 UpSpeed{};
			float SideSpeed{};
			float Gravity{};
			FVector HotColor{};
			FVector CoolColor{};
			Core::TArray<Engine::FFloatCurveKey> AlphaCurve{};
			float EndSizeScale{1.0f};
		};

		std::unique_ptr<Engine::UParticleEmitter> BuildEmberEmitter(const FEmberEmitterDesc& Desc, float SizeX, float SizeY) {
			auto Level{Engine::UParticleLODLevel::CreateDefault()};

			// 최대 수명 동안 쌓일 수 있는 수보다 조금 넉넉하게 잡는다
			Level->GetRequiredModule()->SetMaxActiveParticles(static_cast<Uint32>(std::ceil(Desc.Rate * Desc.Lifetime.y * 1.2f)) + 16);
			Level->GetSpawnModule()->GetRate().mConstant = Desc.Rate;

			auto LifetimeModule{CoreUObject::NewObject<Engine::UParticleModuleLifetime>()};
			Engine::FFloatDistribution& LifetimeValue{LifetimeModule->GetLifetime()};
			LifetimeValue.mMode = Engine::EDistributionMode::Uniform;
			LifetimeValue.mMinValue = Desc.Lifetime.x;
			LifetimeValue.mMaxValue = Desc.Lifetime.y;
			Level->AddModule(std::move(LifetimeModule));

			// 표면 전체에서 무작위로 생긴다. 물결 마루 위에서 생기도록 조금 띄운다
			auto Location{CoreUObject::NewObject<Engine::UParticleModuleLocation>()};
			Engine::FVectorDistribution& LocationValue{Location->GetStartLocation()};
			LocationValue.mMode = Engine::EDistributionMode::Uniform;
			LocationValue.mMinValue = FVector{-0.5f * SizeX, -0.5f * SizeY, EmberSpawnHeight.x};
			LocationValue.mMaxValue = FVector{0.5f * SizeX, 0.5f * SizeY, EmberSpawnHeight.y};
			Level->AddModule(std::move(Location));

			auto SizeModule{CoreUObject::NewObject<Engine::UParticleModuleSize>()};
			Engine::FVectorDistribution& SizeValue{SizeModule->GetStartSize()};
			SizeValue.mMode = Engine::EDistributionMode::Uniform;
			SizeValue.mMinValue = FVector{Desc.Size.x, Desc.Size.x, Desc.Size.x};
			SizeValue.mMaxValue = FVector{Desc.Size.y, Desc.Size.y, Desc.Size.y};
			Level->AddModule(std::move(SizeModule));

			auto Velocity{CoreUObject::NewObject<Engine::UParticleModuleVelocity>()};
			Engine::FVectorDistribution& VelocityValue{Velocity->GetStartVelocity()};
			VelocityValue.mMode = Engine::EDistributionMode::Uniform;
			VelocityValue.mMinValue = FVector{-Desc.SideSpeed, -Desc.SideSpeed, Desc.UpSpeed.x};
			VelocityValue.mMaxValue = FVector{Desc.SideSpeed, Desc.SideSpeed, Desc.UpSpeed.y};
			Level->AddModule(std::move(Velocity));

			auto Acceleration{CoreUObject::NewObject<Engine::UParticleModuleAcceleration>()};
			Acceleration->GetAcceleration().mConstant = FVector{0.0f, 0.0f, -Desc.Gravity};
			Level->AddModule(std::move(Acceleration));

			auto Color{CoreUObject::NewObject<Engine::UParticleModuleColorOverLife>()};
			Engine::FVectorDistribution& ColorValue{Color->GetColorOverLife()};
			ColorValue.mMode = Engine::EDistributionMode::Curve;
			ColorValue.mCurveKeysX = {MakeCurveKey(0.0f, Desc.HotColor.x), MakeCurveKey(1.0f, Desc.CoolColor.x)};
			ColorValue.mCurveKeysY = {MakeCurveKey(0.0f, Desc.HotColor.y), MakeCurveKey(1.0f, Desc.CoolColor.y)};
			ColorValue.mCurveKeysZ = {MakeCurveKey(0.0f, Desc.HotColor.z), MakeCurveKey(1.0f, Desc.CoolColor.z)};
			Engine::FFloatDistribution& AlphaValue{Color->GetAlphaOverLife()};
			AlphaValue.mMode = Engine::EDistributionMode::Curve;
			AlphaValue.mCurveKeys = Desc.AlphaCurve;
			Level->AddModule(std::move(Color));

			auto SizeByLife{CoreUObject::NewObject<Engine::UParticleModuleSizeMultiplyLife>()};
			Engine::FVectorDistribution& SizeByLifeValue{SizeByLife->GetLifeMultiplier()};
			SizeByLifeValue.mMode = Engine::EDistributionMode::Curve;
			SizeByLifeValue.mCurveKeysX = {MakeCurveKey(0.0f, 1.0f), MakeCurveKey(1.0f, Desc.EndSizeScale)};
			SizeByLifeValue.mCurveKeysY = SizeByLifeValue.mCurveKeysX;
			SizeByLifeValue.mCurveKeysZ = SizeByLifeValue.mCurveKeysX;
			Level->AddModule(std::move(SizeByLife));

			auto Emitter{CoreUObject::NewObject<Engine::UParticleEmitter>()};
			Emitter->SetName(Desc.Name);
			Emitter->AddLODLevel(std::move(Level));

			return Emitter;
		}
	}

	ALava::ALava() = default;

	ALava::~ALava() = default;

	bool ALava::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 충돌이 없는 격자라 플레이어와 군중이 표면 아래로 빠지고, 높이로 접촉을 판정한다
		std::unique_ptr<Engine::UWaveGridComponent> Surface{CoreUObject::NewObject<Engine::UWaveGridComponent>()};
		Surface->SetName("Surface");

		return AddComponent(std::move(Surface));
	}

	void ALava::BeginPlay() {
		Engine::AActor::BeginPlay();

		mStartZ = GetActorLocation().z;
		mRiseProgress = 0.0f;

		CreateEmberComponent();
	}

	void ALava::EndPlay() {
		// 템플릿(mEmberSystem)이 컴포넌트보다 먼저 사라지므로, 템플릿을 참조하는 파티클을 미리 비운다
		if (Engine::UParticleSystemComponent* Embers{mEmberComponent.Get()}) {
			Embers->ResetParticles();
		}

		// 용암이 사라지면 군중이 더는 빠지지 않게 끈다
		Engine::UWorld* World{GetWorld()};

		if (Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr}) {
			Crowd->SetKillHeight(-std::numeric_limits<float>::infinity());
		}

		Engine::AActor::EndPlay();
	}

	void ALava::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		UpdateSurfaceZ();
		UpdatePlayerRespawnZ();
		UpdateCrowdKillHeight();
		UpdateSurfaceMaterial();
		UpdateEmbers();
	}

	void ALava::CreateEmberComponent() {
		if (mEmberComponent.Get() != nullptr) {
			return;
		}

		std::unique_ptr<Engine::UParticleSystemComponent> Embers{CoreUObject::NewObject<Engine::UParticleSystemComponent>()};
		Embers->SetName("Embers");
		Engine::UParticleSystemComponent* EmbersPtr{Embers.get()};

		if (!AddComponent(std::move(Embers))) {
			MACAW_LOG(LogLava, Warning, "[Lava] Cannot add the ember particle component");
			return;
		}

		// 표면과 함께 올라가도록 표면에 붙인다
		// 붙이기만 해서는 위치가 옮겨지지 않으므로(부모가 움직인 만큼만 따라감) 표면 위치에서 시작시킨다
		Engine::UWaveGridComponent* Surface{GetSurfaceMesh()};
		EmbersPtr->SetAttachParent(Surface);

		if (Surface != nullptr) {
			EmbersPtr->SetTransform(Surface->GetTransform());
		}
		mEmberComponent = CoreUObject::MakeObjectRef(EmbersPtr);
	}

	void ALava::UpdateEmbers() {
		Engine::UParticleSystemComponent* Embers{mEmberComponent.Get()};
		const Engine::UWaveGridComponent* Surface{GetSurfaceMesh()};

		if (Embers == nullptr || Surface == nullptr) {
			return;
		}

		const Core::TStaticArray<float, 2> Key{Surface->GetSizeX(), Surface->GetSizeY()};

		// 컴포넌트가 다시 등록되면 템플릿이 비므로 그때도 다시 붙인다
		if (mEmberSystem != nullptr && Key == mEmberBuildKey && Embers->GetTemplate() == mEmberSystem.get()) {
			return;
		}

		std::unique_ptr<Engine::UParticleSystem> System{BuildEmberSystem()};

		if (!Embers->SetRuntimeTemplate(System.get())) {
			return;
		}

		// 컴포넌트가 새 템플릿으로 다시 시작한 뒤에 이전 템플릿을 놓는다
		mEmberSystem = std::move(System);
		mEmberBuildKey = Key;
	}

	std::unique_ptr<Engine::UParticleSystem> ALava::BuildEmberSystem() const {
		const Engine::UWaveGridComponent* Surface{GetSurfaceMesh()};
		const float SizeX{Surface != nullptr ? Surface->GetSizeX() : 1.0f};
		const float SizeY{Surface != nullptr ? Surface->GetSizeY() : 1.0f};

		// 천천히 떠오르며 식는 불똥. 약한 중력으로 점점 느려지고, 잠깐 나타났다가 끝에서 사라진다
		FEmberEmitterDesc Embers{};
		Embers.Name = "Embers";
		Embers.Rate = EmberRate * SizeX * SizeY;
		Embers.Lifetime = FVector2{EmberLifetime * EmberLifetimeSpread.x, EmberLifetime * EmberLifetimeSpread.y};
		Embers.Size = FVector2{EmberSize * EmberSizeSpread.x, EmberSize * EmberSizeSpread.y};
		Embers.UpSpeed = FVector2{EmberRiseSpeed * EmberRiseSpread.x, EmberRiseSpeed * EmberRiseSpread.y};
		Embers.SideSpeed = EmberSideSpeed;
		Embers.Gravity = EmberGravity;
		Embers.HotColor = EmberHotColor * EmberBrightness;
		Embers.CoolColor = EmberCoolColor * EmberBrightness;
		Embers.AlphaCurve = {MakeCurveKey(0.0f, 0.0f), MakeCurveKey(0.1f, 1.0f), MakeCurveKey(0.7f, 0.8f), MakeCurveKey(1.0f, 0.0f)};
		Embers.EndSizeScale = EmberEndSizeScale;

		// 빠르게 튀어올랐다가 중력으로 다시 떨어지는 불똥
		// 수명은 가장 빠른 불똥이 표면으로 돌아오는 시간에 맞춘다. 먼저 돌아온 불똥은 표면 아래로 들어가 가려진다
		const float SparkFlightSeconds{2.0f * SparkLaunchSpeed * SparkLaunchSpread.y / SparkGravity};

		FEmberEmitterDesc Sparks{};
		Sparks.Name = "Sparks";
		Sparks.Rate = SparkRate * SizeX * SizeY;
		Sparks.Lifetime = FVector2{SparkFlightSeconds, SparkFlightSeconds};
		Sparks.Size = FVector2{SparkSize * SparkSizeSpread.x, SparkSize * SparkSizeSpread.y};
		Sparks.UpSpeed = FVector2{SparkLaunchSpeed * SparkLaunchSpread.x, SparkLaunchSpeed * SparkLaunchSpread.y};
		Sparks.SideSpeed = SparkSideSpeed;
		Sparks.Gravity = SparkGravity;
		Sparks.HotColor = SparkHotColor * SparkBrightness;
		Sparks.CoolColor = SparkCoolColor * SparkBrightness;
		Sparks.AlphaCurve = {MakeCurveKey(0.0f, 1.0f), MakeCurveKey(0.8f, 1.0f), MakeCurveKey(1.0f, 0.0f)};
		Sparks.EndSizeScale = SparkEndSizeScale;

		auto System{CoreUObject::NewObject<Engine::UParticleSystem>()};
		System->SetName("LavaEmbers");
		System->AddEmitter(BuildEmberEmitter(Embers, SizeX, SizeY));
		System->AddEmitter(BuildEmberEmitter(Sparks, SizeX, SizeY));
		System->BuildEmitters();

		return System;
	}

	void ALava::UpdateSurfaceMaterial() {
		Engine::UWaveGridComponent* Surface{GetSurfaceMesh()};

		if (Surface == nullptr) {
			return;
		}

		if (Asset::UMaterial* Material{GetOrCreateMaterial()}) {
			Surface->SetRuntimeMaterial(Material);
		}
	}

	Asset::UMaterial* ALava::GetOrCreateMaterial() {
		// 텍스처를 못 읽었으면 매 Tick 다시 시도하며 경고를 쌓지 않는다
		if (mMaterial != nullptr || mMaterialFailed) {
			return mMaterial.get();
		}

		Engine::UWorld* World{GetWorld()};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			return nullptr;
		}

		auto Material{CoreUObject::NewObject<Asset::UMaterial>()};
		Material->SetName("LavaSurface");
		Material->SetBaseColorTexturePath(LavaTexturePrefix + "_Color.jpg");
		Material->SetEmissiveTexturePath(LavaTexturePrefix + "_Emission.jpg");
		Material->SetNormalMapTexturePath(LavaTexturePrefix + "_NormalDX.jpg");
		// 출렁이는 법선에 하이라이트가 반짝이지 않도록 반사광을 끈다
		Material->SetSpecularStrength(0.0f);
		Material->SetSpecularColor({0.0f, 0.0f, 0.0f, 1.0f});
		Material->SetEmissiveColor({LavaEmissiveStrength, LavaEmissiveStrength, LavaEmissiveStrength, 1.0f});

		Core::FString Error{};

		if (!Material->ResolveTexture(*Assets, Error)) {
			MACAW_LOG(LogLava, Warning, "[Lava] Cannot load the lava textures: {}", Error);
			mMaterialFailed = true;
			return nullptr;
		}

		mMaterial = std::move(Material);

		return mMaterial.get();
	}

	void ALava::UpdatePlayerRespawnZ() {
		Engine::UWorld* World{GetWorld()};
		Engine::AEscapeController* Controller{World != nullptr ? CoreUObject::Cast<Engine::AEscapeController>(World->GetFirstPlayerController()) : nullptr};

		if (Controller == nullptr) {
			return;
		}

		// 처음 만난 컨트롤러의 원래 값을 기억해 두고, 용암이 그보다 낮을 때는 원래 값을 유지한다
		if (Controller != mPlayerController.Get()) {
			mPlayerController = CoreUObject::MakeObjectRef(Controller);
			mOriginalRespawnZ = Controller->GetRespawnZ();
		}

		// 용암에 닿으면 부활하지 않고 타 죽어 스테이지 실패다(UStageFailSubsystem이 발 높이로 판정한다)
		// 그래서 Respawn Z를 용암 높이로 올리지 않고, 맵 밖 낙하 판정만 원래 높이로 남긴다
		// 실패해 타 죽는 중에는 몸이 바닥 아래로 가라앉으므로 부활 판정을 아예 끈다(부활하면 연출이 끊긴다)
		const Engine::UStageFailSubsystem* StageFail{World->GetSubsystem<Engine::UStageFailSubsystem>()};
		const bool Failed{StageFail != nullptr && StageFail->IsStageFailed()};

		Controller->SetRespawnZ(Failed ? std::numeric_limits<float>::lowest() : mOriginalRespawnZ);
	}

	void ALava::UpdateCrowdKillHeight() {
		Engine::UWorld* World{GetWorld()};

		if (Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr}) {
			Crowd->SetKillHeight(GetSurfaceZ());
		}
	}

	void ALava::UpdateSurfaceZ() {
		const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(GetWorld())};

		if (Timer == nullptr) {
			return;
		}

		// 시작 지연이 지난 뒤부터 제한 시간이 끝날 때까지를 0~1로 나눈다
		const float RiseSeconds{Timer->GetTimeLimitSeconds() - mStartDelaySeconds};
		const float RiseElapsed{Timer->GetElapsedSeconds() - mStartDelaySeconds};

		if (RiseSeconds <= 0.0f) {
			mRiseProgress = Timer->IsExpired() ? 1.0f : 0.0f;
		} else {
			mRiseProgress = std::clamp(RiseElapsed / RiseSeconds, 0.0f, 1.0f);
		}

		FVector Location{GetActorLocation()};
		Location.z = mStartZ + mRiseHeight * mRiseProgress;
		SetActorLocation(Location);
	}

	float ALava::GetFootOffset(const Engine::APawn* Pawn) {
		const Engine::ACharacter* Character{CoreUObject::Cast<Engine::ACharacter>(Pawn)};
		const Engine::UCapsuleComponent* Capsule{Character != nullptr ? Character->GetCapsuleComponent() : nullptr};

		return Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight().GetBase() : 0.0f;
	}

	float ALava::GetRiseHeight() const {
		return mRiseHeight;
	}

	bool ALava::SetRiseHeight(float Height) {
		if (!std::isfinite(Height) || Height < 0.0f) {
			return false;
		}

		mRiseHeight = Height;

		return true;
	}

	float ALava::GetStartDelaySeconds() const {
		return mStartDelaySeconds;
	}

	bool ALava::SetStartDelaySeconds(float Seconds) {
		if (!std::isfinite(Seconds) || Seconds < 0.0f) {
			return false;
		}

		mStartDelaySeconds = Seconds;

		return true;
	}

	float ALava::GetStartZ() const {
		return mStartZ;
	}

	float ALava::GetSurfaceZ() const {
		return GetActorLocation().z;
	}

	float ALava::GetRiseProgress() const {
		return mRiseProgress;
	}

	Engine::UWaveGridComponent* ALava::GetSurfaceMesh() const {
		for (const auto& Component : GetComponents()) {
			if (Engine::UWaveGridComponent* Mesh{CoreUObject::Cast<Engine::UWaveGridComponent>(Component.get())}) {
				return Mesh;
			}
		}

		return nullptr;
	}

}
