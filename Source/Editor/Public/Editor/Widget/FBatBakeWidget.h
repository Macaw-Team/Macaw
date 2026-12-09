/**
 * @file FBatBakeWidget.h
 * @brief 스켈레톤의 클립 목록을 BAT(본 행렬 텍스처)로 굽고 저장하는 패널 위젯입니다.
 * @ingroup Editor
 */

#pragma once

#include "Core/Types.h"
#include "Editor/FAssetPicker.h"
#include "Editor/Widget/FEditorContextWidget.h"
#include "Engine/Crowd/FCrowdAnimationBaker.h"
#include "Viewer/FFlyCameraController.h"

#include <memory>

namespace Viewer {
    class FAssetViewer;
}

namespace Editor {

    class FAssetThumbnailCache;
    class FBatPreviewContent;
    class FEditorAssetCatalog;

    /**
     * @brief 메시, 스켈레톤, 클립 표를 입력받아 FCrowdAnimationBaker로 굽고 텍스처 에셋과 사이드카로 저장합니다.
     * @details 클립 이름이 군중 렌더러가 클립을 찾는 키입니다. 기존 BAT를 고르면 그 레시피를 바로 불러오고, 굽기는 그 파일을 덮어씁니다.
     *          기존 BAT를 고르지 않으면 새 BAT이며 출력 경로를 직접 정합니다. 굽기에 성공하면 곧바로 저장하고, 실패하면 아무것도 쓰지 않습니다.
     */
    class FBatBakeWidget final : public Editor::FEditorContextWidget {
    public:
        /**
         * @brief 위젯을 만듭니다.
         * @param[in] Context 편집 컨텍스트의 비소유 주소입니다.
         */
        explicit FBatBakeWidget(Editor::FEditorContext* Context);

        /** @brief 소멸합니다. */
        ~FBatBakeWidget() override;

    public:
        /**
         * @brief 에셋 선택기가 쓰는 목록과 썸네일 캐시를 연결합니다. 종료 전에 nullptr로 끊어야 합니다.
         * @param[in] AssetCatalog 에셋 목록의 비소유 주소입니다.
         * @param[in] Thumbnails 썸네일 캐시의 비소유 주소입니다.
         */
        void SetAssetServices(Editor::FEditorAssetCatalog* AssetCatalog, Editor::FAssetThumbnailCache* Thumbnails);

    private:
        /** @brief 화면에 보이는 클립 한 줄입니다. */
        struct FClipRow {
            Core::FString mName{};
            Core::FString mAnimation{};
            bool mLooping{true};
            float mNativeSpeed{};
        };

        /**
         * @brief 패널 내용을 그립니다. 왼쪽은 미리보기, 오른쪽은 설정입니다.
         * @param[in] DeltaTime 이전 프레임 이후 경과 시간입니다.
         */
        void DrawContent(float DeltaTime) override;

        /** @brief 설정 영역(대상, 클립 표, 굽기)을 그립니다. */
        void DrawSettings(Asset::FAssetManager& Assets);

        /**
         * @brief 고른 메시와 BAT가 바뀌었거나 다시 구웠으면 미리보기를 새로 엽니다. 기존 BAT가 없으면 닫습니다.
         */
        void UpdatePreviewSource(Asset::FAssetManager& Assets);

        /**
         * @brief 미리보기 뷰포트와 재생 조작을 그립니다.
         * @param[in] DeltaTime 이전 프레임 이후 경과 시간입니다.
         * @param[in] Height 사용할 높이입니다.
         */
        void DrawPreview(float DeltaTime, float Height);

        /** @brief 재생, 정지, 프레임 이동, 클립 선택 조작을 그립니다. */
        void DrawTransport();

        /** @brief 메시, 스켈레톤, 출력 경로, 기존 BAT 불러오기를 그립니다. */
        void DrawTarget(Asset::FAssetManager& Assets);

        /** @brief 클립 표를 그립니다. */
        void DrawClips();

        /** @brief 굽기 버튼과 결과 요약을 그립니다. */
        void DrawActions(Asset::FAssetManager& Assets);

        /** @brief 현재 입력으로 굽기 요청을 만듭니다. */
        Engine::FBatBakeRequest MakeRequest() const;

        /** @brief 스켈레톤이 든 캐릭터 폴더의 표준 이름 클립을 표에 채웁니다. */
        void FillFromCharacterFolder();

        /**
         * @brief 기존 BAT 에셋과 사이드카를 읽어 입력과 결과를 채웁니다.
         * @return 읽었으면 true입니다. 실패하면 입력을 바꾸지 않습니다.
         */
        bool LoadExisting(Asset::FAssetManager& Assets);

        /** @brief 현재 요청으로 구워 출력 경로에 바로 저장합니다. 기존 BAT를 골랐으면 그 파일을 덮어씁니다. */
        void BakeAndSave(Asset::FAssetManager& Assets);

        /** @brief 저장할 경로입니다. 기존 BAT를 골랐으면 그 경로, 아니면 새 경로 입력입니다. */
        Core::FString GetOutputPath() const;

        /** @brief 클립 이름이 비었거나 겹치는 줄이 있으면 사유를 돌려주고, 없으면 빈 문자열입니다. */
        Core::FString FindNameProblem() const;

        /** @brief 메시 경로에서 기본 출력 경로를 만듭니다. */
        Core::FString MakeDefaultOutput() const;

        /** @brief 상태 줄을 바꾸고 출력 로그에도 남깁니다. */
        void SetStatus(const Core::FString& Message, bool IsError);

    private:
        Editor::FEditorAssetCatalog* mAssetCatalog{};
        Editor::FAssetThumbnailCache* mThumbnails{};
        Editor::FAssetPicker mPicker{};
        Core::FString mMeshPath{};
        Core::FString mSkeletonPath{};
        Core::FString mExistingPath{};
        Core::TStaticArray<char, 256> mNewOutput{};
        Core::TArray<FClipRow> mClips{};
        Engine::FBatBakeResult mResult{};
        Core::FString mStatus{};
        bool mHasResult{};
        bool mStatusIsError{};
        bool mOutputEdited{};

        /** @brief 카메라, 렌더 타깃을 가진 공통 뷰어입니다. 렌더러가 준비된 뒤 처음 쓸 때 만듭니다. */
        std::unique_ptr<Viewer::FAssetViewer> mViewer{};

        /** @brief 뷰어가 소유한 미리보기 콘텐츠의 비소유 포인터입니다. 열지 못했으면 nullptr입니다. */
        Editor::FBatPreviewContent* mPreview{};
        Core::FString mPreviewMesh{};
        Core::FString mPreviewBat{};
        Core::FString mPreviewError{};
        bool mPreviewStale{};
        bool mPreviewNeedsFit{true};

        /** @brief 뷰포트 안에서 누른 버튼을 뗄 때까지 카메라 입력을 이어서 받는지 여부입니다. 커서가 밖으로 나가도 드래그가 끊기지 않습니다. */
        bool mPreviewCaptured{};

        /** @brief 왼쪽 미리보기가 차지하는 폭 비율입니다. */
        float mSplit{0.5f};

        /** @brief 미리보기 비행 카메라(우클릭 + WASD/QE)입니다. */
        Viewer::FFlyCameraController mFlyCamera{};
    };

}
