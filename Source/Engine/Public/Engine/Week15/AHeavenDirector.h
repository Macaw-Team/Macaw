#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"

#include "AHeavenDirector.generated.h"

namespace Engine {

	class ACameraActor;
	class UHeavenFadeWidget;
	enum class EPlayerInputMode : Uint8;

	// Week15 천국(엔딩) 맵의 연출을 맡는 액터. 천국 맵에 하나 배치한다. 스테이지가 아니라 연출 맵이다
	// 액터 위치가 로고의 기준점이다. 로고 맨 아래 줄 가운데가 여기서 Logo Lift만큼 위에 놓이고, Logo Yaw 쪽을 향한다
	// 마지막 스테이지에서 구출한 인원(UHeavenTransitionSubsystem이 남긴 세션 값, 없으면 Preview Rescued)만큼 사람들이
	// 구름 아래에서 솟아올라 로고 자리를 무작위 순서로 채운다(인원이 모자라면 로고가 흐리게, 많으면 뒤로 겹쳐 진하게)
	// 조작은 없고 카메라 연출만 한다: 구름 아래에서 무리를 따라 상승 → 구름을 뚫고 전경 → 로고 앞에서 천천히 흔들리며 계속(휠 줌 가능)
	// 로고 아래 팀원 이름이 엔딩 크레딧이다. Esc 일시정지 메뉴로만 나간다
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

	private:
		// 첫 Tick에 연출을 시작한다(군중 설정, 카메라, 덮개, 소리)
		void Begin();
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
		// 세션 값이 없을 때(에디터에서 이 맵을 바로 Play) 쓰는 구출 인원
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mPreviewRescued{1930};

		// 기준점(액터 위치)에서 로고 맨 아래 줄까지의 높이(m)
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLogoLift{4.0f};

		// 로고가 향하는 방향(도). 0이면 +X 쪽에서 똑바로 읽힌다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLogoYawDegrees{0.0f};

		// 사람들이 자리로 날아가는 빠르기(1/초). 작을수록 오래 날아간다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlightFollowSpeed{0.4f};

		// 날아오르는 사람의 흰빛 세기(0..1). 크면 사람 대신 빛 덩어리로 보인다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerGlow{0.15f};

		// 자리까지 이 거리(m) 안에 들어오기 전까지는 원래 크기로 똑바로 서서(Idle) 올라온다. 0이면 들어오자마자 작은 로고 자세
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerArriveDistance{8.0f};

		// 사람들이 올라오는 길에 하늘에서 내려오는 빛줄기: 반지름(m), 한 번에 뿌리는 빛 안개·금빛 알갱이 수. 안개 0이면 끔
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mLightColumnRadius{20.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mLightColumnHaze{10};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		Uint32 mLightColumnMotes{30};

		// 사람들이 나타나는 곳: 로고 앞쪽(Flyer Forward m) 아래(Flyer Depth m)의 반경 Flyer Radius m 원
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerForward{25.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerDepth{75.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFlyerRadius{40.0f};

		// 카메라 시간표(초): 구름 아래 상승 → 구름 뚫고 전경. 사람들은 처음부터 Fill Seconds 동안 고르게 나온다
		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mRiseSeconds{6.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mRevealSeconds{3.0f};

		UPROPERTY(Edit, Serialize, Category = "Heaven")
		float mFillSeconds{14.0f};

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

		CoreUObject::TObjectRef<Engine::ACameraActor> mCamera{};
		CoreUObject::TObjectRef<Engine::UHeavenFadeWidget> mFade{};
		FVector mAnchor{};
		float mTime{};
		float mZoom{1.0f};
		float mZoomTarget{1.0f};
		float mAmbientTimer{};
		float mDingBudget{};
		Uint32 mSeatedSeen{};
		bool mStarted{};
		bool mInputLocked{};
		Engine::EPlayerInputMode mSavedInputMode{};
	};

}
