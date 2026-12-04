#include "Engine/GameLogic/AEscapeCharacter.h"
#include "Core/Input.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FVector2.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/Component/UCharacterMovementComponent.h"
#include "Engine/Component/USpringArmComponent.h"
#include "Engine/Collision/FHitResult.h"
#include "Engine/GameLogic/AEscapeGrid.h"

#include <algorithm>
#include <cmath>

using namespace Core::Literals;

namespace Engine {

	namespace {
		constexpr float EscapeJogSpeed{8.0f};
		constexpr float EscapeSprintSpeed{13.0f};
		constexpr float EscapeCrouchSpeed{3.0f};
		constexpr float JumpZVelocity{ 6.0f };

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

	void AEscapeCharacter::Input(const Core::FInput& Input, float DeltaTime) {
		// 좌클릭을 누르면 미리보기 시작(명령이 있는 칸이면 해제)
		if (Input.WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game)) {
			HandleArrowPress();
		}

		// E/Q: 놓을 명령 종류 변경. 누르고 있는 동안이면 미리보기도 바로 바뀜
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
					Grid->ConfirmPreview();
				}
			}
		} else {
			Engine::ATestCharacter::Input(Input, DeltaTime);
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
		mSelectedCommand = Engine::EscapeCommand::Cycle(mSelectedCommand, Step);

		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			Grid->SetPreviewCommand(mSelectedCommand);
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

	void AEscapeCharacter::HandleArrowPress() {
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
			Grid->RemoveCommand(Cell);

			return;
		}

		if (!Grid->CanPlaceCommand(Cell)) {
			return;
		}

		// 캐릭터 전방을 동서남북으로 맞춘 방향으로 미리보기 시작. 떼면 확정
		const FVector Forward{GetActorTransform().mRotation.RotateVector(FVector{1.0f, 0.0f, 0.0f})};
		Engine::EEscapeDirection Direction{Engine::EscapeDirection::FromVector(Forward)};

		if (Direction == Engine::EEscapeDirection::None) {
			Direction = Engine::EEscapeDirection::North;
		}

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

		// 이동과 같은 카메라 기준 축을 사용해 화면 위쪽(W)이 화면에서도 위쪽을 가리키게 함
		const float YawRadians{GetCameraYaw() * 3.14159265358979323846f / 180.0f};
		const FVector Forward{std::cos(YawRadians), std::sin(YawRadians), 0.0f};
		const FVector Right{-Forward.y, Forward.x, 0.0f};
		const Engine::EEscapeDirection Direction{Engine::EscapeDirection::FromVector(Forward * ForwardInput + Right * RightInput)};

		if (Engine::AEscapeGrid* Grid{mGrid.Get()}; Grid != nullptr && !Grid->IsPendingDestroy()) {
			Grid->SetPreviewDirection(Direction);
		}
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

		ApplyGroundFlow(DeltaTime);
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

	void AEscapeCharacter::ApplyEscapeMovementSettings() {
		Engine::UCharacterMovementComponent* Movement{GetCharacterMovement()};

		if (Movement == nullptr) {
			return;
		}

		// 입력에 즉각 반응하도록 가속/감속과 회전 속도를 크게 설정
		Movement->SetMaxWalkSpeed(GetJogSpeed());
		Movement->SetMaxAcceleration(60.0f);
		Movement->SetBrakingDecelerationWalking(60.0f);
		Movement->SetRotationRateYaw(900.0f);
		Movement->SetOrientRotationToMovement(true);
	}

	void AEscapeCharacter::ApplyEscapeCameraSettings() {
		if (Engine::USpringArmComponent* Boom{GetCameraBoom()}) {
			// 맵 전체 흐름이 보이도록 멀리 떨어진 카메라 거리(m)
			Boom->SetTargetArmLength(14.0f);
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
