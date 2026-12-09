/**
 * @file FBatPreviewContent.h
 * @brief 저장된 BAT를 미리보기 월드의 BAT 인스턴싱 경로로 한 명 재생하는 뷰어 콘텐츠입니다.
 * @ingroup Editor
 */

#pragma once

#include "Core/Types.h"
#include "Engine/Crowd/FCrowdAnimationBaker.h"
#include "Viewer/IViewerContent.h"

#include <memory>

namespace Asset {
    class FAssetManager;
    class USkeleton;
}

namespace RenderCore {
    class IRendererModule;
}

namespace Engine {
    class UBatRenderSubsystem;
}

namespace Viewer {
    class FPreviewScene;
}

namespace Editor {

    /**
     * @brief 군중 렌더러와 같은 BAT 경로(텍스처에서 본 행렬을 읽어 스키닝)로 캐릭터 한 명을 그립니다.
     * @details 이 미리보기는 구워서 저장한 BAT 에셋 자체를 보여 주므로, 구운 결과와 셰이더 경로를 함께 확인합니다.
     *          본 표시는 텍스처에서 읽은 행렬로 계산합니다.
     */
    class FBatPreviewContent final : public Viewer::IViewerContent {
    public:
        /**
         * @brief 렌더러와 에셋 관리자를 연결합니다.
         * @param[in] Renderer 외부에서 소유하는 렌더러입니다.
         * @param[in] Assets 외부에서 소유하는 에셋 관리자입니다.
         */
        FBatPreviewContent(RenderCore::IRendererModule* Renderer, Asset::FAssetManager* Assets);

        /** @brief 소멸합니다. */
        ~FBatPreviewContent() override;

    public:
        /**
         * @brief 메시와 저장된 BAT를 읽어 미리보기 월드를 만듭니다. 첫 클립을 재생 상태로 시작합니다.
         * @param[in] MeshPath 스켈레탈 메시의 콘텐츠 경로입니다.
         * @param[in] BatPath BAT 텍스처의 콘텐츠 경로입니다.
         * @param[out] Error 실패 사유입니다.
         * @return 준비했으면 true입니다.
         */
        bool Open(const Core::FString& MeshPath, const Core::FString& BatPath, Core::FString& Error);

        bool IsReady() const override;
        const FBox& GetBounds() const override;
        Engine::FSceneInterface* GetScene() const override;
        void PrepareEnvironment(Engine::FSceneViewFamily& Family) override;
        void Tick(float DeltaTime) override;
        void Synchronize() override;
        void BuildOverlay(Engine::FPrimitiveDrawInterface& Overlay, float Radius) const override;

    public:
        /** @brief 구운 클립 표입니다. */
        const Core::TArray<Engine::FBatClip>& GetClips() const;

        /** @brief 재생할 클립을 고릅니다. 시간은 처음으로 돌리고 반복 여부는 클립 설정을 따릅니다. */
        void SetClip(Int32 Clip);
        Int32 GetClip() const;

        void Play();
        void Pause();
        bool IsPlaying() const;

        /** @brief 현재 시간(초)을 옮깁니다. 재생은 멈춥니다. */
        void Seek(float Seconds);
        float GetTime() const;

        /** @brief 현재 클립을 한 번 재생하는 길이(초)입니다. */
        float GetDuration() const;

        /** @brief 한 프레임만큼 옮깁니다(재생 멈춤). */
        void StepFrame(Int32 Direction);

        void SetLooping(bool Looping);
        bool IsLooping() const;
        void SetRate(float Rate);
        float GetRate() const;
        void SetShowBones(bool Show);
        bool IsShowingBones() const;

        /** @brief 지금 그리는 행(클립 내 순번)입니다. */
        Uint32 GetFrameIndex() const;

    private:
        /** @brief 현재 시간으로 인스턴스를 만들어 장면에 올립니다. */
        void Apply();

    private:
        RenderCore::IRendererModule* mRenderer{};
        Asset::FAssetManager* mAssets{};
        std::unique_ptr<Viewer::FPreviewScene> mScene{};
        Engine::UBatRenderSubsystem* mSubsystem{};
        Asset::USkeleton* mSkeleton{};
        Engine::FBatBakeResult mBaked{};
        FBox mBounds{};
        Index_t mBatch{InvalidIndex};
        Int32 mClip{};
        Uint32 mRow{};
        float mTime{};
        float mRate{1.0f};
        bool mPlaying{true};
        bool mLooping{true};
        bool mShowBones{};
    };

}
