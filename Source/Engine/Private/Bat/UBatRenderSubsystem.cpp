/**
 * @file UBatRenderSubsystem.cpp
 * @brief BAT 배치를 렌더 장면에 올리고 인스턴스 목록을 갱신합니다.
 * @ingroup Engine
 */

#include "Engine/Bat/UBatRenderSubsystem.h"
#include "Asset/FAssetManager.h"
#include "Asset/UMaterial.h"
#include "Asset/UStaticMesh.h"
#include "Asset/USkeletalMesh.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Math/FBox.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/FBatSkinnedSceneProxy.h"
#include "Engine/FSceneInterface.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace Engine {

    struct UBatRenderSubsystem::FBatch {
        Core::FString mMeshPath{};
        Core::FString mBatPath{};
        CoreUObject::TObjectRef<Asset::USkeletalMesh> mMesh{};
        CoreUObject::TObjectRef<Asset::UTexture2D> mTexture{};
        Core::TArray<Engine::FBatClip> mClips{};
        Core::FGuid mId{};
        FBox mLocalBounds{};
        bool mRegistered{};
    };

    struct UBatRenderSubsystem::FBenchAgent {
        FMatrix mWorld{};
        float mTime{};
        float mRate{1.0f};
    };

    UBatRenderSubsystem::UBatRenderSubsystem() = default;

    UBatRenderSubsystem::~UBatRenderSubsystem() = default;

    void UBatRenderSubsystem::RemoveBatchPrimitives() {
        Engine::UWorld* World{GetWorld()};
        Engine::FSceneInterface* Scene{World != nullptr ? World->GetScene() : nullptr};

        for (auto& Batch : mBatches) {
            if (Scene != nullptr && Batch->mRegistered) {
                Scene->RemovePrimitive(Batch->mId);
            }

            Batch->mRegistered = false;
        }
    }

    void UBatRenderSubsystem::Deinitialize() {
        RemoveBatchPrimitives();
        mBatches.clear();
        mBench.clear();
        mBenchBatch = InvalidIndex;
        Engine::UWorldSubsystem::Deinitialize();
    }

    Index_t UBatRenderSubsystem::AcquireBatch(const Core::FString& MeshPath, const Core::FString& BatPath, Core::FString& Error) {
        for (Index_t Index{}; Index < mBatches.size(); ++Index) {
            if (mBatches[Index]->mMeshPath == MeshPath && mBatches[Index]->mBatPath == BatPath) {
                return Index;
            }
        }

        Engine::UWorld* World{GetWorld()};
        Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
        Engine::FSceneInterface* Scene{World != nullptr ? World->GetScene() : nullptr};

        if (Assets == nullptr || Scene == nullptr) {
            Error = "bat: world has no assets or scene";

            return InvalidIndex;
        }

        Asset::USkeletalMesh* Mesh{Assets->LoadSkeletalMesh(Core::FilePath::FromUtf8(MeshPath), Error)};

        if (Mesh == nullptr || Mesh->GetGeometry() == nullptr) {
            Error = "bat: cannot load mesh '" + MeshPath + "': " + Error;

            return InvalidIndex;
        }

        Engine::FBatBakeRequest Request{};
        Engine::FBatBakeResult Baked{};

        if (!Engine::FCrowdAnimationBaker::Load(*Assets, Core::FilePath::FromUtf8(BatPath), Request, Baked, Error)) {
            Error = "bat: cannot load '" + BatPath + "': " + Error;

            return InvalidIndex;
        }

        if (Mesh->GetSkinMatrixCount() > Baked.mBoneCount) {
            Error = "bat: mesh uses more bones than the BAT holds";

            return InvalidIndex;
        }

        Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(BatPath), Error)};

        if (Texture == nullptr) {
            return InvalidIndex;
        }

        auto Batch{std::make_unique<FBatch>()};
        Batch->mMeshPath = MeshPath;
        Batch->mBatPath = BatPath;
        Batch->mMesh = Mesh;
        Batch->mTexture = Texture;
        Batch->mClips = std::move(Baked.mClips);
        Batch->mId = Core::FGuid{};
        Batch->mLocalBounds = Mesh->GetGeometry()->GetMeshData().GetBounds();

        auto Proxy{std::make_unique<Engine::FBatSkinnedSceneProxy>(Mesh, Texture)};
        Proxy->mId = Batch->mId;
        Proxy->mWorld = FMatrix::Identity();
        Proxy->mBounds = Batch->mLocalBounds;

        // 슬롯 머티리얼은 메시에 지정된 기본값을 씁니다. 로드에 실패한 슬롯은 렌더러의 기본 머티리얼로 대체됩니다.
        for (const auto& Slot : Mesh->GetGeometry()->GetMeshData().GetMaterialSlots()) {
            Core::FString MaterialError{};
            Asset::UMaterial* Material{Slot.GetMaterialPath().empty() ? nullptr : Assets->LoadMaterial(Core::FilePath::FromUtf8(Slot.GetMaterialPath()), MaterialError)};

            Proxy->mMaterials.push_back(Material);
        }

        Scene->AddPrimitive(std::move(Proxy));
        Batch->mRegistered = true;
        mBatches.push_back(std::move(Batch));

        return mBatches.size() - 1;
    }

    Int32 UBatRenderSubsystem::FindClip(Index_t Batch, const Core::FString& ClipName) const {
        if (Batch >= mBatches.size()) {
            return -1;
        }

        const auto& Clips{mBatches[Batch]->mClips};

        for (Index_t Index{}; Index < Clips.size(); ++Index) {
            if (Clips[Index].mName == ClipName) {
                return static_cast<Int32>(Index);
            }
        }

        return -1;
    }

    float UBatRenderSubsystem::GetClipDuration(Index_t Batch, Int32 Clip) const {
        if (Batch >= mBatches.size() || Clip < 0 || static_cast<Index_t>(Clip) >= mBatches[Batch]->mClips.size()) {
            return 0.0f;
        }

        const Engine::FBatClip& Data{mBatches[Batch]->mClips[Clip]};

        return Data.mFrameRate > 0.0f ? static_cast<float>(Data.mFrameCount) / Data.mFrameRate : 0.0f;
    }

    bool UBatRenderSubsystem::MakeInstance(Index_t Batch, const FMatrix& World, Int32 Clip, float Seconds, Engine::FBatInstance& Instance) const {
        if (Batch >= mBatches.size() || Clip < 0 || static_cast<Index_t>(Clip) >= mBatches[Batch]->mClips.size()) {
            return false;
        }

        const FBatch& Data{*mBatches[Batch]};
        const Engine::FBatClip& ClipData{Data.mClips[Clip]};

        if (ClipData.mFrameCount == 0 || !World.TryInverse(Instance.mWorldInverse)) {
            return false;
        }

        // 행은 클립의 구운 키입니다. 반복이면 마지막 행 다음에 첫 행으로 이어집니다.
        const float Frames{static_cast<float>(ClipData.mFrameCount)};
        float Position{std::max(Seconds, 0.0f) * ClipData.mFrameRate};

        if (ClipData.mLooping) {
            Position = std::fmod(Position, Frames);
        } else {
            Position = std::min(Position, Frames - 1.0f);
        }

        const Uint32 Base{static_cast<Uint32>(Position)};
        const Uint32 Next{ClipData.mLooping ? (Base + 1) % ClipData.mFrameCount : std::min(Base + 1, ClipData.mFrameCount - 1)};

        Instance.mWorld = World;
        Instance.mRowA = ClipData.mStartRow + Base;
        Instance.mRowB = ClipData.mStartRow + Next;
        Instance.mFrac = Position - static_cast<float>(Base);

        // 바인드 포즈 경계에 팔다리가 뻗는 여유를 더합니다.
        FBox Bounds{Data.mLocalBounds.Transformed(World)};
        constexpr float Padding{0.4f};
        Bounds.mMinimum = FVector{Bounds.mMinimum.x - Padding, Bounds.mMinimum.y - Padding, Bounds.mMinimum.z - Padding};
        Bounds.mMaximum = FVector{Bounds.mMaximum.x + Padding, Bounds.mMaximum.y + Padding, Bounds.mMaximum.z + Padding};
        Instance.mBounds = Bounds;

        return true;
    }

    bool UBatRenderSubsystem::SetBlendFrom(Index_t Batch, Int32 Clip, float Seconds, float Weight, Engine::FBatInstance& Instance) const {
        if (Batch >= mBatches.size() || Clip < 0 || static_cast<Index_t>(Clip) >= mBatches[Batch]->mClips.size() || Weight <= 0.0f) {
            return false;
        }

        const Engine::FBatClip& ClipData{mBatches[Batch]->mClips[Clip]};

        if (ClipData.mFrameCount == 0) {
            return false;
        }

        // MakeInstance와 같은 규칙으로 행과 보간 비율을 구합니다.
        const float Frames{static_cast<float>(ClipData.mFrameCount)};
        float Position{std::max(Seconds, 0.0f) * ClipData.mFrameRate};

        if (ClipData.mLooping) {
            Position = std::fmod(Position, Frames);
        } else {
            Position = std::min(Position, Frames - 1.0f);
        }

        const Uint32 Base{static_cast<Uint32>(Position)};
        const Uint32 Next{ClipData.mLooping ? (Base + 1) % ClipData.mFrameCount : std::min(Base + 1, ClipData.mFrameCount - 1)};

        Instance.mPrevRowA = ClipData.mStartRow + Base;
        Instance.mPrevRowB = ClipData.mStartRow + Next;
        Instance.mPrevFrac = Position - static_cast<float>(Base);
        Instance.mBlend = std::min(Weight, 1.0f);

        return true;
    }

    void UBatRenderSubsystem::SetInstances(Index_t Batch, Core::TArray<Engine::FBatInstance> Instances) {
        Engine::UWorld* World{GetWorld()};
        Engine::FSceneInterface* Scene{World != nullptr ? World->GetScene() : nullptr};

        if (Scene == nullptr || Batch >= mBatches.size() || !mBatches[Batch]->mRegistered) {
            return;
        }

        FBox Bounds{};
        bool First{true};

        for (const Engine::FBatInstance& Instance : Instances) {
            if (First) {
                Bounds = Instance.mBounds;
                First = false;
            } else {
                Bounds.mMinimum = FVector{std::min(Bounds.mMinimum.x, Instance.mBounds.mMinimum.x), std::min(Bounds.mMinimum.y, Instance.mBounds.mMinimum.y), std::min(Bounds.mMinimum.z, Instance.mBounds.mMinimum.z)};
                Bounds.mMaximum = FVector{std::max(Bounds.mMaximum.x, Instance.mBounds.mMaximum.x), std::max(Bounds.mMaximum.y, Instance.mBounds.mMaximum.y), std::max(Bounds.mMaximum.z, Instance.mBounds.mMaximum.z)};
            }
        }

        auto Data{std::make_shared<Engine::FBatRenderData>()};
        Data->mInstances = std::move(Instances);
        Scene->UpdateBatInstances(mBatches[Batch]->mId, std::move(Data), Bounds);
    }

    bool UBatRenderSubsystem::StartBench(const Core::TArray<FVector>& Locations, Core::FString& Message) {
        StopBench();

        Core::FString Error{};
        const Index_t Batch{AcquireBatch("Characters/SK_AdultMale_Regular_Pants/SK_AdultMale_Regular_Pants.masset", "Characters/BAT/BAT_SK_AdultMale_Regular_Pants.masset", Error)};

        if (Batch == InvalidIndex) {
            Message = Error;

            return false;
        }

        const Int32 Clip{FindClip(Batch, "Walk")};

        if (Clip < 0) {
            Message = "bat: the BAT has no 'Walk' clip";

            return false;
        }

        std::mt19937 Random{12345u};
        std::uniform_real_distribution<float> Rate{0.85f, 1.15f};
        std::uniform_real_distribution<float> Phase{0.0f, 1.0f};
        const float Duration{GetClipDuration(Batch, Clip)};

        mBench.clear();

        for (const FVector& Location : Locations) {
            FBenchAgent Agent{};
            Agent.mWorld = FMatrix::Identity();
            Agent.mWorld(3, 0) = Location.x;
            Agent.mWorld(3, 1) = Location.y;
            Agent.mWorld(3, 2) = Location.z;
            Agent.mRate = Rate(Random);
            Agent.mTime = Phase(Random) * Duration;
            mBench.push_back(Agent);
        }

        mBenchBatch = Batch;
        mBenchClip = Clip;
        Message = "bat: " + std::to_string(mBench.size()) + " instances (Walk clip, " + std::to_string(Duration).substr(0, 4) + " s)";

        return true;
    }

    void UBatRenderSubsystem::StopBench() {
        if (mBenchBatch != InvalidIndex) {
            SetInstances(mBenchBatch, {});
        }

        mBench.clear();
        mBenchBatch = InvalidIndex;
    }

    Uint32 UBatRenderSubsystem::GetBenchCount() const {
        return static_cast<Uint32>(mBench.size());
    }

    void UBatRenderSubsystem::Tick(float DeltaTime) {
        if (mBench.empty() || mBenchBatch == InvalidIndex) {
            return;
        }

        Core::TArray<Engine::FBatInstance> Instances{};
        Instances.reserve(mBench.size());

        for (FBenchAgent& Agent : mBench) {
            Agent.mTime += DeltaTime * Agent.mRate;

            Engine::FBatInstance Instance{};

            if (MakeInstance(mBenchBatch, Agent.mWorld, mBenchClip, Agent.mTime, Instance)) {
                Instances.push_back(Instance);
            }
        }

        SetInstances(mBenchBatch, std::move(Instances));
    }

}
