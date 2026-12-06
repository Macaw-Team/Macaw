#include "Engine/Week15/ACollapseDirector.h"

#include "Core/Literals/QuantityTypes.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Component/UAmbientLightComponent.h"
#include "Engine/Component/UDirectionalLightComponent.h"
#include "Engine/Component/UHeightFogComponent.h"
#include "Engine/Component/UParticleSystemComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/Curves/FFloatCurveKey.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/Particles/FParticleEmitterInstance.h"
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
#include "Engine/UCameraShakeModifier.h"
#include "Engine/UGameInstance.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/ALava.h"
#include "Engine/Week15/AStageTimer.h"
#include "Engine/Week15/UCollapseVignetteWidget.h"
#include "Engine/Week15/UStageClearSubsystem.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

using namespace Core::Literals;

namespace Engine {

	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogCollapse, Log, All);

		// 파티클 에미터 순서
		constexpr Index_t DustBigEmitter{0};
		constexpr Index_t DustSmallEmitter{1};
		constexpr Index_t FireEmitter{2};
		constexpr Index_t SparkEmitter{3};
		constexpr Index_t SmokeEmitter{4};

		// 쓰지 않는 조각을 숨겨 두는 곳. 격자 범위에서 아주 멀다
		constexpr float ParkOffset{20000.0f};

		// 떨어지는 조각의 중력(m/초²). 기둥은 커서 실제 중력에 가깝게 느리게 보이도록 따로 둔다
		constexpr float DebrisGravity{14.0f};
		constexpr float PillarGravity{9.8f};

		// 돌덩이 풀 크기
		constexpr Index_t RockPoolSize{24};
		// 클리어 순간 쏟아지는 돌덩이 수
		constexpr Int32 FinaleRockCount{18};

		// 지평선 기둥은 멀리 있어 흔들림·소리가 너무 작아지지 않게 기준 거리를 늘린다
		constexpr float PillarFalloffScale{2.5f};

		// 하늘색이 목표로 따라가는 속도(초당 진행도)
		constexpr float DoomFollowRate{0.25f};
		constexpr float FinaleDoomFollowRate{0.8f};

		// 카메라 흔들림 세기 1일 때의 진폭
		const FVector ShakeLocation{0.05f, 0.05f, 0.09f};
		const FVector ShakeRotation{0.8f, 0.6f, 0.7f};

		Engine::FFloatCurveKey MakeKey(float Time, float Value) {
			Engine::FFloatCurveKey Key{};
			Key.mTime = Time;
			Key.mValue = Value;

			return Key;
		}

		struct FRange {
			float x{};
			float y{};
		};

		// 스스로 뿜지 않고 ForceSpawn으로만 파티클을 넣는 에미터 하나의 모양
		struct FEmitterDesc {
			const char* Name{};
			Uint32 MaxParticles{};
			FRange Lifetime{};
			FVector LocationMin{};
			FVector LocationMax{};
			FVector VelocityMin{};
			FVector VelocityMax{};
			FRange Size{};
			float Gravity{};
			FVector StartColor{};
			FVector MidColor{};
			FVector EndColor{};
			Core::TArray<Engine::FFloatCurveKey> Alpha{};
			float EndSizeScale{1.0f};
		};

		std::unique_ptr<Engine::UParticleEmitter> BuildEmitter(const FEmitterDesc& Desc) {
			auto Level{Engine::UParticleLODLevel::CreateDefault()};

			// Rate 0, 반복 0(무한). 파티클은 Emit이 ForceSpawn으로 월드 좌표에 넣는다
			Level->GetRequiredModule()->SetMaxActiveParticles(Desc.MaxParticles);
			Level->GetRequiredModule()->SetEmitterLoops(0);
			Level->GetRequiredModule()->SetUseLocalSpace(false);
			Level->GetSpawnModule()->GetRate().mConstant = 0.0f;

			auto Lifetime{CoreUObject::NewObject<Engine::UParticleModuleLifetime>()};
			Engine::FFloatDistribution& LifetimeValue{Lifetime->GetLifetime()};
			LifetimeValue.mMode = Engine::EDistributionMode::Uniform;
			LifetimeValue.mMinValue = Desc.Lifetime.x;
			LifetimeValue.mMaxValue = Desc.Lifetime.y;
			Level->AddModule(std::move(Lifetime));

			auto Location{CoreUObject::NewObject<Engine::UParticleModuleLocation>()};
			Engine::FVectorDistribution& LocationValue{Location->GetStartLocation()};
			LocationValue.mMode = Engine::EDistributionMode::Uniform;
			LocationValue.mMinValue = Desc.LocationMin;
			LocationValue.mMaxValue = Desc.LocationMax;
			Level->AddModule(std::move(Location));

			auto Size{CoreUObject::NewObject<Engine::UParticleModuleSize>()};
			Engine::FVectorDistribution& SizeValue{Size->GetStartSize()};
			SizeValue.mMode = Engine::EDistributionMode::Uniform;
			SizeValue.mLockAxes = true;
			SizeValue.mMinValue = FVector{Desc.Size.x, Desc.Size.x, Desc.Size.x};
			SizeValue.mMaxValue = FVector{Desc.Size.y, Desc.Size.y, Desc.Size.y};
			Level->AddModule(std::move(Size));

			auto Velocity{CoreUObject::NewObject<Engine::UParticleModuleVelocity>()};
			Engine::FVectorDistribution& VelocityValue{Velocity->GetStartVelocity()};
			VelocityValue.mMode = Engine::EDistributionMode::Uniform;
			VelocityValue.mMinValue = Desc.VelocityMin;
			VelocityValue.mMaxValue = Desc.VelocityMax;
			Level->AddModule(std::move(Velocity));

			if (Desc.Gravity != 0.0f) {
				auto Acceleration{CoreUObject::NewObject<Engine::UParticleModuleAcceleration>()};
				Acceleration->GetAcceleration().mConstant = FVector{0.0f, 0.0f, -Desc.Gravity};
				Level->AddModule(std::move(Acceleration));
			}

			auto Color{CoreUObject::NewObject<Engine::UParticleModuleColorOverLife>()};
			Engine::FVectorDistribution& ColorValue{Color->GetColorOverLife()};
			ColorValue.mMode = Engine::EDistributionMode::Curve;
			ColorValue.mCurveKeysX = {MakeKey(0.0f, Desc.StartColor.x), MakeKey(0.5f, Desc.MidColor.x), MakeKey(1.0f, Desc.EndColor.x)};
			ColorValue.mCurveKeysY = {MakeKey(0.0f, Desc.StartColor.y), MakeKey(0.5f, Desc.MidColor.y), MakeKey(1.0f, Desc.EndColor.y)};
			ColorValue.mCurveKeysZ = {MakeKey(0.0f, Desc.StartColor.z), MakeKey(0.5f, Desc.MidColor.z), MakeKey(1.0f, Desc.EndColor.z)};
			Engine::FFloatDistribution& AlphaValue{Color->GetAlphaOverLife()};
			AlphaValue.mMode = Engine::EDistributionMode::Curve;
			AlphaValue.mCurveKeys = Desc.Alpha;
			Level->AddModule(std::move(Color));

			auto SizeByLife{CoreUObject::NewObject<Engine::UParticleModuleSizeMultiplyLife>()};
			Engine::FVectorDistribution& SizeByLifeValue{SizeByLife->GetLifeMultiplier()};
			SizeByLifeValue.mMode = Engine::EDistributionMode::Curve;
			SizeByLifeValue.mCurveKeysX = {MakeKey(0.0f, 1.0f), MakeKey(1.0f, Desc.EndSizeScale)};
			SizeByLifeValue.mCurveKeysY = SizeByLifeValue.mCurveKeysX;
			SizeByLifeValue.mCurveKeysZ = SizeByLifeValue.mCurveKeysX;
			Level->AddModule(std::move(SizeByLife));

			auto Emitter{CoreUObject::NewObject<Engine::UParticleEmitter>()};
			Emitter->SetName(Desc.Name);
			Emitter->AddLODLevel(std::move(Level));

			return Emitter;
		}

		float Lerp(float A, float B, float T) {
			return A + (B - A) * T;
		}

		FVector LerpVector(const FVector& A, const FVector& B, float T) {
			return FVector{Lerp(A.x, B.x, T), Lerp(A.y, B.y, T), Lerp(A.z, B.z, T)};
		}

		// XY 평면에서 길이 1로 만든다. 길이가 0이면 +X
		FVector FlatDirection(float X, float Y) {
			const float Length{std::sqrt(X * X + Y * Y)};

			return Length > 0.0001f ? FVector{X / Length, Y / Length, 0.0f} : FVector{1.0f, 0.0f, 0.0f};
		}
	}

	ACollapseDirector::ACollapseDirector() = default;

	ACollapseDirector::~ACollapseDirector() = default;

	bool ACollapseDirector::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		std::unique_ptr<Engine::USceneComponent> Root{CoreUObject::NewObject<Engine::USceneComponent>()};
		Root->SetName("Root");

		return AddComponent(std::move(Root));
	}

	void ACollapseDirector::BeginPlay() {
		Engine::AActor::BeginPlay();

		mSetupDone = false;
		mFinaleStarted = false;
		mElapsed = 0.0f;
		mDoom = 0.0f;
		mShownDoom = 0.0f;
		mStage = 1;
		mHeartbeatTimer = 0.0f;
		mHeartPulse = 0.0f;
		mVignetteAmount = 0.0f;
		mVignetteAttempts = 0;

		// 파티클 컴포넌트는 런타임에 붙인다(ALava 불똥과 같은 방식). 템플릿은 첫 Tick에 건다
		if (mEffects.Get() == nullptr) {
			std::unique_ptr<Engine::UParticleSystemComponent> Effects{CoreUObject::NewObject<Engine::UParticleSystemComponent>()};
			Effects->SetName("CollapseEffects");
			Engine::UParticleSystemComponent* EffectsPtr{Effects.get()};

			if (AddComponent(std::move(Effects))) {
				mEffects = CoreUObject::MakeObjectRef(EffectsPtr);
			} else {
				MACAW_LOG(LogCollapse, Warning, "[Collapse] Cannot add the particle component");
			}
		}
	}

	void ACollapseDirector::EndPlay() {
		// 템플릿이 컴포넌트보다 먼저 사라지므로 파티클을 먼저 비운다
		if (Engine::UParticleSystemComponent* Effects{mEffects.Get()}) {
			Effects->ResetParticles();
		}

		if (Engine::UCollapseVignetteWidget* Vignette{mVignette.Get()}) {
			Vignette->RemoveFromParent();
		}
		mVignette = CoreUObject::TObjectRef<Engine::UCollapseVignetteWidget>{};

		// 하늘·조명을 원래대로 돌린다
		if (mFog != nullptr) {
			mFog->SetFogInscatteringColor(FVector4{mFogStartColor.x, mFogStartColor.y, mFogStartColor.z, 1.0f});
			mFog->SetFogDensity(Core::FInverseLength::FromBase(mFogStartDensity));
		}

		for (const Engine::FCollapseLightState& Light : mLights) {
			if (Light.mLight != nullptr) {
				Light.mLight->SetLightColor(FVector4{Light.mColor.x, Light.mColor.y, Light.mColor.z, 1.0f});
				Light.mLight->SetIntensity(Light.mIntensity);
			}
		}

		mLights.clear();
		mFog = nullptr;

		Engine::AActor::EndPlay();
	}

	void ACollapseDirector::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		if (!std::isfinite(DeltaTime) || DeltaTime <= 0.0f) {
			return;
		}

		// 모든 액터의 BeginPlay(격자 칸 계산 포함)가 끝난 뒤에 장식을 만든다
		if (!mSetupDone) {
			SetupScene();
			mSetupDone = true;
		}

		EnsureEffects();
		UpdateProgress(DeltaTime);
		UpdateAtmosphere(DeltaTime);
		UpdateEvents(DeltaTime);
		UpdateDebris(DeltaTime);
		UpdateHeartbeat(DeltaTime);
		UpdateVignette(DeltaTime);
	}

	Int32 ACollapseDirector::GetStage() const {
		return mStage;
	}

	// ---------------------------------------------------------------- 준비

	void ACollapseDirector::SetupScene() {
		ReadPlayArea();
		CaptureAtmosphere();
		BuildPillars();
		BuildEdgeTiles();
		BuildRockPool();

		mPillarTimer = mCalmSeconds + 2.0f;
		mRockTimer = mCalmSeconds;
		mTileTimer = mCalmSeconds + 1.0f;

		MACAW_LOG(LogCollapse, Log, "[Collapse] Ready: {} pillars, {} edge tiles, {} rocks. Play area X {}~{} Y {}~{}",
				  mPillars.size(), mTileQueue.size(), mRocks.size(), mAreaMinX, mAreaMaxX, mAreaMinY, mAreaMaxY);
	}

	bool ACollapseDirector::ReadPlayArea() {
		Engine::UWorld* World{GetWorld()};

		if (const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(World)}) {
			const FVector Origin{Grid->GetGridOrigin()};
			const float CellSize{Grid->GetCellSize()};

			mAreaMinX = Origin.x;
			mAreaMinY = Origin.y;
			mAreaMaxX = Origin.x + CellSize * static_cast<float>(Grid->GetGridWidth());
			mAreaMaxY = Origin.y + CellSize * static_cast<float>(Grid->GetGridHeight());
			mAreaBottomZ = Origin.z;
			mAreaTopZ = Origin.z + Grid->GetLayerHeight() * static_cast<float>(Grid->GetGridDepth());
			mHasArea = true;
		} else {
			// 격자가 없는 맵은 이 액터 둘레 80 m를 플레이 구역으로 본다
			const FVector Location{GetActorLocation()};
			mAreaMinX = Location.x - 40.0f;
			mAreaMinY = Location.y - 40.0f;
			mAreaMaxX = Location.x + 40.0f;
			mAreaMaxY = Location.y + 40.0f;
			mAreaBottomZ = Location.z;
			mAreaTopZ = Location.z + 30.0f;
			mHasArea = false;
			MACAW_LOG(LogCollapse, Warning, "[Collapse] No AEscapeGrid in the map: using 80 m around the director as the play area");
		}

		mAreaCenter = FVector{0.5f * (mAreaMinX + mAreaMaxX), 0.5f * (mAreaMinY + mAreaMaxY), mAreaBottomZ};

		// 용암(있으면)의 시작 높이를 장식 높이의 기준으로 쓴다
		mLava = CoreUObject::TObjectRef<Engine::ALava>{};
		mLavaStartZ = mAreaBottomZ;

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Engine::ALava* Lava{CoreUObject::Cast<Engine::ALava>(Actor.get())}) {
					if (!Lava->IsPendingDestroy()) {
						mLava = CoreUObject::MakeObjectRef(Lava);
						mLavaStartZ = Lava->GetStartZ();
						break;
					}
				}
			}
		}

		return mHasArea;
	}

	void ACollapseDirector::CaptureAtmosphere() {
		mLights.clear();
		mFog = nullptr;

		const Engine::UWorld* World{GetWorld()};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				if (Actor == nullptr || Actor->IsPendingDestroy()) {
					continue;
				}

				for (const auto& Component : Actor->GetComponents()) {
					if (Engine::UHeightFogComponent* Fog{CoreUObject::Cast<Engine::UHeightFogComponent>(Component.get())}) {
						if (mFog == nullptr) {
							mFog = Fog;
							const FVector4& Color{Fog->GetFogInscatteringColor()};
							mFogStartColor = FVector{Color.x, Color.y, Color.z};
							mFogStartDensity = Fog->GetFogDensity().GetBase();
						}
						continue;
					}

					Engine::ULightComponentBase* Light{CoreUObject::Cast<Engine::UDirectionalLightComponent>(Component.get())};
					const bool Ambient{Light == nullptr};

					if (Light == nullptr) {
						Light = CoreUObject::Cast<Engine::UAmbientLightComponent>(Component.get());
					}

					if (Light == nullptr) {
						continue;
					}

					const FVector4& Color{Light->GetLightColor()};
					Engine::FCollapseLightState State{};
					State.mLight = Light;
					State.mColor = FVector{Color.x, Color.y, Color.z};
					State.mIntensity = Light->GetIntensity();
					State.mAmbient = Ambient;
					mLights.push_back(State);
				}
			}
		}
	}

	Engine::UStaticMeshComponent* ACollapseDirector::CreatePiece(const Core::FString& MaterialPath, const char* Name) {
		std::unique_ptr<Engine::UStaticMeshComponent> Mesh{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
		const std::string UniqueName{std::string{Name} + "_" + std::to_string(mDebris.size())};
		Mesh->SetName(UniqueName.c_str());
		// 기본 상자(1 m). 충돌을 끄고 그림자도 만들지 않는다(장식이 판정이나 플레이 구역 그림자에 끼지 않게)
		Mesh->SetPrimitiveType(Engine::EPrimitiveType::Cube);
		Mesh->SetCollisionEnabled(false);
		Mesh->SetCastShadow(false);
		Mesh->SetMaterialPath(MaterialPath);

		Engine::UStaticMeshComponent* MeshPtr{Mesh.get()};

		if (!AddComponent(std::move(Mesh))) {
			return nullptr;
		}

		return MeshPtr;
	}

	void ACollapseDirector::BuildPillars() {
		mPillars.clear();

		const Int32 Count{std::max(mPillarCount, 0)};
		const Int32 Segments{std::clamp(mPillarSegments, 1, 12)};
		// 발을 용암 아래로 묻어 떠 보이지 않게 한다
		const float FootDepth{8.0f};

		for (Int32 Index{}; Index < Count; ++Index) {
			// 고르게 나눈 방위에 조금씩 흔들어 둘러 세운다
			const float Angle{(static_cast<float>(Index) + RandomRange(-0.3f, 0.3f)) / static_cast<float>(Count) * 6.2831853f};
			const float Distance{RandomRange(mPillarDistanceMin, std::max(mPillarDistanceMin, mPillarDistanceMax))};
			const FVector Outward{std::cos(Angle), std::sin(Angle), 0.0f};
			const float Width{RandomRange(mPillarWidthMin, std::max(mPillarWidthMin, mPillarWidthMax))};
			const float Height{RandomRange(mPillarHeightMin, std::max(mPillarHeightMin, mPillarHeightMax)) + FootDepth};
			const FVector Base{mAreaCenter.x + Outward.x * Distance, mAreaCenter.y + Outward.y * Distance, mLavaStartZ - FootDepth};

			// 플레이 구역에 걸치는 기둥은 만들지 않는다
			if (IsCellArea(Base.x - Width, Base.y - Width, Base.x + Width, Base.y + Width)) {
				continue;
			}

			Engine::FCollapsePillar Pillar{};
			Pillar.mFirst = mDebris.size();
			Pillar.mBase = Base;
			Pillar.mOutward = Outward;
			Pillar.mWidth = Width;

			const float SegmentHeight{Height / static_cast<float>(Segments)};
			const float Yaw{RandomRange(0.0f, 90.0f)};

			for (Int32 Segment{}; Segment < Segments; ++Segment) {
				Engine::UStaticMeshComponent* Mesh{CreatePiece(mPillarMaterial, "CollapsePillar")};

				if (Mesh == nullptr) {
					break;
				}

				// 위로 갈수록 가늘고, 덩어리마다 조금씩 어긋나 바위산처럼 보이게 한다
				const float Taper{1.0f - 0.09f * static_cast<float>(Segment)};
				Engine::FCollapseDebris Debris{};
				Debris.mMesh = Mesh;
				Debris.mKind = Engine::ECollapseDebrisKind::PillarSegment;
				Debris.mPillar = static_cast<Int32>(mPillars.size());
				Debris.mOutward = Outward;
				Debris.mJitter = 0.35f;
				Debris.mScale = FVector{Width * Taper * RandomRange(0.85f, 1.1f), Width * Taper * RandomRange(0.85f, 1.1f), SegmentHeight * 1.02f};
				Debris.mRestLocation = FVector{Base.x + RandomRange(-0.06f, 0.06f) * Width, Base.y + RandomRange(-0.06f, 0.06f) * Width, Base.z + SegmentHeight * (static_cast<float>(Segment) + 0.5f)};
				Debris.mRestRotation = FVector{RandomRange(-2.0f, 2.0f), Yaw + RandomRange(-12.0f, 12.0f), RandomRange(-2.0f, 2.0f)};
				Debris.mLocation = Debris.mRestLocation;
				Debris.mRotation = Debris.mRestRotation;
				ApplyTransform(Debris);
				mDebris.push_back(Debris);
			}

			Pillar.mCount = mDebris.size() - Pillar.mFirst;

			if (Pillar.mCount > 0) {
				mPillars.push_back(Pillar);
			}
		}
	}

	void ACollapseDirector::BuildEdgeTiles() {
		mTileQueue.clear();

		const Int32 Rings{std::clamp(mEdgeRings, 0, 6)};
		const float Size{std::max(mEdgeTileSize, 0.5f)};
		const float Step{Size * 1.15f};

		for (Int32 Ring{}; Ring < Rings; ++Ring) {
			const float Expand{std::max(mEdgeMargin, 0.0f) + static_cast<float>(Ring) * Step + Size * 0.5f};
			const float MinX{mAreaMinX - Expand};
			const float MaxX{mAreaMaxX + Expand};
			const float MinY{mAreaMinY - Expand};
			const float MaxY{mAreaMaxY + Expand};

			// 플레이 구역을 둘러싼 사각 둘레의 자리들
			Core::TArray<FVector> Spots{};

			for (float X{MinX}; X <= MaxX + 0.01f; X += Step) {
				Spots.push_back(FVector{X, MinY, 0.0f});
				Spots.push_back(FVector{X, MaxY, 0.0f});
			}

			for (float Y{MinY + Step}; Y < MaxY - 0.01f; Y += Step) {
				Spots.push_back(FVector{MinX, Y, 0.0f});
				Spots.push_back(FVector{MaxX, Y, 0.0f});
			}

			Core::TArray<Index_t> RingTiles{};

			for (const FVector& Spot : Spots) {
				// 군데군데 비워 부서진 가장자리처럼 보이게 한다
				if (RandomRange(0.0f, 1.0f) < 0.15f) {
					continue;
				}

				const float TileSize{Size * RandomRange(0.7f, 1.0f)};
				const float Reach{TileSize * 0.75f};

				if (IsCellArea(Spot.x - Reach, Spot.y - Reach, Spot.x + Reach, Spot.y + Reach)) {
					continue;
				}

				Engine::UStaticMeshComponent* Mesh{CreatePiece(mEdgeMaterial, "CollapseEdge")};

				if (Mesh == nullptr) {
					break;
				}

				Engine::FCollapseDebris Debris{};
				Debris.mMesh = Mesh;
				Debris.mKind = Engine::ECollapseDebrisKind::EdgeTile;
				Debris.mOutward = FlatDirection(Spot.x - mAreaCenter.x, Spot.y - mAreaCenter.y);
				Debris.mJitter = 0.12f;
				Debris.mScale = FVector{TileSize, TileSize * RandomRange(0.8f, 1.1f), RandomRange(1.2f, 3.0f)};
				Debris.mRestLocation = FVector{Spot.x + RandomRange(-0.4f, 0.4f), Spot.y + RandomRange(-0.4f, 0.4f), mLavaStartZ + RandomRange(mEdgeHeightMin, std::max(mEdgeHeightMin, mEdgeHeightMax))};
				Debris.mRestRotation = FVector{RandomRange(-6.0f, 6.0f), RandomRange(0.0f, 90.0f), RandomRange(-6.0f, 6.0f)};
				Debris.mLocation = Debris.mRestLocation;
				Debris.mRotation = Debris.mRestRotation;
				ApplyTransform(Debris);

				RingTiles.push_back(mDebris.size());
				mDebris.push_back(Debris);
			}

			// 줄 안에서는 무작위 순서. 바깥 줄을 큐 뒤에 쌓아 먼저 무너지게 한다
			std::shuffle(RingTiles.begin(), RingTiles.end(), mRandom);
			mTileQueue.insert(mTileQueue.end(), RingTiles.begin(), RingTiles.end());
		}
	}

	void ACollapseDirector::BuildRockPool() {
		mRocks.clear();

		for (Index_t Index{}; Index < RockPoolSize; ++Index) {
			Engine::UStaticMeshComponent* Mesh{CreatePiece(mRockMaterial, "CollapseRock")};

			if (Mesh == nullptr) {
				break;
			}

			Engine::FCollapseDebris Debris{};
			Debris.mMesh = Mesh;
			Debris.mKind = Engine::ECollapseDebrisKind::Rock;
			Debris.mState = Engine::ECollapseDebrisState::Gone;
			Debris.mTrail = true;
			Park(Debris);

			mRocks.push_back(mDebris.size());
			mDebris.push_back(Debris);
		}
	}

	// ---------------------------------------------------------------- 진행

	void ACollapseDirector::UpdateProgress(float DeltaTime) {
		mElapsed += DeltaTime;

		Engine::UWorld* World{GetWorld()};

		if (const Engine::AStageTimer* Timer{Engine::AStageTimer::FindInWorld(World)}) {
			const float Progress{Timer->GetProgress()};
			mDoom = Progress;
			mStage = Progress >= mStage3Progress ? 3 : (Progress >= mStage2Progress ? 2 : 1);
		} else {
			const float End{std::max(mStage3Seconds * 1.4f, 1.0f)};
			mDoom = std::clamp(mElapsed / End, 0.0f, 1.0f);
			mStage = mElapsed >= mStage3Seconds ? 3 : (mElapsed >= mStage2Seconds ? 2 : 1);
		}

		const Engine::UStageClearSubsystem* StageClear{World->GetSubsystem<Engine::UStageClearSubsystem>()};

		if (mFinaleEnabled && !mFinaleStarted && StageClear != nullptr && StageClear->IsStageClearActive()) {
			StartFinale();
		}
	}

	void ACollapseDirector::UpdateAtmosphere(float DeltaTime) {
		const float Target{mFinaleStarted ? 1.0f : mDoom};
		const float Rate{(mFinaleStarted ? FinaleDoomFollowRate : DoomFollowRate) * DeltaTime};
		const float Previous{mShownDoom};

		mShownDoom = mShownDoom < Target ? std::min(mShownDoom + Rate, Target) : std::max(mShownDoom - Rate, Target);

		if (std::fabs(mShownDoom - Previous) < 0.0005f) {
			return;
		}

		// 천천히 시작해 끝에서 빨라지게 한다
		const float T{mShownDoom * mShownDoom * (3.0f - 2.0f * mShownDoom)};

		if (mFog != nullptr) {
			const FVector Color{LerpVector(mFogStartColor, mFogEndColor, T)};
			mFog->SetFogInscatteringColor(FVector4{Color.x, Color.y, Color.z, 1.0f});
			mFog->SetFogDensity(Core::FInverseLength::FromBase(mFogStartDensity * Lerp(1.0f, mFogDensityScale, T)));
		}

		for (const Engine::FCollapseLightState& Light : mLights) {
			if (Light.mLight == nullptr) {
				continue;
			}

			const FVector EndColor{Light.mAmbient ? mAmbientEndColor : mSunEndColor};
			const float EndScale{Light.mAmbient ? mAmbientIntensityScale : mSunIntensityScale};
			const FVector Color{LerpVector(Light.mColor, EndColor, T)};

			Light.mLight->SetLightColor(FVector4{Color.x, Color.y, Color.z, 1.0f});
			Light.mLight->SetIntensity(Light.mIntensity * Lerp(1.0f, EndScale, T));
		}
	}

	void ACollapseDirector::UpdateEvents(float DeltaTime) {
		// 클리어 순간 쏟아지는 돌덩이
		if (mFinaleRocks > 0) {
			mFinaleRockTimer -= DeltaTime;

			if (mFinaleRockTimer <= 0.0f) {
				DropRock();
				--mFinaleRocks;
				mFinaleRockTimer = RandomRange(0.1f, 0.25f);
			}
		}

		if (mFinaleStarted || mElapsed < mCalmSeconds) {
			return;
		}

		mPillarTimer -= DeltaTime;

		if (mPillarTimer <= 0.0f) {
			Core::TArray<Index_t> Standing{};

			for (Index_t Index{}; Index < mPillars.size(); ++Index) {
				if (!mPillars[Index].mCollapsed) {
					Standing.push_back(Index);
				}
			}

			if (!Standing.empty()) {
				const auto Pick{static_cast<Index_t>(RandomRange(0.0f, static_cast<float>(Standing.size()) - 0.001f))};
				CollapsePillar(Standing[Pick], 0.0f);
			}

			mPillarTimer = StageValue(mPillarInterval) * RandomRange(0.7f, 1.3f);
		}

		mRockTimer -= DeltaTime;

		if (mRockTimer <= 0.0f) {
			DropRock();
			mRockTimer = StageValue(mRockInterval) * RandomRange(0.6f, 1.4f);
		}

		mTileTimer -= DeltaTime;

		if (mTileTimer <= 0.0f) {
			CrumbleNextTile(0.0f);
			mTileTimer = StageValue(mEdgeInterval) * RandomRange(0.6f, 1.4f);
		}
	}

	void ACollapseDirector::StartFinale() {
		mFinaleStarted = true;

		// 남은 기둥을 모두 조금씩 어긋나게 무너뜨린다
		for (Index_t Index{}; Index < mPillars.size(); ++Index) {
			if (!mPillars[Index].mCollapsed) {
				CollapsePillar(Index, RandomRange(0.0f, 2.5f));
			}
		}

		// 남은 가장자리 파편을 바깥부터 차례로 떨어뜨린다
		float Delay{0.1f};

		while (CrumbleNextTile(Delay)) {
			Delay = std::min(Delay + 0.03f, 4.0f);
		}

		mFinaleRocks = FinaleRockCount;
		mFinaleRockTimer = 0.0f;

		PlayShake(1.6f, 3.0f, 8.0f);
		PlaySound(mImpactSound, 1.0f);
		PlaySound(mRumbleSound, 1.0f);

		MACAW_LOG(LogCollapse, Log, "[Collapse] Stage clear: final collapse");
	}

	// ---------------------------------------------------------------- 사건

	void ACollapseDirector::CollapsePillar(Index_t PillarIndex, float Delay) {
		if (PillarIndex >= mPillars.size()) {
			return;
		}

		Engine::FCollapsePillar& Pillar{mPillars[PillarIndex]};

		if (Pillar.mCollapsed) {
			return;
		}

		Pillar.mCollapsed = true;

		// 0.8초 흔들린 뒤 꼭대기 덩어리부터 차례로 떨어진다
		for (Index_t Offset{}; Offset < Pillar.mCount; ++Offset) {
			Engine::FCollapseDebris& Debris{mDebris[Pillar.mFirst + Offset]};
			const float FromTop{static_cast<float>(Pillar.mCount - 1 - Offset)};

			Debris.mState = Engine::ECollapseDebrisState::Warn;
			Debris.mTimer = Delay + 0.8f + FromTop * 0.18f;
		}
	}

	bool ACollapseDirector::CrumbleNextTile(float Delay) {
		while (!mTileQueue.empty()) {
			const Index_t Index{mTileQueue.back()};
			mTileQueue.pop_back();

			if (Index >= mDebris.size()) {
				continue;
			}

			Engine::FCollapseDebris& Debris{mDebris[Index]};

			// 이미 용암에 잠긴 파편은 건너뛴다
			if (Debris.mState != Engine::ECollapseDebrisState::Idle) {
				continue;
			}

			// 떨어지기 전 흔들리며 금이 간다(빛나는 머티리얼)
			Debris.mState = Engine::ECollapseDebrisState::Warn;
			Debris.mTimer = Delay + std::max(mEdgeWarnSeconds, 0.0f);

			if (Debris.mMesh != nullptr && !mCrackMaterial.empty()) {
				Debris.mMesh->SetMaterialPath(mCrackMaterial);
			}

			return true;
		}

		return false;
	}

	bool ACollapseDirector::DropRock() {
		for (const Index_t Index : mRocks) {
			Engine::FCollapseDebris& Rock{mDebris[Index]};

			if (Rock.mState != Engine::ECollapseDebrisState::Gone) {
				continue;
			}

			// 플레이 구역을 둘러싼 원 바깥에서 떨어뜨린다. 옆 속도는 바깥·옆쪽으로만 줘서 구역 안으로 들어오지 않는다
			const float HalfX{0.5f * (mAreaMaxX - mAreaMinX)};
			const float HalfY{0.5f * (mAreaMaxY - mAreaMinY)};
			const float Radius{std::sqrt(HalfX * HalfX + HalfY * HalfY) + RandomRange(mRockDistanceMin, std::max(mRockDistanceMin, mRockDistanceMax))};
			const float Angle{RandomRange(0.0f, 6.2831853f)};
			const FVector Outward{std::cos(Angle), std::sin(Angle), 0.0f};
			const FVector Side{-Outward.y, Outward.x, 0.0f};
			const float Size{RandomRange(mRockSizeMin, std::max(mRockSizeMin, mRockSizeMax))};
			const float SideSpeed{RandomRange(-4.0f, 4.0f)};
			const float OutSpeed{RandomRange(0.0f, 4.0f)};

			Rock.mScale = FVector{Size, Size * RandomRange(0.7f, 1.2f), Size * RandomRange(0.7f, 1.1f)};
			Rock.mLocation = FVector{mAreaCenter.x + Outward.x * Radius, mAreaCenter.y + Outward.y * Radius, mAreaTopZ + mRockSpawnHeight + RandomRange(-10.0f, 10.0f)};
			Rock.mRotation = FVector{RandomRange(0.0f, 90.0f), RandomRange(0.0f, 90.0f), RandomRange(0.0f, 90.0f)};
			Rock.mVelocity = FVector{Outward.x * OutSpeed + Side.x * SideSpeed, Outward.y * OutSpeed + Side.y * SideSpeed, -mRockFallSpeed};
			Rock.mSpin = FVector{RandomRange(-200.0f, 200.0f), RandomRange(-200.0f, 200.0f), RandomRange(-200.0f, 200.0f)};
			Rock.mOutward = Outward;
			Rock.mTimer = 0.0f;
			Rock.mState = Engine::ECollapseDebrisState::Fall;

			if (Rock.mMesh != nullptr) {
				Rock.mMesh->SetHiddenInGame(false);
			}

			ApplyTransform(Rock);

			return true;
		}

		return false;
	}

	void ACollapseDirector::StartFalling(Engine::FCollapseDebris& Debris) {
		Debris.mState = Engine::ECollapseDebrisState::Fall;
		Debris.mLocation = Debris.mRestLocation;
		Debris.mTimer = 0.0f;

		const FVector Side{-Debris.mOutward.y, Debris.mOutward.x, 0.0f};

		if (Debris.mKind == Engine::ECollapseDebrisKind::PillarSegment) {
			// 거대한 덩어리는 바깥으로 기울며 천천히 굴러떨어진다
			const float Out{RandomRange(1.5f, 5.0f)};
			const float Across{RandomRange(-1.5f, 1.5f)};
			Debris.mVelocity = FVector{Debris.mOutward.x * Out + Side.x * Across, Debris.mOutward.y * Out + Side.y * Across, 0.0f};
			Debris.mSpin = FVector{RandomRange(-35.0f, 35.0f), RandomRange(-10.0f, 10.0f), RandomRange(-35.0f, 35.0f)};

			// 꼭대기 덩어리가 떨어지기 시작할 때 기둥 붕괴 연출(먼지 기둥, 굉음, 흔들림)
			if (Debris.mPillar >= 0 && static_cast<Index_t>(Debris.mPillar) < mPillars.size()) {
				const Engine::FCollapsePillar& Pillar{mPillars[static_cast<Index_t>(Debris.mPillar)]};

				if (&Debris == &mDebris[Pillar.mFirst + Pillar.mCount - 1]) {
					const float LavaZ{GetLavaZ()};
					const float Half{Pillar.mWidth * 0.5f};

					for (Int32 Puff{}; Puff < 4; ++Puff) {
						Emit(DustBigEmitter, 10, FVector{Pillar.mBase.x + RandomRange(-Half, Half), Pillar.mBase.y + RandomRange(-Half, Half), LavaZ});
					}

					const float Near{Falloff(Pillar.mBase, mFalloffDistance * PillarFalloffScale)};
					PlaySound(mRumbleSound, 0.9f * Near);
					PlayShake(0.5f * Near * StageValue(FVector{0.7f, 1.0f, 1.4f}), 2.5f, 5.0f);
				}
			}
		} else {
			// 가장자리 파편은 바깥으로 살짝 밀리며 뒤집힌다
			const float Out{RandomRange(0.5f, 2.0f)};
			Debris.mVelocity = FVector{Debris.mOutward.x * Out, Debris.mOutward.y * Out, -RandomRange(0.0f, 1.0f)};
			Debris.mSpin = FVector{RandomRange(-90.0f, 90.0f), RandomRange(-30.0f, 30.0f), RandomRange(-90.0f, 90.0f)};

			Emit(DustSmallEmitter, 6, Debris.mRestLocation);

			const float Near{Falloff(Debris.mRestLocation, mFalloffDistance)};

			if (!mFinaleStarted || RandomRange(0.0f, 1.0f) < 0.15f) {
				PlaySound(mCrumbleSound, 0.6f * Near);
			}

			if (!mFinaleStarted) {
				PlayShake(0.25f * Near * StageValue(FVector{0.7f, 1.0f, 1.4f}), 0.5f, 14.0f);
			}
		}
	}

	void ACollapseDirector::OnDebrisLanded(Engine::FCollapseDebris& Debris) {
		const float LavaZ{GetLavaZ()};
		const FVector Splash{Debris.mLocation.x, Debris.mLocation.y, LavaZ};

		switch (Debris.mKind) {
		case Engine::ECollapseDebrisKind::Rock: {
			Emit(SparkEmitter, 40, Splash);
			Emit(DustSmallEmitter, 8, Splash);
			Emit(SmokeEmitter, 6, Splash);

			const float Near{Falloff(Splash, mFalloffDistance)};
			PlaySound(mImpactSound, 0.8f * Near);
			PlayShake(0.9f * Near * StageValue(FVector{0.7f, 1.0f, 1.4f}), 0.8f, 16.0f);
			break;
		}
		case Engine::ECollapseDebrisKind::PillarSegment: {
			Emit(DustBigEmitter, 6, Splash);
			Emit(SparkEmitter, 30, Splash);

			if (Debris.mPillar >= 0 && static_cast<Index_t>(Debris.mPillar) < mPillars.size()) {
				Engine::FCollapsePillar& Pillar{mPillars[static_cast<Index_t>(Debris.mPillar)]};

				if (!Pillar.mImpactPlayed) {
					Pillar.mImpactPlayed = true;
					const float Near{Falloff(Splash, mFalloffDistance * PillarFalloffScale)};
					PlaySound(mImpactSound, Near);
					PlayShake(0.6f * Near * StageValue(FVector{0.7f, 1.0f, 1.4f}), 1.2f, 9.0f);
				}
			}
			break;
		}
		case Engine::ECollapseDebrisKind::EdgeTile:
		default:
			Emit(SparkEmitter, 10, Splash);
			Emit(DustSmallEmitter, 4, Splash);
			break;
		}
	}

	// ---------------------------------------------------------------- 조각 움직임

	void ACollapseDirector::UpdateDebris(float DeltaTime) {
		const float LavaZ{GetLavaZ()};
		const float LostZ{std::min(mAreaBottomZ, LavaZ) - 200.0f};

		for (Engine::FCollapseDebris& Debris : mDebris) {
			switch (Debris.mState) {
			case Engine::ECollapseDebrisState::Idle:
				// 차오르는 용암에 완전히 잠긴 파편은 그대로 사라진다
				if (Debris.mKind == Engine::ECollapseDebrisKind::EdgeTile && Debris.mRestLocation.z + Debris.mScale.z * 0.5f < LavaZ) {
					Debris.mState = Engine::ECollapseDebrisState::Gone;
					Park(Debris);
				}
				break;

			case Engine::ECollapseDebrisState::Warn: {
				Debris.mTimer -= DeltaTime;
				const float Jitter{Debris.mJitter};
				Debris.mLocation = FVector{Debris.mRestLocation.x + RandomRange(-Jitter, Jitter), Debris.mRestLocation.y + RandomRange(-Jitter, Jitter), Debris.mRestLocation.z + RandomRange(-Jitter, Jitter) * 0.5f};
				ApplyTransform(Debris);

				if (Debris.mTimer <= 0.0f) {
					StartFalling(Debris);
				}
				break;
			}

			case Engine::ECollapseDebrisState::Fall: {
				const float Gravity{Debris.mKind == Engine::ECollapseDebrisKind::PillarSegment ? PillarGravity : DebrisGravity};
				Debris.mVelocity.z -= Gravity * DeltaTime;
				Debris.mLocation = Debris.mLocation + Debris.mVelocity * DeltaTime;
				Debris.mRotation = Debris.mRotation + Debris.mSpin * DeltaTime;
				ApplyTransform(Debris);

				// 불꼬리: 초당 일정한 수만큼 뿌린다
				if (Debris.mTrail) {
					Debris.mTimer += DeltaTime * 60.0f;
					const auto Puffs{static_cast<Int32>(Debris.mTimer)};

					if (Puffs > 0) {
						Debris.mTimer -= static_cast<float>(Puffs);
						Emit(FireEmitter, Puffs * 2, Debris.mLocation);
						Emit(SmokeEmitter, Puffs, Debris.mLocation);
					}
				}

				// 조각 대부분이 용암 아래로 들어가면 사라진다
				if (Debris.mLocation.z + Debris.mScale.z * 0.25f < LavaZ || Debris.mLocation.z < LostZ) {
					OnDebrisLanded(Debris);
					Debris.mState = Engine::ECollapseDebrisState::Gone;
					Park(Debris);
				}
				break;
			}

			case Engine::ECollapseDebrisState::Gone:
			default:
				break;
			}
		}
	}

	void ACollapseDirector::ApplyTransform(Engine::FCollapseDebris& Debris) const {
		if (Debris.mMesh == nullptr) {
			return;
		}

		const FQuat Rotation{FRotator{Debris.mRotation.x, Debris.mRotation.y, Debris.mRotation.z}.Quaternion()};
		Debris.mMesh->SetTransform(FTransform{Debris.mLocation, Rotation, Debris.mScale});
	}

	void ACollapseDirector::Park(Engine::FCollapseDebris& Debris) const {
		// 숨기고 플레이 구역에서 아주 먼 곳으로 치운다
		Debris.mLocation = FVector{mAreaCenter.x + ParkOffset, mAreaCenter.y + ParkOffset, mAreaBottomZ - ParkOffset};
		Debris.mVelocity = FVector{};

		if (Debris.mMesh != nullptr) {
			Debris.mMesh->SetHiddenInGame(true);
		}

		ApplyTransform(Debris);
	}

	// ---------------------------------------------------------------- 3단계 심장박동·붉은 화면

	void ACollapseDirector::UpdateHeartbeat(float DeltaTime) {
		mHeartPulse = std::max(mHeartPulse - DeltaTime * 2.5f, 0.0f);

		if (mStage < 3 || mFinaleStarted) {
			mHeartbeatTimer = 0.0f;
			return;
		}

		mHeartbeatTimer -= DeltaTime;

		if (mHeartbeatTimer <= 0.0f) {
			PlaySound(mHeartbeatSound, 0.55f);
			mHeartPulse = 1.0f;
			mHeartbeatTimer = std::max(mHeartbeatInterval, 0.3f);
		}
	}

	void ACollapseDirector::UpdateVignette(float DeltaTime) {
		const bool Wanted{mStage >= 3 && !mFinaleStarted && mVignetteStrength > 0.0f};
		const float Target{Wanted ? mVignetteStrength * (0.75f + 0.25f * mHeartPulse) : 0.0f};
		const float Step{DeltaTime * 1.5f};

		mVignetteAmount = mVignetteAmount < Target ? std::min(mVignetteAmount + Step, Target) : std::max(mVignetteAmount - Step, Target);

		// HUD가 준비된 뒤에 붙도록 처음 필요할 때 만든다
		if (mVignette.Get() == nullptr && Wanted && mVignetteAttempts < 120) {
			++mVignetteAttempts;
			std::unique_ptr<Engine::UCollapseVignetteWidget> Widget{CoreUObject::NewObject<Engine::UCollapseVignetteWidget>()};
			Widget->SetName("CollapseVignette");
			Engine::UCollapseVignetteWidget* WidgetPtr{Widget.get()};

			// 게임 HUD 위젯보다 아래(배경 쪽)에 깐다
			if (Engine::UUserWidget::AddWidgetToWorldHUD(GetWorld(), std::move(Widget), -10)) {
				mVignette = CoreUObject::MakeObjectRef(WidgetPtr);
			}
		}

		if (Engine::UCollapseVignetteWidget* Vignette{mVignette.Get()}) {
			Vignette->SetAmount(mVignetteAmount);
		}
	}

	// ---------------------------------------------------------------- 파티클

	void ACollapseDirector::EnsureEffects() {
		Engine::UParticleSystemComponent* Effects{mEffects.Get()};

		if (Effects == nullptr || mEffectsFailed) {
			return;
		}

		// 컴포넌트가 다시 등록되면 템플릿이 비므로 그때도 다시 건다
		if (mEffectSystem != nullptr && Effects->GetTemplate() == mEffectSystem.get()) {
			return;
		}

		std::unique_ptr<Engine::UParticleSystem> System{BuildEffectSystem()};

		if (!Effects->SetRuntimeTemplate(System.get())) {
			mEffectsFailed = true;
			MACAW_LOG(LogCollapse, Warning, "[Collapse] The particle component refused the runtime template");
			return;
		}

		Effects->ActivateSystem(true);
		mEffectSystem = std::move(System);
	}

	std::unique_ptr<Engine::UParticleSystem> ACollapseDirector::BuildEffectSystem() const {
		// 무너진 기둥 밑에서 솟는 거대한 먼지 기둥
		FEmitterDesc DustBig{};
		DustBig.Name = "DustBig";
		DustBig.MaxParticles = 1200;
		DustBig.Lifetime = {4.0f, 7.0f};
		DustBig.LocationMin = {-5.0f, -5.0f, 0.0f};
		DustBig.LocationMax = {5.0f, 5.0f, 8.0f};
		DustBig.VelocityMin = {-1.5f, -1.5f, 2.0f};
		DustBig.VelocityMax = {1.5f, 1.5f, 6.0f};
		DustBig.Size = {5.0f, 10.0f};
		DustBig.StartColor = {0.34f, 0.27f, 0.22f};
		DustBig.MidColor = {0.24f, 0.18f, 0.15f};
		DustBig.EndColor = {0.13f, 0.11f, 0.1f};
		DustBig.Alpha = {MakeKey(0.0f, 0.0f), MakeKey(0.12f, 0.55f), MakeKey(0.6f, 0.35f), MakeKey(1.0f, 0.0f)};
		DustBig.EndSizeScale = 3.2f;

		// 파편이 떨어질 때 이는 작은 먼지
		FEmitterDesc DustSmall{};
		DustSmall.Name = "DustSmall";
		DustSmall.MaxParticles = 800;
		DustSmall.Lifetime = {1.2f, 2.4f};
		DustSmall.LocationMin = {-0.8f, -0.8f, 0.0f};
		DustSmall.LocationMax = {0.8f, 0.8f, 0.6f};
		DustSmall.VelocityMin = {-1.5f, -1.5f, 0.3f};
		DustSmall.VelocityMax = {1.5f, 1.5f, 2.0f};
		DustSmall.Size = {0.8f, 2.0f};
		DustSmall.StartColor = {0.34f, 0.27f, 0.22f};
		DustSmall.MidColor = {0.24f, 0.18f, 0.15f};
		DustSmall.EndColor = {0.13f, 0.11f, 0.1f};
		DustSmall.Alpha = {MakeKey(0.0f, 0.0f), MakeKey(0.1f, 0.6f), MakeKey(1.0f, 0.0f)};
		DustSmall.EndSizeScale = 2.6f;

		// 돌덩이 불꼬리
		FEmitterDesc Fire{};
		Fire.Name = "Fire";
		Fire.MaxParticles = 2000;
		Fire.Lifetime = {0.35f, 0.8f};
		Fire.LocationMin = {-0.4f, -0.4f, -0.4f};
		Fire.LocationMax = {0.4f, 0.4f, 0.4f};
		Fire.VelocityMin = {-0.6f, -0.6f, -0.5f};
		Fire.VelocityMax = {0.6f, 0.6f, 1.2f};
		Fire.Size = {0.9f, 1.8f};
		Fire.StartColor = {5.0f, 2.2f, 0.5f};
		Fire.MidColor = {3.5f, 0.8f, 0.15f};
		Fire.EndColor = {1.0f, 0.12f, 0.03f};
		Fire.Alpha = {MakeKey(0.0f, 0.9f), MakeKey(0.6f, 0.6f), MakeKey(1.0f, 0.0f)};
		Fire.EndSizeScale = 0.35f;

		// 충돌 때 튀는 불티
		FEmitterDesc Sparks{};
		Sparks.Name = "Sparks";
		Sparks.MaxParticles = 2000;
		Sparks.Lifetime = {0.7f, 1.5f};
		Sparks.LocationMin = {-0.5f, -0.5f, 0.0f};
		Sparks.LocationMax = {0.5f, 0.5f, 0.5f};
		Sparks.VelocityMin = {-9.0f, -9.0f, 5.0f};
		Sparks.VelocityMax = {9.0f, 9.0f, 16.0f};
		Sparks.Size = {0.15f, 0.35f};
		Sparks.Gravity = 18.0f;
		Sparks.StartColor = {7.0f, 3.0f, 0.8f};
		Sparks.MidColor = {5.0f, 1.4f, 0.2f};
		Sparks.EndColor = {2.0f, 0.3f, 0.05f};
		Sparks.Alpha = {MakeKey(0.0f, 1.0f), MakeKey(0.7f, 1.0f), MakeKey(1.0f, 0.0f)};
		Sparks.EndSizeScale = 0.5f;

		// 검은 연기(불꼬리와 충돌)
		FEmitterDesc Smoke{};
		Smoke.Name = "Smoke";
		Smoke.MaxParticles = 1200;
		Smoke.Lifetime = {1.6f, 2.8f};
		Smoke.LocationMin = {-0.5f, -0.5f, 0.0f};
		Smoke.LocationMax = {0.5f, 0.5f, 0.5f};
		Smoke.VelocityMin = {-0.6f, -0.6f, 0.4f};
		Smoke.VelocityMax = {0.6f, 0.6f, 1.6f};
		Smoke.Size = {1.4f, 2.8f};
		Smoke.StartColor = {0.07f, 0.05f, 0.04f};
		Smoke.MidColor = {0.05f, 0.045f, 0.04f};
		Smoke.EndColor = {0.04f, 0.04f, 0.04f};
		Smoke.Alpha = {MakeKey(0.0f, 0.0f), MakeKey(0.15f, 0.6f), MakeKey(0.6f, 0.4f), MakeKey(1.0f, 0.0f)};
		Smoke.EndSizeScale = 3.0f;

		auto System{CoreUObject::NewObject<Engine::UParticleSystem>()};
		System->SetName("CollapseEffects");
		System->AddEmitter(BuildEmitter(DustBig));   // DustBigEmitter
		System->AddEmitter(BuildEmitter(DustSmall)); // DustSmallEmitter
		System->AddEmitter(BuildEmitter(Fire));      // FireEmitter
		System->AddEmitter(BuildEmitter(Sparks));    // SparkEmitter
		System->AddEmitter(BuildEmitter(Smoke));     // SmokeEmitter
		System->BuildEmitters();

		return System;
	}

	void ACollapseDirector::Emit(Index_t Emitter, Int32 Count, const FVector& Location) const {
		Engine::UParticleSystemComponent* Effects{mEffects.Get()};

		if (Effects == nullptr || Count <= 0) {
			return;
		}

		const auto& Instances{Effects->GetEmitterInstances()};

		if (Emitter < Instances.size() && Instances[Emitter] != nullptr) {
			Instances[Emitter]->ForceSpawn(Count, Location, FVector{0.0f, 0.0f, 0.0f});
		}
	}

	// ---------------------------------------------------------------- 흔들림·소리

	FVector ACollapseDirector::GetListenerLocation() const {
		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerCameraManager* Camera{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

		if (Camera != nullptr && Camera->HasCameraCache()) {
			return Camera->GetCameraLocation();
		}

		return mAreaCenter;
	}

	float ACollapseDirector::Falloff(const FVector& Location, float ReferenceDistance) const {
		const FVector Listener{GetListenerLocation()};
		const float DX{Location.x - Listener.x};
		const float DY{Location.y - Listener.y};
		const float DZ{Location.z - Listener.z};
		const float Distance{std::sqrt(DX * DX + DY * DY + DZ * DZ)};
		const float Ratio{Distance / std::max(ReferenceDistance, 1.0f)};

		return 1.0f / (1.0f + Ratio * Ratio);
	}

	void ACollapseDirector::PlayShake(float Strength, float Duration, float Frequency) {
		const float Scaled{Strength * mShakeScale};

		if (!std::isfinite(Scaled) || Scaled < 0.03f) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::APlayerCameraManager* Camera{World != nullptr ? World->GetPlayerCameraManager() : nullptr};
		Engine::UCameraShakeModifier* Shake{Camera != nullptr ? Camera->GetCameraShakeModifier() : nullptr};

		if (Shake == nullptr) {
			return;
		}

		Shake->StartShake(1_s * Duration, 1_Hz * Frequency, ShakeLocation * Scaled, ShakeRotation * Scaled, 0_deg, 1_s * 0.05f, 1_s * (Duration * 0.7f));

		// 지진 소리: 흔들림 세기(배율 적용 전)만큼 크게. 쿨다운 안에서는 방금 것보다 확실히 센 흔들림만 다시 울린다
		const bool CoolingDown{mElapsed - mLastQuakeTime < mQuakeCooldown};

		if (Strength < mQuakeMinStrength || (CoolingDown && Strength < mLastQuakeStrength * 1.5f)) {
			return;
		}

		mLastQuakeTime = mElapsed;
		mLastQuakeStrength = Strength;

		const float Volume{std::min(Strength, 1.0f) * mQuakeVolume * mVolume};

		if (mQuakeSound.empty() || !std::isfinite(Volume) || Volume < 0.02f) {
			return;
		}

		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr) {
			// 높낮이를 조금씩 바꿔 매번 같은 소리로 들리지 않게 한다. 센 흔들림일수록 낮고 무겁게
			const float Pitch{RandomRange(0.9f, 1.05f) - 0.1f * std::min(Strength, 1.0f)};
			Audio->PlaySound2D(mQuakeSound, std::min(Volume, 1.0f), Pitch);
		}
	}

	void ACollapseDirector::PlaySound(const Core::FString& Path, float Volume) const {
		const float Scaled{Volume * mVolume};

		if (Path.empty() || !std::isfinite(Scaled) || Scaled < 0.02f) {
			return;
		}

		const Engine::UWorld* World{GetWorld()};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr};

		if (Audio != nullptr) {
			Audio->PlaySound2D(Path, std::min(Scaled, 1.0f));
		}
	}

	// ---------------------------------------------------------------- 도우미

	bool ACollapseDirector::IsCellArea(float MinX, float MinY, float MaxX, float MaxY) const {
		// 격자 바닥 범위에 1 m 여유를 더해 겹치면 true
		constexpr float Margin{1.0f};

		return MaxX >= mAreaMinX - Margin && MinX <= mAreaMaxX + Margin && MaxY >= mAreaMinY - Margin && MinY <= mAreaMaxY + Margin;
	}

	float ACollapseDirector::GetLavaZ() const {
		if (const Engine::ALava* Lava{mLava.Get()}) {
			return Lava->GetSurfaceZ();
		}

		// 용암이 없는 맵은 격자 바닥 아래로 떨어지면 사라진다
		return mAreaBottomZ - 5.0f;
	}

	float ACollapseDirector::RandomRange(float Min, float Max) {
		if (!(Max > Min)) {
			return Min;
		}

		std::uniform_real_distribution<float> Distribution{Min, Max};

		return Distribution(mRandom);
	}

	float ACollapseDirector::StageValue(const FVector& PerStage) const {
		const float Value{mStage >= 3 ? PerStage.z : (mStage == 2 ? PerStage.y : PerStage.x)};

		return std::max(Value, 0.05f);
	}

}
