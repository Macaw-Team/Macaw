// 스크린 공간 게임 UI 사각형 및 텍스처 출력 셰이더
// 둥근 모서리와 안쪽 외곽선은 SDF로 계산해 안티에일리어싱한다
// 사각형은 중심을 축으로 돌릴 수 있고, 채움에 방사형·선형 그라데이션을 줄 수 있다

cbuffer GameUIConstants : register(b0) {
	// x,y: 사각형 중심(px), z,w: 회전 각도의 cos, sin
	float4 RectTransform;
	// x,y: 뷰포트 크기(px)
	float4 ViewportSize;
	float4 UVRect;
	float4 Color;
	// x: 텍스처 사용, y: 그라데이션 종류(0 없음, 1 방사형, 2 선형), z: 그라데이션 시작 구간(0~1)
	// w: 텍스처가 sRGB 뷰라 샘플이 선형값이면 1. UI는 sRGB 값을 그대로 쓰므로 샘플을 sRGB로 되돌린다
	float4 Options;
	// x,y: 사각형 픽셀 크기, z: 모서리 반지름(px), w: 외곽선 두께(px)
	float4 Shape;
	float4 OutlineColor;
	// 그라데이션 끝 색
	float4 GradientColor;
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

	// 중심 기준 꼭짓점을 픽셀 공간에서 돌린 뒤 NDC로 옮긴다(화면 아래가 +Y라 양의 각도가 시계 방향)
	float2 Local = (Corner - 0.5f) * Shape.xy;
	float2 Rotated = float2(Local.x * RectTransform.z - Local.y * RectTransform.w, Local.x * RectTransform.w + Local.y * RectTransform.z);
	float2 Pixel = RectTransform.xy + Rotated;
	float2 ViewSize = max(ViewportSize.xy, float2(1.0f, 1.0f));

	Output.Position = float4(2.0f * Pixel.x / ViewSize.x - 1.0f, 1.0f - 2.0f * Pixel.y / ViewSize.y, 0.0f, 1.0f);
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

// 선형값을 sRGB 값으로 바꾼다(정확한 구간식)
float3 LinearToSRGB(float3 Linear) {
	Linear = saturate(Linear);
	float3 Low = Linear * 12.92f;
	float3 High = 1.055f * pow(Linear, 1.0f / 2.4f) - 0.055f;
	return lerp(Low, High, step(0.0031308f, Linear));
}

float4 PixelMain(FPixelInput Input) : SV_TARGET {
	float4 Sampled = float4(1.0f, 1.0f, 1.0f, 1.0f);

	if (Options.x > 0.5f) {
		Sampled = UITexture.Sample(UISampler, Input.UV);

		if (Options.w > 0.5f) {
			Sampled.rgb = LinearToSRGB(Sampled.rgb);
		}
	}

	float4 Tint = Color;

	if (Options.y > 0.5f) {
		float Progress;

		if (Options.y < 1.5f) {
			// 방사형: 가장자리 중점에서 1이 되는 중심 거리
			float2 Offset = (Input.LocalPixel - 0.5f * Shape.xy) / max(0.5f * Shape.xy, float2(1e-4f, 1e-4f));
			Progress = length(Offset);
		} else {
			// 선형: 위 0, 아래 1
			Progress = Input.LocalPixel.y / max(Shape.y, 1e-4f);
		}

		Progress = saturate((Progress - Options.z) / max(1.0f - Options.z, 1e-4f));

		// 프리멀티플라이 공간에서 섞어 투명으로 사라지는 쪽의 색이 검게 비치지 않게 한다
		float4 StartPM = float4(Color.rgb * Color.a, Color.a);
		float4 EndPM = float4(GradientColor.rgb * GradientColor.a, GradientColor.a);
		float4 MixedPM = lerp(StartPM, EndPM, Progress);
		Tint = float4(MixedPM.rgb / max(MixedPM.a, 1e-5f), MixedPM.a);
	}

	float4 Fill = Sampled * Tint;

	// 둥근 모서리도 외곽선도 회전도 없으면 기존 사각형 그대로. 돌린 사각형은 가장자리를 SDF로 부드럽게 한다
	if (Shape.z <= 0.0f && Shape.w <= 0.0f && RectTransform.w == 0.0f) {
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
