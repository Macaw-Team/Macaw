#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"

#include <memory>
#include <random>

#include "ACollapseDirector.generated.h"

namespace Engine {

	class ALava;
	class UCollapseVignetteWidget;
	class UHeightFogComponent;
	class ULightComponentBase;
	class UParticleSystem;
	class UParticleSystemComponent;
	class UStaticMeshComponent;

	enum class ECollapseDebrisState : Uint8 {
		Idle,
		// 떨어지기 전 흔들리는 중(파편은 금이 간 머티리얼로 바뀜)
		Warn,
		Fall,
		Gone
	};

	enum class ECollapseDebrisKind : Uint8 {
		PillarSegment,
		EdgeTile,
		Rock
	};

	// 떨어지는 장식 조각 하나. 컴포넌트는 이 액터가 소유한다
	struct FCollapseDebris {
		Engine::UStaticMeshComponent* mMesh{};
		ECollapseDebrisKind mKind{ECollapseDebrisKind::EdgeTile};
		ECollapseDebrisState mState{ECollapseDebrisState::Idle};
		// 서 있을 때의 위치·회전(도)·크기(m)
		FVector mRestLocation{};
		FVector mRestRotation{};
		FVector mScale{1.0f, 1.0f, 1.0f};
		FVector mLocation{};
		FVector mRotation{};
		FVector mVelocity{};
		// 초당 회전(도)
		FVector mSpin{};
		// Warn이면 남은 흔들림 시간, Fall 대기 중이면 남은 지연
		float mTimer{};
		// 흔들림 세기(m)
		float mJitter{};
		// 바깥 방향(XY, 길이 1)
		FVector mOutward{1.0f, 0.0f, 0.0f};
		// 기둥 번호(기둥 조각만)
		Int32 mPillar{-1};
		// 떨어지며 불꼬리를 남김(돌덩이)
		bool mTrail{};
	};

	struct FCollapsePillar {
		Index_t mFirst{};
		Index_t mCount{};
		FVector mBase{};
		FVector mOutward{1.0f, 0.0f, 0.0f};
		float mWidth{};
		bool mCollapsed{};
		// 첫 조각이 용암에 닿을 때 한 번만 충격 연출
		bool mImpactPlayed{};
	};

	// 연출 전 하늘·조명 값
	struct FCollapseLightState {
		Engine::ULightComponentBase* mLight{};
		FVector mColor{};
		float mIntensity{};
		bool mAmbient{};
	};

	// 세상이 무너지는 듯한 연출만 담당하는 액터. 맵마다 하나 놓는다. 게임 판정에는 전혀 관여하지 않는다
	// - 하늘(안개)과 조명이 시간이 갈수록 붉고 어두워진다
	// - 맵 멀리 지평선의 거대한 기둥이 하나씩 무너지며 먼지 기둥이 솟는다
	// - 플레이 구역 바깥 허공으로 불붙은 돌덩이가 꼬리를 남기며 떨어진다
	// - 플레이 구역 바깥을 둘러싼 장식 파편이 가장자리부터 흔들리고 금이 간 뒤(빛나는 머티리얼) 떨어진다
	// - 붕괴·낙하·충돌마다 효과음과 거리에 따라 줄어드는 카메라 흔들림
	// - 단계(1~3)는 AStageTimer 진행도로, 타이머가 없는 맵은 경과 시간으로 오른다. 3단계에서는 화면 가장자리가 붉어지고 심장박동이 들린다
	// - 클리어(UStageClearSubsystem)하면 남은 기둥·파편이 한꺼번에 무너지고 돌덩이가 쏟아진다
	// 판정 안전 장치: 모든 장식은 이 액터의 런타임 컴포넌트이고 충돌이 꺼져 있다. 첫 Tick(모든 BeginPlay 뒤)에 만들고,
	// 격자(AEscapeGrid) 바닥 범위(XY) 밖에만 놓으며, 쓰지 않는 조각은 맵에서 아주 먼 곳에 숨겨 둔다.
	// 그래서 격자 칸 계산, 군중, 플레이어 충돌, 퍼즐 어느 것도 이 액터를 보지 못한다
	UCLASS()
	class ACollapseDirector final : public Engine::AActor {
		GENERATED_BODY()

	public:
		ACollapseDirector();
		~ACollapseDirector() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void EndPlay() override;
		void Tick(float DeltaTime) override;

		// 현재 단계(1~3). 플레이 전에는 0
		Int32 GetStage() const;

	private:
		// 첫 Tick에 지형 범위를 읽고 장식을 만든다
		void SetupScene();
		bool ReadPlayArea();
		void CaptureAtmosphere();
		void BuildPillars();
		void BuildEdgeTiles();
		void BuildRockPool();
		Engine::UStaticMeshComponent* CreatePiece(const Core::FString& MaterialPath, const char* Name);

		void UpdateProgress(float DeltaTime);
		void UpdateAtmosphere(float DeltaTime);
		void UpdateEvents(float DeltaTime);
		void UpdateDebris(float DeltaTime);
		void UpdateHeartbeat(float DeltaTime);
		void UpdateVignette(float DeltaTime);
		void StartFinale();

		void CollapsePillar(Index_t Pillar, float Delay);
		bool CrumbleNextTile(float Delay);
		bool DropRock();
		void StartFalling(Engine::FCollapseDebris& Debris);
		void OnDebrisLanded(Engine::FCollapseDebris& Debris);
		void ApplyTransform(Engine::FCollapseDebris& Debris) const;
		void Park(Engine::FCollapseDebris& Debris) const;

		// 파티클
		void EnsureEffects();
		std::unique_ptr<Engine::UParticleSystem> BuildEffectSystem() const;
		void Emit(Index_t Emitter, Int32 Count, const FVector& Location) const;

		// 거리에 따라 줄인 흔들림과 소리
		float Falloff(const FVector& Location, float ReferenceDistance) const;
		FVector GetListenerLocation() const;
		// 카메라를 흔들고, 충분히 센 흔들림이면 지진 소리도 낸다
		void PlayShake(float Strength, float Duration, float Frequency);
		void PlaySound(const Core::FString& Path, float Volume) const;

		bool IsCellArea(float MinX, float MinY, float MaxX, float MaxY) const;
		float GetLavaZ() const;
		float RandomRange(float Min, float Max);
		float StageValue(const FVector& PerStage) const;

	private:
		// ---- 단계 ----
		// AStageTimer 진행도(0~1)가 이 값을 넘으면 2단계, 3단계
		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		float mStage2Progress{0.25f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		float mStage3Progress{0.6f};

		// 타이머가 없는 맵에서 2단계, 3단계가 되는 경과 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		float mStage2Seconds{60.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		float mStage3Seconds{130.0f};

		// 시작 후 아무 일도 일어나지 않는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		float mCalmSeconds{6.0f};

		// 클리어하면 남은 장식을 한꺼번에 무너뜨린다
		UPROPERTY(Edit, Serialize, Category = "Collapse Stage")
		bool mFinaleEnabled{true};

		// ---- 하늘·조명 ----
		// 마지막에 도달할 안개 색(0~1)
		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		FVector mFogEndColor{0.32f, 0.03f, 0.01f};

		// 마지막에 안개 밀도에 곱하는 배율
		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		float mFogDensityScale{1.8f};

		// 마지막 햇빛(방향광) 색과 세기 배율
		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		FVector mSunEndColor{1.0f, 0.38f, 0.16f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		float mSunIntensityScale{0.6f};

		// 마지막 주변광 색과 세기 배율
		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		FVector mAmbientEndColor{0.7f, 0.18f, 0.1f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Sky")
		float mAmbientIntensityScale{0.85f};

		// ---- 지평선 기둥 ----
		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		Int32 mPillarCount{12};

		// 플레이 구역 가운데에서 기둥까지의 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarDistanceMin{110.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarDistanceMax{170.0f};

		// 용암 표면 위로 솟은 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarHeightMin{35.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarHeightMax{80.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarWidthMin{7.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		float mPillarWidthMax{15.0f};

		// 기둥 하나를 이루는 덩어리 수
		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		Int32 mPillarSegments{5};

		// 단계 1·2·3에서 기둥이 무너지는 평균 간격(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		FVector mPillarInterval{28.0f, 16.0f, 8.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Horizon")
		Core::FString mPillarMaterial{"Materials/FlowTest2/M_FT2_FloorConcrete.masset"};

		// ---- 불타는 돌덩이 ----
		// 단계 1·2·3에서 돌덩이가 떨어지는 평균 간격(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		FVector mRockInterval{7.0f, 3.5f, 1.4f};

		// 플레이 구역 가장자리에서 떨어지는 지점까지의 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockDistanceMin{14.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockDistanceMax{70.0f};

		// 맵 꼭대기 위로 돌덩이가 나타나는 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockSpawnHeight{70.0f};

		// 처음 떨어지는 속도(m/초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockFallSpeed{28.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockSizeMin{1.4f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		float mRockSizeMax{3.2f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Rocks")
		Core::FString mRockMaterial{"Materials/FlowTest2/M_FT2_PitGlow.masset"};

		// ---- 가장자리 파편 ----
		// 플레이 구역을 둘러싸는 줄 수
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		Int32 mEdgeRings{2};

		// 격자 바닥 범위 바깥으로 띄우는 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		float mEdgeMargin{4.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		float mEdgeTileSize{5.0f};

		// 용암 시작 높이 위로 파편이 떠 있는 높이 범위(m)
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		float mEdgeHeightMin{5.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		float mEdgeHeightMax{20.0f};

		// 단계 1·2·3에서 파편이 떨어지는 평균 간격(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		FVector mEdgeInterval{5.0f, 2.5f, 1.0f};

		// 떨어지기 전에 흔들리고 금이 가는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		float mEdgeWarnSeconds{0.5f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		Core::FString mEdgeMaterial{"Materials/FlowTest2/M_FT2_PitDebris.masset"};

		// 금이 간 파편에 잠깐 입히는 빛나는 머티리얼
		UPROPERTY(Edit, Serialize, Category = "Collapse Edge")
		Core::FString mCrackMaterial{"Materials/FlowTest2/M_FT2_PitGlow.masset"};

		// ---- 흔들림·소리 ----
		// 모든 카메라 흔들림에 곱하는 배율. 0이면 흔들지 않는다
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mShakeScale{1.0f};

		// 이 거리(m)에서 흔들림·소리가 절반이 된다
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mFalloffDistance{70.0f};

		// 모든 효과음에 곱하는 볼륨(0~1)
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mVolume{1.0f};

		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		Core::FString mRumbleSound{"Audio/Week15/Collapse/collapse_rumble.wav"};

		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		Core::FString mImpactSound{"Audio/Week15/Collapse/collapse_impact.wav"};

		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		Core::FString mCrumbleSound{"Audio/Week15/Collapse/collapse_crumble.wav"};

		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		Core::FString mHeartbeatSound{"Audio/Week15/Collapse/heartbeat.wav"};

		// 카메라가 흔들릴 때(지진) 나는 땅울림 소리
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		Core::FString mQuakeSound{"Audio/Week15/Collapse/earthquake.wav"};

		// 흔들림 세기 1일 때 지진 소리 볼륨(0~1). 세기에 비례해 커지고 1에서 멈춘다
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mQuakeVolume{0.8f};

		// 이보다 약한 흔들림(파편 하나 떨어짐 등)에는 지진 소리를 내지 않는다
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mQuakeMinStrength{0.2f};

		// 지진 소리가 겹쳐 울리지 않게 두는 최소 간격(초). 이 안의 더 센 흔들림은 그대로 소리를 낸다
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mQuakeCooldown{1.5f};

		// 3단계 심장박동 간격(초)
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mHeartbeatInterval{0.85f};

		// 3단계 화면 가장자리 붉은 정도(0~1)
		UPROPERTY(Edit, Serialize, Category = "Collapse Feedback")
		float mVignetteStrength{0.55f};

		// ---- 런타임 상태 ----
		bool mSetupDone{};
		bool mFinaleStarted{};
		float mElapsed{};
		// 0(시작) ~ 1(끝). 하늘색과 단계에 쓴다
		float mDoom{};
		float mShownDoom{};
		Int32 mStage{};

		// 격자 바닥 범위(XY)와 높이
		bool mHasArea{};
		float mAreaMinX{};
		float mAreaMinY{};
		float mAreaMaxX{};
		float mAreaMaxY{};
		float mAreaBottomZ{};
		float mAreaTopZ{};
		FVector mAreaCenter{};
		float mLavaStartZ{};

		CoreUObject::TObjectRef<Engine::ALava> mLava{};

		Core::TArray<Engine::FCollapseDebris> mDebris{};
		Core::TArray<Engine::FCollapsePillar> mPillars{};
		// 떨어질 순서대로 쌓은 가장자리 파편 번호(뒤에서 꺼냄)
		Core::TArray<Index_t> mTileQueue{};
		// 돌덩이 풀
		Core::TArray<Index_t> mRocks{};

		float mPillarTimer{};
		float mRockTimer{};
		float mTileTimer{};
		float mHeartbeatTimer{};
		Int32 mFinaleRocks{};
		float mFinaleRockTimer{};

		Core::TArray<Engine::FCollapseLightState> mLights{};
		Engine::UHeightFogComponent* mFog{};
		FVector mFogStartColor{};
		float mFogStartDensity{};

		CoreUObject::TObjectRef<Engine::UParticleSystemComponent> mEffects{};
		std::unique_ptr<Engine::UParticleSystem> mEffectSystem{};
		bool mEffectsFailed{};

		CoreUObject::TObjectRef<Engine::UCollapseVignetteWidget> mVignette{};
		Int32 mVignetteAttempts{};
		float mVignetteAmount{};
		// 마지막 지진 소리를 낸 시각(mElapsed)과 그때의 세기
		float mLastQuakeTime{-100.0f};
		float mLastQuakeStrength{};
		float mHeartPulse{};

		std::mt19937 mRandom{std::random_device{}()};
	};

}
