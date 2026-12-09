/**
 * @file FBatSkinnedSceneProxy.h
 * @brief BAT로 인스턴싱해 그리는 스켈레탈 메시 배치의 렌더 프록시입니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/FBatRenderData.h"
#include "Engine/FPrimitiveSceneProxy.h"

#include <memory>

namespace Asset {
    class USkeletalMesh;
    class UTexture2D;
}

namespace Engine {

    /**
     * @brief 메시 하나와 BAT 텍스처 하나를 공유하는 인스턴스 배치입니다. 인스턴스 목록은 프레임마다 교체합니다.
     */
    class FBatSkinnedSceneProxy final : public Engine::FPrimitiveSceneProxy {
    public:
        /**
         * @brief 메시와 BAT를 연결한 배치를 만듭니다.
         * @param[in] SkeletalMesh 정점과 본 가중치를 제공하는 메시입니다.
         * @param[in] Bat 본 행렬 텍스처이며 RGBA32Float 선형 텍스처여야 합니다.
         */
        FBatSkinnedSceneProxy(CoreUObject::TObjectRef<Asset::USkeletalMesh> SkeletalMesh, CoreUObject::TObjectRef<Asset::UTexture2D> Bat);

    public:
        Engine::EVertexFactoryType GetVertexFactoryType() const override;

        /**
         * @brief 배치가 쓰는 메시를 반환합니다.
         */
        Asset::USkeletalMesh* GetSkeletalMesh() const;

        /**
         * @brief 배치가 읽는 BAT 텍스처를 반환합니다.
         */
        Asset::UTexture2D* GetBatTexture() const;

        /**
         * @brief 이번 프레임에 그릴 인스턴스 목록을 교체합니다.
         * @param[in] Data 소유권을 공유하는 인스턴스 목록입니다.
         * @param[in] Bounds 모든 인스턴스를 감싸는 경계입니다.
         */
        void SetInstances(std::shared_ptr<const Engine::FBatRenderData> Data, const FBox& Bounds);

        /**
         * @brief 현재 인스턴스 목록을 반환합니다. 없으면 nullptr입니다.
         */
        const Engine::FBatRenderData* GetInstances() const;

        /**
         * @brief 프록시가 BAT 배치이면 형변환해 반환하고, 아니면 nullptr입니다.
         */
        static const Engine::FBatSkinnedSceneProxy* FindBatProxy(const Engine::FPrimitiveSceneProxy& Proxy);

    private:
        CoreUObject::TObjectRef<Asset::USkeletalMesh> mSkeletalMesh{};
        CoreUObject::TObjectRef<Asset::UTexture2D> mBat{};
        std::shared_ptr<const Engine::FBatRenderData> mInstances{};
    };

}
