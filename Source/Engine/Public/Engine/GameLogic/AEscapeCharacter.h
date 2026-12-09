#pragma once

#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/ATestCharacter.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "Engine/GameLogic/EEscapeDirection.h"
#include "AEscapeCharacter.generated.h"

namespace Engine {

	class AEscapeCommandPickup;
	class UEscapeCommandSubsystem;
	class AEscapeGrid;

	// 군중 탈출 게임의 플레이어 캐릭터. 높은 곳에서 넓게 내려다보는 카메라와 빠른 이동을 사용
	UCLASS()
	class AEscapeCharacter : public Engine::ATestCharacter {
		GENERATED_BODY()

	public:
		AEscapeCharacter();
		~AEscapeCharacter() override;

	public:
		bool InitializeDefaultComponents() override;
		void BeginPlay() override;
		void Input(const Core::FInput& Input, float DeltaTime) override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 화살표 배치 미리보기 중인지
		bool IsPlacingArrow() const;
		void CancelArrowPlacement();

		// 좌클릭으로 놓을 명령 종류. E/Q 로 가진 명령 사이를 순환(좌클릭을 누르고 있는 동안이면 미리보기에도 반영)
		Engine::EEscapeCommand GetSelectedCommand() const;
		void CycleSelectedCommand(Int32 Step);

		// 명령 보유. Turn 은 처음부터 갖고, 나머지는 루트 아이템을 주워 얻음.
		// 원본은 게임 인스턴스의 UEscapeCommandSubsystem 이 들고(레벨·메뉴 이동에도 유지), 캐릭터는 BeginPlay 에서 복사본을 받아 씀
		bool HasCommand(Engine::EEscapeCommand Command) const;
		// 명령을 얻고 그 명령을 바로 선택. 복사본과 게임 인스턴스 원본을 함께 갱신. 새로 얻었으면 true
		bool UnlockCommand(Engine::EEscapeCommand Command);
		// 디버그용(U 키): 모든 명령을 한 번에 얻음. 고르고 있던 명령은 그대로 둠. 새로 얻은 명령 수
		Int32 UnlockAllCommands();

		// 줍기 범위에 들어온/나간 루트 아이템. 루트 아이템의 트리거가 부름
		void SetNearbyPickup(Engine::AEscapeCommandPickup* Pickup);
		void ClearNearbyPickup(Engine::AEscapeCommandPickup* Pickup);
		Engine::AEscapeCommandPickup* GetNearbyPickup() const;

		float GetMaxArrowPlaceDistance() const;
		bool SetMaxArrowPlaceDistance(float Distance);

		// 스테이지 실패(UStageFailSubsystem)로 용암에 타 죽기 시작한다. 이동을 멈추고(MovementMode None) 입력을 무시하며,
		// 강아지 Fall 클립을 빠르게 반복해 버둥거린다. 색·가라앉기·파티클은 서브시스템이 맡는다. 되돌리지 않는다(다시 하기는 맵을 새로 연다)
		void BeginLavaDeath();
		bool IsLavaDying() const;

		// BeginLavaDeath 의 반대. 목숨이 남아 되살아날 때 부른다. 입력·이동(Falling)·애니메이션 고르기를 다시 켜고 재생 속도를 되돌린다
		// 위치와 보이기는 부르는 쪽이 정한다. 타 죽는 중이 아니면 아무것도 하지 않는다
		void EndLavaDeath();

	protected:
		float ResolveMaxWalkSpeed(bool Crouching, bool SprintPressed) const override;

	private:
		// 게임 인스턴스의 보유 명령 서브시스템. 게임 인스턴스가 없으면(에디터 등) nullptr
		Engine::UEscapeCommandSubsystem* GetCommandSubsystem() const;
		// F: 범위 안의 루트 아이템을 주움
		void HandlePickupPress();
		// 좌클릭 누름: 미리보기 시작(명령이 있는 칸이면 해제). 처음 방향은 누르고 있는 WASD 방향(카메라 기준). 떼면 Input 에서 확정
		void HandleArrowPress(const Core::FInput& Input);
		// 미리보기 중 WASD 로 방향 변경(카메라 기준)
		void HandleArrowDirectionInput(const Core::FInput& Input);
		// 카메라 전방을 W 로 본 입력(앞 +1/뒤 -1, 오른쪽 +1/왼쪽 -1)을 동서남북으로 맞춤. 입력이 없으면 None
		Engine::EEscapeDirection ResolveCameraRelativeDirection(float ForwardInput, float RightInput) const;
		// 지금 누르고 있는 WASD 의 카메라 기준 방향. 아무것도 누르지 않았으면 None
		Engine::EEscapeDirection ResolveHeldDirection(const Core::FInput& Input) const;
		// 미리보기 중 이동 대신 시점 회전만 처리
		void HandleLookInput(const Core::FInput& Input);
		Engine::AEscapeGrid* ResolveGrid();
		FVector GetFootLocation() const;
		float GetCameraYaw() const;

		void ApplyEscapeMovementSettings();
		// SettingsAsset 이 있으면 그 에셋의 이동·점프 값을 이동 컴포넌트와 이 캐릭터에 덮어씀(모든 레벨에서 같은 값을 쓰기 위함)
		void ApplySettingsAsset();
		// 공중에서 Space: 남은 점프 횟수가 있으면 위로 다시 튀어 오름(2단 점프). 땅에 닿으면 횟수 초기화
		void HandleAirJump(bool WasGroundedBeforeInput);
		// Space 를 떼면 상승 속도를 줄여 낮게 뜀(JumpCutMultiplier). 점프 직후 한 번만 적용
		void ApplyJumpCut();
		// 땅 점프(Jump) 속도로 위로 튀어 오름. 코요테 점프와 선입력 점프가 같이 씀
		void LaunchGroundJump();
		// 땅에 서 있을 때 발밑 칸의 흐름(컨베이어)만큼 밀림. 막히면 벽을 따라 미끄러짐
		void ApplyGroundFlow(float DeltaTime);
		void ApplyEscapeCameraSettings();
		// 플레이 시작 때 카메라가 입구 정문(본대 스포너)을 바라보게 함
		void FaceCameraTowardCrowdGate();
		// 마우스 휠: 위로 굴리면 줌인(카메라가 가까워짐), 아래로 굴리면 줌아웃
		void HandleZoomInput(const Core::FInput& Input);
		// 카메라 거리를 목표 거리로 부드럽게 옮김
		void UpdateCameraZoom(float DeltaTime);
		// 맵에 저장된 캐릭터 에셋 대신 강아지 메시를 쓰고, 애니메이션 그래프 없이 시퀀스 하나씩 재생하도록 바꿈
		void ApplyPupAssets();
		// 이동 상태(서기·달리기·점프·2단 점프·낙하·착지·화살표 배치)에 맞는 강아지 시퀀스를 고름
		void UpdatePupAnimation(float DeltaTime);
		// 점프·공중 점프·착지 순간과, 땅에서 걸은 거리마다 발소리를 낸다
		void UpdateMovementSounds(float DeltaTime);

		// SK_Pup.fbx 에 든 강아지 클립. 값은 경로 표의 순서
		enum class EPupClip : Uint8 { Idle, Run, Jump, DoubleJump, Fall, Land, Point };
		// 클립을 처음부터 재생. 한 번만 재생하는 클립은 길이(초)만큼 다른 반복 클립으로 넘어가지 않음
		void PlayPupClip(EPupClip Clip);

	private:
		// 화살표를 놓을 칸을 찾을 때 발에서 칸 중심까지 허용하는 최대 수평 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Escape Command", Getter = GetMaxArrowPlaceDistance, Setter = SetMaxArrowPlaceDistance)
		float mMaxArrowPlaceDistance{3.0f};

		// 달리기 구분 없이 항상 쓰는 이동 속도(m/s). 맵에 저장된 Jog/Sprint 속도와 Shift 입력은 무시한다.
		// 칸을 크게 만든 맵은 같은 시간에 지나가도록 칸 크기 비율만큼 올린다
		UPROPERTY(Edit, Serialize, Category = "Escape Movement")
		float mRunSpeed{13.0f};

		// 땅을 떠난 뒤까지 합친 최대 점프 횟수. 2면 2단 점프, 1이면 기존 한 번 점프
		UPROPERTY(Edit, Serialize, Category = "Escape Movement")
		Uint32 mMaxJumpCount{2};

		// 이번 공중 체공 동안 쓴 점프 횟수(런타임 전용). 걸어서 떨어지면 첫 점프를 쓴 것으로 침
		Uint32 mJumpCount{0};

		// 이동·점프 값을 담은 Escape Character Settings 에셋. 시작할 때 아래 값과 이동 컴포넌트 값을 이 에셋 값으로 덮어씀.
		// 비워 두면 기본 에셋(Settings/EscapeSettings.masset)을 쓰므로 레벨마다 지정할 필요가 없음. 에셋 파일이 없으면 이 캐릭터의 값을 그대로 씀
		UPROPERTY(Edit, Serialize, Category = "Escape Jump", Meta = (AssetType = "EscapeSettings", EmptyLabel = "Default (Settings/EscapeSettings)"))
		Core::FString mSettingsAssetPath{};

		// 발판을 걸어서 벗어난 뒤에도 이 시간(초) 안에 Space 를 누르면 땅 점프(첫 점프)로 침. 0 이면 끔
		UPROPERTY(Edit, Serialize, Category = "Escape Jump")
		float mCoyoteTime{0.1f};

		// 점프할 수 없을 때(공중 점프를 다 씀 등) 누른 Space 를 이 시간(초) 동안 기억했다가 착지하면 바로 점프. 0 이면 끔
		UPROPERTY(Edit, Serialize, Category = "Escape Jump")
		float mJumpBufferTime{0.12f};

		// 상승 중에 Space 를 떼면 위 속도에 곱함. 1 이면 끔(항상 같은 높이), 0.5 면 짧게 누를 때 낮게 뜀
		UPROPERTY(Edit, Serialize, Category = "Escape Jump")
		float mJumpCutMultiplier{1.0f};

		// 공중 점프(2단 점프)의 위 방향 속도(m/s). 0 이하면 땅 점프 속도(JumpZVelocity)와 같음
		UPROPERTY(Edit, Serialize, Category = "Escape Jump")
		float mAirJumpZVelocity{0.0f};

		// 공중 점프 순간 수평 속도에 곱함. 1 이면 그대로, 0 이면 수평으로 멈추고 수직으로만 뜀
		UPROPERTY(Edit, Serialize, Category = "Escape Jump")
		float mAirJumpHorizontalScale{1.0f};

		// 런타임 상태: 땅을 떠난 뒤 코요테 남은 시간, 선입력 남은 시간, 점프 컷 적용 가능 여부, 코요테 점프 애니메이션 표시용
		float mCoyoteTimer{0.0f};
		float mJumpBufferTimer{0.0f};
		bool mJumpCutArmed{false};
		bool mPupGroundJumpPending{false};

		// 시작할 때 카메라 거리(m). 맵 전체 흐름이 보이도록 멀리 둔다
		UPROPERTY(Edit, Serialize, Category = "Escape Camera")
		float mDefaultZoomDistance{14.0f};

		// 줌인했을 때 가장 가까운 카메라 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Escape Camera")
		float mMinZoomDistance{6.0f};

		// 줌아웃했을 때 가장 먼 카메라 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Escape Camera")
		float mMaxZoomDistance{24.0f};

		// 휠 한 칸에 바뀌는 카메라 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Escape Camera")
		float mZoomStep{2.0f};

		// 목표 거리로 따라가는 빠르기. 클수록 빨리 도착하고, 0이면 바로 바뀜
		UPROPERTY(Edit, Serialize, Category = "Escape Camera")
		float mZoomSmoothSpeed{10.0f};

		// 휠로 정한 목표 카메라 거리(m). BeginPlay 에서 처음 거리로 맞춤
		float mZoomTargetDistance{14.0f};

		// 강아지 애니메이션 상태(런타임 전용). 클립이 바뀔 때만 시퀀스를 갈아 끼움
		EPupClip mPupClip{EPupClip::Idle};
		// 남은 한 번 재생 클립(Jump·DoubleJump·Land) 시간(초). 0 이하면 반복 클립을 고름
		float mPupOneShotTimeLeft{0.0f};
		// 지난 틱의 공중 여부와 수직 속도. 이륙·착지·2단 점프 순간을 알아내는 데 씀
		bool mPupWasInAir{false};
		float mPupLastVerticalSpeed{0.0f};

		// 움직임 소리 상태(런타임 전용). 지난 틱의 공중 여부와 수직 속도, 다음 발소리까지 남은 거리(m)
		bool mSoundWasInAir{false};
		float mSoundLastVerticalSpeed{0.0f};
		float mFootstepDistanceLeft{0.0f};

		// 용암에 타 죽는 중(런타임 전용). 켜지면 입력·이동·애니메이션 고르기를 멈춤
		bool mLavaDying{false};

		CoreUObject::TObjectRef<Engine::AEscapeGrid> mGrid{};
		Engine::EEscapeCommand mSelectedCommand{Engine::EEscapeCommand::Turn};

		// 가진 명령 비트(EscapeCommand::ToBit). 게임 인스턴스 원본의 복사본
		Uint32 mUnlockedCommands{Engine::EscapeCommand::ToBit(Engine::EEscapeCommand::Turn)};

		CoreUObject::TObjectRef<Engine::AEscapeCommandPickup> mNearbyPickup{};
	};

}
