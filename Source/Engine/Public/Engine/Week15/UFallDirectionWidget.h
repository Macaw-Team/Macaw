#pragma once

#include "Core/Math/FVector.h"
#include "Core/Math/FVector2.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/UI/UUserWidget.h"

#include <array>

#include "UFallDirectionWidget.generated.h"

namespace Engine {
	struct FWidgetDrawList;
	struct FWidgetRect;

	// 화면 밖에서 사람이 떨어지면 그쪽 화면 가장자리에 붉은 빛 번짐, 바깥을 가리키는 화살표, "-N" 숫자를 잠깐 띄우는 인게임 위젯(표시 전용)
	// 떨어지기 시작한 위치는 군중 서브시스템(UCrowdSubsystem)에서 받고, 플레이어 카메라로 화면에 투영해 화면 안이면 무시한다
	// 표시는 떨어진 월드 위치를 기억하고 매 프레임 다시 투영하므로, 카메라를 돌리면 화살표도 가장자리를 따라 움직인다
	// 카메라를 돌려 그 위치가 화면 안에 들어오면 표시를 흐리고, 다시 벗어나면 남은 시간 동안 되살린다
	// 표시가 남아 있는 곳 가까이에서 또 떨어지면 같은 표시에 숫자를 더하고 시간을 다시 잰다
	// 위치가 매 프레임 바뀌므로 위젯 트리 대신 드로우 명령을 직접 낸다(빛 번짐은 방사형 그라데이션 타원, 화살표는 돌린 캡슐 사각형)
	UCLASS()
	class UFallDirectionWidget : public Engine::UUserWidget {
		GENERATED_BODY()

	public:
		UFallDirectionWidget();
		~UFallDirectionWidget() override;

	public:
		void NativeTick(float DeltaTime) override;
		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;

		// 표시를 허용할지 정한다. 막으면 떠 있던 표시도 모두 지우고 그동안 떨어진 사람은 무시한다
		void SetShouldShow(bool ShouldShow);

	private:
		// 한 곳의 표시 상태
		struct FIndicator {
			// 떨어진 위치(월드). 묶인 인원의 평균이다
			FVector mLocation{};
			// 이곳에서 떨어진 인원. 0이면 빈 칸
			Uint32 mCount{};
			// 마지막으로 떨어진 뒤 지난 시간(초)
			float mElapsed{};
			// 이번 프레임에 그 위치를 가리키는 화면 방향(단위 벡터, 아래가 +Y)
			FVector2 mDirection{0.0f, 1.0f};
			// 화면 밖이라 보여야 하는 정도(0~1). 화면 안에 들어오면 줄어든다
			float mOffscreen{1.0f};
		};

		static constexpr Int32 MaxIndicators{8};

		// 군중에서 새로 떨어진 위치를 받아 화면 밖인 것만 가까운 표시에 묶어 센다
		void ConsumeFalls();
		// 표시마다 화면 방향과 화면 밖 정도를 다시 구한다
		void UpdateDirections(float DeltaTime);
		// 월드 위치를 가리키는 화면 방향(단위 벡터)을 OutDirection에 넣는다. 화면 밖이면 true
		// 카메라가 없으면 false이며 OutDirection은 바꾸지 않는다
		bool ProjectDirection(const FVector& WorldLocation, FVector2& OutDirection) const;
		void DrawIndicator(const FIndicator& Indicator, const Engine::FWidgetRect& Rect, float Opacity, Int32 ZOrder, Engine::FWidgetDrawList& OutDrawList) const;

	private:
		std::array<FIndicator, MaxIndicators> mIndicators{};
		// 마지막으로 처리한 군중의 추락 번호
		Uint32 mLastFallSerial{};
		bool mFallSerialInitialized{};
		bool mShouldShow{true};
		// 마지막으로 그린 논리 뷰포트 크기. 투영할 때 화면 비율에 쓴다. 그리기 전에는 16:9로 본다
		mutable FVector2 mViewportSize{2560.0f, 1440.0f};
	};
}
