// 게임 UI 배경 흐림용 축소·분리 가우시안 셰이더
// 화면을 1/4 해상도로 줄인 뒤 가로·세로 가우시안을 차례로 적용한다

cbuffer GameUIBlurConstants : register(b0) {
	// xy: 원본 텍셀 크기(1/폭, 1/높이), z: 가우시안 반경(탭 수), w: 탭 간격(텍셀)
	float4 SourceTexel;
	// xy: 흐림 방향, z: 표준편차(텍셀)
	float4 BlurParams;
};

struct FPixelInput {
	float4 Position : SV_POSITION;
	float2 UV : TEXCOORD0;
};

Texture2D SourceTexture : register(t0);
SamplerState LinearClamp : register(s0);

// 전체 화면 삼각형
FPixelInput FullscreenVertex(uint VertexId : SV_VertexID) {
	FPixelInput Output;
	float2 UV = float2((VertexId << 1) & 2, VertexId & 2);
	Output.Position = float4(UV * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
	Output.UV = UV;
	return Output;
}

// 출력 한 픽셀이 원본 4x4 텍셀을 덮는다. 쌍선형 4탭으로 16텍셀 평균을 낸다
float4 DownsamplePixel(FPixelInput Input) : SV_TARGET {
	float2 Texel = SourceTexel.xy;
	float3 Sum = SourceTexture.Sample(LinearClamp, Input.UV + float2(-1.0f, -1.0f) * Texel).rgb;
	Sum += SourceTexture.Sample(LinearClamp, Input.UV + float2(1.0f, -1.0f) * Texel).rgb;
	Sum += SourceTexture.Sample(LinearClamp, Input.UV + float2(-1.0f, 1.0f) * Texel).rgb;
	Sum += SourceTexture.Sample(LinearClamp, Input.UV + float2(1.0f, 1.0f) * Texel).rgb;
	return float4(Sum * 0.25f, 1.0f);
}

float4 GaussianPixel(FPixelInput Input) : SV_TARGET {
	int Radius = (int)SourceTexel.z;
	float Step = SourceTexel.w;
	float Sigma = max(BlurParams.z, 1e-3f);
	float2 Direction = BlurParams.xy * SourceTexel.xy;

	float3 Sum = 0.0f;
	float WeightSum = 0.0f;

	[loop]
	for (int Index = -Radius; Index <= Radius; ++Index) {
		float Offset = Index * Step;
		float Weight = exp(-(Offset * Offset) / (2.0f * Sigma * Sigma));
		Sum += SourceTexture.Sample(LinearClamp, Input.UV + Direction * Offset).rgb * Weight;
		WeightSum += Weight;
	}

	// 합성 단계에서 알파는 위젯 불투명도로만 정하므로 1로 고정
	return float4(Sum / WeightSum, 1.0f);
}
