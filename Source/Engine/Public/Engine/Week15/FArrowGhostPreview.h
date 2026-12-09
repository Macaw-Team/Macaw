#pragma once

#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"

namespace Engine {

	class AActor;
	class UParticleSystemComponent;
	class UWorld;

	// 놓기 전에 화살표가 어디에 어떤 방향으로 놓이는지 흐리게 미리 보여 주는 튜토리얼 안내
	// 플레이어가 선 칸 위에 카메라 정면 방향의 흐린 화살표를 띄운다(WASD 없이 클릭을 떼면 놓이는 모양과 같다)
	// 클릭해 실제 미리보기가 뜨는 동안, 이미 명령이 놓인 칸, 놓을 수 없는 칸에서는 숨기고, 첫 화살표가 놓이면 지우고 끝난다
	// 파티클 에셋(P_ArrowGhost)은 P_Arrow의 투명도만 낮춘 것이다
	class FArrowGhostPreview final {
	public:
		FArrowGhostPreview();
		~FArrowGhostPreview();

	public:
		// 매 프레임 부른다. 이미 끝났으면 아무것도 하지 않는다
		void Update(Engine::UWorld& World);

		// 만든 파티클 액터를 지우고 끝낸다
		void Destroy(Engine::UWorld& World);

		// 월드가 종료되며 액터를 정리하므로 참조만 비운다
		void Forget();

		// 첫 화살표가 놓였거나 Destroy를 불러 더 보이지 않는지
		bool IsFinished() const;

	private:
		// 흐린 화살표를 보이는 파티클 컴포넌트. 처음 부를 때 액터를 만들며, 만들지 못하면 nullptr
		Engine::UParticleSystemComponent* AcquireComponent(Engine::UWorld& World);

		void Show(Engine::UParticleSystemComponent& Component);
		void Hide();

	private:
		CoreUObject::TObjectRef<Engine::AActor> mActor{};
		Int32 mInitialCommandCount{};
		bool mInitialCountCaptured{};
		bool mShown{};
		bool mSpawnFailed{};
		bool mFinished{};
	};

}
