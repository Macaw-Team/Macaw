// 스크린 공간 게임 UI 사각형 및 텍스처 출력 셰이더
// 둥근 모서리와 안쪽 외곽선은 SDF로 계산해 안티에일리어싱한다

cbuffer GameUIConstants : register(b0) {
	float4 RectNDC;
	float4 UVRect;
	float4 Color;
	float4 Options;
	// x,y: 사각형 픽셀 크기, z: 모서리 반지름(px), w: 외곽선 두께(px)
	float4 Shape;
	float4 OutlineColor;
};

struct FPixelInput {
	float4 Position : SV_POSITION;
	float2 UV : TEXCOORD0;
	// 사각형 내부 픽셀 좌표(좌상단 0,0)
	float2 LocalPixel : TEXCOORD1;
};

Texture2D UITexture : register(t0);
SamplerState UISampler : register(s0);

FPixelInput VertexMain(uint VertexId : SV_VertexID) {
	FPixelInput Output;

	float2 Corner;
	Corner.x = (VertexId == 1 || VertexId == 3) ? 1.0f : 0.0f;
	Corner.y = (VertexId >= 2) ? 1.0f : 0.0f;

	float PosX = lerp(RectNDC.x, RectNDC.z, Corner.x);
	float PosY = lerp(RectNDC.y, RectNDC.w, Corner.y);

	Output.Position = float4(PosX, PosY, 0.0f, 1.0f);
	Output.UV.x = lerp(UVRect.x, UVRect.z, Corner.x);
	Output.UV.y = lerp(UVRect.y, UVRect.w, Corner.y);
	Output.LocalPixel = Corner * Shape.xy;

	return Output;
}

// 중심 기준 둥근 사각형의 부호 거리(px). 안쪽이 음수
float RoundedRectDistance(float2 LocalPixel, float2 Size, float Radius) {
	float2 HalfSize = 0.5f * Size;
	float2 Q = abs(LocalPixel - HalfSize) - (HalfSize - Radius);
	return length(max(Q, 0.0f)) + min(max(Q.x, Q.y), 0.0f) - Radius;
}

float4 PixelMain(FPixelInput Input) : SV_TARGET {
	float4 Sampled = float4(1.0f, 1.0f, 1.0f, 1.0f);

	if (Options.x > 0.5f) {
		Sampled = UITexture.Sample(UISampler, Input.UV);
	}

	float4 Fill = Sampled * Color;

	// 둥근 모서리도 외곽선도 없으면 기존 사각형 그대로
	if (Shape.z <= 0.0f && Shape.w <= 0.0f) {
		return Fill;
	}

	float Distance = RoundedRectDistance(Input.LocalPixel, Shape.xy, Shape.z);
	float PixelWidth = max(fwidth(Distance), 1e-4f);
	float ShapeCoverage = saturate(0.5f - Distance / PixelWidth);

	if (Shape.w <= 0.0f) {
		return float4(Fill.rgb, Fill.a * ShapeCoverage);
	}

	// 외곽선 안쪽 영역 비율. 프리멀티플라이 공간에서 섞어 투명 채움(링)의 가장자리 색 번짐을 막는다
	float FillCoverage = saturate(0.5f - (Distance + Shape.w) / PixelWidth);
	float4 OutlinePM = float4(OutlineColor.rgb * OutlineColor.a, OutlineColor.a);
	float4 FillPM = float4(Fill.rgb * Fill.a, Fill.a);
	float4 Result = lerp(OutlinePM, FillPM, FillCoverage) * ShapeCoverage;

	return float4(Result.rgb / max(Result.a, 1e-5f), Result.a);
}
