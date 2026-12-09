#include "Engine/GameLogic/AEscapeSwitch.h"
#include "Core/Log/Log.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UBillboardTextComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/Crowd/ACrowdSpawner.h"
#include "Engine/Crowd/UCrowdSubsystem.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "Engine/Week15/MenuButtonSounds.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace Engine {

	namespace {
		// 바닥 판(칸 4m 보다 조금 작게)과 그 위 버튼 크기(m)
		constexpr float FrameSize{3.6f};
		constexpr float FrameThickness{0.1f};
		constexpr float ButtonSize{2.6f};
		constexpr float ButtonThickness{0.12f};
		// 눌리면 버튼이 내려가는 깊이(m). 판 위로 살짝만 남음
		constexpr float ButtonPressDepth{0.1f};
		// 액터 위치가 바닥에 딱 붙어 있어도 아래층 칸으로 잡히지 않게 칸을 찾을 때 올려 보는 높이(m)
		constexpr float CellProbeHeight{0.1f};
		// 눌림 모션: 내려가다 바닥을 조금 지나쳤다가(깊이의 이 비율만큼) 되돌아와 멈춤
		constexpr float PressOvershoot{0.25f};
		// 모션 진행도에서 버튼이 바닥에 닿는 지점(PressCurve 의 DropPart 안). 여기서 눌림 색으로 바뀜
		constexpr float PressColorAlpha{0.6f};

		// 0~1 진행도를 내려간 정도(0 = 올라옴, 1 = 눌림)로. 앞 70%는 가속하며 지나치게 내려가고, 뒤 30%는 되돌아옴
		float PressCurve(float Alpha) {
			constexpr float DropPart{0.7f};

			if (Alpha <= 0.0f) {
				return 0.0f;
			}

			if (Alpha >= 1.0f) {
				return 1.0f;
			}

			if (Alpha < DropPart) {
				const float T{Alpha / DropPart};
				return (1.0f + PressOvershoot) * T * T;
			}

			const float T{(Alpha - DropPart) / (1.0f - DropPart)};
			const float Ease{1.0f - (1.0f - T) * (1.0f - T)};
			return 1.0f + PressOvershoot * (1.0f - Ease);
		}
		constexpr float SnapTolerance{0.001f};

		// 필요 인원 눈금: 판 테두리(버튼 바깥) 둘레에 놓는 막대
		constexpr Int32 MaxSegments{24};
		constexpr float SegmentHeight{0.08f};
		// 판 윗면에서 살짝 띄움. 같은 높이 면이 겹쳐 깜빡이는(z-fighting) 것을 막음
		constexpr float SegmentLift{0.02f};
		constexpr float SegmentFill{0.72f};
	}

	AEscapeSwitch::AEscapeSwitch() = default;

	AEscapeSwitch::~AEscapeSwitch() = default;

	bool AEscapeSwitch::InitializeDefaultComponents() {
		if (!GetComponents().empty()) {
			return false;
		}

		// 크기를 갖지 않는 뿌리. 판과 버튼의 비균등 스케일이 서로에게 번지지 않게 둘 다 이 뿌리에 붙임
		auto Root{CoreUObject::NewObject<Engine::USceneComponent>()};
		Root->SetName("Root");
		Engine::USceneComponent* RootPtr{Root.get()};

		if (!AddComponent(std::move(Root))) {
			return false;
		}

		auto Frame{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
		Frame->SetName("Frame");
		Frame->SetPrimitiveType(Engine::EPrimitiveType::Cube);
		Frame->SetCollisionEnabled(false);
		Frame->SetTransform(FTransform{FVector{0.0f, 0.0f, FrameThickness * 0.5f}, FQuat{}, FVector{FrameSize, FrameSize, FrameThickness}});
		Engine::UStaticMeshComponent* FramePtr{Frame.get()};

		if (!AddComponent(std::move(Frame))) {
			return false;
		}

		auto Button{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
		Button->SetName("Button");
		Button->SetPrimitiveType(Engine::EPrimitiveType::Cube);
		Button->SetCollisionEnabled(false);
		Button->SetTransform(FTransform{FVector{0.0f, 0.0f, FrameThickness + ButtonThickness * 0.5f}, FQuat{}, FVector{ButtonSize, ButtonSize, ButtonThickness}});
		Engine::UStaticMeshComponent* ButtonPtr{Button.get()};

		if (!AddComponent(std::move(Button))) {
			return false;
		}

		FramePtr->SetAttachParent(RootPtr);
		ButtonPtr->SetAttachParent(RootPtr);
		mFrame = FramePtr;
		mButton = ButtonPtr;
		ApplyMaterials();

		return true;
	}

	void AEscapeSwitch::BeginPlay() {
		Engine::AActor::BeginPlay();

		mPressed = false;
		mPressElapsed = 0.0f;
		mPressedLook = false;
		mHasCell = false;
		SnapToGrid();
		ApplyButtonHeight();
		ApplyMaterials();
		BuildCountIndicator();
	}

	void AEscapeSwitch::Tick(float DeltaTime) {
		Engine::AActor::Tick(DeltaTime);

		// 눌린 뒤에는 버튼이 내려가는 모션만 진행
		if (mPressed) {
			if (mPressElapsed < mPressDuration) {
				mPressElapsed = std::min(mPressElapsed + DeltaTime, mPressDuration);
				ApplyButtonHeight();
			}

			// 버튼이 바닥에 닿는 순간 눌림 색으로 바꿈
			if (!mPressedLook && (mPressDuration <= 0.0f || mPressElapsed >= mPressDuration * PressColorAlpha)) {
				mPressedLook = true;
				ApplyMaterials();
			}

			return;
		}

		if (!mEnabled) {
			return;
		}

		// 격자는 자기 BeginPlay 에서 칸을 만드므로 칸이 생긴 뒤에 스위치 칸을 찾음
		if (!mHasCell && !ResolveCell()) {
			return;
		}

		const Uint32 Count{CountCrowdOnSwitch()};
		UpdateCountIndicator(Count);

		if (Count >= static_cast<Uint32>(std::max(mRequiredCount, 1))) {
			Press();
		}
	}

	void AEscapeSwitch::EndPlay() {
		mHasCell = false;

		Engine::AActor::EndPlay();
	}

	bool AEscapeSwitch::Press() {
		if (mPressed || !mEnabled) {
			return false;
		}

		mPressed = true;
		mPressElapsed = 0.0f;
		ApplyButtonHeight();
		UpdateCountIndicator(static_cast<Uint32>(std::max(mRequiredCount, 1)));
		Engine::PlayWeek15Sound(GetWorld(), Engine::Week15Sound::SwitchPress, 0.8f);
		UE_LOG(LogTemp, Log, "EscapeSwitch: {} pressed.", GetName());
		ReleaseWaitingSpawners();
		mOnSwitchPressed.Broadcast(this);

		return true;
	}

	bool AEscapeSwitch::IsPressed() const {
		return mPressed;
	}

	Engine::AEscapeSwitch::FSwitchPressedDelegate& AEscapeSwitch::GetOnSwitchPressed() {
		return mOnSwitchPressed;
	}

	bool AEscapeSwitch::GetSwitchCell(Engine::FEscapeCellIndex& OutCell) const {
		OutCell = mCell;

		return mHasCell;
	}

	const Core::FString& AEscapeSwitch::GetSwitchTag() const {
		return mSwitchTag;
	}

	bool AEscapeSwitch::SetSwitchTag(const Core::FString& Tag) {
		mSwitchTag = Tag;

		return true;
	}

	bool AEscapeSwitch::IsTagPressed(const Engine::UWorld* World, const Core::FString& Tag) {
		if (World == nullptr || Tag.empty()) {
			return false;
		}

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				const Engine::AEscapeSwitch* Switch{CoreUObject::Cast<Engine::AEscapeSwitch>(Actor.get())};

				if (Switch != nullptr && Switch->mPressed && Switch->mSwitchTag == Tag) {
					return true;
				}
			}
		}

		return false;
	}

	Int32 AEscapeSwitch::GetRequiredCount() const {
		return mRequiredCount;
	}

	bool AEscapeSwitch::SetRequiredCount(Int32 Count) {
		if (Count < 1) {
			return false;
		}

		mRequiredCount = Count;

		return true;
	}

	const Core::FString& AEscapeSwitch::GetFrameMaterialPath() const {
		return mFrameMaterialPath;
	}

	bool AEscapeSwitch::SetFrameMaterialPath(const Core::FString& Path) {
		mFrameMaterialPath = Path;
		ApplyMaterials();

		return true;
	}

	const Core::FString& AEscapeSwitch::GetIdleMaterialPath() const {
		return mIdleMaterialPath;
	}

	bool AEscapeSwitch::SetIdleMaterialPath(const Core::FString& Path) {
		mIdleMaterialPath = Path;
		ApplyMaterials();

		return true;
	}

	const Core::FString& AEscapeSwitch::GetPressedMaterialPath() const {
		return mPressedMaterialPath;
	}

	bool AEscapeSwitch::SetPressedMaterialPath(const Core::FString& Path) {
		mPressedMaterialPath = Path;
		ApplyMaterials();

		return true;
	}

	float AEscapeSwitch::GetPressDuration() const {
		return mPressDuration;
	}

	bool AEscapeSwitch::SetPressDuration(float Duration) {
		if (!std::isfinite(Duration) || Duration < 0.0f) {
			return false;
		}

		mPressDuration = Duration;

		return true;
	}

	bool AEscapeSwitch::IsSnapToGrid() const {
		return mSnapToGrid;
	}

	bool AEscapeSwitch::SetSnapToGrid(bool Snap) {
		mSnapToGrid = Snap;
		SnapToGrid();

		return true;
	}

	bool AEscapeSwitch::IsSwitchEnabled() const {
		return mEnabled;
	}

	bool AEscapeSwitch::SetSwitchEnabled(bool Enabled) {
		mEnabled = Enabled;

		return true;
	}

	Engine::UStaticMeshComponent* AEscapeSwitch::GetFrame() const {
		return mFrame.Get();
	}

	Engine::UStaticMeshComponent* AEscapeSwitch::GetButton() const {
		return mButton.Get();
	}

	void AEscapeSwitch::OnWorldChanged(Engine::UWorld* PreviousWorld) {
		(void)PreviousWorld;

		SnapToGrid();
	}

	void AEscapeSwitch::OnActorTransformChanged(const FTransform& PreviousTransform) {
		(void)PreviousTransform;

		SnapToGrid();
	}

	void AEscapeSwitch::SnapToGrid() {
		// 맞추는 중에 옮긴 것이 다시 이 함수를 부르므로 한 번만 돌게 막음
		if (!mSnapToGrid || mSnapping) {
			return;
		}

		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(GetWorld())};

		if (Grid == nullptr || Grid->GetCellSize() <= 0.0f) {
			return;
		}

		// 칸 번호와 중심은 격자 원점과 칸 크기만으로 정해지므로 에디터(칸 배열이 없을 때)에서도 맞출 수 있음
		const float CellSize{Grid->GetCellSize()};
		const FVector& Origin{Grid->GetGridOrigin()};
		const FVector Location{GetActorLocation()};
		const float CellX{std::floor((Location.x - Origin.x) / CellSize)};
		const float CellY{std::floor((Location.y - Origin.y) / CellSize)};
		const FVector Snapped{Origin.x + (CellX + 0.5f) * CellSize, Origin.y + (CellY + 0.5f) * CellSize, Location.z};

		if (std::abs(Snapped.x - Location.x) <= SnapTolerance && std::abs(Snapped.y - Location.y) <= SnapTolerance) {
			return;
		}

		mSnapping = true;
		SetActorLocation(Snapped);
		mSnapping = false;
	}

	bool AEscapeSwitch::ResolveCell() {
		const Engine::AEscapeGrid* Grid{Engine::AEscapeGrid::Find(GetWorld())};

		if (Grid == nullptr || !Grid->HasCells()) {
			return false;
		}

		Engine::FEscapeCellIndex Cell{};

		if (!Grid->WorldToCell(GetActorLocation() + FVector{0.0f, 0.0f, CellProbeHeight}, Cell)) {
			UE_LOG(LogTemp, Warning, "EscapeSwitch: {} is outside the escape grid.", GetName());
			mEnabled = false;

			return false;
		}

		mCell = Cell;
		mHasCell = true;

		return true;
	}

	Uint32 AEscapeSwitch::CountCrowdOnSwitch() const {
		Engine::UWorld* World{GetWorld()};
		const Engine::UCrowdSubsystem* Crowd{World != nullptr ? World->GetSubsystem<Engine::UCrowdSubsystem>() : nullptr};

		if (Crowd == nullptr || !Crowd->IsRunning()) {
			return 0;
		}

		// 층까지 같은 칸만 셈. 위아래로 겹친 다른 층 바닥의 사람은 세지 않음
		return Crowd->CountAgentsInCell(mCell.mX, mCell.mY, mCell.mZ);
	}

	void AEscapeSwitch::ReleaseWaitingSpawners() {
		Engine::UWorld* World{GetWorld()};

		if (mSwitchTag.empty() || World == nullptr) {
			return;
		}

		Uint32 Released{};

		for (const Engine::ULevel* Level : World->GetActiveLevels()) {
			if (Level == nullptr) {
				continue;
			}

			for (const auto& Actor : Level->GetActors()) {
				Engine::ACrowdSpawner* Spawner{CoreUObject::Cast<Engine::ACrowdSpawner>(Actor.get())};

				// 태그가 맞는지, 이미 내보냈는지는 스포너가 판단함
				if (Spawner != nullptr && !Spawner->IsPendingDestroy() && Spawner->HandleSwitchPressed(mSwitchTag)) {
					++Released;
				}
			}
		}

		if (Released == 0) {
			UE_LOG(LogTemp, Warning, "EscapeSwitch: {} found no crowd spawner waiting for tag '{}'.", GetName(), mSwitchTag);
		}
	}

	void AEscapeSwitch::ApplyButtonHeight() {
		Engine::UStaticMeshComponent* Button{GetButton()};

		if (Button == nullptr) {
			return;
		}

		// 버튼 높이를 액터 위치 기준으로 다시 계산해 모션이 몇 프레임을 거쳐도 어긋나지 않게 함
		const float Alpha{!mPressed ? 0.0f : mPressDuration > 0.0f ? mPressElapsed / mPressDuration : 1.0f};
		const float Lift{FrameThickness + ButtonThickness * 0.5f - ButtonPressDepth * PressCurve(Alpha)};
		FTransform Transform{Button->GetTransform()};
		Transform.mLocation = GetActorLocation() + FVector{0.0f, 0.0f, Lift};
		Button->SetTransform(Transform);
	}

	void AEscapeSwitch::BuildCountIndicator() {
		mShownCount = -1;

		if (!mShowCountIndicator) {
			return;
		}

		const FVector Center{GetActorLocation()};

		// 맵마다 판·버튼 크기를 바꿔 둘 수 있으므로(칸 6 m 맵은 5.4 m 판) 실제 컴포넌트 크기로 테두리 자리를 잡음
		const Engine::UStaticMeshComponent* FrameMesh{GetFrame()};
		const Engine::UStaticMeshComponent* ButtonMesh{GetButton()};
		const float FrameHalf{FrameMesh != nullptr ? FrameMesh->GetTransform().mScale.x * 0.5f : FrameSize * 0.5f};
		const float ButtonHalf{ButtonMesh != nullptr ? ButtonMesh->GetTransform().mScale.x * 0.5f : ButtonSize * 0.5f};
		const float FrameTop{FrameMesh != nullptr ? FrameMesh->GetTransform().mLocation.z + FrameMesh->GetTransform().mScale.z * 0.5f - Center.z : FrameThickness};
		const float SegmentRing{(FrameHalf + ButtonHalf) * 0.5f};
		const float SegmentWidth{std::max((FrameHalf - ButtonHalf) * 0.6f, 0.05f)};

		// 이미 만들었으면(같은 월드에서 다시 BeginPlay) 그대로 씀
		if (mSegments.empty()) {
			const Int32 Count{std::clamp(mRequiredCount, 1, MaxSegments)};
			const float Perimeter{SegmentRing * 8.0f};
			const float Step{Perimeter / static_cast<float>(Count)};
			const float Length{std::min(Step * SegmentFill, SegmentRing * 2.0f)};

			for (Int32 Index{}; Index < Count; ++Index) {
				auto Segment{CoreUObject::NewObject<Engine::UStaticMeshComponent>()};
				Segment->SetName(("CountSegment_" + std::to_string(Index)).c_str());
				Segment->SetPrimitiveType(Engine::EPrimitiveType::Cube);
				Segment->SetCollisionEnabled(false);
				Segment->SetCastShadow(false);
				Segment->SetMaterialPath(mIndicatorDimMaterialPath);

				// 북서쪽 모서리에서 시계 방향으로 둘레를 따라 놓음(북 → 동 → 남 → 서)
				const float Along{(static_cast<float>(Index) + 0.5f) * Step};
				const Int32 Edge{std::min(static_cast<Int32>(Along / (SegmentRing * 2.0f)), 3)};
				const float U{Along - static_cast<float>(Edge) * SegmentRing * 2.0f - SegmentRing};
				FVector Offset{};
				FVector Scale{};

				switch (Edge) {
					case 0: Offset = {U, SegmentRing, 0.0f}; Scale = {Length, SegmentWidth, SegmentHeight}; break;
					case 1: Offset = {SegmentRing, -U, 0.0f}; Scale = {SegmentWidth, Length, SegmentHeight}; break;
					case 2: Offset = {-U, -SegmentRing, 0.0f}; Scale = {Length, SegmentWidth, SegmentHeight}; break;
					default: Offset = {-SegmentRing, U, 0.0f}; Scale = {SegmentWidth, Length, SegmentHeight}; break;
				}

				Offset.z = FrameTop + SegmentLift + SegmentHeight * 0.5f;
				Segment->SetTransform(FTransform{Center + Offset, FQuat{}, Scale});
				Engine::UStaticMeshComponent* SegmentPtr{Segment.get()};

				if (AddComponent(std::move(Segment))) {
					mSegments.push_back(SegmentPtr);
				}
			}
		}

		if (mCountLabel == nullptr && mCountLabelHeight > 0.0f) {
			auto Label{CoreUObject::NewObject<Engine::UBillboardTextComponent>()};
			Label->SetName("CountLabel");
			Label->SetTextSize(std::max(mCountLabelSize, 0.1f));
			Label->SetTextColor({1.0f, 1.0f, 1.0f, 1.0f});
			// 벽·메시에 가려지면 안 보이게 깊이 비교(끄면 늘 보임)
			Label->SetDepthTest(mCountLabelDepthTest);
			Label->SetTransform(FTransform{Center + FVector{0.0f, 0.0f, mCountLabelHeight}, FQuat{}, FVector{1.0f, 1.0f, 1.0f}});
			Engine::UBillboardTextComponent* LabelPtr{Label.get()};

			if (AddComponent(std::move(Label))) {
				mCountLabel = LabelPtr;
			}
		}

		UpdateCountIndicator(0);
	}

	void AEscapeSwitch::UpdateCountIndicator(Uint32 Count) {
		if (!mShowCountIndicator) {
			return;
		}

		const Int32 Required{std::max(mRequiredCount, 1)};
		const Int32 Shown{std::min(static_cast<Int32>(std::min<Uint32>(Count, 1000000u)), Required)};

		if (Shown == mShownCount) {
			return;
		}

		mShownCount = Shown;

		// 눈금 하나 = 필요 인원 / 눈금 수. 다 차야 마지막 눈금이 켜짐
		const Int32 SegmentCount{static_cast<Int32>(mSegments.size())};
		const Int32 Lit{SegmentCount > 0 ? Shown * SegmentCount / Required : 0};

		for (Int32 Index{}; Index < SegmentCount; ++Index) {
			Engine::UStaticMeshComponent* Segment{mSegments[static_cast<std::size_t>(Index)]};
			const Core::FString& Path{Index < Lit ? mIndicatorLitMaterialPath : mIndicatorDimMaterialPath};

			if (Segment != nullptr && Segment->GetMaterialPath() != Path) {
				Segment->SetMaterialPath(Path);
			}
		}

		if (mCountLabel != nullptr) {
			mCountLabel->SetText(std::to_string(Shown) + "/" + std::to_string(Required));
			// 아무도 없으면 흰색, 모이는 중이면 노랑, 다 차면(눌림) 초록
			const FVector4 Color{Shown >= Required ? FVector4{0.4f, 1.0f, 0.45f, 1.0f} : Shown > 0 ? FVector4{1.0f, 0.85f, 0.25f, 1.0f} : FVector4{1.0f, 1.0f, 1.0f, 1.0f}};
			mCountLabel->SetTextColor(Color);
		}
	}

	void AEscapeSwitch::ApplyMaterials() {
		if (Engine::UStaticMeshComponent* Frame{GetFrame()}; Frame != nullptr && Frame->GetMaterialPath() != mFrameMaterialPath) {
			Frame->SetMaterialPath(mFrameMaterialPath);
		}

		const Core::FString& ButtonPath{mPressedLook ? mPressedMaterialPath : mIdleMaterialPath};

		if (Engine::UStaticMeshComponent* Button{GetButton()}; Button != nullptr && Button->GetMaterialPath() != ButtonPath) {
			Button->SetMaterialPath(ButtonPath);
		}
	}

}
