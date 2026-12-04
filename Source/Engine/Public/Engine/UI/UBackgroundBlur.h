#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/UI/UWidget.h"

#include "UBackgroundBlur.generated.h"

namespace Engine {

	// 자기보다 먼저 그려진 화면(3D 장면과 아래 ZOrder의 UI)을 흐리게 해서 자기 영역에 그리는 위젯
	// 렌더 불투명도로 흐림을 서서히 켜고 끌 수 있다
	UCLASS()
	class UBackgroundBlur : public Engine::UWidget {
		GENERATED_BODY()

	public:
		UBackgroundBlur();
		~UBackgroundBlur() override;

	public:
		// 가우시안 표준편차(화면 픽셀). 클수록 더 흐리다
		float GetBlurStrength() const;
		bool SetBlurStrength(float Strength);

		// 모서리 반지름(픽셀)
		float GetCornerRadius() const;
		bool SetCornerRadius(float Radius);

		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;

	private:
		float mBlurStrength{16.0f};
		float mCornerRadius{};
	};

}
