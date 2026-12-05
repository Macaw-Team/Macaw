#pragma once

#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/UI/FWidgetDrawList.h"
#include "Engine/UI/UWidget.h"
#include "UImage.generated.h"

namespace Asset {
	class UTexture2D;
}

namespace Engine {

	// 단색 사각형 또는 텍스처를 그리는 이미지 위젯
	UCLASS()
	class UImage : public Engine::UWidget {
		GENERATED_BODY()

	public:
		UImage();
		~UImage() override;

	public:
		const FVector4& GetColorAndOpacity() const;
		bool SetColorAndOpacity(const FVector4& Color);

		Asset::UTexture2D* GetTexture() const;
		void SetTexture(Asset::UTexture2D* Texture);

		const FVector4& GetUVRect() const;
		void SetUVRect(const FVector4& UVRect);

		// 모서리 반지름(픽셀). 정사각형에 변 길이의 절반 이상을 주면 원이 된다
		float GetCornerRadius() const;
		bool SetCornerRadius(float Radius);

		// 가장자리 안쪽 외곽선 두께(픽셀). 0이면 외곽선 없음
		float GetOutlineThickness() const;
		bool SetOutlineThickness(float Thickness);

		// 외곽선 색. 위젯 불투명도가 알파에 곱해진다
		const FVector4& GetOutlineColor() const;
		bool SetOutlineColor(const FVector4& Color);

		// 사각형 중심을 축으로 돌리는 각도(도). 양수가 시계 방향. 그리기만 돌며 포인터 판정은 그대로다
		float GetRenderAngle() const;
		bool SetRenderAngle(float Degrees);

		// 채움 그라데이션. 시작 색은 ColorAndOpacity, 끝 색은 EndColor다
		// Start는 시작 색을 그대로 유지하는 구간(0~1)으로, 방사형은 중심에서, 선형은 위에서부터 잰다
		Engine::EWidgetGradientType GetGradientType() const;
		const FVector4& GetGradientColor() const;
		float GetGradientStart() const;
		bool SetGradient(Engine::EWidgetGradientType Type, const FVector4& EndColor, float Start = 0.0f);
		void ClearGradient();

		void CollectDrawCommands(const Engine::FWidgetRect& AllocatedRect, float EffectiveOpacity, Int32 BaseZOrder, Engine::FWidgetDrawList& OutDrawList) const override;

	private:
		FVector4 mColorAndOpacity{1.0f, 1.0f, 1.0f, 1.0f};
		FVector4 mUVRect{0.0f, 0.0f, 1.0f, 1.0f};
		float mCornerRadius{};
		float mOutlineThickness{};
		FVector4 mOutlineColor{1.0f, 1.0f, 1.0f, 1.0f};
		float mRenderAngle{};
		Engine::EWidgetGradientType mGradientType{Engine::EWidgetGradientType::None};
		FVector4 mGradientColor{0.0f, 0.0f, 0.0f, 0.0f};
		float mGradientStart{};
		CoreUObject::TObjectRef<Asset::UTexture2D> mTexture{};
	};

}
