#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"

#include "AHeavenDirector.generated.h"

namespace Engine {

	class ACameraActor;
	class ACharacter;
	class UAmbientLightComponent;
	class UDirectionalLightComponent;
	struct FCrowdSettings;
	class UHeavenFadeWidget;
	class UHeavenRescuedWidget;
	class UHeightFogComponent;
	class UPrimitiveComponent;
	class UWorld;
	enum class EPlayerInputMode : Uint8;

	// Week15 천국(엔딩) 맵의 연출을 맡는 액터. 천국 맵에 하나 배치한다. 스테이지가 아니라 연출 맵이다
	// 액터 위치가 로고의 기준점이다. 로고 맨 아래 줄 가운데가 여기서 Logo Lift만큼 위에 놓이고, Logo Yaw 쪽을 향한다
	// 마지막 스테이지에서 구출한 인원(UHeavenTransitionSubsystem이 남긴 세션 값, 없으면 Preview Rescued)만큼 사람들이
	// 구름 아래에서 솟아올라 로고 자리를 무작위 순서로 채운다(인원이 모자라면 로고가 흐리게, 많으면 뒤로 겹쳐 진하게)
	// 조작은 없고 카메라 연출만 한다: 구름 아래에서 무리를 따라 상승 → 구름을 뚫고 전경 → 로고 앞에서 천천히 흔들리며 계속(휠 줌 가능)
	// 로고 아래 팀원 이름이 엔딩 크레딧이다. Esc 일시정지 메뉴로만 나간다
	// Start On Stage Clear를 켜면 스테이지 맵 위에 띄운 천국이다: 이름이 Stage Scene Prefix로 시작하는 액터를 플레이 중 숨겨 두고,
	// 클리어 뒤 UHeavenTransitionSubsystem이 드러내고(RevealScene) 구출 인원으로 시작한다(StartFromStage). 흰 화면과 맵 이동이 없다
	// 그 사이 카메라가 이어지는 두 장면으로 천국까지 간다(StartStageFinale): 멀리 대각선 위에서 출구의 승천을 내려다봄 → 그 자리에서 고개만 들어 하늘(천국)
	UCLASS()
	class AHeavenDirector final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AHeavenDirector();
		~AHeavenDirector() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 이 월드에서 스테이지 위 천국(Start On Stage Clear)을 찾는다. 없으면 nullptr
		static AHeavenDirector* FindStageDirector(const Engine::UWorld* World);
		// 디버그용: 이 월드의 스테이지 위 천국에 정한 구출 인원 덮어쓰기 값. 없거나 꺼져 있으면 0. 0이 아니면 구출 0명이어도 실패하지 않고 천국으로 간다
		static Uint32 GetDebugRescuedOverride(const Engine::UWorld* World);
		// 숨겨 둔 천국을 드러내고 빛·안개를 천국 값으로 바꾸기 시작한다. 여러 번 불러도 된다
		void RevealScene();
		// 구출 인원으로 연출을 시작한다. 지금 카메라에서 천국 카메라로 블렌드한다(흰 화면 없음)
		void StartFromStage(Uint32 Rescued);
		// 천국 카메라가 처음 서는 높이(월드 Z). 승천을 따라가는 카메라가 이보다 높이 솟지 않는다
		float GetStartCameraHeight() const;
		// 목적지(플레이어에서 가장 가까운 출구)를 비추며 마지막 연출을 시작한다. 플레이어도 그 자리에서 군중처럼 승천한다. 카메라가 없으면 false
		// 클리어 직후 불러 남은 사람을 기다리는 동안 출구를 비추고, 고개를 들기 전(장면 1 끝)에서 ContinueStageFinale까지 멈춰 있는다
		bool StartStageFinale();
		// 출구에서 멈춰 있던 마지막 연출을 이어 고개를 들어 하늘을 본다. 아직 시작하지 않았으면 시작한다. 카메라가 없으면 false
		bool ContinueStageFinale();
		// 하늘로 고개를 반쯤 들어 맵이 화면에서 벗어났는지 여부(남은 게임을 배속으로 끝내기 시작)
		bool IsFinaleLookingUp() const;
		// 하늘을 다 올려다봤는지 여부(천국 연출로 넘길 때)
		bool IsFinaleDone() const;
		// 클리어 뒤 승천을 시작하기 전까지 배너를 보여 주는 시간(초)
		float GetClearHoldSeconds() const;

	private:
		// 연출을 시작한다(군중 설정, 카메라, 덮개, 소리). FromStage면 흰 덮개 없이 카메라를 블렌드한다
		void Begin(Uint32 Rescued, bool FromStage);
		// 이름이 Stage Scene Prefix로 시작하는 액터를 숨기거나 드러낸다
		void SetSceneHidden(bool Hidden);
		// 드러낸 뒤 빛·안개를 천국 값으로 옮긴다
		void UpdateMood(float DeltaTime);
		// 마지막 연출 카메라와 승천하는 플레이어를 옮긴다
		void UpdateFinale(float DeltaTime);
		// 승천하는 플레이어 몸을 군중과 같은 빛기둥(P_AscendTrail의 Beam)으로 감싼다
		// 로고가 다 찬 뒤 클릭하면 처음 화면(MainMenu)으로 넘어간다
		void ReturnToMainMenu();
		void SpawnPlayerBeam(const FVector& BodyCenter, const Engine::FCrowdSettings& Settings, float DeltaTime);
		// 로고 가운데(월드)와 로고가 향하는 쪽 단위 벡터
		FVector GetLogoCenter() const;
		FVector GetLogoNormal() const;
		// 연출 시간에 맞춰 카메라를 옮긴다
		void UpdateCamera(float DeltaTime);
		void UpdateZoom(float DeltaTime);
		void UpdateSounds(float DeltaTime);
		void PlaySound(const Core::FString& Path, float Volume) const;
		Uint32 ReadRescued() const;

	private:
		// 디버그 확인용: 구출 인원이 0명이거나 없을 때(에디터에서 천국 맵을 바로 Play 등) 로고를 만들 인원. 0이면 끔. 제출 전 0으로
		UPROPERTY(Edit, Serialize, Category = "Heaven Debug")
		Uint32 mDebugEmptyRescuedCount{4000};

		// 디버그용: 구출 0명일 때만 이 인원으로 로고와 구출 인원 표시를 만든다(구출 0명이어도 실패하지 않고 천국으로 간다). 0이면 꺼짐(구출 0명 = 실패). 제출 전 0으로
		UPROPERTY(Edit, Serialize, Category = "Heaven Debug")
		Uint32 mDebugRescuedOverride{4000};

		// 기준점(액터 위치)에서 로고 맨 아래 줄까지의 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLogoLift{4.0f};

		// 로고가 향하는 방향(도). 0이면 +X 쪽에서 똑바로 읽힌다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLogoYawDegrees{0.0f};

		// 사람들이 자리로 날아가는 빠르기(1/초). 작을수록 오래 날아간다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlightFollowSpeed{1.0f};

		// 날아오르는 사람의 흰빛 세기(0..1). 크면 사람 대신 빛 덩어리로 보인다. 자리에 가까워지면 꺼진다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerGlow{0.3f};

		// 출구 승천처럼 빛 꼬리를 동시에 다는 날아오르는 사람 수(아직 자리에 박히지 않은 사람만). 0이면 꼬리 없음
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mFlyerTrailMax{400};

		// 자리까지 이 거리(m) 안에 들어오기 전까지는 원래 크기로 똑바로 서서(Idle) 올라온다. 0이면 들어오자마자 작은 로고 자세
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerArriveDistance{8.0f};

		// 사람들이 올라오는 길에 하늘에서 내려오는 빛줄기: 반지름(m), 한 번에 뿌리는 빛 안개·금빛 알갱이 수. 안개 0이면 끔.
		// 반지름은 사람들이 나타나는 원(Flyer Radius)을 덮도록 둔다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLightColumnRadius{40.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mLightColumnHaze{16};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mLightColumnMotes{60};

		// 사람들이 나타나는 곳: 로고 앞쪽(Flyer Forward m) 아래(Flyer Depth m)의 반경 Flyer Radius m 원
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerForward{25.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerDepth{75.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerRadius{40.0f};

		// 카메라 시간표(초): 구름 아래 상승 → 구름 뚫고 전경. 사람들은 처음부터 Fill Seconds 동안 고르게 나온다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mRiseSeconds{4.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mRevealSeconds{2.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFillSeconds{6.0f};

		// 흰 화면이 걷히는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFadeInSeconds{1.5f};

		// 처음 카메라 높이(기준점 기준, m). 구름 바다(기준점 아래 약 15 m)보다 아래에서 시작한다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mStartHeight{-60.0f};

		// 구름을 뚫는 순간의 카메라 높이(기준점 기준, m)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mCloudHeight{-6.0f};

		// 마지막 카메라가 로고 가운데에서 떨어진 거리(m)와 위로 올린 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mViewDistance{78.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mViewHeight{6.0f};

		// 전경 뒤 카메라가 로고 가운데를 축으로 좌우로 흔들리는 각(도)과 한 번 오가는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mSwayDegrees{7.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mSwayPeriodSeconds{24.0f};

		// 휠 한 칸에 바뀌는 거리 비율과 범위
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mZoomStep{0.12f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mMinZoom{0.35f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mMaxZoom{2.5f};

		// 소리: 바람과 합창풍 배경음은 길이(Ambient Loop Seconds)마다 다시 튼다. 끝을 겹쳐 이어 붙인다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Core::FString mWindSoundPath{"Audio/Week15/Heaven/heaven_wind.wav"};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mWindVolume{0.45f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Core::FString mChoirSoundPath{"Audio/Week15/Heaven/heaven_choir.wav"};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mChoirVolume{0.6f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mAmbientLoopSeconds{36.0f};

		// 사람이 로고 자리에 박힐 때의 소리. 초당 Ding Max Per Second번까지만 낸다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Core::FString mDingSoundPath{"Audio/Week15/Heaven/heaven_ding.wav"};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mDingVolume{0.22f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mDingMaxPerSecond{7.0f};

		// 켜면 스테이지 맵 위에 띄운 천국: 처음엔 숨겨 두고, 클리어 뒤 UHeavenTransitionSubsystem이 부를 때 시작한다(흰 화면 없음)
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		bool mStartOnStageClear{false};

		// 플레이 중 숨겨 둘 천국 액터 이름의 앞부분
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		Core::FString mStageScenePrefix{"Heaven_"};

		// 스테이지 카메라에서 천국 카메라로 넘어가는 블렌드 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mStageCameraBlendSeconds{2.5f};

		// 드러낼 때 맵의 해·주변광·안개를 아래 천국 값으로 바꾸는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mMoodBlendSeconds{3.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mSunIntensity{1.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		FVector mSunColor{1.0f, 0.86f, 0.66f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mAmbientIntensity{0.45f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		FVector mAmbientColor{0.85f, 0.85f, 1.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mFogDensity{0.0035f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mFogMaxOpacity{0.6f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		FVector mFogColor{0.75f, 0.66f, 0.62f};

		// 클리어(배너) 뒤 승천을 시작하기 전까지 기다리는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mClearHoldSeconds{1.5f};

		// 장면 1(목적지): 카메라가 목적지로 옮겨 가는 블렌드 시간(초)과, 그것을 포함해 대각선 위에서 승천을 내려다보는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalBlendSeconds{1.5f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalWatchSeconds{4.5f};

		// 장면 1 카메라: 출구 입구 쪽으로 떨어진 수평 거리(m), 높이(m), 바라보는 높이(목적지 위 m), 입구 정면에서 옆으로 돌린 각(도).
		// 거리와 높이가 같으면 45도 위에서 내려다본다. 보는 동안 Goal Drift Height(m)만큼 천천히 오른다
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalCameraDistance{26.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalCameraHeight{12.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalLookHeight{2.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalDriftHeight{2.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mGoalCameraYawOffset{35.0f};

		// 장면 2(하늘): 카메라 자리와 좌우 방향은 그대로 두고 고개(pitch)만 들어 하늘을 보는 시간(초)과, 다 들었을 때의 각(도, 위가 +).
		// 시작할 때 천국이 드러나고, 다 든 뒤 천국 카메라로 이어진다
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mSkyTiltSeconds{4.5f};

		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mSkyPitchDegrees{70.0f};

		// 플레이어가 장면 1이 시작되고 이만큼(초) 뒤에 군중과 같은 빠르기(군중 설정 "Crowd Ascend")로 승천한다. 음수면 승천하지 않는다
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mPlayerAscendDelaySeconds{1.0f};

		// 플레이어가 떠오르는 자리에 내리는 빛기둥 반지름(m). 0이면 끔
		UPROPERTY(Edit, Serialize, Category = "Heaven Stage")
		float mPlayerColumnRadius{3.0f};

		CoreUObject::TObjectRef<Engine::ACameraActor> mCamera{};
		CoreUObject::TObjectRef<Engine::UHeavenFadeWidget> mFade{};
		// 왼쪽 위 살린 사람 수(HUD가 소유)와 로고를 만드는 인원
		CoreUObject::TObjectRef<Engine::UHeavenRescuedWidget> mRescuedWidget{};
		Uint32 mRescued{};
		// 로고가 다 찼는지(이때부터 클릭하면 처음 화면으로), 처음 화면으로 넘어가기 시작했는지
		bool mLogoDone{};
		bool mReturning{};
		FVector mAnchor{};
		float mTime{};
		float mZoom{1.0f};
		float mZoomTarget{1.0f};
		float mAmbientTimer{};
		float mDingBudget{};
		Uint32 mSeatedSeen{};
		bool mStarted{};
		// 스테이지 위 천국: 드러냈는지, 빛·안개를 옮긴 시간과 처음 값
		bool mRevealed{};
		// 플레이 중 숨겨 둔 천국 메시(드러낼 때 이것만 되돌린다)
		Core::TArray<CoreUObject::TObjectRef<Engine::UPrimitiveComponent>> mSceneHiddenPrimitives{};
		float mMoodTime{};
		// 마지막 연출: 카메라, 흐른 시간, 목적지, 목적지에서 맵 바깥쪽 수평 방향, 맵 가운데
		// 승천하는 플레이어: 떠오르기 시작했는지, 사라졌는지, 빠르기, 오른 높이, 처음 자리
		CoreUObject::TObjectRef<Engine::ACameraActor> mFinaleCamera{};
		CoreUObject::TObjectRef<Engine::ACharacter> mAscender{};
		bool mFinale{};
		// 남은 사람을 기다리는 동안 장면 1(출구)에 멈춰 있다
		bool mFinaleHold{};
		float mFinaleTime{};
		FVector mGoal{};
		FVector mFinaleOut{};
		// 목적지에서 출구 입구 쪽 수평 방향(장면 1 카메라가 서는 쪽)
		FVector mFinaleIn{};
		FVector mMapCenter{};
		bool mAscendRising{};
		bool mAscendVanished{};
		float mAscendSpeed{};
		float mAscendRise{};
		FVector mAscendStart{};
		// 플레이어 빛기둥을 뿌리는 파티클 액터와 다음에 뿌릴 때까지 남은 시간(초)
		CoreUObject::TObjectRef<Engine::AActor> mBeamActor{};
		float mBeamTimer{};
		Engine::UDirectionalLightComponent* mSun{};
		Engine::UAmbientLightComponent* mAmbient{};
		Engine::UHeightFogComponent* mFog{};
		float mSunStartIntensity{};
		FVector mSunStartColor{};
		float mAmbientStartIntensity{};
		FVector mAmbientStartColor{};
		float mFogStartDensity{};
		float mFogStartOpacity{};
		FVector mFogStartColor{};
		bool mInputLocked{};
		Engine::EPlayerInputMode mSavedInputMode{};
	};

}
