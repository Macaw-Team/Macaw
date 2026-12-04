/**
 * @file FBatSkinnedSceneProxy.cpp
 * @brief BAT 배치 프록시의 접근자를 구현합니다.
 * @ingroup Engine
 */

#include "Engine/FBatSkinnedSceneProxy.h"
#include "Asset/UStaticMesh.h"
#include "Asset/UTexture2D.h"
#include "Asset/USkeletalMesh.h"

#include <utility>

using namespace Engine;

FBatSkinnedSceneProxy::FBatSkinnedSceneProxy(CoreUObject::TObjectRef<Asset::USkeletalMesh> SkeletalMesh, CoreUObject::TObjectRef<Asset::UTexture2D> Bat)
    : mSkeletalMesh{SkeletalMesh},
      mBat{Bat} {
    // 메시의 모든 인스턴스가 같은 형상을 쓰므로 공통 형상을 프록시에 연결합니다.
    mMesh = SkeletalMesh != nullptr ? CoreUObject::TObjectRef<Asset::UStaticMesh>{SkeletalMesh->GetGeometry()} : CoreUObject::TObjectRef<Asset::UStaticMesh>{};
    mReceivesDecals = false;
}

EVertexFactoryType FBatSkinnedSceneProxy::GetVertexFactoryType() const {
    return mSkeletalMesh != nullptr && mBat != nullptr ? EVertexFactoryType::BatSkinned : EVertexFactoryType::Static;
}

Asset::USkeletalMesh* FBatSkinnedSceneProxy::GetSkeletalMesh() const {
    return mSkeletalMesh.Get();
}

Asset::UTexture2D* FBatSkinnedSceneProxy::GetBatTexture() const {
    return mBat.Get();
}

void FBatSkinnedSceneProxy::SetInstances(std::shared_ptr<const Engine::FBatRenderData> Data, const FBox& Bounds) {
    mInstances = std::move(Data);
    mBounds = Bounds;
}

const FBatRenderData* FBatSkinnedSceneProxy::GetInstances() const {
    return mInstances.get();
}

const FBatSkinnedSceneProxy* FBatSkinnedSceneProxy::FindBatProxy(const FPrimitiveSceneProxy& Proxy) {
    return Proxy.GetVertexFactoryType() == EVertexFactoryType::BatSkinned ? dynamic_cast<const FBatSkinnedSceneProxy*>(&Proxy) : nullptr;
}
