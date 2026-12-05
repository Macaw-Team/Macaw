/**
 * @file FHumanityReimport.cpp
 * @brief Humanity 캐릭터 FBX를 이미 임포트된 에셋 위에 다시 읽어 BAT까지 다시 굽습니다.
 * @ingroup Editor
 */

#include "FHumanityReimport.h"
#include "Asset/Animation/UAnimSequence.h"
#include "Asset/FAssetManager.h"
#include "Asset/Import/FAssetImportOption.h"
#include "Asset/Import/FMeshImportResult.h"
#include "Asset/Import/IMeshImporter.h"
#include "Asset/USkeletalMesh.h"
#include "Asset/USkeleton.h"
#include "Core/FilePath.h"
#include "Engine/Crowd/FCrowdAnimationBaker.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>

namespace Editor {

    /** @brief 이 파일에서만 쓰는 값과 도우미입니다. */
    namespace {

        /** @brief 레시피 하나(군중 캐릭터 한 종)와 그것을 가리키는 파일 경로입니다. */
        struct FRecipe {
            Core::FString mTexturePath{};
            Engine::FBatBakeRequest mRequest{};
            Engine::FBatBakeResult mLoaded{};
            Core::FString mBody{};
            std::filesystem::path mMeshFbx{};
            Asset::FMeshImportResult mImported{};
        };

        /** @brief "SK_AdultFemale_Regular_Skirt" → "AdultFemale". VIP는 성인 남성 본을 씁니다. */
        Core::FString BodyOf(const Core::FString& Stem) {
            Core::TArray<Core::FString> Tokens{};
            Core::FString Current{};

            for (const char Character : Stem) {
                if (Character == '_') {
                    Tokens.push_back(Current);
                    Current.clear();
                } else {
                    Current.push_back(Character);
                }
            }

            Tokens.push_back(Current);

            if (Tokens.size() >= 2 && Tokens[0] == "SK") {
                return Tokens[1] == "VIP" ? Core::FString{"AdultMale"} : Tokens[1];
            }

            return {};
        }

        Core::FString StemOf(const Core::FString& Path) {
            return Core::FilePath::ToUtf8(Core::FilePath::FromUtf8(Path).stem());
        }

        Core::FString Lower(Core::FString Text) {
            std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char Character) { return static_cast<char>(std::tolower(Character)); });

            return Text;
        }

        /** @brief 본 이름·부모가 같은 순서로 같은지 비교합니다. 다르면 이유를 돌려줍니다. */
        Core::FString CompareBones(const Core::TArray<Asset::FMeshImportBone>& Old, const Core::TArray<Asset::FMeshImportBone>& New) {
            if (Old.size() != New.size()) {
                return "bone count " + std::to_string(Old.size()) + " vs " + std::to_string(New.size());
            }

            for (Index_t Index{}; Index < Old.size(); ++Index) {
                if (Old[Index].GetName() != New[Index].GetName() || Old[Index].GetParentIndex() != New[Index].GetParentIndex()) {
                    return "bone " + std::to_string(Index) + " '" + Old[Index].GetName() + "' vs '" + New[Index].GetName() + "'";
                }
            }

            return {};
        }

        bool ImportFile(const std::filesystem::path& Source, bool Mesh, Asset::FMeshImportResult& Result, Core::FString& Error) {
            Asset::FAssetImportOption Option{};
            Option.mImportMesh = Mesh;
            Option.mImportSkeleton = Mesh;
            Option.mImportMaterials = false;
            Option.mImportTextures = false;
            Option.mImportAnimations = true;

            auto Importer{Asset::IMeshImporter::CreateForSource(Source, Option)};

            return Importer->Import(Result, Error);
        }

        /** @brief 임포트된 애니메이션 중 클립 이름에 맞는 것을 고릅니다. 하나뿐이면 그것을 씁니다. */
        const Asset::FMeshImportAnimation* PickAnimation(const Asset::FMeshImportResult& Imported, const Core::FString& Clip, Core::FString& Names) {
            const auto& Animations{Imported.GetAnimations()};
            const Asset::FMeshImportAnimation* Found{};
            Uint32 Matches{};

            for (const Asset::FMeshImportAnimation& Animation : Animations) {
                Names += (Names.empty() ? "" : ", ") + Animation.GetName();

                if (Lower(Animation.GetName()).find(Lower(Clip)) != Core::FString::npos) {
                    Found = &Animation;
                    ++Matches;
                }
            }

            if (Matches == 1) {
                return Found;
            }

            return Animations.size() == 1 && Matches == 0 ? &Animations.front() : nullptr;
        }

        std::filesystem::path ClipSource(const std::filesystem::path& Root, const FRecipe& Recipe, const Engine::FBatClipSource& Clip) {
            if (Clip.mName == "Idle" || Clip.mName == "Walk") {
                return Recipe.mMeshFbx;
            }

            // 애니메이션 에셋 이름은 "AdultFemale_Anim_Run_Anim"처럼 제각각이라, "_Anim_" 앞의 체형 이름만 쓰고 FBX 이름을 새로 만듭니다.
            const Core::FString Stem{StemOf(Clip.mAnimationPath)};
            const auto Split{Stem.find("_Anim_")};
            const Core::FString Prefix{Split == Core::FString::npos ? Recipe.mBody : Stem.substr(0, Split)};

            return Root / "Animations" / Core::FilePath::FromUtf8(Prefix + "_Anim_" + Clip.mName + ".fbx");
        }

    }

    bool ReimportHumanity(Asset::FAssetManager& Assets, const std::filesystem::path& SourceRoot, bool Apply, const std::function<void(const Core::FString&)>& Log) {
        const auto Say{[&](const Core::FString& Line) {
            Log("humanity: " + Line);
        }};

        bool Blocked{};
        const auto Block{[&](const Core::FString& Line) {
            Say("BLOCKED " + Line);
            Blocked = true;
        }};

        // 1. 레시피 목록은 BAT 폴더의 .bat.json에서 읽습니다.
        Core::TArray<FRecipe> Recipes{};
        std::error_code Code{};

        for (const auto& Entry : std::filesystem::directory_iterator(Assets.GetContentRoot() / "Characters" / "BAT", Code)) {
            const Core::FString Name{Core::FilePath::ToUtf8(Entry.path().filename())};

            if (Name.size() <= 9 || Name.substr(Name.size() - 9) != ".bat.json") {
                continue;
            }

            FRecipe Recipe{};
            Recipe.mTexturePath = "Characters/BAT/" + Name.substr(0, Name.size() - 9) + ".masset";
            Core::FString Error{};

            if (!Engine::FCrowdAnimationBaker::Load(Assets, Core::FilePath::FromUtf8(Recipe.mTexturePath), Recipe.mRequest, Recipe.mLoaded, Error)) {
                Block("cannot read recipe " + Name + ": " + Error);

                continue;
            }

            Recipe.mBody = BodyOf(StemOf(Recipe.mRequest.mMeshPath));
            Recipe.mMeshFbx = SourceRoot / Core::FilePath::FromUtf8(StemOf(Recipe.mRequest.mMeshPath) + ".fbx");
            Recipes.push_back(std::move(Recipe));
        }

        if (Recipes.empty()) {
            Block("no BAT recipes found under Characters/BAT");

            return false;
        }

        // 2. 레시피마다 메시 FBX의 새 스켈레톤을 읽습니다.
        std::map<Core::FString, FRecipe*> ByBody{};

        for (FRecipe& Recipe : Recipes) {
            Core::FString Error{};

            if (!ImportFile(Recipe.mMeshFbx, true, Recipe.mImported, Error)) {
                Block("cannot import " + Core::FilePath::ToUtf8(Recipe.mMeshFbx) + ": " + Error);

                continue;
            }

            ByBody[Recipe.mBody] = &Recipe;

            Asset::USkeleton* Old{Assets.LoadSkeleton(Core::FilePath::FromUtf8(Recipe.mRequest.mSkeletonPath), Error)};

            Say("[" + Recipe.mBody + "] skeleton " + Recipe.mRequest.mSkeletonPath + ": " + std::to_string(Old != nullptr ? Old->GetBones().size() : 0) + " -> " + std::to_string(Recipe.mImported.GetBones().size()) + " bones");

            if (Old == nullptr) {
                Block("cannot load skeleton " + Recipe.mRequest.mSkeletonPath + ": " + Error);
            }
        }

        // 3. 모든 클립의 새 애니메이션이 새 스켈레톤의 본에 얼마나 맞는지 봅니다.
        for (FRecipe& Recipe : Recipes) {
            std::set<Core::FString> Bones{};

            for (const auto& Bone : Recipe.mImported.GetBones()) {
                Bones.insert(Bone.GetName());
            }

            for (const Engine::FBatClipSource& Clip : Recipe.mRequest.mClips) {
                const auto Source{ClipSource(SourceRoot, Recipe, Clip)};
                Asset::FMeshImportResult Imported{};
                Core::FString Error{};

                if (!ImportFile(Source, false, Imported, Error)) {
                    Block("[" + Recipe.mBody + "] " + Clip.mName + ": cannot import " + Core::FilePath::ToUtf8(Source) + ": " + Error);

                    continue;
                }

                Core::FString Names{};
                const Asset::FMeshImportAnimation* Animation{PickAnimation(Imported, Clip.mName, Names)};

                if (Animation == nullptr) {
                    Block("[" + Recipe.mBody + "] " + Clip.mName + ": no unique animation in " + Core::FilePath::ToUtf8(Source.filename()) + " (stacks: " + Names + ")");

                    continue;
                }

                const auto& Tracks{Animation->GetDataModel().GetBoneAnimationTracks()};
                Uint32 Matched{};

                for (const auto& Track : Tracks) {
                    Matched += Bones.contains(Track.mName) ? 1u : 0u;
                }

                Say("[" + Recipe.mBody + "] " + Clip.mName + " <- " + Core::FilePath::ToUtf8(Source.filename()) + " '" + Animation->GetName() + "' tracks " + std::to_string(Matched) + "/" + std::to_string(Tracks.size()) + " matched, bones " + std::to_string(Bones.size()) + ", frames " + std::to_string(Animation->GetDataModel().GetNumberOfFrames()) + " -> " + Clip.mAnimationPath);

                if (Matched == 0 || Matched < Bones.size() / 2) {
                    Block("[" + Recipe.mBody + "] " + Clip.mName + ": too few tracks match the new skeleton");
                }
            }
        }

        // 4. 14개 메시(군중 10 + VIP 4): 체형 스켈레톤과 본이 같은지, 크기가 크게 달라지지 않았는지 봅니다.
        struct FMeshJob {
            std::filesystem::path mSource{};
            Core::FString mContentPath{};
            Core::FString mSkeletonPath{};
        };

        Core::TArray<FMeshJob> Meshes{};

        for (const auto& Entry : std::filesystem::directory_iterator(SourceRoot, Code)) {
            const Core::FString Stem{Core::FilePath::ToUtf8(Entry.path().stem())};

            if (Lower(Core::FilePath::ToUtf8(Entry.path().extension())) != ".fbx" || BodyOf(Stem).empty()) {
                continue;
            }

            const auto Body{ByBody.find(BodyOf(Stem))};

            if (Body == ByBody.end()) {
                Block(Stem + ": no BAT recipe for body '" + BodyOf(Stem) + "'");

                continue;
            }

            Asset::FMeshImportResult Imported{};
            Core::FString Error{};

            if (!ImportFile(Entry.path(), true, Imported, Error)) {
                Block(Stem + ": cannot import: " + Error);

                continue;
            }

            const Core::FString Mismatch{CompareBones(Body->second->mImported.GetBones(), Imported.GetBones())};

            if (!Mismatch.empty()) {
                Block(Stem + ": skeleton differs from [" + Body->first + "] (" + Mismatch + ")");
            }

            const Core::FString ContentPath{"Characters/" + Stem + "/" + Stem + ".masset"};
            Asset::USkeletalMesh* Old{Assets.LoadSkeletalMesh(Core::FilePath::FromUtf8(ContentPath), Error)};

            if (Old == nullptr) {
                Block(Stem + ": existing mesh " + ContentPath + " not found: " + Error);

                continue;
            }

            if (Imported.GetMeshes().size() == 1) {
                // 임포트 결과의 경계 상자는 아직 계산되지 않아 있으므로(메시 에셋이 되어야 계산됨) 정점에서 직접 높이를 구합니다.
                const FBox Previous{Old->GetBounds()};
                const float OldHeight{Previous.mMaximum.z - Previous.mMinimum.z};
                float Lowest{};
                float Highest{};
                bool First{true};

                for (const FVector& Position : Imported.GetMeshes().front().GetMeshData().GetPositions()) {
                    Lowest = First ? Position.z : std::min(Lowest, Position.z);
                    Highest = First ? Position.z : std::max(Highest, Position.z);
                    First = false;
                }

                const float NewHeight{Highest - Lowest};

                Say(Stem + ": height " + std::to_string(OldHeight) + " -> " + std::to_string(NewHeight) + ", bones ok=" + (Mismatch.empty() ? "yes" : "NO"));

                if (OldHeight > 0.0f && std::abs(NewHeight / OldHeight - 1.0f) > 0.1f) {
                    Block(Stem + ": height changed by more than 10% (import options/axis differ from the first import?)");
                }
            } else {
                Block(Stem + ": produced " + std::to_string(Imported.GetMeshes().size()) + " meshes");
            }

            Meshes.push_back({Entry.path(), ContentPath, Body->second->mRequest.mSkeletonPath});
        }

        Say(Core::FString{"check done: "} + (Blocked ? "BLOCKED, nothing will be written" : "all checks passed") + ", " + std::to_string(Recipes.size()) + " recipes, " + std::to_string(Meshes.size()) + " meshes");

        if (!Apply || Blocked) {
            return !Blocked;
        }

        // 5. 쓰기. 스켈레톤 → 메시 → 애니메이션 → BAT 순서입니다. 하나라도 실패하면 거기서 멈춥니다(git으로 되돌릴 수 있게 먼저 커밋해 두세요).
        Asset::FAssetImportOption MeshOption{};

        for (FRecipe& Recipe : Recipes) {
            Core::FString Error{};
            Asset::USkeleton* Skeleton{Assets.LoadSkeleton(Core::FilePath::FromUtf8(Recipe.mRequest.mSkeletonPath), Error)};

            if (Skeleton == nullptr || !Skeleton->SetBones(Recipe.mImported.GetBones()) || !Assets.SaveSkeleton(Core::FilePath::FromUtf8(Recipe.mRequest.mSkeletonPath), *Skeleton, Error)) {
                Say("FAILED skeleton " + Recipe.mRequest.mSkeletonPath + ": " + Error);

                return false;
            }

            Say("skeleton written: " + Recipe.mRequest.mSkeletonPath);
        }

        for (const FMeshJob& Job : Meshes) {
            Core::FString Error{};

            if (!Assets.ReImportSkeletalMesh(Job.mSource, Core::FilePath::FromUtf8(Job.mContentPath), MeshOption, Error, Core::FilePath::FromUtf8(Job.mSkeletonPath))) {
                Say("FAILED mesh " + Job.mContentPath + ": " + Error);

                return false;
            }

            Say("mesh written: " + Job.mContentPath);
        }

        for (FRecipe& Recipe : Recipes) {
            for (const Engine::FBatClipSource& Clip : Recipe.mRequest.mClips) {
                const auto Source{ClipSource(SourceRoot, Recipe, Clip)};
                Asset::FMeshImportResult Imported{};
                Core::FString Error{};
                Core::FString Names{};

                if (!ImportFile(Source, false, Imported, Error)) {
                    Say("FAILED animation import " + Core::FilePath::ToUtf8(Source) + ": " + Error);

                    return false;
                }

                const Asset::FMeshImportAnimation* Animation{PickAnimation(Imported, Clip.mName, Names)};
                Asset::UAnimSequence* Sequence{Assets.LoadAnimSequence(Core::FilePath::FromUtf8(Clip.mAnimationPath), Error)};

                if (Animation == nullptr || Sequence == nullptr || !Sequence->SetDataModel(Animation->GetDataModel(), Error) || !Assets.SaveAnimSequence(Core::FilePath::FromUtf8(Clip.mAnimationPath), *Sequence, Error)) {
                    Say("FAILED animation " + Clip.mAnimationPath + ": " + Error);

                    return false;
                }

                Say("animation written: " + Clip.mAnimationPath);
            }
        }

        // 6. 새 스켈레톤·애니메이션·메시로 BAT를 다시 굽습니다.
        for (FRecipe& Recipe : Recipes) {
            Engine::FBatBakeResult Result{};
            Core::FString Error{};

            if (!Engine::FCrowdAnimationBaker::Bake(Assets, Recipe.mRequest, Result, Error) || !Engine::FCrowdAnimationBaker::Save(Assets, Core::FilePath::FromUtf8(Recipe.mTexturePath), Recipe.mRequest, Result, Error)) {
                Say("FAILED bake " + Recipe.mTexturePath + ": " + Error);

                return false;
            }

            Say("baked " + Recipe.mTexturePath + " " + std::to_string(Result.mWidth) + "x" + std::to_string(Result.mHeight) + " | " + Result.mReport.mLog);
        }

        Say("done. Restart the editor (or PIE and the BAT window) so GPU caches reload.");

        return true;
    }

}
