// BAT 배치: 본 입력과 인스턴스 입력을 함께 쓰고, 본 팔레트 대신 인스턴스가 고른 BAT 두 행을 보간합니다.
#define MacawSkinned 1
#define MacawInstanced 1
#include "Skinning.hlsl"
#include "MeshVertex.hlsli"

FPixelInput VertexMain(FMeshVertexInput Input) {
    SkinVertexBat(Input.mPosition, Input.mNormal, Input.mTangent, Input.mBoneIndices, Input.mBoneWeights, Input.mBat, Input.mBatPrev);

    return BuildPixelInput(Input);
}
