/**
 * @file FBatPreviewContent.cpp
 * @brief 저장된 BAT를 미리보기 월드의 BAT 인스턴싱 경로로 한 명 재생하는 뷰어 콘텐츠입니다.
 * @ingroup Editor
 */

#include "FBatPreviewContent.h"
#include "Asset/FAssetManager.h"
#include "Asset/USkeleton.h"
#include "Core/FilePath.h"
#include "Core/Math/FMatrix.h"
#include "Engine/Bat/UBatRenderSubsystem.h"
#include "Engine/FBatRenderData.h"
#include "Engine/FPrimitiveDrawInterface.h"
#include "Engine/FSceneInterface.h"
#include "Engine/UWorld.h"
#include "Viewer/FBonePreview.h"
#include "Viewer/FPreviewScene.h"

#include <algorithm>
#include <cmath>

namespace Editor {

    namespace {
        constexpr float EndEpsilon{1.0e-4f};
    }

    FBatPreviewContent::FBatPreviewContent(RenderCore::IRendererModule* Renderer, Asset::FAssetManager* Assets)
        : mRenderer{Renderer},
          mAssets{Assets} {
    }

    FBatPreviewContent::~FBatPreviewContent() = default;

    bool FBatPreviewContent::Open(const Core::FString& MeshPath, const Core::FString& BatPath, Core::FString& Error) {
        Engine::FBatBakeRequest Request{};

        if (mAssets == nullptr || !Engine::FCrowdAnimationBaker::Load(*mAssets, Core::FilePath::FromUtf8(BatPath), Request, mBaked, Error)) {
            return false;
        }

        if (mBaked.mClips.empty()) {
            Error = "The BAT has no clips.";

            return false;
        }

        mSkeleton = mAssets->LoadSkeleton(Core::FilePath::FromUtf8(Request.mSkeletonPath), Error);

        if (mSkeleton == nullptr) {
            return false;
        }

        auto Scene{std::make_unique<Viewer::FPreviewScene>(mRenderer, mAssets)};

        if (!Scene->Initialize(Error)) {
            return false;
        }

        Engine::UWorld* World{Scene->GetWorld()};
        Engine::UBatRenderSubsystem* Subsystem{World != nullptr ? World->GetSubsystem<Engine::UBatRenderSubsystem>() : nullptr};

        if (Subsystem == nullptr) {
            Error = "The preview world has no BAT render subsystem.";

            return false;
        }

        const Index_t Batch{Subsystem->AcquireBatch(MeshPath, BatPath, Error)};

        if (Batch == InvalidIndex) {
            return false;
        }

        mScene = std::move(Scene);
        mSubsystem = Subsystem;
        mBatch = Batch;
        SetClip(0);
        Apply();

        return true;
    }

    bool FBatPreviewContent::IsReady() const {
        return mScene != nullptr && mBatch != InvalidIndex;
    }

    const FBox& FBatPreviewContent::GetBounds() const {
        return mBounds;
    }

    Engine::FSceneInterface* FBatPreviewContent::GetScene() const {
        return mScene != nullptr ? mScene->GetScene() : nullptr;
    }

    void FBatPreviewContent::PrepareEnvironment(Engine::FSceneViewFamily& Family) {
        if (mScene != nullptr) {
            mScene->PrepareEnvironment(Family, mBounds);
        }
    }

    void FBatPreviewContent::Synchronize() {
        if (mScene != nullptr) {
            mScene->Synchronize();
        }
    }

    void FBatPreviewContent::Tick(float DeltaTime) {
        if (!IsReady() || !mPlaying) {
            return;
        }

        const float Duration{GetDuration()};

        if (Duration <= 0.0f) {
            return;
        }

        mTime += DeltaTime * mRate;

        if (mLooping) {
            mTime = std::fmod(mTime, Duration);

            if (mTime < 0.0f) {
                mTime += Duration;
            }
        } else if (mTime >= Duration) {
            mTime = Duration;
            mPlaying = false;
        } else if (mTime <= 0.0f) {
            mTime = 0.0f;
            mPlaying = false;
        }

        Apply();
    }

    void FBatPreviewContent::Apply() {
        if (!IsReady() || mClip < 0 || static_cast<Index_t>(mClip) >= mBaked.mClips.size()) {
            return;
        }

        const float Duration{GetDuration()};
        const float Seconds{Duration > 0.0f ? std::min(mTime, std::max(Duration - EndEpsilon, 0.0f)) : 0.0f};
        Engine::FBatInstance Instance{};

        if (!mSubsystem->MakeInstance(mBatch, FMatrix::Identity(), mClip, Seconds, Instance)) {
            return;
        }

        mBounds = Instance.mBounds;
        mRow = Instance.mRowA;
        Core::TArray<Engine::FBatInstance> Instances{};
        Instances.push_back(Instance);
        mSubsystem->SetInstances(mBatch, std::move(Instances));
    }

    void FBatPreviewContent::BuildOverlay(Engine::FPrimitiveDrawInterface& Overlay, float Radius) const {
        if (!mShowBones || mSkeleton == nullptr || mBaked.mBoneCount == 0) {
            return;
        }

        const auto& GlobalBind{mSkeleton->GetGlobalBindPoses()};
        const std::size_t Offset{static_cast<std::size_t>(mRow) * mBaked.mWidth * 4};

        if (GlobalBind.size() != mBaked.mBoneCount || Offset + static_cast<std::size_t>(mBaked.mWidth) * 4 > mBaked.mTexels.size()) {
            return;
        }

        // 스킨 행렬 = 역바인드 × 현재 전역이므로, 현재 전역 = 바인드 × 스킨입니다. 스킨 행렬의 세 열은 텍스처에서 읽습니다.
        Core::TArray<FMatrix> Globals{};
        Globals.reserve(mBaked.mBoneCount);

        for (Uint32 Bone{}; Bone < mBaked.mBoneCount; ++Bone) {
            FMatrix Skin{FMatrix::Identity()};

            for (Uint32 Column{}; Column < 3; ++Column) {
                const float* Texel{&mBaked.mTexels[Offset + (static_cast<std::size_t>(Bone) * 3 + Column) * 4]};

                for (Index_t Row{}; Row < 4; ++Row) {
                    Skin(Row, Column) = Texel[Row];
                }
            }

            Globals.push_back(GlobalBind[Bone] * Skin);
        }

        for (const Viewer::FBoneShape& Shape : Viewer::BuildBoneShapes(mSkeleton->GetBones(), Globals, Radius)) {
            Overlay.DrawMesh({Shape.GetMesh(), Shape.GetWorld(), {0.45f, 0.8f, 1.0f, 1.0f}});
        }
    }

    const Core::TArray<Engine::FBatClip>& FBatPreviewContent::GetClips() const {
        return mBaked.mClips;
    }

    void FBatPreviewContent::SetClip(Int32 Clip) {
        if (mBaked.mClips.empty()) {
            return;
        }

        mClip = std::clamp(Clip, 0, static_cast<Int32>(mBaked.mClips.size()) - 1);
        mTime = 0.0f;
        mLooping = mBaked.mClips[mClip].mLooping;
        mPlaying = true;
        Apply();
    }

    Int32 FBatPreviewContent::GetClip() const {
        return mClip;
    }

    void FBatPreviewContent::Play() {
        // 끝에서 멈춘 클립은 처음부터 다시 재생합니다.
        if (!mLooping && mRate > 0.0f && mTime >= GetDuration()) {
            mTime = 0.0f;
        } else if (!mLooping && mRate < 0.0f && mTime <= 0.0f) {
            mTime = GetDuration();
        }

        mPlaying = true;
    }

    void FBatPreviewContent::Pause() {
        mPlaying = false;
    }

    bool FBatPreviewContent::IsPlaying() const {
        return mPlaying;
    }

    void FBatPreviewContent::Seek(float Seconds) {
        mPlaying = false;
        mTime = std::clamp(Seconds, 0.0f, GetDuration());
        Apply();
    }

    float FBatPreviewContent::GetTime() const {
        return mTime;
    }

    float FBatPreviewContent::GetDuration() const {
        if (mBaked.mClips.empty() || mClip < 0 || static_cast<Index_t>(mClip) >= mBaked.mClips.size()) {
            return 0.0f;
        }

        const Engine::FBatClip& Clip{mBaked.mClips[mClip]};

        if (Clip.mFrameRate <= 0.0f || Clip.mFrameCount == 0) {
            return 0.0f;
        }

        // 반복 클립은 마지막 행에서 첫 행으로 이어지는 구간까지 한 바퀴이고, 한 번 재생하는 클립은 마지막 행에서 끝납니다.
        const Uint32 Frames{Clip.mLooping ? Clip.mFrameCount : Clip.mFrameCount - 1};

        return static_cast<float>(Frames) / Clip.mFrameRate;
    }

    void FBatPreviewContent::StepFrame(Int32 Direction) {
        if (mBaked.mClips.empty()) {
            return;
        }

        const float FrameRate{mBaked.mClips[mClip].mFrameRate};
        const float Frame{std::round(mTime * FrameRate) + static_cast<float>(Direction)};
        const float Duration{GetDuration()};
        float Next{FrameRate > 0.0f ? Frame / FrameRate : 0.0f};

        if (mLooping && Duration > 0.0f) {
            Next = std::fmod(Next, Duration);

            if (Next < 0.0f) {
                Next += Duration;
            }
        }

        Seek(Next);
    }

    void FBatPreviewContent::SetLooping(bool Looping) {
        mLooping = Looping;
    }

    bool FBatPreviewContent::IsLooping() const {
        return mLooping;
    }

    void FBatPreviewContent::SetRate(float Rate) {
        mRate = std::isfinite(Rate) ? std::clamp(Rate, -4.0f, 4.0f) : 1.0f;
    }

    float FBatPreviewContent::GetRate() const {
        return mRate;
    }

    void FBatPreviewContent::SetShowBones(bool Show) {
        mShowBones = Show;
    }

    bool FBatPreviewContent::IsShowingBones() const {
        return mShowBones;
    }

    Uint32 FBatPreviewContent::GetFrameIndex() const {
        return mBaked.mClips.empty() ? 0u : mRow - mBaked.mClips[mClip].mStartRow;
    }

}
