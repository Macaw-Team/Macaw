#include "Engine/Week15/UWaveGridComponent.h"

#include "Asset/FMeshData.h"
#include "Asset/UMaterial.h"
#include "Asset/UStaticMesh.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/FStaticMeshSceneProxy.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Engine {

	namespace {
		// 가장 큰 물결의 높이(m)
		constexpr float WaveHeight{0.4f};
		// 가장 큰 물결의 파장(m)
		constexpr float WaveLength{10.0f};
		// 물결이 흐르는 속도(m/초)
		constexpr float WaveSpeed{2.0f};

		// 텍스처 반복이 덜 보이도록 UV를 비트는 세기(m)
		constexpr float UVWarpStrength{1.2f};
		// UV 비틀림의 파장(m). 텍스처 반복 길이와 맞지 않을수록 반복이 덜 보인다
		constexpr float UVWarpLength{30.0f};
		// UV 비틀림이 흘러가는 속도(m/초)
		constexpr float UVWarpSpeed{0.8f};

		// 한 변의 최대 정점 수. 넘으면 칸 크기를 키워 맞춘다
		constexpr Uint32 MaxVerticesPerSide{256};
		constexpr float TwoPi{6.28318530718f};
		// 텍스처가 흐르는 속도 = 물결 속도 x 이 배율. 용암은 물결보다 느리게 흘러야 무거워 보인다
		constexpr float FlowSpeedScale{0.35f};

		// 서로 다른 방향·크기의 사인 파형 세 개를 겹쳐 규칙성이 덜 보이게 한다
		// 파장·높이·속도는 위 기준값에 곱하는 배율
		struct FWaveLayer {
			FVector2 mDirection;
			float mLengthScale;
			float mHeightScale;
			float mSpeedScale;
			float mPhase;
		};

		const FWaveLayer WaveLayers[]{
			{FVector2{0.96f, 0.28f}, 1.00f, 1.00f, 1.00f, 0.0f},
			{FVector2{-0.37f, 0.93f}, 0.63f, 0.45f, 0.80f, 1.7f},
			{FVector2{0.71f, -0.71f}, 0.41f, 0.25f, 1.30f, 4.1f}
		};

		// 정점의 사인 항 하나: sin(SpatialScale·P + Phase + TimeRate·t)
		// 공간 부분은 정점마다 고정이라 격자를 만들 때 sin/cos를 미리 구해 두고,
		// 매 Tick에는 sin(A + B) = sinA·cosB + cosA·sinB로 시간 부분만 섞어 삼각함수 호출을 없앤다
		struct FSineTerm {
			FVector2 mSpatialScale;
			float mPhase;
			float mTimeRate;
		};

		constexpr std::size_t WaveTermCount{std::size(WaveLayers)};
		// UV 비틀림에 쓰는 사인 항 수
		constexpr std::size_t WarpTermCount{4};
		constexpr std::size_t SineTermCount{WaveTermCount + WarpTermCount};

		// 앞의 WaveTermCount개는 물결, 나머지는 UV 비틀림이다
		std::array<FSineTerm, SineTermCount> MakeSineTerms() {
			std::array<FSineTerm, SineTermCount> Terms{};

			for (std::size_t Index{}; Index < WaveTermCount; ++Index) {
				const FWaveLayer& Layer{WaveLayers[Index]};
				const float WaveNumber{TwoPi / (WaveLength * Layer.mLengthScale)};
				Terms[Index] = {FVector2{WaveNumber * Layer.mDirection.x, WaveNumber * Layer.mDirection.y}, Layer.mPhase, -WaveNumber * WaveSpeed * Layer.mSpeedScale};
			}

			// 파장이 긴 사인 두 개씩을 X, Y 비틀림에 더한다. 방향과 배율을 서로 다르게 해 규칙성을 숨긴다
			constexpr float Warp{TwoPi / UVWarpLength};
			Terms[WaveTermCount + 0] = {FVector2{0.0f, Warp}, 0.0f, -Warp * UVWarpSpeed};
			Terms[WaveTermCount + 1] = {FVector2{Warp * 1.73f, Warp * 1.73f}, 2.3f, Warp * 1.73f * UVWarpSpeed};
			Terms[WaveTermCount + 2] = {FVector2{Warp * 0.83f, 0.0f}, 1.1f, Warp * 0.83f * UVWarpSpeed};
			Terms[WaveTermCount + 3] = {FVector2{Warp * 1.41f, -Warp * 1.41f}, 4.7f, -Warp * 1.41f * UVWarpSpeed};

			return Terms;
		}

		const std::array<FSineTerm, SineTermCount> SineTerms{MakeSineTerms()};
	}

	UWaveGridComponent::UWaveGridComponent() = default;

	UWaveGridComponent::~UWaveGridComponent() = default;

	Engine::EPrimitiveType UWaveGridComponent::GetPrimitiveType() const {
		return Engine::EPrimitiveType::Plane;
	}

	Asset::UStaticMesh* UWaveGridComponent::GetStaticMesh() const {
		return mMesh.get();
	}

	const Asset::FMeshData& UWaveGridComponent::GetMeshData() const {
		if (mMesh != nullptr) {
			return mMesh->GetMeshData();
		}

		return Engine::UMeshComponent::GetMeshData();
	}

	bool UWaveGridComponent::ResolveMesh() {
		return true;
	}

	std::unique_ptr<Engine::FPrimitiveSceneProxy> UWaveGridComponent::CreateSceneProxy() const {
		auto Proxy{std::make_unique<Engine::FStaticMeshSceneProxy>()};
		InitializeMeshSceneProxy(*Proxy);

		if (Asset::UMaterial* Material{mRuntimeMaterial.Get()}) {
			Proxy->mMaterial = Material;

			for (auto& Slot : Proxy->mMaterials) {
				Slot = Material;
			}
		}

		return Proxy;
	}

	void UWaveGridComponent::SetRuntimeMaterial(Asset::UMaterial* Material) {
		if (mRuntimeMaterial.Get() == Material) {
			return;
		}

		mRuntimeMaterial = Material;
		MarkRenderStateDirty();
	}

	void UWaveGridComponent::OnRegister() {
		RebuildGrid();

		Engine::UMeshComponent::OnRegister();
	}

	void UWaveGridComponent::Tick(float DeltaTime) {
		Engine::UMeshComponent::Tick(DeltaTime);

		if (std::isfinite(DeltaTime) && DeltaTime > 0.0f) {
			// 오래 켜 두어도 float 정밀도가 떨어지지 않도록 되돌린다
			mWaveSeconds = std::fmod(mWaveSeconds + DeltaTime, 3600.0f);
		}

		UpdateWaves();
	}

	void UWaveGridComponent::RebuildGrid() {
		const Uint32 CellsX{std::clamp(static_cast<Uint32>(std::ceil(mSizeX / mCellSize)), 1u, MaxVerticesPerSide - 1)};
		const Uint32 CellsY{std::clamp(static_cast<Uint32>(std::ceil(mSizeY / mCellSize)), 1u, MaxVerticesPerSide - 1)};
		const Uint32 VerticesX{CellsX + 1};

		mGridPoints.clear();
		mGridPoints.reserve(static_cast<std::size_t>(VerticesX) * (CellsY + 1));

		for (Uint32 Y{}; Y <= CellsY; ++Y) {
			for (Uint32 X{}; X <= CellsX; ++X) {
				mGridPoints.push_back({(static_cast<float>(X) / CellsX - 0.5f) * mSizeX, (static_cast<float>(Y) / CellsY - 0.5f) * mSizeY});
			}
		}

		// 정점마다 각 사인 항의 공간 부분 sin/cos(x: sin, y: cos)
		mVertexPhases.clear();
		mVertexPhases.reserve(mGridPoints.size() * SineTermCount);

		for (const FVector2& Point : mGridPoints) {
			for (const FSineTerm& Term : SineTerms) {
				const float Angle{Term.mSpatialScale.x * Point.x + Term.mSpatialScale.y * Point.y + Term.mPhase};
				mVertexPhases.push_back({std::sin(Angle), std::cos(Angle)});
			}
		}

		mIndices.clear();
		mIndices.reserve(static_cast<std::size_t>(CellsX) * CellsY * 6);

		for (Uint32 Y{}; Y < CellsY; ++Y) {
			for (Uint32 X{}; X < CellsX; ++X) {
				const Uint32 Corner{Y * VerticesX + X};

				// 기본 Plane과 같은 감김 순서로 위를 향하게 한다
				mIndices.insert(mIndices.end(), {Corner, Corner + 1, Corner + VerticesX + 1, Corner, Corner + VerticesX + 1, Corner + VerticesX});
			}
		}

		if (mMesh == nullptr) {
			mMesh = CoreUObject::NewObject<Asset::UStaticMesh>();
			mMesh->SetName("WaveGridMesh");
			mMesh->SetOuter(this);
		}

		UpdateWaves();
		MarkRenderStateDirty();
	}

	void UWaveGridComponent::UpdateWaves() {
		if (mMesh == nullptr || mGridPoints.empty() || mIndices.empty()) {
			return;
		}

		if (mVertexPhases.size() != mGridPoints.size() * SineTermCount) {
			return;
		}

		Asset::FMeshData Data{};
		Data.GetIndices() = mIndices;
		Data.GetUVChannels().resize(1);

		Core::TArray<FVector>& Positions{Data.GetPositions()};
		Core::TArray<FVector>& Normals{Data.GetNormals()};
		Core::TArray<FVector4>& Tangents{Data.GetTangents()};
		Core::TArray<FVector2>& UVs{Data.GetUVChannels().front()};

		// 가장 큰 물결 방향으로 텍스처를 밀어 표면이 흐르게 한다
		const FWaveLayer& MainLayer{WaveLayers[0]};
		const float FlowDistance{WaveSpeed * FlowSpeedScale * mWaveSeconds};
		const FVector2 FlowOffset{MainLayer.mDirection.x * FlowDistance, MainLayer.mDirection.y * FlowDistance};

		// 모든 정점이 같이 쓰는 시간 부분 sin/cos과 항별 계수
		std::array<FVector2, SineTermCount> TimePhases{};
		std::array<float, WaveTermCount> Amplitudes{};
		std::array<FVector2, WaveTermCount> SlopeScales{};

		for (std::size_t Term{}; Term < SineTermCount; ++Term) {
			const float Angle{SineTerms[Term].mTimeRate * mWaveSeconds};
			TimePhases[Term] = {std::sin(Angle), std::cos(Angle)};
		}

		for (std::size_t Term{}; Term < WaveTermCount; ++Term) {
			Amplitudes[Term] = WaveHeight * WaveLayers[Term].mHeightScale;
			// 높이를 X, Y로 미분하면 진폭 x 공간 계수 x cos이다
			SlopeScales[Term] = {Amplitudes[Term] * SineTerms[Term].mSpatialScale.x, Amplitudes[Term] * SineTerms[Term].mSpatialScale.y};
		}

		const std::size_t Count{mGridPoints.size()};
		Positions.resize(Count);
		Normals.resize(Count);
		Tangents.resize(Count);
		UVs.resize(Count);

		const FVector2* Phases{mVertexPhases.data()};

		for (std::size_t Index{}; Index < Count; ++Index, Phases += SineTermCount) {
			const FVector2& Point{mGridPoints[Index]};
			float Height{};
			float SlopeX{};
			float SlopeY{};

			for (std::size_t Term{}; Term < WaveTermCount; ++Term) {
				const float Sin{Phases[Term].x * TimePhases[Term].y + Phases[Term].y * TimePhases[Term].x};
				const float Cos{Phases[Term].y * TimePhases[Term].y - Phases[Term].x * TimePhases[Term].x};

				Height += Amplitudes[Term] * Sin;
				SlopeX += SlopeScales[Term].x * Cos;
				SlopeY += SlopeScales[Term].y * Cos;
			}

			// 비틀림 항은 sin만 필요하다
			float Warp[WarpTermCount]{};

			for (std::size_t Term{}; Term < WarpTermCount; ++Term) {
				const FVector2& Phase{Phases[WaveTermCount + Term]};
				const FVector2& Time{TimePhases[WaveTermCount + Term]};
				Warp[Term] = Phase.x * Time.y + Phase.y * Time.x;
			}

			Positions[Index] = {Point.x, Point.y, Height};
			Normals[Index] = FVector{-SlopeX, -SlopeY, 1.0f}.Normalized();
			Tangents[Index] = FVector4{FVector{1.0f, 0.0f, SlopeX}.Normalized(), 1.0f};
			// 텍스처를 읽을 위치를 긴 파장의 사인 두 개씩으로 비틀어 반복되는 격자 모양을 깬다
			const float WarpX{UVWarpStrength * (Warp[0] + 0.5f * Warp[1])};
			const float WarpY{UVWarpStrength * (Warp[2] + 0.5f * Warp[3])};

			UVs[Index] = {(Point.x + WarpX - FlowOffset.x) / mTextureTileSize, (Point.y + WarpY - FlowOffset.y) / mTextureTileSize};
		}

		mMesh->SetMeshData(std::move(Data));
	}

	float UWaveGridComponent::GetSizeX() const {
		return mSizeX;
	}

	bool UWaveGridComponent::SetSizeX(float Size) {
		if (!std::isfinite(Size) || Size <= 0.0f) {
			return false;
		}

		mSizeX = Size;
		RebuildGrid();

		return true;
	}

	float UWaveGridComponent::GetSizeY() const {
		return mSizeY;
	}

	bool UWaveGridComponent::SetSizeY(float Size) {
		if (!std::isfinite(Size) || Size <= 0.0f) {
			return false;
		}

		mSizeY = Size;
		RebuildGrid();

		return true;
	}

	float UWaveGridComponent::GetCellSize() const {
		return mCellSize;
	}

	bool UWaveGridComponent::SetCellSize(float Size) {
		if (!std::isfinite(Size) || Size < 0.05f) {
			return false;
		}

		mCellSize = Size;
		RebuildGrid();

		return true;
	}

	float UWaveGridComponent::GetTextureTileSize() const {
		return mTextureTileSize;
	}

	bool UWaveGridComponent::SetTextureTileSize(float Size) {
		if (!std::isfinite(Size) || Size <= 0.0f) {
			return false;
		}

		mTextureTileSize = Size;
		UpdateWaves();

		return true;
	}

}
