/**
 * @file FBatBakeWidget.cpp
 * @brief 스켈레톤의 클립 목록을 BAT(본 행렬 텍스처)로 굽고 저장하는 패널 위젯입니다.
 * @ingroup Editor
 */

#include "Editor/Widget/FBatBakeWidget.h"
#include "Asset/FAssetFile.h"
#include "Asset/FAssetManager.h"
#include "Core/FilePath.h"
#include "Editor/FAssetThumbnailCache.h"
#include "Editor/FEditorAssetCatalog.h"
#include "Editor/FEditorContext.h"
#include "Engine/FProject.h"
#include "FBatPreviewContent.h"
#include "Core/Literals/UnitLiterals.h"
#include "Viewer/FAssetViewer.h"
#include "Viewer/FFlyCameraController.h"

#include <imgui.h>

#include <cfloat>
#include <cstdint>

#include <algorithm>
#include <cstring>
#include <set>
#include <string>

namespace Editor {

    /** @brief 이 파일에서만 쓰는 값입니다. */
    namespace {

        /**
         * @brief 캐릭터 폴더 자동 채우기가 찾는 클립입니다. 이름은 군중 렌더러가 클립을 찾는 키와 같아야 합니다.
         */
        struct FStandardClip {
            const char* mName;
            bool mLooping;
        };

        constexpr FStandardClip StandardClips[]{
            {"Idle", true},
            {"Walk", true},
            {"Run", true},
            {"Jump_Start", false},
            {"Jump_Loop", true},
            {"Jump_End", false},
            {"Fall", true},
        };

        constexpr const char* SkeletonSuffix{"_Skeleton"};

        /**
         * @brief 경로의 파일 이름(확장자 없음)을 돌려줍니다.
         */
        Core::FString StemOf(const Core::FString& Path) {
            return Path.empty() ? Core::FString{} : Core::FilePath::ToUtf8(Core::FilePath::FromUtf8(Path).stem());
        }

        /**
         * @brief 경로의 부모 폴더 경로(슬래시 구분)를 돌려줍니다.
         */
        Core::FString ParentOf(const Core::FString& Path) {
            return Core::FilePath::ToGenericUtf8(Core::FilePath::FromUtf8(Path).parent_path());
        }

        /**
         * @brief 입력 칸에 문자열을 복사합니다.
         */
        void CopyToBuffer(Core::TStaticArray<char, 256>& Buffer, const Core::FString& Text) {
            const std::size_t Length{std::min(Text.size(), Buffer.size() - 1)};

            std::memcpy(Buffer.data(), Text.data(), Length);
            Buffer[Length] = '\0';
        }
    }

    FBatBakeWidget::FBatBakeWidget(Editor::FEditorContext* Context)
        : Editor::FEditorContextWidget{Context, "BatBake"} {
    }

    FBatBakeWidget::~FBatBakeWidget() = default;


    void FBatBakeWidget::SetAssetServices(Editor::FEditorAssetCatalog* AssetCatalog, Editor::FAssetThumbnailCache* Thumbnails) {
        mAssetCatalog = AssetCatalog;
        mThumbnails = Thumbnails;

        // 서비스를 끊을 때(편집기 종료)는 렌더러보다 먼저 뷰어와 렌더 타깃을 놓습니다.
        if (AssetCatalog == nullptr) {
            mPreview = nullptr;
            mViewer.reset();
            mPreviewMesh.clear();
            mPreviewBat.clear();
        }
    }

    void FBatBakeWidget::DrawContent(float DeltaTime) {
        Editor::FEditorContext* Context{GetEditorContext()};
        Asset::FAssetManager* Assets{Context != nullptr && Context->GetProject() != nullptr ? Context->GetProject()->GetAssets() : nullptr};

        if (Assets == nullptr || mAssetCatalog == nullptr || mThumbnails == nullptr) {
            ImGui::TextDisabled("No project is open.");

            return;
        }

        UpdatePreviewSource(*Assets);

        const float Height{std::max(ImGui::GetContentRegionAvail().y, 200.0f)};

        // 왼쪽은 미리보기, 오른쪽은 설정입니다. 가운데 줄을 끌어 폭을 조절합니다.
        constexpr float SplitterWidth{6.0f};
        constexpr float MinimumPane{220.0f};
        const float Total{std::max(ImGui::GetContentRegionAvail().x - SplitterWidth, MinimumPane * 2.0f)};
        const float LeftWidth{std::clamp(mSplit * Total, MinimumPane, Total - MinimumPane)};
        const ImGuiWindowFlags PaneFlags{ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse};

        if (ImGui::BeginChild("##BatPreviewPane", ImVec2{LeftWidth, Height}, ImGuiChildFlags_None, PaneFlags)) {
            DrawPreview(DeltaTime, Height);
        }

        ImGui::EndChild();
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::InvisibleButton("##BatSplitter", ImVec2{SplitterWidth, Height});

        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }

        if (ImGui::IsItemActive()) {
            mSplit = std::clamp((LeftWidth + ImGui::GetIO().MouseDelta.x) / Total, MinimumPane / Total, 1.0f - MinimumPane / Total);
        }

        ImGui::SameLine(0.0f, 0.0f);

        if (ImGui::BeginChild("##BatBakeSettings", ImVec2{0.0f, Height})) {
            DrawSettings(*Assets);
        }

        ImGui::EndChild();
    }

    void FBatBakeWidget::DrawSettings(Asset::FAssetManager& Assets) {
        DrawTarget(Assets);
        ImGui::Separator();
        DrawClips();
        ImGui::Separator();
        DrawActions(Assets);
    }

    void FBatBakeWidget::UpdatePreviewSource(Asset::FAssetManager& Assets) {
        // 미리보기는 저장된 BAT를 그립니다. 기존 BAT가 없으면(새 BAT를 굽기 전) 보여 줄 것이 없습니다.
        if (mExistingPath.empty() || mMeshPath.empty()) {
            if (mViewer != nullptr && mPreview != nullptr) {
                mViewer->Close(false);
            }

            mPreview = nullptr;
            mPreviewMesh.clear();
            mPreviewBat.clear();
            mPreviewError.clear();

            return;
        }

        if (mPreviewMesh == mMeshPath && mPreviewBat == mExistingPath && !mPreviewStale) {
            return;
        }

        // 실패해도 같은 입력으로는 다시 시도하지 않습니다.
        mPreviewMesh = mMeshPath;
        mPreviewBat = mExistingPath;
        mPreviewStale = false;
        mPreviewError.clear();

        Editor::FEditorContext* Context{GetEditorContext()};

        if (Context == nullptr || Context->GetRenderer() == nullptr) {
            mPreviewError = "No renderer is available for the preview.";

            return;
        }

        if (mViewer == nullptr) {
            mViewer = std::make_unique<Viewer::FAssetViewer>(Context->GetRenderer(), nullptr, true);
        }

        // 메시만 바꿀 때는 보던 클립과 재생 상태를 그대로 이어 갑니다.
        const bool HadPreview{mPreview != nullptr};
        std::string KeepClip;
        float KeepTime{};
        float KeepRate{1.0f};
        bool KeepPlaying{true};
        bool KeepBones{};

        if (HadPreview && mPreview->GetClip() >= 0 && static_cast<Index_t>(mPreview->GetClip()) < mPreview->GetClips().size()) {
            KeepClip = mPreview->GetClips()[mPreview->GetClip()].mName;
            KeepTime = mPreview->GetTime();
            KeepRate = mPreview->GetRate();
            KeepPlaying = mPreview->IsPlaying();
            KeepBones = mPreview->IsShowingBones();
        }

        auto Content{std::make_unique<FBatPreviewContent>(Context->GetRenderer(), &Assets)};

        if (!Content->Open(mMeshPath, mExistingPath, mPreviewError)) {
            mViewer->Close(false);
            mPreview = nullptr;

            return;
        }

        if (!KeepClip.empty()) {
            const auto& Clips{Content->GetClips()};

            for (Index_t Index{0}; Index < Clips.size(); ++Index) {
                if (Clips[Index].mName == KeepClip) {
                    Content->SetClip(static_cast<Int32>(Index));
                    Content->Seek(KeepTime);
                    break;
                }
            }

            Content->SetRate(KeepRate);
            Content->SetShowBones(KeepBones);

            if (!KeepPlaying) {
                Content->Pause();
            }
        }

        mPreview = Content.get();
        mViewer->SetContent(std::move(Content));

        if (!HadPreview) {
            using namespace Core::Literals;
            mViewer->GetCamera().SetRotation({-15_deg, 35_deg, 0_deg});
        }

        mPreviewNeedsFit = true;
    }

    void FBatBakeWidget::DrawPreview(float DeltaTime, float Height) {
        if (mPreview == nullptr || mViewer == nullptr) {
            ImGui::TextWrapped("%s", mPreviewError.empty() ? "Pick an existing BAT (or bake a new one) to preview it here." : mPreviewError.c_str());

            return;
        }

        constexpr float TransportHeight{132.0f};
        const ImVec2 Available{ImGui::GetContentRegionAvail()};
        const float Width{std::max(Available.x, 64.0f)};
        const float ViewHeight{std::max(Height - TransportHeight, 96.0f)};

        mViewer->Tick(DeltaTime);

        if (!mViewer->Resize(static_cast<Uint32>(Width), static_cast<Uint32>(ViewHeight))) {
            return;
        }

        if (mPreviewNeedsFit) {
            mPreviewNeedsFit = !mViewer->Fit();
        }

        ImGui::InvisibleButton("##BatPreview", ImVec2{Width, ViewHeight}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);

        const ImGuiIO& Input{ImGui::GetIO()};
        const bool Hovered{ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)};
        const bool AnyButtonDown{ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle)};

        // 뷰포트 위에서 버튼을 누르면 뗄 때까지 카메라 입력을 이어서 받습니다(커서가 밖으로 나가도 끊기지 않음).
        if (Hovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle))) {
            mPreviewCaptured = true;
        }

        if (!AnyButtonDown) {
            mPreviewCaptured = false;
        }

        // 오른쪽 버튼을 누른 동안은 비행(시선 회전 + WASD/QE 이동, 휠은 속도), 왼쪽은 궤도 회전, 가운데는 이동입니다.
        const bool Flying{mPreviewCaptured && ImGui::IsMouseDown(ImGuiMouseButton_Right) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)};

        if (Flying) {
            Viewer::FFlyInput Fly{};

            Fly.mMouseDelta = {Input.MouseDelta.x, Input.MouseDelta.y};
            Fly.mWheel = Input.MouseWheel;
            Fly.mDeltaTime = Input.DeltaTime;
            Fly.mFast = Input.KeyShift;

            if (!Input.WantTextInput) {
                Fly.mForward = ImGui::IsKeyDown(ImGuiKey_W);
                Fly.mBackward = ImGui::IsKeyDown(ImGuiKey_S);
                Fly.mRight = ImGui::IsKeyDown(ImGuiKey_D);
                Fly.mLeft = ImGui::IsKeyDown(ImGuiKey_A);
                Fly.mUp = ImGui::IsKeyDown(ImGuiKey_E);
                Fly.mDown = ImGui::IsKeyDown(ImGuiKey_Q);
            }

            mFlyCamera.Update(mViewer->GetCamera(), Fly);
        } else if (mPreviewCaptured && ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            mViewer->GetCamera().Pan({Input.MouseDelta.x, Input.MouseDelta.y}, ViewHeight);
        } else if (mPreviewCaptured && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            mViewer->GetCamera().Orbit({Input.MouseDelta.x, Input.MouseDelta.y});
        }

        if (Hovered) {
            if (!Flying) {
                mViewer->GetCamera().Zoom(Input.MouseWheel);
            }

            if (!Input.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F)) {
                mPreviewNeedsFit = true;
            }
        }

        mViewer->Render(nullptr, nullptr);

        const ImVec2 Origin{ImGui::GetItemRectMin()};
        const ImVec2 End{ImGui::GetItemRectMax()};

        ImGui::GetWindowDrawList()->AddImage(ImTextureRef{static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(mViewer->GetNativeTexture()))}, Origin, End);
        ImGui::GetWindowDrawList()->AddText({Origin.x + 8.0f, End.y - ImGui::GetTextLineHeight() - 6.0f}, IM_COL32(220, 225, 235, 255), "LMB: orbit | MMB: pan | Wheel: zoom | RMB + WASD/QE: fly | Shift: fast | F: frame");

        DrawTransport();
    }

    void FBatBakeWidget::DrawTransport() {
        FBatPreviewContent& Preview{*mPreview};
        const auto& Clips{Preview.GetClips()};
        const Int32 ClipIndex{Preview.GetClip()};

        // 클립 선택
        ImGui::SetNextItemWidth(160.0f);

        if (ImGui::BeginCombo("##PreviewClip", Clips[ClipIndex].mName.c_str())) {
            for (Int32 Index{}; Index < static_cast<Int32>(Clips.size()); ++Index) {
                if (ImGui::Selectable(Clips[Index].mName.c_str(), Index == ClipIndex)) {
                    Preview.SetClip(Index);
                }
            }

            ImGui::EndCombo();
        }

        ImGui::SameLine();

        if (ImGui::Button("|<")) {
            Preview.StepFrame(-1);
        }

        ImGui::SetItemTooltip("Previous frame");
        ImGui::SameLine();

        if (ImGui::Button(Preview.IsPlaying() ? "Pause" : "Play")) {
            if (Preview.IsPlaying()) {
                Preview.Pause();
            } else {
                Preview.Play();
            }
        }

        ImGui::SameLine();

        if (ImGui::Button(">|")) {
            Preview.StepFrame(1);
        }

        ImGui::SetItemTooltip("Next frame");
        ImGui::SameLine();

        bool Looping{Preview.IsLooping()};

        if (ImGui::Checkbox("Loop", &Looping)) {
            Preview.SetLooping(Looping);
        }

        ImGui::SameLine();

        bool Bones{Preview.IsShowingBones()};

        if (ImGui::Checkbox("Bones", &Bones)) {
            Preview.SetShowBones(Bones);
        }

        // 시간 슬라이더와 속도
        float Time{Preview.GetTime()};
        const float Duration{Preview.GetDuration()};
        ImGui::SetNextItemWidth(-130.0f);

        if (ImGui::SliderFloat("##PreviewTime", &Time, 0.0f, std::max(Duration, 0.001f), "%.3f s")) {
            Preview.Seek(Time);
        }

        ImGui::SameLine();
        float Rate{Preview.GetRate()};
        ImGui::SetNextItemWidth(110.0f);

        if (ImGui::SliderFloat("##PreviewRate", &Rate, 0.1f, 2.0f, "x%.2f")) {
            Preview.SetRate(Rate);
        }

        const Engine::FBatClip& Clip{Clips[ClipIndex]};

        ImGui::TextDisabled("%s  frame %u / %u  rows %u..%u  %.1f fps  %s", Clip.mName.c_str(), Preview.GetFrameIndex(), Clip.mFrameCount - 1, Clip.mStartRow, Clip.mStartRow + Clip.mFrameCount - 1, Clip.mFrameRate, Clip.mLooping ? "looping clip" : "one-shot clip");
    }

    void FBatBakeWidget::DrawTarget(Asset::FAssetManager& Assets) {
        // 기존 BAT를 고르면 그 레시피를 바로 불러오고, 고르지 않으면 새 BAT입니다.
        ImGui::TextUnformatted("Existing BAT (pick one to update it, leave empty for a new BAT)");
        ImGui::PushID("Existing");
        const Core::FString PreviousExisting{mExistingPath};

        if (mPicker.Draw(*mAssetCatalog, *mThumbnails, "##Existing", mExistingPath, Asset::EAssetType::Texture, {}, "New BAT (none selected)", "", false)) {
            if (mExistingPath.empty()) {
                // 새 BAT로 돌아옵니다. 지금 표는 그대로 두고 출력 경로만 기본값으로 시작합니다.
                mOutputEdited = false;
                CopyToBuffer(mNewOutput, MakeDefaultOutput());
                mHasResult = false;
            } else if (!LoadExisting(Assets)) {
                mExistingPath = PreviousExisting;
            }
        }

        ImGui::PopID();
        ImGui::Separator();

        const Core::FString PreviousMesh{mMeshPath};
        ImGui::PushID("Mesh");
        ImGui::TextUnformatted("Skeletal Mesh (bone count is checked against the skeleton)");
        mPicker.Draw(*mAssetCatalog, *mThumbnails, "##Mesh", mMeshPath, Asset::EAssetType::SkeletalMesh, {}, "None", "", false);
        ImGui::PopID();

        ImGui::PushID("Skeleton");
        ImGui::TextUnformatted("Skeleton (inverse bind poses and bone order)");
        const bool SkeletonChanged{mPicker.Draw(*mAssetCatalog, *mThumbnails, "##Skeleton", mSkeletonPath, Asset::EAssetType::Skeleton, {}, "None", "", false)};
        ImGui::PopID();

        // 새 BAT이고 출력 경로를 직접 고치지 않았으면 메시 이름을 따라갑니다.
        if (mMeshPath != PreviousMesh && !mOutputEdited && mExistingPath.empty()) {
            CopyToBuffer(mNewOutput, MakeDefaultOutput());
        }

        if (SkeletonChanged && mClips.empty() && !mSkeletonPath.empty() && mExistingPath.empty()) {
            FillFromCharacterFolder();
        }

        ImGui::Separator();

        // 출력 경로는 한 곳에만 있습니다. 기존 BAT면 그 경로로 고정(회색), 새 BAT면 직접 입력합니다.
        if (!mExistingPath.empty()) {
            ImGui::TextUnformatted("Output (the existing BAT is overwritten)");
            Core::TStaticArray<char, 256> Fixed{};
            CopyToBuffer(Fixed, mExistingPath);
            ImGui::BeginDisabled();
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputText("##OutputFixed", Fixed.data(), Fixed.size(), ImGuiInputTextFlags_ReadOnly);
            ImGui::EndDisabled();
        } else {
            ImGui::TextUnformatted("New BAT output (content path)");
            ImGui::SetNextItemWidth(-FLT_MIN);

            if (ImGui::InputText("##OutputNew", mNewOutput.data(), mNewOutput.size())) {
                mOutputEdited = true;
            }
        }

        ImGui::TextDisabled("Sidecar: %s", Engine::FCrowdAnimationBaker::GetSidecarPath(Core::FilePath::FromUtf8(GetOutputPath())).generic_string().c_str());
    }

    void FBatBakeWidget::DrawClips() {
        ImGui::TextUnformatted("Clips (the name is the key the crowd renderer looks up)");

        ImGui::BeginDisabled(!mExistingPath.empty());

        if (ImGui::Button("Fill from character folder")) {
            FillFromCharacterFolder();
        }

        ImGui::EndDisabled();

        ImGui::SameLine();

        if (ImGui::Button("Add clip")) {
            mClips.push_back({});
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(mClips.empty());

        if (ImGui::Button("Clear clips")) {
            mClips.clear();
        }

        ImGui::EndDisabled();

        int Remove{-1};
        int MoveUp{-1};
        int MoveDown{-1};

        for (int Index{}; Index < static_cast<int>(mClips.size()); ++Index) {
            FClipRow& Row{mClips[Index]};

            ImGui::PushID(Index);

            Core::TStaticArray<char, 64> Name{};
            std::memcpy(Name.data(), Row.mName.data(), std::min(Row.mName.size(), Name.size() - 1));
            ImGui::SetNextItemWidth(130.0f);

            if (ImGui::InputText("##Name", Name.data(), Name.size())) {
                Row.mName = Name.data();
            }

            ImGui::SameLine();
            ImGui::Checkbox("Loop", &Row.mLooping);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70.0f);
            ImGui::DragFloat("m/s", &Row.mNativeSpeed, 0.05f, 0.0f, 20.0f, "%.2f");
            ImGui::SetItemTooltip("Travel speed at which this clip's feet do not slide. 0 = not used.");

            ImGui::SameLine();

            if (ImGui::SmallButton("Up")) {
                MoveUp = Index;
            }

            ImGui::SameLine();

            if (ImGui::SmallButton("Down")) {
                MoveDown = Index;
            }

            ImGui::SameLine();

            if (ImGui::SmallButton("X")) {
                Remove = Index;
            }

            const Core::FString Display{Row.mAnimation.empty() ? Core::FString{"None"} : StemOf(Row.mAnimation)};
            mPicker.DrawCompact(*mAssetCatalog, *mThumbnails, "##Animation", Display.c_str(), Row.mAnimation, Asset::EAssetType::AnimSequence);

            ImGui::PopID();
        }

        if (Remove >= 0) {
            mClips.erase(mClips.begin() + Remove);
        } else if (MoveUp > 0) {
            std::swap(mClips[MoveUp], mClips[MoveUp - 1]);
        } else if (MoveDown >= 0 && MoveDown + 1 < static_cast<int>(mClips.size())) {
            std::swap(mClips[MoveDown], mClips[MoveDown + 1]);
        }
    }

    void FBatBakeWidget::DrawActions(Asset::FAssetManager& Assets) {
        const Core::FString Problem{FindNameProblem()};
        const bool IsExisting{!mExistingPath.empty()};
        const Core::FString Output{GetOutputPath()};

        // 새 BAT인데 이미 있는 경로를 적으면 실수로 덮어쓰기 쉽습니다. 기존 BAT로 고르게 안내하고 막습니다.
        const bool NewCollides{!IsExisting && !Output.empty() && mAssetCatalog->Find(Core::FilePath::FromUtf8(Output)) != nullptr};
        const bool CanBake{!mMeshPath.empty() && !mSkeletonPath.empty() && !mClips.empty() && Problem.empty() && !Output.empty() && !NewCollides};

        if (!Problem.empty()) {
            ImGui::TextColored(ImVec4{0.95f, 0.45f, 0.35f, 1.0f}, "%s", Problem.c_str());
        }

        if (NewCollides) {
            ImGui::TextColored(ImVec4{0.95f, 0.45f, 0.35f, 1.0f}, "A file already exists at this path. Pick it as the existing BAT above to update it, or use another name.");
        }

        ImGui::BeginDisabled(!CanBake);

        if (ImGui::Button(IsExisting ? "Bake and overwrite" : "Bake and save")) {
            BakeAndSave(Assets);
        }

        ImGui::EndDisabled();

        if (!mStatus.empty()) {
            ImGui::TextColored(mStatusIsError ? ImVec4{0.95f, 0.45f, 0.35f, 1.0f} : ImVec4{0.55f, 0.85f, 0.55f, 1.0f}, "%s", mStatus.c_str());
        }

        if (!mHasResult) {
            return;
        }

        const Engine::FBatBakeReport& Report{mResult.mReport};

        ImGui::Separator();
        ImGui::Text("Texture %ux%u (%u bones x 3 columns, %u rows)", mResult.mWidth, mResult.mHeight, mResult.mBoneCount, mResult.mHeight);

        if (ImGui::BeginTable("Clips", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("Name");
            ImGui::TableSetupColumn("Rows");
            ImGui::TableSetupColumn("fps");
            ImGui::TableSetupColumn("Loop");
            ImGui::TableSetupColumn("m/s");
            ImGui::TableHeadersRow();

            for (const Engine::FBatClip& Clip : mResult.mClips) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(Clip.mName.c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%u..%u (%u)", Clip.mStartRow, Clip.mStartRow + Clip.mFrameCount - 1, Clip.mFrameCount);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", Clip.mFrameRate);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(Clip.mLooping ? "yes" : "no");
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", Clip.mNativeSpeed);
            }

            ImGui::EndTable();
        }

        ImGui::Text("orthogonality %.6f  maxFrameStep %.6f  loopSeam %.6f  halfFrame %.6f", Report.mMaxOrthogonalityError, Report.mMaxFrameStep, Report.mMaxLoopSeamError, Report.mMaxHalfFrameError);

        if (Report.mUnmatchedTracks != 0 || Report.mBonesWithoutTrack != 0) {
            ImGui::TextColored(ImVec4{0.95f, 0.45f, 0.35f, 1.0f}, "Track mismatch: %u tracks without a bone, %u bones without a track (see the log below)", Report.mUnmatchedTracks, Report.mBonesWithoutTrack);
        }

        if (!Report.mLog.empty()) {
            ImGui::BeginChild("BakeLog", ImVec2{0.0f, 140.0f}, ImGuiChildFlags_Borders);
            ImGui::TextUnformatted(Report.mLog.c_str());
            ImGui::EndChild();
        }
    }

    Engine::FBatBakeRequest FBatBakeWidget::MakeRequest() const {
        Engine::FBatBakeRequest Request{};

        Request.mMeshPath = mMeshPath;
        Request.mSkeletonPath = mSkeletonPath;

        for (const FClipRow& Row : mClips) {
            Request.mClips.push_back({Row.mName, Row.mAnimation, Row.mLooping, Row.mNativeSpeed});
        }

        return Request;
    }

    Core::FString FBatBakeWidget::FindNameProblem() const {
        std::set<Core::FString> Names{};

        for (const FClipRow& Row : mClips) {
            if (Row.mName.empty()) {
                return "A clip has no name.";
            }

            if (!Names.insert(Row.mName).second) {
                return "Clip name '" + Row.mName + "' is used twice.";
            }

            if (Row.mAnimation.empty()) {
                return "Clip '" + Row.mName + "' has no animation.";
            }
        }

        return {};
    }

    Core::FString FBatBakeWidget::MakeDefaultOutput() const {
        return mMeshPath.empty() ? Core::FString{} : "Characters/BAT/BAT_" + StemOf(mMeshPath) + ".masset";
    }

    Core::FString FBatBakeWidget::GetOutputPath() const {
        return mExistingPath.empty() ? Core::FString{mNewOutput.data()} : mExistingPath;
    }

    void FBatBakeWidget::FillFromCharacterFolder() {
        if (mSkeletonPath.empty()) {
            SetStatus("Pick a skeleton first. The folder is taken from its path.", true);

            return;
        }

        // 폴더 규칙: <폴더>/<이름>_Skeleton.masset, <폴더>/Animations/<이름>_Anim_<클립>.masset
        Core::FString Name{StemOf(mSkeletonPath)};
        const Core::FString Suffix{SkeletonSuffix};

        if (Name.size() > Suffix.size() && Name.compare(Name.size() - Suffix.size(), Suffix.size(), Suffix) == 0) {
            Name.resize(Name.size() - Suffix.size());
        }

        const Core::FString Folder{ParentOf(mSkeletonPath)};
        Core::TArray<FClipRow> Found{};

        for (const FStandardClip& Standard : StandardClips) {
            const Core::FString Path{Folder + "/Animations/" + Name + "_Anim_" + Standard.mName + ".masset"};

            // 아직 만들지 않은 클립은 건너뜁니다. 직접 추가할 수 있으니 알림은 띄우지 않습니다.
            if (mAssetCatalog->Find(Core::FilePath::FromUtf8(Path)) == nullptr) {
                continue;
            }

            Found.push_back({Standard.mName, Path, Standard.mLooping, 0.0f});
        }

        if (Found.empty()) {
            return;
        }

        mClips = std::move(Found);

        if (mMeshPath.empty()) {
            // 같은 폴더의 메시를 기본으로 제안합니다.
            const Core::FString MeshPath{Folder + "/" + Name + ".masset"};

            if (mAssetCatalog->Find(Core::FilePath::FromUtf8(MeshPath)) != nullptr) {
                mMeshPath = MeshPath;

                if (!mOutputEdited && mExistingPath.empty()) {
                    CopyToBuffer(mNewOutput, MakeDefaultOutput());
                }
            }
        }
    }

    bool FBatBakeWidget::LoadExisting(Asset::FAssetManager& Assets) {
        Engine::FBatBakeRequest Request{};
        Engine::FBatBakeResult Result{};
        Core::FString Error{};

        if (!Engine::FCrowdAnimationBaker::Load(Assets, Core::FilePath::FromUtf8(mExistingPath), Request, Result, Error)) {
            SetStatus("This texture is not a BAT or cannot be read: " + Error, true);

            return false;
        }

        mMeshPath = Request.mMeshPath;
        mSkeletonPath = Request.mSkeletonPath;
        mClips.clear();

        for (const Engine::FBatClipSource& Source : Request.mClips) {
            mClips.push_back({Source.mName, Source.mAnimationPath, Source.mLooping, Source.mNativeSpeed});
        }

        mResult = std::move(Result);
        mHasResult = true;
        SetStatus("Loaded '" + mExistingPath + "'.", false);

        return true;
    }

    void FBatBakeWidget::BakeAndSave(Asset::FAssetManager& Assets) {
        const Engine::FBatBakeRequest Request{MakeRequest()};
        Engine::FBatBakeResult Result{};
        Core::FString Error{};

        // 굽기에 실패하면 아무것도 쓰지 않아 기존 파일이 그대로 남습니다.
        if (!Engine::FCrowdAnimationBaker::Bake(Assets, Request, Result, Error)) {
            SetStatus("Bake failed (nothing was written): " + Error, true);

            return;
        }

        const Core::FString Output{GetOutputPath()};

        if (!Engine::FCrowdAnimationBaker::Save(Assets, Core::FilePath::FromUtf8(Output), Request, Result, Error)) {
            SetStatus("Save failed: " + Error, true);

            return;
        }

        mResult = std::move(Result);
        mHasResult = true;

        // 새 파일이 목록에 보이도록 다시 읽고, 이제부터는 이 파일이 기존 BAT입니다.
        Core::FString RefreshError{};
        mAssetCatalog->Refresh(RefreshError);
        mExistingPath = Output;
        mPreviewStale = true;

        const Engine::FBatBakeReport& Report{mResult.mReport};
        const bool Warn{Report.mUnmatchedTracks != 0 || Report.mBonesWithoutTrack != 0};

        SetStatus((Warn ? "Saved '" : "Baked and saved '") + Output + (Warn ? "' with track warnings. Check the log." : "'."), Warn);

        if (Editor::FEditorContext* Context{GetEditorContext()}) {
            Context->AddLog("BAT bake: " + Report.mLog);
        }
    }

    void FBatBakeWidget::SetStatus(const Core::FString& Message, bool IsError) {
        mStatus = Message;
        mStatusIsError = IsError;

        if (Editor::FEditorContext* Context{GetEditorContext()}) {
            Context->AddLog("BAT window: " + Message);
        }
    }

}
