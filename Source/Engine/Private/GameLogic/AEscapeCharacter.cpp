#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Asset/FAssetManager.h"
#include "Core/Input.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FVector2.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USkeletalMeshComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/APlayerController.h"
#include "Engine/Audio/UAudioSubsystem.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/ULevel.h"
#include "Engine/Collision/FHitResult.h"
#include "Engine/GameLogic/AEscapeCommandPickup.h"
#include "Engine/GameLogic/AEscapeGrid.h"
#include "Engine/GameLogic/EscapeCharacterSettingsAssets.h"
#include "Engine/GameLogic/UEscapeCharacterSettings.h"
#include "Engine/UWorld.h"
#include "Engine/GameLogic/UEscapeCommandSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>

using namespace Core::Literals;

namespace Engine {

	namespace {
		constexpr float EscapeJogSpeed{8.0f};
		constexpr float EscapeSprintSpeed{13.0f};
		constexpr float EscapeCrouchSpeed{3.0f};
		constexpr float JumpZVelocity{ 6.0f };
		// 용암에 타 죽을 때 Fall 클립 재생 속도. 빠르게 돌려 버둥거리게 보임
		constexpr float LavaDeathPlayRate{1.6f};

		// 플레이어 강아지 에셋. SourceArt/Pup/SK_Pup.fbx 를 Content/Characters/Pup 에 임포트한 결과(임포터가 SK_Pup 하위 폴더를 만듦)
		constexpr const char* PupMeshPath{"Characters/Pup/SK_Pup/SK_Pup.masset"};
		constexpr const char* PupSkeletonPath{"Characters/Pup/SK_Pup/SK_Pup_Skeleton.masset"};

		// EPupClip 순서와 같은 클립 경로와, 한 번만 재생하는 클립의 길이(초, 30fps 기준). 0 이면 반복 클립
		struct FPupClipInfo {
			const char* mPath;
			float mOneShotSeconds;
		};

		constexpr FPupClipInfo PupClips[]{
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Idle.masset", 0.0f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Run.masset", 0.0f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Jump.masset", 0.4f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_DoubleJump.masset", 0.5f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Fall.masset", 0.0f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Land.masset", 0.3f},
			{"Characters/Pup/SK_Pup/Animations/SK_Pup_Anim_Point.masset", 0.0f},
		};

		// 명령 확정 소리: 짖는 소리 중 하나를 고르되 바로 전과 같은 소리는 피함
		void PlayCommandPlaceSound(const Engine::UWorld* World) {
			constexpr std::size_t Count{std::size(Engine::Week15Sound::CommandPlace)};
			static std::minstd_rand Random{std::random_device{}()};
			static std::size_t Last{Count};

			std::size_t Index{std::uniform_int_distribution<std::size_t>{0, Count - 1}(Random)};

			if (Count > 1 && Index == Last) {
				Index = (Index + 1) % Count;
			}

			Last = Index;
			Engine::PlayWeek15Sound(World, Engine::Week15Sound::CommandPlace[Index]);
		}

		// 맵의 입구 정문(본대 군중이 나오는 곳) 위치를 찾는다. 스위치를 기다리지 않는 스포너들의 인원 가중 평균
		// 정문이 없거나(메뉴·천국 맵) 인원이 0이면 false
		bool FindCrowdGateLocation(const Engine::UWorld* World, FVector& OutLocation) {
			if (World == nullptr) {
				return false;
			}

			FVector Sum{};
			float TotalWeight{};

			for (const Engine::ULevel* Level : World->GetActiveLevels()) {
				if (Level == nullptr) {
					continue;
				}

				for (const auto& Actor : Level->GetActors()) {
					if (Actor == nullptr || Actor->IsPendingDestroy()) {
						continue;
					}

					const auto* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())};

					if (Spawner == nullptr || !Spawner->GetWaitSwitchTag().empty() || Spawner->GetCount() <= 0) {
						continue;
					}

					const float Weight{static_cast<float>(Spawner->GetCount())};
					Sum += Spawner->GetActorLocation() * Weight;
					TotalWeight += Weight;
				}
			}

			if (TotalWeight <= 0.0f) {
				return false;
			}

			OutLocation = Sum * (1.0f / TotalWeight);
			return true;
		}

		// 음높이를 바꿔 소리를 낸다. 오디오가 없으면 아무것도 하지 않음
		void PlayPitchedSound(const Engine::UWorld* World, const char* Path, float Volume, float Pitch) {
			const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};

			if (Engine::UAudioSubsystem* Audio{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UAudioSubsystem>() : nullptr}) {
				Audio->PlaySound2D(Path, Volume, Pitch);
			}
		}
	}

	AEscapeCharacter::AEscapeCharacter() {
		SetJogSpeed(EscapeJogSpeed);
		SetSprintSpeed(EscapeSprintSpeed);
		SetCrouchSpeed(EscapeCrouchSpeed);
	}

	AEscapeCharacter::~AEscapeCharacter() = default;

	bool AEscapeCharacter::InitializeDefaultComponents() {
		if (!Engine::ATestCharacter::InitializeDefaultComponents()) {
			return false;
		}

		ApplyEscapeMovementSettings();
		ApplyEscapeCameraSettings();

		return true;
	}

	void AEscapeCharacter::BeginPlay() {
		Engine::ATestCharacter::BeginPlay();

		// 이전 레벨이나 메뉴 이동 전에 얻은 명령을 게임 인스턴스에서 복사해 옴
		if (const Engine::UEscapeCommandSubsystem* Commands{GetCommandSubsystem()}) {
			mUnlockedCommands = Commands->GetUnlockedCommands();
		}

		if (!HasCommand(mSelectedCommand)) {
			mSelectedCommand = Engine::EEscapeCommand::Turn;
		}

		// 캡슐은 충돌용이라 게임 화면에 보이지 않게 함. 레벨에 저장된 값과 상관없이 매번 숨김
		if (Engine::UCapsuleComponent* Capsule{GetCapsuleComponent()}) {
			Capsule->SetHiddenInGame(true);
		}

		ApplySettingsAsset();
		ApplyPupAssets();

		// 줌은 처음 카메라 거리에서 시작
		if (const Engine::USpringArmComponent* Boom{GetCameraBoom()}) {
			mZoomTargetDistance = std::clamp(Boom->GetTargetArmLength(), std::min(mMinZoomDistance, mMaxZoomDistance), std::max(mMinZoomDistance, mMaxZoomDistance));
		}

		FaceCameraTowardCrowdGate();
	}

	// 플레이 시작 때 카메라가 입구 정문(군중이 쏟아져 나오는 문)을 정면으로 바라보게 yaw 를 돌린다. 모든 맵에 적용, 정문이 없는 맵은 그대로
	void AEscapeCharacter::FaceCameraTowardCrowdGate() {
		Engine::USpringArmComponent* Boom{GetCameraBoom()};
		FVector Gate{};

		if (Boom == nullptr || !FindCrowdGateLocation(GetWorld(), Gate)) {
			return;
		}

		const FVector Location{GetActorLocation()};
		const float DeltaX{Gate.x - Location.x};
		const float DeltaY{Gate.y - Location.y};

		// 정문 바로 위에서 시작하면 방향이 정해지지 않으므로 그대로 둠
		if (DeltaX * DeltaX + DeltaY * DeltaY < 1.0f) {
			return;
		}

		const float Yaw{std::atan2(DeltaY, DeltaX) * 180.0f / 3.14159265358979323846f};
		FRotator Rotation{Boom->GetControlRotation()};
		Rotation.yaw = Yaw;
		Boom->SetControlRotation(Rotation);
		Boom->UpdateDesiredArmLocation(0.0f);

		// 컨트롤러 마우스 룩을 쓰는 경우 스프링 암이 컨트롤러 회전을 따르므로 같이 맞춤
		if (Engine::UWorld* World{GetWorld()}) {
			if (Engine::APlayerController* Controller{World->GetFirstPlayerController()}; Controller != nullptr && Controller->GetPawn() == this) {
				FRotator ControlRotation{Controller->GetControlRotation()};
				ControlRotation.yaw = Yaw;
				Controller->SetControlRotation(ControlRotation);
			}
		}
	}

	void AEscapeCharacter::Input(const Core::FInput& Input, float DeltaTime) {
		// 타 죽는 동안에는 아무 입력도 받지 않음
		if (mLavaDying) {
			return;
		}

		// 휠 줌은 화살표 미리보기 중에도 받음
		HandleZoomInput(Input);

		// 좌클릭을 누르면 미리보기 시작(명령이 있는 칸이면 해제)
		if (Input.WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game)) {
			HandleArrowPress(Input);
		}

		// F: 범위 안의 루트 아이템(새 명령)을 주움
		if (Input.WasPressed(Core::EKey::F, Core::EInputRoute::Game)) {
			HandlePickupPress();
		}

		// U(디버그): 모든 명령을 바로 얻음
		if (Input.WasPressed(Core::EKey::U, Core::EInputRoute::Game)) {
			UnlockAllCommands();
		}

		// E/Q: 가진 명령 사이에서 놓을 명령 종류 변경. 누르고 있는 동안이면 미리보기도 바로 바뀜
		if (Input.WasPressed(Core::EKey::E, Core::EInputRoute::Game)) {
			CycleSelectedCommand(1);
		} else if (Input.WasPressed(Core::EKey::Q, Core::EInputRoute::Game)) {
			CycleSelectedCommand(-1);
		}

		if (IsPlacingArrow()) {
			// 누르고 있는 동안에는 WASD 가 이동 대신 화살표 방향을 바꾸므로 시점 회전만 처리
			Engine::APawn::Input(Input, DeltaTime);
			HandleLookInput(Input);
			HandleArrowDirectionInput(Input);

			// 좌클릭을 떼면 확정. 떼는 입력을 놓쳐도(포커스 이동 등) 버튼이 올라가 있으면 확정
			if (!Input.IsDown(Core::EKey::MouseLeft, Core::EInputRoute::Game)) {
				if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
					// 방향을 고르지 않은 채 떼면 그때 누르고 있는 WASD 방향, 그것도 없으면 카메라 전방으로 놓음
					if (Engine::EscapeCommand::UsesDirection(Grid->GetPreviewCommand()) && Grid->GetPreviewDirection() == Engine::EEscapeDirection::None) {
						Engine::EEscapeDirection Direction{ResolveHeldDirection(Input)};

						if (Direction == Engine::EEscapeDirection::None) {
							Direction = ResolveCameraRelativeDirection(1.0f, 0.0f);
						}

						Grid->SetPreviewDirection(Direction != Engine::EEscapeDirection::None ? Direction : Engine::EEscapeDirection::North);
					}

					if (Grid->ConfirmPreview()) {
						PlayCommandPlaceSound(GetWorld());
					}
				}
			}
		} else {
			// 땅 점프는 부모가 처리하므로, 같은 프레임에 공중 점프가 겹치지 않게 입력 전 상태를 기억
			const Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};
			const bool WasGrounded{Movement != nullptr && Movement->IsMovingOnGround()};

			Engine::ATestCharacter::Input(Input, DeltaTime);

			if (Input.WasPressed(Core::EKey::Space, Core::EInputRoute::Game)) {
				HandleAirJump(WasGrounded);
			}

			if (Input.WasReleased(Core::EKey::Space, Core::EInputRoute::Game)) {
				ApplyJumpCut();
			}
		}
	}

	void AEscapeCharacter::HandleAirJump(bool WasGroundedBeforeInput) {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr) {
			return;
		}

		if (WasGroundedBeforeInput) {
			// 이번 Space 는 부모의 땅 점프로 쓰임
			if (Movement->IsFalling()) {
				mJumpCount = 1;
				mCoyoteTimer = 0.0f;
				mJumpCutArmed = true;
			}

			return;
		}

		if (!Movement->IsFalling()) {
			return;
		}

		// 코요테: 걸어서 발판을 막 벗어난 직후면 이 Space 를 땅 점프(첫 점프)로 침. 공중 점프는 그대로 남음
		if (mCoyoteTimer > 0.0f && mJumpCount == 0) {
			LaunchGroundJump();
			return;
		}

		// 점프 없이 떨어지는 중이면 땅 점프 한 번을 이미 쓴 것으로 침
		mJumpCount = std::max(mJumpCount, 1u);

		if (mJumpCount >= mMaxJumpCount) {
			// 더 뛸 수 없음. 곧 착지하면 바로 뛰도록 입력을 기억
			mJumpBufferTimer = mJumpBufferTime;
			return;
		}

		// 기본은 첫 점프와 같은 높이(JumpZVelocity). AirJumpZVelocity 가 있으면 그 값. 떨어지던 속도는 버림
		FVector Velocity{Movement->GetVelocity()};
		Velocity.x *= mAirJumpHorizontalScale;
		Velocity.y *= mAirJumpHorizontalScale;
		Velocity.z = mAirJumpZVelocity > 0.0f ? mAirJumpZVelocity : Movement->GetJumpZVelocity();

		if (Movement->SetVelocity(Velocity)) {
			++mJumpCount;
			mJumpCutArmed = true;
		}
	}

	void AEscapeCharacter::LaunchGroundJump() {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr) {
			return;
		}

		FVector Velocity{Movement->GetVelocity()};
		Velocity.z = Movement->GetJumpZVelocity();

		if (Movement->SetVelocity(Velocity)) {
			mJumpCount = 1;
			mCoyoteTimer = 0.0f;
			mJumpBufferTimer = 0.0f;
			mJumpCutArmed = true;
			// 이미 공중이라 위로 크게 빨라지지만 2단 점프 클립이 아니라 점프 클립을 재생
			mPupGroundJumpPending = true;
		}
	}

	void AEscapeCharacter::ApplyJumpCut() {
		if (!mJumpCutArmed) {
			return;
		}

		mJumpCutArmed = false;

		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr || mJumpCutMultiplier >= 1.0f || !Movement->IsFalling()) {
			return;
		}

		FVector Velocity{Movement->GetVelocity()};

		if (Velocity.z > 0.0f) {
			Velocity.z *= std::max(mJumpCutMultiplier, 0.0f);
			Movement->SetVelocity(Velocity);
		}
	}

	void AEscapeCharacter::EndPlay() {
		CancelArrowPlacement();
		mGrid = {};

		Engine::ATestCharacter::EndPlay();
	}

	bool AEscapeCharacter::IsPlacingArrow() const {
		// 미리보기 상태는 격자가 가지므로 격자에 물어봄
		const Engine::AEscapeGrid* Grid{mGrid.Get()};

		return Grid != nullptr && !Grid->IsPendingDestroy() && Grid->HasPreview();
	}

	void AEscapeCharacter::CancelArrowPlacement() {
		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			Grid->CancelPreview();
		}
	}

	Engine::EEscapeCommand AEscapeCharacter::GetSelectedCommand() const {
		return mSelectedCommand;
	}

	void AEscapeCharacter::CycleSelectedCommand(Int32 Step) {
		// 가진 명령만 순환. 한 바퀴를 돌아도 없으면(가진 게 하나뿐) 그대로
		const Int32 Count{static_cast<Int32>(Engine::EscapeCommand::Last) - static_cast<Int32>(Engine::EscapeCommand::First) + 1};
		const Int32 Direction{Step < 0 ? -1 : 1};
		Engine::EEscapeCommand Next{mSelectedCommand};

		for (Int32 Tried{}; Tried < Count; ++Tried) {
			Next = Engine::EscapeCommand::Cycle(Next, Direction);

			if (HasCommand(Next)) {
				break;
			}
		}

		if (!HasCommand(Next) || Next == mSelectedCommand) {
			return;
		}

		mSelectedCommand = Next;
		Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::CommandCycle);

		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			Grid->SetPreviewCommand(mSelectedCommand);
		}
	}

	bool AEscapeCharacter::HasCommand(Engine::EEscapeCommand Command) const {
		if (Command == Engine::EEscapeCommand::None) {
			return false;
		}

		return Engine::EscapeCommand::IsDefaultUnlocked(Command) || (mUnlockedCommands & Engine::EscapeCommand::ToBit(Command)) != 0u;
	}

	bool AEscapeCharacter::UnlockCommand(Engine::EEscapeCommand Command) {
		if (Command == Engine::EEscapeCommand::None) {
			return false;
		}

		const bool Added{!HasCommand(Command)};
		mUnlockedCommands |= Engine::EscapeCommand::ToBit(Command);

		// 다음 레벨과 메뉴 이동 뒤에도 남도록 게임 인스턴스 원본에도 기록
		if (Engine::UEscapeCommandSubsystem* Commands{GetCommandSubsystem()}) {
			Commands->UnlockCommand(Command);
		}

		// 얻은 명령은 해금만 하고 지금 고른 명령은 그대로 둔다. 고른 명령이 없을 때만(해금 상태가 아닐 때) 얻은 명령을 고름
		if (!HasCommand(mSelectedCommand)) {
			mSelectedCommand = Command;

			if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
				Grid->SetPreviewCommand(mSelectedCommand);
			}
		}

		return Added;
	}

	Int32 AEscapeCharacter::UnlockAllCommands() {
		// UnlockCommand 는 얻은 명령을 선택하므로, 고르고 있던 명령을 기억했다가 되돌림
		const Engine::EEscapeCommand Selected{mSelectedCommand};
		Int32 Added{};

		for (Int32 Index{static_cast<Int32>(Engine::EscapeCommand::First)}; Index <= static_cast<Int32>(Engine::EscapeCommand::Last); ++Index) {
			if (UnlockCommand(static_cast<Engine::EEscapeCommand>(Index))) {
				++Added;
			}
		}

		mSelectedCommand = HasCommand(Selected) ? Selected : Engine::EscapeCommand::First;

		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			Grid->SetPreviewCommand(mSelectedCommand);
		}

		return Added;
	}

	void AEscapeCharacter::SetNearbyPickup(Engine::AEscapeCommandPickup* Pickup) {
		mNearbyPickup = Pickup;
	}

	void AEscapeCharacter::ClearNearbyPickup(Engine::AEscapeCommandPickup* Pickup) {
		// 겹친 두 아이템 사이를 지날 때 다른 아이템의 이탈로 지우지 않게, 기억한 아이템일 때만 지움
		if (mNearbyPickup.Get() == Pickup) {
			mNearbyPickup = nullptr;
		}
	}

	Engine::AEscapeCommandPickup* AEscapeCharacter::GetNearbyPickup() const {
		Engine::AEscapeCommandPickup* Pickup{mNearbyPickup.Get()};

		return Pickup != nullptr && !Pickup->IsPendingDestroy() ? Pickup : nullptr;
	}

	Engine::UEscapeCommandSubsystem* AEscapeCharacter::GetCommandSubsystem() const {
		const Engine::UGameInstance* GameInstance{GetGameInstance()};

		return GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UEscapeCommandSubsystem>() : nullptr;
	}

	void AEscapeCharacter::HandlePickupPress() {
		if (Engine::AEscapeCommandPickup* Pickup{GetNearbyPickup()}) {
			mNearbyPickup = nullptr;
			Pickup->Collect(*this);
		}
	}

	float AEscapeCharacter::GetMaxArrowPlaceDistance() const {
		return mMaxArrowPlaceDistance;
	}

	bool AEscapeCharacter::SetMaxArrowPlaceDistance(float Distance) {
		if (!std::isfinite(Distance) || Distance < 0.0f) {
			return false;
		}

		mMaxArrowPlaceDistance = Distance;

		return true;
	}

	void AEscapeCharacter::HandleArrowPress(const Core::FInput& Input) {
		Engine::AEscapeGrid* Grid{ResolveGrid()};

		if (Grid == nullptr) {
			return;
		}

		// 이전 미리보기가 남아 있으면 확정하지 않고 새로 시작
		Grid->CancelPreview();

		Engine::FEscapeCellIndex Cell{};

		if (!Grid->FindBestCell(GetFootLocation(), mMaxArrowPlaceDistance, Cell)) {
			return;
		}

		// 명령이 있는 칸이면 해제
		if (Grid->GetCommand(Cell) != Engine::EEscapeCommand::None) {
			if (Grid->RemoveCommand(Cell)) {
				Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::CommandRemove);
			}

			return;
		}

		if (!Grid->CanPlaceCommand(Cell)) {
			return;
		}

		// 방향 전환은 누르는 순간 잡고 있던 WASD 방향(카메라 전방 = W)으로 미리보기 시작. 아무것도 안 잡고 있으면 방향 없이
		// 사방 선택 파티클이 뜨고, 누른 채 WASD 로 방향을 고르면 그 방향 화살표로 바뀜.
		// 떼면 확정(끝까지 방향을 고르지 않았으면 카메라 전방으로 놓임)
		const Engine::EEscapeDirection Direction{Engine::EscapeCommand::UsesDirection(mSelectedCommand) ? ResolveHeldDirection(Input) : Engine::EEscapeDirection::None};
		Grid->BeginPreview(Cell, mSelectedCommand, Direction);
	}

	void AEscapeCharacter::HandleArrowDirectionInput(const Core::FInput& Input) {
		float ForwardInput{};
		float RightInput{};

		if (Input.WasPressed(Core::EKey::W, Core::EInputRoute::Game)) {
			ForwardInput = 1.0f;
		} else if (Input.WasPressed(Core::EKey::S, Core::EInputRoute::Game)) {
			ForwardInput = -1.0f;
		} else if (Input.WasPressed(Core::EKey::D, Core::EInputRoute::Game)) {
			RightInput = 1.0f;
		} else if (Input.WasPressed(Core::EKey::A, Core::EInputRoute::Game)) {
			RightInput = -1.0f;
		} else {
			return;
		}

		const Engine::EEscapeDirection Direction{ResolveCameraRelativeDirection(ForwardInput, RightInput)};

		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			const Engine::EEscapeDirection Previous{Grid->GetPreviewDirection()};
			Grid->SetPreviewDirection(Direction);

			// 방향이 실제로 바뀌었을 때만 소리를 냄
			if (Grid->GetPreviewDirection() != Previous) {
				Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::CommandRotate);
			}
		}
	}

	Engine::EEscapeDirection AEscapeCharacter::ResolveCameraRelativeDirection(float ForwardInput, float RightInput) const {
		if (std::fabs(ForwardInput) < 0.0001f && std::fabs(RightInput) < 0.0001f) {
			return Engine::EEscapeDirection::None;
		}

		// 이동과 같은 카메라 기준 축을 사용해 화면 위쪽(W)이 화면에서도 위쪽을 가리키게 함
		const float YawRadians{GetCameraYaw() * 3.14159265358979323846f / 180.0f};
		const FVector Forward{std::cos(YawRadians), std::sin(YawRadians), 0.0f};
		const FVector Right{-Forward.y, Forward.x, 0.0f};

		return Engine::EscapeDirection::FromVector(Forward * ForwardInput + Right * RightInput);
	}

	Engine::EEscapeDirection AEscapeCharacter::ResolveHeldDirection(const Core::FInput& Input) const {
		float ForwardInput{};
		float RightInput{};

		if (Input.IsDown(Core::EKey::W, Core::EInputRoute::Game)) {
			ForwardInput += 1.0f;
		}

		if (Input.IsDown(Core::EKey::S, Core::EInputRoute::Game)) {
			ForwardInput -= 1.0f;
		}

		if (Input.IsDown(Core::EKey::D, Core::EInputRoute::Game)) {
			RightInput += 1.0f;
		}

		if (Input.IsDown(Core::EKey::A, Core::EInputRoute::Game)) {
			RightInput -= 1.0f;
		}

		return ResolveCameraRelativeDirection(ForwardInput, RightInput);
	}

	void AEscapeCharacter::HandleLookInput(const Core::FInput& Input) {
		Engine::USpringArmComponent* Boom{GetCameraBoom()};

		if (Boom == nullptr) {
			return;
		}

		const FVector2 MouseDelta{Input.GetMouseDelta(Core::EInputRoute::Game)};

		if (std::fabs(MouseDelta.x) > 0.0001f) {
			Boom->AddControlYawInput(MouseDelta.x * GetLookSensitivity());
		}

		if (std::fabs(MouseDelta.y) > 0.0001f) {
			Boom->AddControlPitchInput(-MouseDelta.y * GetLookSensitivity());
		}
	}

	void AEscapeCharacter::Tick(float DeltaTime) {
		Engine::ATestCharacter::Tick(DeltaTime);

		if (!HasBegunPlay()) {
			return;
		}

		// 벽이 강아지를 가려 반투명해지는 동안에만 외곽선과 벽 뒤 실루엣을 켬(렌더러 FPlayerOutlinePass). 스프링 암 결과라 한 틱 늦을 수 있음
		if (Engine::USkeletalMeshComponent* PupMesh{GetMesh()}) {
			const Engine::USpringArmComponent* Boom{GetCameraBoom()};
			PupMesh->SetOutlineEnabled(Boom != nullptr && Boom->IsTargetOccluded());
		}

		// 타 죽는 동안에는 흐름에 밀리지도, 클립을 바꾸지도 않음(Fall 클립 유지)
		if (mLavaDying) {
			return;
		}

		// 땅에 닿으면 점프 횟수 초기화. 땅에 있는 동안 코요테 시간을 채우고, 벗어나면 줄임
		if (const Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()}; Movement != nullptr) {
			if (Movement->IsMovingOnGround()) {
				mJumpCount = 0;
				mCoyoteTimer = mCoyoteTime;
				mJumpCutArmed = false;

				// 공중에서 눌러 둔 점프가 아직 유효하면 착지 즉시 점프
				if (mJumpBufferTimer > 0.0f) {
					mJumpBufferTimer = 0.0f;
					Jump();

					if (Movement->IsFalling()) {
						mJumpCount = 1;
						mCoyoteTimer = 0.0f;
						mJumpCutArmed = true;
						mPupGroundJumpPending = true;
					}
				}
			} else {
				mCoyoteTimer = std::max(mCoyoteTimer - DeltaTime, 0.0f);
			}

			mJumpBufferTimer = std::max(mJumpBufferTimer - DeltaTime, 0.0f);
		}

		ApplyGroundFlow(DeltaTime);
		UpdateCameraZoom(DeltaTime);
		UpdatePupAnimation(DeltaTime);
		UpdateMovementSounds(DeltaTime);
	}

	void AEscapeCharacter::UpdateMovementSounds(float DeltaTime) {
		// 공중에서 한 틱 만에 위로 이만큼(m/s) 빨라지면 공중 점프로 봄(UpdatePupAnimation 과 같은 기준)
		constexpr float AirJumpBoost{3.0f};
		// 이보다 빠르게(m/s) 떨어지다 닿아야 착지 소리를 냄. 계단 정도의 작은 낙차는 조용히 넘김
		constexpr float MinLandFallSpeed{4.0f};
		// 발소리 간격(m) = 기본 보폭 + 속도 × 배율. 빨리 달릴수록 보폭이 넓어져 소리가 너무 촘촘해지지 않음
		constexpr float BaseStride{1.2f};
		constexpr float StridePerSpeed{0.12f};
		// 이보다 느리면(m/s) 서 있는 것으로 봄
		constexpr float MinStepSpeed{0.5f};
		constexpr float JumpVolume{0.5f};
		constexpr float AirJumpPitch{1.25f};
		constexpr float LandVolume{0.6f};
		constexpr float FootstepVolume{0.3f};

		const Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};
		const Engine::UWorld* World{GetWorld()};

		if (Movement == nullptr || World == nullptr) {
			return;
		}

		const FVector Velocity{Movement->GetVelocity()};
		const bool InAir{Movement->IsFalling()};

		if (InAir && !mSoundWasInAir) {
			// 걸어서 떨어질 때(위로 속도가 없을 때)는 소리를 내지 않음
			if (Velocity.z > 0.0f) {
				PlayPitchedSound(World, Engine::Week15Sound::PlayerJump, JumpVolume, 1.0f);
			}
		} else if (InAir && Velocity.z - mSoundLastVerticalSpeed > AirJumpBoost) {
			PlayPitchedSound(World, Engine::Week15Sound::PlayerJump, JumpVolume, AirJumpPitch);
		} else if (!InAir && mSoundWasInAir && -mSoundLastVerticalSpeed > MinLandFallSpeed) {
			PlayPitchedSound(World, Engine::Week15Sound::PlayerLand, LandVolume, 1.0f);
			// 착지 직후 바로 발소리가 겹치지 않게 한 걸음 쉼
			mFootstepDistanceLeft = BaseStride;
		}

		mSoundWasInAir = InAir;
		mSoundLastVerticalSpeed = Velocity.z;

		const float Speed{std::sqrt(Velocity.x * Velocity.x + Velocity.y * Velocity.y)};

		if (InAir || !Movement->IsMovingOnGround() || Speed < MinStepSpeed || !std::isfinite(DeltaTime)) {
			// 멈췄다가 다시 걸으면 반 걸음 뒤에 첫 발소리
			mFootstepDistanceLeft = std::min(mFootstepDistanceLeft, BaseStride * 0.5f);
			return;
		}

		mFootstepDistanceLeft -= Speed * std::max(0.0f, DeltaTime);

		if (mFootstepDistanceLeft > 0.0f) {
			return;
		}

		mFootstepDistanceLeft = BaseStride + Speed * StridePerSpeed;

		// 같은 발소리가 연달아 나지 않게 고르고, 음높이를 조금씩 흔들어 단조롭지 않게 함
		constexpr std::size_t Count{std::size(Engine::Week15Sound::PlayerFootstep)};
		static std::minstd_rand Random{std::random_device{}()};
		static std::size_t Last{Count};
		std::size_t Index{std::uniform_int_distribution<std::size_t>{0, Count - 1}(Random)};

		if (Count > 1 && Index == Last) {
			Index = (Index + 1) % Count;
		}

		Last = Index;
		const float Pitch{std::uniform_real_distribution<float>{0.9f, 1.1f}(Random)};
		PlayPitchedSound(World, Engine::Week15Sound::PlayerFootstep[Index], FootstepVolume, Pitch);
	}

	void AEscapeCharacter::BeginLavaDeath() {
		if (mLavaDying) {
			return;
		}

		mLavaDying = true;
		CancelArrowPlacement();

		// 중력·바닥 판정 없이 서브시스템이 위치를 옮기며 가라앉힘
		if (Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()}) {
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(Engine::EMovementMode::None);
		}

		PlayPupClip(EPupClip::Fall);

		if (Engine::USkeletalMeshComponent* Mesh{GetMesh()}) {
			Mesh->SetPlayRate(LavaDeathPlayRate);
		}
	}

	bool AEscapeCharacter::IsLavaDying() const {
		return mLavaDying;
	}

	void AEscapeCharacter::EndLavaDeath() {
		if (!mLavaDying) {
			return;
		}

		mLavaDying = false;
		mJumpCount = 0;
		mPupWasInAir = false;
		mPupLastVerticalSpeed = 0.0f;
		mPupOneShotTimeLeft = 0.0f;

		if (Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()}) {
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(Engine::EMovementMode::Falling);
		}

		PlayPupClip(EPupClip::Fall);

		if (Engine::USkeletalMeshComponent* Mesh{GetMesh()}) {
			Mesh->SetPlayRate(1.0f);
		}
	}

	void AEscapeCharacter::ApplyPupAssets() {
		Engine::USkeletalMeshComponent* Mesh{GetMesh()};

		if (Mesh == nullptr) {
			return;
		}

		// 맵에는 사람 캐릭터 경로가 저장돼 있으므로 플레이 시작 때 덮어씀. 강아지 에셋이 아직 없으면 기존 캐릭터를 그대로 둠
		if (!SetDefaultSkeletonPath(PupSkeletonPath) || !SetDefaultMeshPath(PupMeshPath)) {
			return;
		}

		// 사람용 애니메이션 그래프는 본 구조가 달라 못 쓰므로 그래프를 끄고 시퀀스 하나씩 재생
		SetDefaultAnimGraphPath({});
		Mesh->SetAnimClass({});
		// 강아지 FBX 는 사람 캐릭터와 정면이 반대라서, 사람용 보정(Yaw 90)에서 180도 더 돌림.
		// SetTransform 은 월드 변환이므로 캡슐(루트) 기준 상대 변환에 루트의 월드 변환을 곱해 넣음
		if (const Engine::USceneComponent* Root{GetRootComponent()}) {
			const FTransform PupRelative{FVector{0.0f, 0.0f, -0.90f}, FQuat{FRotator{0.0f, -90.0f, 0.0f}}, FVector{1.0f, 1.0f, 1.0f}};
			Mesh->SetTransform(PupRelative * Root->GetTransform());
		}
		mPupWasInAir = false;
		mPupLastVerticalSpeed = 0.0f;
		PlayPupClip(EPupClip::Idle);
	}

	void AEscapeCharacter::PlayPupClip(EPupClip Clip) {
		Engine::USkeletalMeshComponent* Mesh{GetMesh()};

		if (Mesh == nullptr) {
			return;
		}

		const FPupClipInfo& Info{PupClips[static_cast<Uint8>(Clip)]};
		mPupClip = Clip;
		mPupOneShotTimeLeft = Info.mOneShotSeconds;
		// 한 번 재생 클립은 끝 포즈에서 멈춤. 경로를 다시 넣으면 같은 클립이라도 처음부터 재생
		Mesh->SetLooping(Info.mOneShotSeconds <= 0.0f);
		Mesh->SetPlayRate(1.0f);
		Mesh->SetAnimationPath(Info.mPath);
	}

	void AEscapeCharacter::UpdatePupAnimation(float DeltaTime) {
		Engine::USkeletalMeshComponent* Mesh{GetMesh()};
		const Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		// 강아지 에셋을 못 불러 사람 캐릭터 그래프를 쓰는 중이면 손대지 않음
		if (Mesh == nullptr || Movement == nullptr || Mesh->GetAnimationPath().empty()) {
			return;
		}

		const FVector Velocity{Movement->GetVelocity()};
		const float HorizontalSpeed{std::sqrt(Velocity.x * Velocity.x + Velocity.y * Velocity.y)};
		const bool InAir{Movement->IsFalling()};

		// TODO(human): 달리기로 바꿀 속도 기준과 달리기 재생 속도 배율을 정한다
		constexpr float RunThreshold{0.5f};
		const bool Running{HorizontalSpeed > RunThreshold};
		const float RunPlayRate{std::clamp(HorizontalSpeed / 6.0f, 0.8f, 2.0f)};

		// 공중에서 한 틱 만에 위로 이만큼(m/s) 빨라지면 공중 점프(2단 점프)로 봄. 중력만으로는 위로 빨라지지 않음
		constexpr float PupAirJumpBoost{3.0f};

		// 순간 동작: 이륙(점프면 Jump, 걸어서 떨어지면 Fall), 공중 점프, 착지(멈춰 있을 때만 Land, 달리던 중이면 바로 Run)
		if (InAir && !mPupWasInAir) {
			PlayPupClip(Velocity.z > 0.0f ? EPupClip::Jump : EPupClip::Fall);
		} else if (InAir && Velocity.z - mPupLastVerticalSpeed > PupAirJumpBoost) {
			PlayPupClip(mPupGroundJumpPending ? EPupClip::Jump : EPupClip::DoubleJump);
		} else if (!InAir && mPupWasInAir) {
			PlayPupClip(Running ? EPupClip::Run : EPupClip::Land);
		}

		mPupGroundJumpPending = false;
		mPupWasInAir = InAir;
		mPupLastVerticalSpeed = Velocity.z;
		mPupOneShotTimeLeft -= DeltaTime;

		// 한 번 재생 클립이 끝났으면 지금 상태에 맞는 반복 클립으로. 땅에서 움직이기 시작하면 착지 동작은 끊음
		const bool OneShotPlaying{mPupOneShotTimeLeft > 0.0f && !(mPupClip == EPupClip::Land && Running)};

		if (!OneShotPlaying) {
			EPupClip Loop{EPupClip::Idle};

			if (IsPlacingArrow()) {
				Loop = EPupClip::Point;
			} else if (InAir) {
				Loop = EPupClip::Fall;
			} else if (Running) {
				Loop = EPupClip::Run;
			}

			if (Loop != mPupClip) {
				PlayPupClip(Loop);
			}
		}

		Mesh->SetPlayRate(mPupClip == EPupClip::Run ? RunPlayRate : 1.0f);
	}

	void AEscapeCharacter::HandleZoomInput(const Core::FInput& Input) {
		const float Wheel{Input.GetMouseWheel(Core::EInputRoute::Game)};

		if (Wheel == 0.0f) {
			return;
		}

		// 휠 값은 한 칸에 1. 위(+)로 굴리면 거리를 줄여 줌인
		const float MinDistance{std::min(mMinZoomDistance, mMaxZoomDistance)};
		const float MaxDistance{std::max(mMinZoomDistance, mMaxZoomDistance)};
		mZoomTargetDistance = std::clamp(mZoomTargetDistance - Wheel * mZoomStep, MinDistance, MaxDistance);
	}

	void AEscapeCharacter::UpdateCameraZoom(float DeltaTime) {
		Engine::USpringArmComponent* Boom{GetCameraBoom()};

		if (Boom == nullptr) {
			return;
		}

		const float Current{Boom->GetTargetArmLength()};

		if (Current == mZoomTargetDistance) {
			return;
		}

		// 프레임 속도와 상관없이 같은 느낌으로 다가가게 지수 감쇠. 거의 닿으면 딱 맞춤
		float Next{mZoomTargetDistance};

		if (mZoomSmoothSpeed > 0.0f && DeltaTime > 0.0f) {
			const float Alpha{1.0f - std::exp(-mZoomSmoothSpeed * DeltaTime)};
			Next = Current + (mZoomTargetDistance - Current) * Alpha;

			if (std::abs(mZoomTargetDistance - Next) < 0.01f) {
				Next = mZoomTargetDistance;
			}
		}

		Boom->SetTargetArmLength(Next);
	}

	void AEscapeCharacter::ApplyGroundFlow(float DeltaTime) {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr || !Movement->IsMovingOnGround() || !std::isfinite(DeltaTime) || DeltaTime <= 0.0f) {
			return;
		}

		Engine::AEscapeGrid* Grid{ResolveGrid()};
		Engine::USceneComponent* Updated{Movement->GetUpdatedComponent()};

		if (Grid == nullptr || !Grid->HasCells() || Updated == nullptr) {
			return;
		}

		const FVector Flow{Grid->GetFlowAt(GetFootLocation())};

		if (Flow.LengthSquared() < 0.0001f) {
			return;
		}

		// 걷기 이동은 이미 끝났으므로 흐름만큼 따로 옮김. 낭떠러지로 밀려나면 다음 틱 바닥 검사에서 낙하로 바뀜
		const FVector Delta{Flow.x * DeltaTime, Flow.y * DeltaTime, 0.0f};
		const FQuat Rotation{Updated->GetTransform().mRotation};
		Engine::FHitResult Hit{};

		if (Movement->SafeMoveUpdatedComponent(Delta, Rotation, true, Hit) && Hit.mBlockingHit) {
			Movement->SlideAlongSurface(Delta * (1.0f - std::clamp(Hit.mTime, 0.0f, 1.0f)), Hit);
		}
	}

	Engine::AEscapeGrid* AEscapeCharacter::ResolveGrid() {
		Engine::AEscapeGrid* Grid{mGrid.Get()};

		if (Grid == nullptr || Grid->IsPendingDestroy()) {
			Grid = Engine::AEscapeGrid::Find(GetWorld());
			mGrid = Grid;
		}

		return Grid;
	}

	FVector AEscapeCharacter::GetFootLocation() const {
		FVector Location{GetActorLocation()};

		if (const Engine::UCapsuleComponent* Capsule{GetCapsuleComponent()}) {
			Location.z -= Capsule->GetScaledCapsuleHalfHeight().GetBase();
		}

		return Location;
	}

	float AEscapeCharacter::GetCameraYaw() const {
		const Engine::USpringArmComponent* Boom{GetCameraBoom()};

		return Boom != nullptr ? Boom->GetControlRotation().yaw : FRotator{GetActorTransform().mRotation}.yaw;
	}

	float AEscapeCharacter::ResolveMaxWalkSpeed(bool Crouching, bool) const {
		// 달리기 구분이 없다. Shift는 이동 속도에 쓰지 않는다
		return Crouching ? GetCrouchSpeed() : mRunSpeed;
	}

	void AEscapeCharacter::ApplySettingsAsset() {
		Engine::UWorld* World{GetWorld()};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Assets == nullptr || Movement == nullptr) {
			return;
		}

		Core::FString Error{};
		// 모든 레벨이 같은 값을 쓰도록 비어 있으면 기본 설정 에셋
		static const Core::FString DefaultSettingsPath{"Settings/EscapeSettings.masset"};
		const Core::FString& SettingsPath{mSettingsAssetPath.empty() ? DefaultSettingsPath : mSettingsAssetPath};
		const Engine::UEscapeCharacterSettings* Settings{Engine::LoadEscapeCharacterSettings(*Assets, Core::FilePath::FromUtf8(SettingsPath), Error)};

		if (Settings == nullptr) {
			return;
		}

		mRunSpeed = Settings->mRunSpeed;
		mMaxJumpCount = Settings->mMaxJumpCount;
		mAirJumpZVelocity = Settings->mAirJumpZVelocity;
		mAirJumpHorizontalScale = Settings->mAirJumpHorizontalScale;
		mCoyoteTime = Settings->mCoyoteTime;
		mJumpBufferTime = Settings->mJumpBufferTime;
		mJumpCutMultiplier = Settings->mJumpCutMultiplier;

		Movement->SetMaxWalkSpeed(mRunSpeed);
		Movement->SetMaxAcceleration(Settings->mMaxAcceleration);
		Movement->SetBrakingDecelerationWalking(Settings->mBrakingDeceleration);
		Movement->SetRotationRateYaw(Settings->mRotationRateYaw);
		Movement->SetJumpZVelocity(Settings->mJumpZVelocity);
		Movement->SetGravityScale(Settings->mGravityScale);
		Movement->SetFallGravityMultiplier(Settings->mFallGravityMultiplier);
		Movement->SetAirControl(Settings->mAirControl);
		Movement->SetAirSpeedScale(Settings->mAirSpeedScale);
	}

	void AEscapeCharacter::ApplyEscapeMovementSettings() {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr) {
			return;
		}

		// 입력에 즉각 반응하도록 가속/감속과 회전 속도를 크게 설정
		Movement->SetMaxWalkSpeed(mRunSpeed);
		Movement->SetMaxAcceleration(60.0f);
		Movement->SetBrakingDecelerationWalking(60.0f);
		Movement->SetRotationRateYaw(900.0f);
		Movement->SetOrientRotationToMovement(true);
	}

	void AEscapeCharacter::ApplyEscapeCameraSettings() {
		if (Engine::USpringArmComponent* Boom{GetCameraBoom()}) {
			// 맵 전체 흐름이 보이도록 멀리 떨어진 카메라 거리(m)
			Boom->SetTargetArmLength(mDefaultZoomDistance);
			Boom->SetTargetOffset({0.0f, 0.0f, 0.5f});
			// 멀리 있는 카메라가 지형에 막혀 끌려오지 않도록 충돌 검사를 끄고, 빠른 이동에 맞춰 부드럽게 따라가게 함
			Boom->SetDoCollisionTest(false);
			// 높은 곳에서 내려다보는 시점으로 시작하고, 위아래 시점 범위를 좁게 제한
			Boom->SetInitialPitch(-50.0f);
			Boom->SetMinPitch(-65.0f);
			Boom->SetMaxPitch(-30.0f);
			Boom->SetCameraLagEnabled(true);
			Boom->SetCameraLagSpeed(20.0f);
			Boom->SetCameraRotationLagEnabled(true);
			Boom->SetCameraRotationLagSpeed(8.0f);
		}

		if (Engine::UCameraComponent* Camera{GetFollowCamera()}) {
			Camera->SetUseFieldOfView(true);
			Camera->SetFieldOfView(60.0f * 1_deg);
		}
	}

}
