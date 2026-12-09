/**
 * @file FCrowdAnimationBaker.h
 * @brief 스켈레톤 하나의 클립 목록을 본 행렬 텍스처(BAT)용 float 배열과 클립 표로 굽습니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"

#include <filesystem>

namespace Asset {
    class FAssetManager;
}

namespace Engine {

    /**
     * @brief 굽기 입력의 클립 한 줄입니다. 이름이 군중 상태와 연결되는 키입니다.
     */
    struct FBatClipSource {
        /**
         * @brief 클립 이름입니다. 스켈레톤 그룹 안에서 유일해야 합니다.
         */
        Core::FString mName{};

        /**
         * @brief UAnimSequence 에셋의 콘텐츠 기준 경로입니다.
         */
        Core::FString mAnimationPath{};

        /**
         * @brief 반복 재생 여부입니다. 반복이면 끝 프레임을 굽지 않고 처음으로 돌아갑니다.
         */
        bool mLooping{true};

        /**
         * @brief 클립이 원래 속도로 한 걸음 걷는 이동 속도입니다. 0이면 속도 정규화를 쓰지 않습니다.
         */
        float mNativeSpeed{};
    };

    /**
     * @brief 굽기 요청입니다. 스켈레톤 하나(바인드 포즈가 같은 메시 묶음)에 대한 목록입니다.
     */
    struct FBatBakeRequest {
        /**
         * @brief 스킨 행렬 수와 본 수를 검증할 메시 경로입니다.
         */
        Core::FString mMeshPath{};

        /**
         * @brief 계층·기준 포즈·역바인드 행렬을 제공하는 스켈레톤 경로입니다.
         */
        Core::FString mSkeletonPath{};

        /**
         * @brief 텍스처 행 순서를 정하는 클립 목록입니다.
         */
        Core::TArray<FBatClipSource> mClips{};
    };

    /**
     * @brief 구워진 클립이 텍스처의 어느 행에 있는지 나타냅니다.
     */
    struct FBatClip {
        Core::FString mName{};
        Core::FString mAnimationPath{};
        Uint32 mStartRow{};
        Uint32 mFrameCount{};
        float mFrameRate{30.0f};
        bool mLooping{true};
        float mNativeSpeed{};
    };

    /**
     * @brief 굽기 결과의 품질 지표입니다. 길이 단위는 엔진 단위입니다.
     */
    struct FBatBakeReport {
        /**
         * @brief 행렬 상삼각 3x3의 직교성 최대 편차입니다.
         */
        float mMaxOrthogonalityError{};

        /**
         * @brief 프레임 사이 중간 시각을 인접한 두 프레임의 선형 보간으로 근사할 때, 본 바인드 위치 오차의 최댓값입니다.
         */
        float mMaxHalfFrameError{};

        /**
         * @brief 반복 클립에서 마지막 키와 첫 키의 본 위치 차이의 최댓값입니다.
         */
        float mMaxLoopSeamError{};

        /**
         * @brief 인접한 구운 프레임 사이 본 바인드 위치 이동량의 최댓값입니다. 루프 이음새 오차와 비교해 마지막 키가 첫 키의 복제인지 판단합니다.
         */
        float mMaxFrameStep{};

        /**
         * @brief 루트 잠금이 적용된 클립 수입니다.
         */
        Uint32 mRootLockedClips{};

        /**
         * @brief 어느 본과도 이름이 맞지 않은 트랙 수의 합입니다. 0이 아니면 그 본은 기준 포즈로 굳은 채 구워집니다.
         */
        Uint32 mUnmatchedTracks{};

        /**
         * @brief 어떤 트랙도 받지 못한 본 수의 합입니다. 클립마다 센 값을 더합니다. 0이 아니면 그 본이 움직이지 않습니다.
         */
        Uint32 mBonesWithoutTrack{};

        /**
         * @brief 사람이 읽을 요약과 경고입니다.
         */
        Core::FString mLog{};
    };

    /**
     * @brief 굽기 결과입니다. 텍셀은 폭 mBoneCount*3, 높이 mHeight, 텍셀당 float4입니다.
     * @details 행렬 M의 열 j(0..2)를 (M(0,j), M(1,j), M(2,j), M(3,j))로 저장합니다. 셰이더는 pos'.j = dot(float4(pos,1), texel_j)로 복원합니다.
     */
    struct FBatBakeResult {
        Uint32 mBoneCount{};
        Uint32 mWidth{};
        Uint32 mHeight{};
        Core::TArray<float> mTexels{};
        Core::TArray<FBatClip> mClips{};
        FBatBakeReport mReport{};
    };

    /**
     * @brief 클립 목록을 BAT 데이터로 굽고, 텍스처 에셋과 JSON 사이드카로 저장·읽기를 합니다.
     */
    class FCrowdAnimationBaker {
    public:
        /**
         * @brief 목록 전체를 처음부터 다시 굽습니다.
         * @param[in] Assets 에셋을 읽을 관리자입니다.
         * @param[in] Request 메시, 스켈레톤, 클립 목록입니다.
         * @param[out] Result 구워진 텍셀·클립 표·품질 지표입니다.
         * @param[out] Error 실패 사유입니다.
         * @return 모든 클립을 구웠으면 true입니다.
         */
        static bool Bake(Asset::FAssetManager& Assets, const FBatBakeRequest& Request, FBatBakeResult& Result, Core::FString& Error);

        /**
         * @brief 텍셀을 RGBA32Float 선형 텍스처 에셋으로, 클립 표를 `<이름>.bat.json`으로 저장합니다.
         * @param[in] Assets 저장할 관리자입니다.
         * @param[in] TexturePath 텍스처 에셋의 콘텐츠 기준 경로입니다.
         * @param[in] Request 굽기 때 쓴 입력(레시피)입니다.
         * @param[in] Result 저장할 결과입니다.
         * @param[out] Error 실패 사유입니다.
         * @return 두 파일을 모두 저장했으면 true입니다.
         */
        static bool Save(Asset::FAssetManager& Assets, const std::filesystem::path& TexturePath, const FBatBakeRequest& Request, const FBatBakeResult& Result, Core::FString& Error);

        /**
         * @brief 저장된 텍스처와 사이드카를 읽어 결과 구조로 복원합니다.
         * @param[in] Assets 읽을 관리자입니다.
         * @param[in] TexturePath 텍스처 에셋의 콘텐츠 기준 경로입니다.
         * @param[out] Request 사이드카에 기록된 레시피입니다.
         * @param[out] Result 복원된 텍셀과 클립 표입니다.
         * @param[out] Error 실패 사유입니다.
         * @return 읽기에 성공하면 true입니다.
         */
        static bool Load(Asset::FAssetManager& Assets, const std::filesystem::path& TexturePath, FBatBakeRequest& Request, FBatBakeResult& Result, Core::FString& Error);

        /**
         * @brief 텍스처 경로에 대응하는 사이드카 경로를 반환합니다.
         * @param[in] TexturePath 텍스처 에셋의 콘텐츠 기준 경로입니다.
         * @return 확장자를 `.bat.json`으로 바꾼 경로입니다.
         */
        static std::filesystem::path GetSidecarPath(const std::filesystem::path& TexturePath);
    };

} // namespace Engine
