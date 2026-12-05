#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/Component/UMeshComponent.h"

#include <memory>

#include "UWaveGridComponent.generated.h"

namespace Asset {
	class UMaterial;
	class UStaticMesh;
}

namespace Engine {

	// Week15 용암 표면용 출렁이는 격자 메시
	// 컴포넌트 중심에 Size X x Size Y(m) 크기의 격자를 만들고, 플레이 중 매 Tick 사인 파형 합으로 정점 높이와 법선을 다시 계산한다
	// UV는 Texture Tile Size(m)마다 한 번 반복되므로 격자 크기를 바꿔도 텍스처가 늘어나지 않는다. 충돌은 없다
	// UV는 가장 큰 물결이 흐르는 방향으로 함께 밀려 표면이 흐르는 것처럼 보인다
	UCLASS()
	class UWaveGridComponent final : public Engine::UMeshComponent {
		GENERATED_BODY()

	public:
		UWaveGridComponent();
		~UWaveGridComponent() override;

	public:
		Engine::EPrimitiveType GetPrimitiveType() const override;
		Asset::UStaticMesh* GetStaticMesh() const override;
		const Asset::FMeshData& GetMeshData() const override;
		bool ResolveMesh() override;
		std::unique_ptr<Engine::FPrimitiveSceneProxy> CreateSceneProxy() const override;
		void Tick(float DeltaTime) override;

		float GetSizeX() const;
		bool SetSizeX(float Size);

		float GetSizeY() const;
		bool SetSizeY(float Size);

		float GetCellSize() const;
		bool SetCellSize(float Size);

		float GetTextureTileSize() const;
		bool SetTextureTileSize(float Size);

		// 에셋 경로 대신 코드에서 만든 머티리얼을 쓴다. nullptr이면 Material 경로 설정으로 돌아간다
		void SetRuntimeMaterial(Asset::UMaterial* Material);

	protected:
		void OnRegister() override;

	private:
		// 격자 정점과 인덱스를 새로 만든다. 크기나 해상도가 바뀌면 호출한다
		void RebuildGrid();
		// 현재 시간의 파형으로 정점 높이·법선·접선을 갱신해 메시에 올린다
		void UpdateWaves();

	private:
		// 격자의 X 방향 크기(m)
		UPROPERTY(Edit, Serialize, Category = "Wave Grid", Getter = GetSizeX, Setter = SetSizeX)
		float mSizeX{50.0f};

		// 격자의 Y 방향 크기(m)
		UPROPERTY(Edit, Serialize, Category = "Wave Grid", Getter = GetSizeY, Setter = SetSizeY)
		float mSizeY{50.0f};

		// 격자 한 칸의 크기(m). 작을수록 물결이 매끄럽지만 매 Tick 계산할 정점이 늘어난다
		UPROPERTY(Edit, Serialize, Category = "Wave Grid", Getter = GetCellSize, Setter = SetCellSize)
		float mCellSize{0.5f};

		// 텍스처가 한 번 반복되는 길이(m)
		UPROPERTY(Edit, Serialize, Category = "Wave Grid", Getter = GetTextureTileSize, Setter = SetTextureTileSize)
		float mTextureTileSize{12.0f};

		std::unique_ptr<Asset::UStaticMesh> mMesh{};
		CoreUObject::TObjectRef<Asset::UMaterial> mRuntimeMaterial{};
		// 높이를 뺀 격자 평면 좌표. 매 Tick 이 값에서 높이만 다시 계산한다
		Core::TArray<FVector2> mGridPoints{};
		// 정점마다 사인 항들의 공간 부분 sin/cos(x: sin, y: cos). 격자를 만들 때 한 번 계산한다
		Core::TArray<FVector2> mVertexPhases{};
		Core::TArray<Uint32> mIndices{};
		float mWaveSeconds{};
	};

}
