#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include "UFastForwardSubsystem.generated.h"

namespace Engine {

	// Week15 배속 기능을 맡는 월드 서브시스템
	// 스테이지를 플레이하는 동안 Shift를 누르고 있으면 월드 시간(UWorldSettings TimeDilation)을 2배로 흐르게 한다
	// 메인 메뉴, 스테이지 클리어 연출, 화면 전환 중에는 배속하지 않는다
	// 단, 클리어 후 용암이 다 차오르기를 기다리는 동안(UStageClearSubsystem::IsAwaitingLava)에는 입력 없이 4배속한다 (맵에 남은 군중이 없으면 16배속)
	// 일시정지 메뉴와 도움말 창은 월드를 멈추므로 그동안은 배속이 의미가 없다
	UCLASS()
	class UFastForwardSubsystem final : public Engine::UWorldSubsystem {
		GENERATED_BODY()

	public:
		// 클리어 후 용암이 다 차오를 때까지의 배속 배율
		static constexpr float LavaRushScale{4.0f};
		// 클리어 후 용암을 기다리는데 맵에 남은 군중이 없을 때의 배속 배율
		static constexpr float LavaRushEmptyScale{16.0f};
		// 용암을 기다린 지 실제 LavaRushLateDelaySeconds가 지나도 안 끝나면(끼인 사람, 같은 길을 계속 도는 사람) 이 배율로 용암을 빨리 채운다
		static constexpr float LavaRushLateScale{1000.0f};
		static constexpr float LavaRushLateDelaySeconds{8.0f};

		UFastForwardSubsystem();
		~UFastForwardSubsystem() override;

	public:
		void Deinitialize() override;
		void Tick(float DeltaTime) override;

		// 지금 배속 중인지 여부
		bool IsFastForwarding() const;
		// 지금 적용 중인 배속 배율. 배속 중이 아니면 1
		float GetScale() const;

	private:
		bool IsShiftDown() const;
		// 지금 상황에 맞는 배속 배율
		float ChooseScale() const;
		void SetScale(float Scale);
		// 월드 배속 상한(20배)을 넘는 용암 대기 배속은 스테이지 타이머를 직접 앞당겨 채운다
		void AdvanceLavaBeyondCap(float DeltaTime);

	private:
		float mScale{1.0f};
		// 배속을 켜기 전의 TimeDilation. 끌 때 이 값으로 되돌린다
		float mBaseTimeDilation{1.0f};
	};

}
