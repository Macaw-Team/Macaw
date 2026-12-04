#pragma once

#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/ATestCharacter.h"
#include "Engine/GameLogic/EEscapeCommand.h"
#include "AEscapeCharacter.generated.h"

namespace Engine {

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
		void Input(const Core::FInput& Input, float DeltaTime) override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

		// 화살표 배치 미리보기 중인지
		bool IsPlacingArrow() const;
		void CancelArrowPlacement();

		// 좌클릭으로 놓을 명령 종류. E/Q 로 순환(좌클릭을 누르고 있는 동안이면 미리보기에도 반영)
		Engine::EEscapeCommand GetSelectedCommand() const;
		void CycleSelectedCommand(Int32 Step);

		float GetMaxArrowPlaceDistance() const;
		bool SetMaxArrowPlaceDistance(float Distance);

	private:
		// 좌클릭 누름: 미리보기 시작(명령이 있는 칸이면 해제). 떼면 Input 에서 확정
		void HandleArrowPress();
		// 미리보기 중 WASD 로 방향 변경(카메라 기준)
		void HandleArrowDirectionInput(const Core::FInput& Input);
		// 미리보기 중 이동 대신 시점 회전만 처리
		void HandleLookInput(const Core::FInput& Input);
		Engine::AEscapeGrid* ResolveGrid();
		FVector GetFootLocation() const;
		float GetCameraYaw() const;

		void ApplyEscapeMovementSettings();
		// 땅에 서 있을 때 발밑 칸의 흐름(컨베이어)만큼 밀림. 막히면 벽을 따라 미끄러짐
		void ApplyGroundFlow(float DeltaTime);
		void ApplyEscapeCameraSettings();

	private:
		// 화살표를 놓을 칸을 찾을 때 발에서 칸 중심까지 허용하는 최대 수평 거리(m)
		UPROPERTY(Edit, Serialize, Category = "Escape Command", Getter = GetMaxArrowPlaceDistance, Setter = SetMaxArrowPlaceDistance)
		float mMaxArrowPlaceDistance{3.0f};

		CoreUObject::TObjectRef<Engine::AEscapeGrid> mGrid{};
		Engine::EEscapeCommand mSelectedCommand{Engine::EEscapeCommand::Turn};
	};

}
