#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/Component/UShapeComponent.h"
#include "UEscapeGridDebugComponent.generated.h"

namespace Engine {

	// 소유한 AEscapeGrid 의 격자를 디버그 선으로 그리는 컴포넌트.
	// 에디터에서는 0층 격자 전체를, 플레이 중에는 지형을 읽은 층별 걷기 가능 칸을 바닥 높이에 그리고 명령 칸과 계단 칸은 다른 색으로 표시
	UCLASS()
	class UEscapeGridDebugComponent : public Engine::UShapeComponent {
		GENERATED_BODY()

	public:
		UEscapeGridDebugComponent();
		~UEscapeGridDebugComponent() override;

	public:
		FBox CalcLocalBounds() const override;

	protected:
		void DrawShape(Engine::FPrimitiveDrawInterface& DrawInterface, const FVector& Color, float Opacity) const override;
		void UpdateBodySetup(PhysicsRuntime::FKAggregateGeom& Geometry) const override;
	};

}
