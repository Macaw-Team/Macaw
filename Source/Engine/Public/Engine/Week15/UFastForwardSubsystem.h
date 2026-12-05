#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include "UFastForwardSubsystem.generated.h"

namespace Engine {

	// Week15 배속 기능을 맡는 월드 서브시스템
	// 스테이지를 플레이하는 동안 Shift를 누르고 있으면 월드 시간(UWorldSettings TimeDilation)을 2배로 흐르게 한다
	// 메인 메뉴, 스테이지 클리어 연출, 화면 전환 중에는 배속하지 않는다
	// 일시정지 메뉴와 도움말 창은 월드를 멈추므로 그동안은 배속이 의미가 없다
	UCLASS()
	class UFastForwardSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		UFastForwardSubsystem();
		~UFastForwardSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 지금 배속 중인지 여부
		bool IsFastForwarding() const;

	private:
		bool IsShiftDown() const;
		// 배속을 막는 상황인지 여부
		bool IsBlocked() const;
		void SetFastForwarding(bool FastForwarding);

	private:
		bool mFastForwarding{};
		// 배속을 켜기 전의 TimeDilation. 끌 때 이 값으로 되돌린다
		float mBaseTimeDilation{1.0f};
	};

}
