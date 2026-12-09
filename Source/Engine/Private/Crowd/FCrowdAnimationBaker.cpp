/**
 * @file FCrowdAnimationBaker.cpp
 * @brief 클립 목록을 본 행렬 텍스처(BAT) 데이터로 굽고 텍스처·JSON으로 저장합니다.
 * @ingroup Engine
 */

#include "Engine/Crowd/FCrowdAnimationBaker.h"
#include "Asset/ETextureFormat.h"
#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Asset/USkeletalMesh.h"
#include "Asset/USkeleton.h"
#include "Asset/Animation/FAnimDataModel.h"
#include "Asset/Animation/UAnimSequence.h"
#include "Core/FilePath.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/FSkeletalMeshPose.h"
#include "Serialization/JsonArchive.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <system_error>

namespace Engine {

    namespace {

        constexpr Uint32 ColumnsPerBone{3};
        constexpr Int32 SidecarVersion{1};

        /**
         * @brief 본 이름별 트랙 인덱스 대응과 루트 정보를 담습니다.
         */
        struct FTrackMapping {
            Core::TArray<Int32> mTrackToBone{};
            Int32 mRootBone{-1};
            Int32 mRootTrack{-1};
        };

        FTrackMapping MakeMapping(const Asset::USkeleton& Skeleton, const Asset::UAnimSequence& Sequence) {
            FTrackMapping Mapping{};
            const auto& Bones{Skeleton.GetBones()};
            const auto& Tracks{Sequence.GetDataModel().GetBoneAnimationTracks()};
            const Core::FString& RootName{Sequence.GetRootMotionBone()};
            Int32 RootCount{};

            Mapping.mTrackToBone.assign(Tracks.size(), -1);

            for (Index_t Index{}; Index < Bones.size(); ++Index) {
                if (Bones[Index].GetParentIndex() < 0 && (RootName.empty() || Bones[Index].GetName() == RootName)) {
                    Mapping.mRootBone = static_cast<Int32>(Index);
                    ++RootCount;
                }
            }

            if (RootCount != 1) {
                Mapping.mRootBone = -1;
            }

            for (Index_t Track{}; Track < Tracks.size(); ++Track) {
                for (Index_t Index{}; Index < Bones.size(); ++Index) {
                    if (Bones[Index].GetName() == Tracks[Track].mName) {
                        Mapping.mTrackToBone[Track] = static_cast<Int32>(Index);

                        if (static_cast<Int32>(Index) == Mapping.mRootBone) {
                            Mapping.mRootTrack = static_cast<Int32>(Track);
                        }

                        break;
                    }
                }
            }

            return Mapping;
        }

        /**
         * @brief 한 시각의 스킨 행렬을 계산합니다. UAnimInstance::EvaluateSequence와 같은 규칙을 따릅니다.
         */
        bool EvaluateSkin(const Asset::USkeletalMesh& Mesh, const Asset::USkeleton& Skeleton, const Asset::UAnimSequence& Sequence, const FTrackMapping& Mapping, bool RootLocked, double Time, Engine::FSkeletalMeshPose& Pose, Core::TArray<FTransform>& TrackPose, Core::TArray<FMatrix>& OutSkin) {
            Core::TArray<FTransform> Locals{Skeleton.GetReferencePose()};

            Sequence.GetTrackPose(Time, false, TrackPose);

            for (Index_t Track{}; Track < std::min(TrackPose.size(), Mapping.mTrackToBone.size()); ++Track) {
                const Int32 Bone{Mapping.mTrackToBone[Track]};

                if (Bone >= 0 && Bone < static_cast<Int32>(Locals.size())) {
                    Locals[Bone] = TrackPose[Track];
                }
            }

            if (RootLocked) {
                const FTransform Lock{Sequence.GetRootLockTransform(Mapping.mRootTrack, Skeleton.GetReferencePose()[Mapping.mRootBone])};

                Locals[Mapping.mRootBone].mLocation = Lock.mLocation;
                Locals[Mapping.mRootBone].mRotation = Lock.mRotation;
            }

            Core::TArray<FMatrix> Matrices{};
            Matrices.reserve(Locals.size());

            for (const FTransform& Local : Locals) {
                Matrices.push_back(Local.ToMatrix());
            }

            if (!Pose.SetAnimatedLocalTransforms(Mesh, Skeleton, std::move(Matrices))) {
                return false;
            }

            OutSkin = Pose.GetSkinMatrices();

            return OutSkin.size() == Locals.size();
        }

        void WriteRow(Core::TArray<float>& Texels, Uint32 Width, Uint32 Row, const Core::TArray<FMatrix>& Skin) {
            for (Index_t Bone{}; Bone < Skin.size(); ++Bone) {
                for (Uint32 Column{}; Column < ColumnsPerBone; ++Column) {
                    float* Texel{&Texels[(static_cast<std::size_t>(Row) * Width + Bone * ColumnsPerBone + Column) * 4]};
                    const FMatrix& M{Skin[Bone]};

                    Texel[0] = M(0, Column);
                    Texel[1] = M(1, Column);
                    Texel[2] = M(2, Column);
                    Texel[3] = M(3, Column);
                }
            }
        }

        std::filesystem::path ContentPath(Asset::FAssetManager& Assets, const std::filesystem::path& Path) {
            return Path.is_absolute() ? Path : Assets.GetContentRoot() / Path;
        }

    } // namespace

    bool FCrowdAnimationBaker::Bake(Asset::FAssetManager& Assets, const FBatBakeRequest& Request, FBatBakeResult& Result, Core::FString& Error) {
        Result = {};

        if (Request.mClips.empty()) {
            Error = "No clips to bake";

            return false;
        }

        Asset::USkeletalMesh* Mesh{Assets.LoadSkeletalMesh(Core::FilePath::FromUtf8(Request.mMeshPath), Error)};

        if (Mesh == nullptr) {
            Error = "Cannot load mesh '" + Request.mMeshPath + "': " + Error;

            return false;
        }

        Asset::USkeleton* Skeleton{Assets.LoadSkeleton(Core::FilePath::FromUtf8(Request.mSkeletonPath), Error)};

        if (Skeleton == nullptr) {
            Error = "Cannot load skeleton '" + Request.mSkeletonPath + "': " + Error;

            return false;
        }

        const Uint32 BoneCount{static_cast<Uint32>(Skeleton->GetBones().size())};

        // 스킨 행렬 수는 메시가 실제로 가리키는 가장 큰 본 번호 + 1이라서, 가중치를 받지 않는 끝 본(손끝·보조 본 등)이 있으면 본 수보다 작을 수 있습니다.
        // 그건 정상입니다(런타임 UBatRenderSubsystem도 같은 기준). 메시가 스켈레톤에 없는 본을 가리킬 때만 잘못된 짝입니다.
        if (BoneCount == 0 || Mesh->GetSkinMatrixCount() > BoneCount) {
            Error = "Mesh uses " + std::to_string(Mesh->GetSkinMatrixCount()) + " skin matrices but the skeleton has only " + std::to_string(BoneCount) + " bones";

            return false;
        }

        std::set<Core::FString> Names{};
        Engine::FSkeletalMeshPose Pose{};

        if (!Pose.Reset(*Mesh, *Skeleton)) {
            Error = "Cannot initialize pose for the mesh and skeleton";

            return false;
        }

        // 바인드 포즈 본 위치(메시 공간). 스킨 행렬을 적용하면 현재 포즈의 본 위치가 됩니다.
        Core::TArray<FVector> BindPositions{};

        for (const FMatrix& InverseBind : Skeleton->GetInverseBindPoses()) {
            FMatrix Bind{};

            if (!InverseBind.TryInverse(Bind)) {
                Error = "Inverse bind matrix is singular";

                return false;
            }

            BindPositions.push_back(Bind.TransformPosition(FVector{0.0f, 0.0f, 0.0f}));
        }

        const Uint32 Width{BoneCount * ColumnsPerBone};
        Uint32 Rows{};
        Core::FString Log{};
        FBatBakeReport& Report{Result.mReport};
        Core::TArray<FTransform> TrackPose{};
        Core::TArray<FMatrix> Skin{};
        Core::TArray<FMatrix> SkinNext{};

        for (const FBatClipSource& Source : Request.mClips) {
            if (Source.mName.empty() || !Names.insert(Source.mName).second) {
                Error = "Clip name is empty or duplicated: '" + Source.mName + "'";

                return false;
            }

            const Asset::UAnimSequence* Sequence{Assets.LoadAnimSequence(Core::FilePath::FromUtf8(Source.mAnimationPath), Error)};

            if (Sequence == nullptr || !Sequence->IsValid()) {
                Error = "Cannot load animation '" + Source.mAnimationPath + "' for clip '" + Source.mName + "': " + Error;

                return false;
            }

            const Uint32 Frames{Sequence->GetDataModel().GetNumberOfFrames()};
            const double Rate{Sequence->GetDataModel().GetFrameRate().AsDecimal()};

            if (Frames == 0 || Rate <= 0.0) {
                Error = "Clip '" + Source.mName + "' has no frames or an invalid frame rate";

                return false;
            }

            const FTrackMapping Mapping{MakeMapping(*Skeleton, *Sequence)};
            const bool RootLocked{Mapping.mRootTrack >= 0 && Mapping.mRootBone >= 0 && (Sequence->IsRootLockForced() || Sequence->IsRootMotionEnabled())};

            Report.mRootLockedClips += RootLocked ? 1u : 0u;

            // 이름이 맞지 않는 트랙은 조용히 무시되어 그 본이 기준 포즈로 굳습니다. 눈에 띄도록 센 뒤 기록합니다.
            Core::TArray<Uint8> BoneHasTrack(BoneCount, 0);
            Core::FString UnmatchedNames{};
            Uint32 UnmatchedCount{};
            const auto& Tracks{Sequence->GetDataModel().GetBoneAnimationTracks()};

            for (Index_t Track{}; Track < Mapping.mTrackToBone.size(); ++Track) {
                const Int32 Bone{Mapping.mTrackToBone[Track]};

                if (Bone >= 0 && Bone < static_cast<Int32>(BoneCount)) {
                    BoneHasTrack[Bone] = 1;
                } else {
                    ++UnmatchedCount;
                    UnmatchedNames += (UnmatchedNames.empty() ? "" : ", ") + Tracks[Track].mName;
                }
            }

            Core::FString BonesWithoutTrackNames{};
            Uint32 BonesWithoutTrack{};

            for (Uint32 Bone{}; Bone < BoneCount; ++Bone) {
                if (BoneHasTrack[Bone] == 0) {
                    ++BonesWithoutTrack;
                    BonesWithoutTrackNames += (BonesWithoutTrackNames.empty() ? "" : ", ") + Skeleton->GetBones()[Bone].GetName();
                }
            }

            Report.mUnmatchedTracks += UnmatchedCount;
            Report.mBonesWithoutTrack += BonesWithoutTrack;

            // 끝 키는 첫 키의 복제가 아니라 별개의 포즈입니다(이음새 오차가 한 프레임 이동량과 같음). 키 N+1개를 모두 굽고, 반복이면 마지막 행에서 첫 행으로 이어 붙입니다.
            const Uint32 RowCount{Frames + 1};
            const Uint32 StartRow{Rows};

            Rows += RowCount;
            Result.mTexels.resize(static_cast<std::size_t>(Rows) * Width * 4);

            Core::TArray<Core::TArray<FMatrix>> Baked{};
            Baked.reserve(RowCount);

            for (Uint32 Row{}; Row < RowCount; ++Row) {
                if (!EvaluateSkin(*Mesh, *Skeleton, *Sequence, Mapping, RootLocked, static_cast<double>(Row) / Rate, Pose, TrackPose, Skin)) {
                    Error = "Pose evaluation failed for clip '" + Source.mName + "' at frame " + std::to_string(Row);

                    return false;
                }

                WriteRow(Result.mTexels, Width, StartRow + Row, Skin);
                Baked.push_back(Skin);

                for (const FMatrix& M : Skin) {
                    for (Index_t A{}; A < 3; ++A) {
                        for (Index_t B{}; B < 3; ++B) {
                            float Dot{};

                            for (Index_t K{}; K < 3; ++K) {
                                Dot += M(A, K) * M(B, K);
                            }

                            Report.mMaxOrthogonalityError = std::max(Report.mMaxOrthogonalityError, std::fabs(Dot - (A == B ? 1.0f : 0.0f)));
                        }
                    }
                }
            }

            // 프레임 사이 중간 시각을 이웃 두 프레임의 선형 보간으로 근사했을 때의 위치 오차입니다.
            float HalfError{};
            const Uint32 Pairs{RowCount - 1};

            for (Uint32 Row{}; Row < Pairs; ++Row) {
                const Uint32 Next{(Row + 1) % RowCount};
                const double Time{(static_cast<double>(Row) + 0.5) / Rate};

                if (!EvaluateSkin(*Mesh, *Skeleton, *Sequence, Mapping, RootLocked, Time, Pose, TrackPose, SkinNext)) {
                    break;
                }

                for (Index_t Bone{}; Bone < BindPositions.size(); ++Bone) {
                    const FVector A{Baked[Row][Bone].TransformPosition(BindPositions[Bone])};
                    const FVector B{Baked[Next][Bone].TransformPosition(BindPositions[Bone])};
                    const FVector Truth{SkinNext[Bone].TransformPosition(BindPositions[Bone])};
                    const FVector Lerp{(A + B) * 0.5f};

                    HalfError = std::max(HalfError, Lerp.Distance(Truth));
                }
            }

            float Step{};

            for (Uint32 Row{}; Row + 1 < RowCount; ++Row) {
                for (Index_t Bone{}; Bone < BindPositions.size(); ++Bone) {
                    Step = std::max(Step, Baked[Row + 1][Bone].TransformPosition(BindPositions[Bone]).Distance(Baked[Row][Bone].TransformPosition(BindPositions[Bone])));
                }
            }

            Report.mMaxFrameStep = std::max(Report.mMaxFrameStep, Step);

            Report.mMaxHalfFrameError = std::max(Report.mMaxHalfFrameError, HalfError);

            float Seam{};

            if (Source.mLooping) {
                // 마지막 행에서 첫 행으로 넘어갈 때의 이동량입니다. 최대 프레임 이동량과 비슷하면 이음새가 자연스럽습니다.
                for (Index_t Bone{}; Bone < BindPositions.size(); ++Bone) {
                    Seam = std::max(Seam, Baked[RowCount - 1][Bone].TransformPosition(BindPositions[Bone]).Distance(Baked[0][Bone].TransformPosition(BindPositions[Bone])));
                }
            }

            Report.mMaxLoopSeamError = std::max(Report.mMaxLoopSeamError, Seam);

            FBatClip Clip{};
            Clip.mName = Source.mName;
            Clip.mAnimationPath = Source.mAnimationPath;
            Clip.mStartRow = StartRow;
            Clip.mFrameCount = RowCount;
            Clip.mFrameRate = static_cast<float>(Rate);
            Clip.mLooping = Source.mLooping;
            Clip.mNativeSpeed = Source.mNativeSpeed;
            Result.mClips.push_back(std::move(Clip));

            Log += "clip '" + Source.mName + "': rows " + std::to_string(StartRow) + ".." + std::to_string(StartRow + RowCount - 1) + ", " + std::to_string(Rate) + " fps, rootLocked=" + (RootLocked ? "yes" : "no") + ", halfFrameErr=" + std::to_string(HalfError) + ", loopSeamErr=" + std::to_string(Seam) + ", maxFrameStep=" + std::to_string(Step) + "\n";

            Log += "  tracks: " + std::to_string(Mapping.mTrackToBone.size() - UnmatchedCount) + "/" + std::to_string(Mapping.mTrackToBone.size()) + " matched a bone, " + std::to_string(BoneCount - BonesWithoutTrack) + "/" + std::to_string(BoneCount) + " bones animated\n";

            if (UnmatchedCount != 0) {
                Log += "  warning: tracks without a bone (ignored): " + UnmatchedNames + "\n";
            }

            if (BonesWithoutTrack != 0) {
                Log += "  warning: bones without a track (frozen at reference pose): " + BonesWithoutTrackNames + "\n";
            }

            if (Mapping.mRootTrack < 0) {
                Log += "  warning: no track for the root bone\n";
            }
        }

        Result.mBoneCount = BoneCount;
        Result.mWidth = Width;
        Result.mHeight = Rows;
        Log += "texture " + std::to_string(Width) + "x" + std::to_string(Rows) + " RGBA32F (" + std::to_string(Result.mTexels.size() * sizeof(float) / 1024) + " KiB), orthogonality max dev " + std::to_string(Report.mMaxOrthogonalityError) + "\n";
        Report.mLog = std::move(Log);

        return true;
    }

    std::filesystem::path FCrowdAnimationBaker::GetSidecarPath(const std::filesystem::path& TexturePath) {
        std::filesystem::path Path{TexturePath};

        Path.replace_extension(".bat.json");

        return Path;
    }

    bool FCrowdAnimationBaker::Save(Asset::FAssetManager& Assets, const std::filesystem::path& TexturePath, const FBatBakeRequest& Request, const FBatBakeResult& Result, Core::FString& Error) {
        if (Result.mWidth == 0 || Result.mHeight == 0 || Result.mTexels.size() != static_cast<std::size_t>(Result.mWidth) * Result.mHeight * 4) {
            Error = "Bake result is empty or inconsistent";

            return false;
        }

        Core::TArray<Uint8> Bytes(Result.mTexels.size() * sizeof(float));
        std::memcpy(Bytes.data(), Result.mTexels.data(), Bytes.size());

        auto Updated{CoreUObject::NewObject<Asset::UTexture2D>()};

        if (!Updated->SetSRGB(false) || !Updated->SetPixels(Result.mWidth, Result.mHeight, Asset::ETextureFormat::RGBA32Float, std::move(Bytes))) {
            Error = "Cannot build the BAT texture";

            return false;
        }

        std::error_code Code{};
        const std::filesystem::path Absolute{ContentPath(Assets, TexturePath)};

        std::filesystem::create_directories(Absolute.parent_path(), Code);

        if (std::filesystem::exists(Absolute, Code)) {
            // 이미 있는 에셋은 같은 GUID로 갱신해야 하므로 읽어 온 객체를 기준으로 저장합니다.
            Asset::UTexture2D* Existing{Assets.LoadTexture(TexturePath, Error)};

            if (Existing == nullptr || !Assets.SaveTexture(TexturePath, *Existing, *Updated, Error)) {
                return false;
            }
        } else if (!Assets.SaveTexture(TexturePath, *Updated, Error)) {
            return false;
        }

        Serialization::FJsonArchive Archive{Core::EArchiveMode::Saving};
        Int32 Version{SidecarVersion};
        Core::FString MeshPath{Request.mMeshPath};
        Core::FString SkeletonPath{Request.mSkeletonPath};
        Uint32 BoneCount{Result.mBoneCount};
        Uint32 Width{Result.mWidth};
        Uint32 Height{Result.mHeight};
        Uint32 Count{static_cast<Uint32>(Result.mClips.size())};

        Archive.Serialize("Version", Version);
        Archive.Serialize("MeshPath", MeshPath);
        Archive.Serialize("SkeletonPath", SkeletonPath);
        Archive.Serialize("BoneCount", BoneCount);
        Archive.Serialize("Width", Width);
        Archive.Serialize("Height", Height);

        if (Archive.BeginArray("Clips", Count)) {
            for (Uint32 Index{}; Index < Count; ++Index) {
                FBatClip Clip{Result.mClips[Index]};

                if (!Archive.BeginObject(std::to_string(Index))) {
                    break;
                }

                Archive.Serialize("Name", Clip.mName);
                Archive.Serialize("AnimationPath", Clip.mAnimationPath);
                Archive.Serialize("StartRow", Clip.mStartRow);
                Archive.Serialize("FrameCount", Clip.mFrameCount);
                Archive.Serialize("FrameRate", Clip.mFrameRate);
                Archive.Serialize("Looping", Clip.mLooping);
                Archive.Serialize("NativeSpeed", Clip.mNativeSpeed);
                Archive.EndObject();
            }

            Archive.EndArray();
        }

        if (Archive.HasError() || !Archive.Save(ContentPath(Assets, GetSidecarPath(TexturePath)))) {
            Error = "Cannot write the BAT sidecar JSON";

            return false;
        }

        return true;
    }

    bool FCrowdAnimationBaker::Load(Asset::FAssetManager& Assets, const std::filesystem::path& TexturePath, FBatBakeRequest& Request, FBatBakeResult& Result, Core::FString& Error) {
        Result = {};
        Request = {};

        const Asset::UTexture2D* Texture{Assets.LoadTexture(TexturePath, Error)};

        if (Texture == nullptr) {
            return false;
        }

        if (Texture->GetFormat() != Asset::ETextureFormat::RGBA32Float) {
            Error = "BAT texture is not RGBA32Float";

            return false;
        }

        Serialization::FJsonArchive Archive{Core::EArchiveMode::Loading};

        if (!Archive.Load(ContentPath(Assets, GetSidecarPath(TexturePath)))) {
            Error = "Cannot read the BAT sidecar JSON";

            return false;
        }

        Int32 Version{};
        Uint32 Count{};

        Archive.Serialize("Version", Version);
        Archive.Serialize("MeshPath", Request.mMeshPath);
        Archive.Serialize("SkeletonPath", Request.mSkeletonPath);
        Archive.Serialize("BoneCount", Result.mBoneCount);
        Archive.Serialize("Width", Result.mWidth);
        Archive.Serialize("Height", Result.mHeight);

        if (Version != SidecarVersion || !Archive.BeginArray("Clips", Count)) {
            Error = "Unsupported or malformed BAT sidecar";

            return false;
        }

        for (Uint32 Index{}; Index < Count; ++Index) {
            FBatClip Clip{};

            if (!Archive.BeginObject(std::to_string(Index))) {
                Error = "Malformed clip entry in the BAT sidecar";

                return false;
            }

            Archive.Serialize("Name", Clip.mName);
            Archive.Serialize("AnimationPath", Clip.mAnimationPath);
            Archive.Serialize("StartRow", Clip.mStartRow);
            Archive.Serialize("FrameCount", Clip.mFrameCount);
            Archive.Serialize("FrameRate", Clip.mFrameRate);
            Archive.Serialize("Looping", Clip.mLooping);
            Archive.Serialize("NativeSpeed", Clip.mNativeSpeed);
            Archive.EndObject();

            Request.mClips.push_back({Clip.mName, Clip.mAnimationPath, Clip.mLooping, Clip.mNativeSpeed});
            Result.mClips.push_back(std::move(Clip));
        }

        Archive.EndArray();

        if (Archive.HasError() || Texture->GetSizeX() != Result.mWidth || Texture->GetSizeY() != Result.mHeight) {
            Error = "BAT sidecar does not match the texture size";

            return false;
        }

        const Core::TArray<Uint8>& Pixels{Texture->GetPixels()};

        if (Pixels.size() != static_cast<std::size_t>(Result.mWidth) * Result.mHeight * 4 * sizeof(float)) {
            Error = "BAT texture pixel data has an unexpected size";

            return false;
        }

        Result.mTexels.resize(Pixels.size() / sizeof(float));
        std::memcpy(Result.mTexels.data(), Pixels.data(), Pixels.size());

        return true;
    }

} // namespace Engine
