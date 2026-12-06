/**
 * @file FAnimatedTexture.h
 * @brief 여러 프레임과 프레임별 표시 시간을 가진 움직이는 텍스처의 선언입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Types.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <thread>

namespace Asset {

    class FAssetManager;
    class UTexture2D;

    /**
     * @brief 디코딩만 끝낸 GIF의 프레임 픽셀과 표시 시간입니다. 엔진 객체를 쓰지 않아 워커 스레드에서 만들 수 있습니다.
     */
    struct FDecodedGif {
        Uint32 mWidth{};
        Uint32 mHeight{};
        Uint32 mFrameCount{};
        /**
         * @brief 모든 프레임의 RGBA8 픽셀을 프레임 순서대로 이어 붙인 것입니다.
         */
        Core::TArray<Uint8> mPixels{};
        /**
         * @brief 프레임마다 재생 시작부터 그 프레임이 끝나는 시각(초)입니다.
         */
        Core::TArray<float> mEndSeconds{};
    };

    /**
     * @brief GIF 파일을 프레임마다 텍스처 한 장으로 풀어 보관합니다.
     * @note 모든 프레임이 압축 없이 메모리에 올라갑니다.
     */
    class FAnimatedTexture {
    public:
        FAnimatedTexture();
        ~FAnimatedTexture();

        FAnimatedTexture(const FAnimatedTexture&) = delete;
        FAnimatedTexture& operator=(const FAnimatedTexture&) = delete;

    public:
        /**
         * @brief GIF 파일의 모든 프레임과 표시 시간을 읽습니다.
         * @param[in] Path 읽을 GIF 파일의 경로입니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         * @return 한 프레임 이상 읽으면 true이며, 실패하면 기존 내용을 바꾸지 않고 false입니다.
         */
        bool LoadFromGif(const std::filesystem::path& Path, Core::FString& Error);

        /**
         * @brief GIF 파일을 읽고 디코딩만 합니다. 텍스처를 만들지 않으므로 어느 스레드에서든 부를 수 있습니다.
         * @param[in] Path 읽을 GIF 파일의 경로입니다.
         * @param[out] Decoded 디코딩 결과를 받습니다. 실패하면 바꾸지 않습니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         */
        static bool DecodeGif(const std::filesystem::path& Path, Asset::FDecodedGif& Decoded, Core::FString& Error);

        /**
         * @brief 디코딩된 프레임으로 텍스처를 만들어 보관합니다. 텍스처 객체를 만들므로 메인 스레드에서 불러야 합니다.
         * @param[in] Decoded DecodeGif의 결과입니다. 성공하면 픽셀은 이 객체로 옮겨 가지 않고 복사됩니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         * @return 한 프레임 이상 만들면 true이며, 실패하면 기존 내용을 바꾸지 않고 false입니다.
         */
        bool LoadFromDecoded(const Asset::FDecodedGif& Decoded, Core::FString& Error);

        /**
         * @brief 모든 프레임을 한 번 보이는 데 걸리는 시간(초)을 반환합니다.
         */
        float GetDurationSeconds() const;

        /**
         * @brief 반복 재생할 때 주어진 시각에 보일 프레임을 반환합니다.
         * @param[in] Seconds 재생을 시작한 뒤 지난 시간(초)이며, 전체 길이를 넘으면 처음부터 이어집니다.
         * @return 이 객체가 소유한 텍스처의 비소유 주소이며, 읽은 프레임이 없으면 nullptr입니다.
         */
        Asset::UTexture2D* GetFrameAt(float Seconds) const;

        Index_t GetFrameCount() const;

    private:
        Core::TArray<std::unique_ptr<Asset::UTexture2D>> mFrames{};
        /**
         * @brief 프레임마다 재생 시작부터 그 프레임이 끝나는 시각(초)입니다.
         */
        Core::TArray<float> mEndSeconds{};
    };

    /**
     * @brief 워커 스레드에서 GIF를 디코딩하는 진행 중인 로드입니다. FAssetManager::BeginLoadAnimatedTexture가 만들고 TryFinishLoadAnimatedTexture가 마무리합니다.
     * @note 소멸할 때 디코딩이 끝나길 기다립니다.
     */
    class FAnimatedTextureLoad {
    public:
        FAnimatedTextureLoad();
        ~FAnimatedTextureLoad();

        FAnimatedTextureLoad(const FAnimatedTextureLoad&) = delete;
        FAnimatedTextureLoad& operator=(const FAnimatedTextureLoad&) = delete;

    public:
        /**
         * @brief 디코딩이 끝났거나 이미 캐시에 있어 기다릴 일이 없으면 true입니다.
         */
        bool IsDecoded() const;

        /**
         * @brief 마무리된 로드의 결과입니다. 성공했으면 캐시와 함께 소유하는 텍스처이고, 실패했거나 아직 끝나지 않았으면 nullptr입니다.
         */
        std::shared_ptr<const Asset::FAnimatedTexture> GetResult() const;

        /**
         * @brief 마무리가 끝났는지(성공이든 실패든) 반환합니다.
         */
        bool IsFinished() const;

    private:
        friend class Asset::FAssetManager;

        Core::FString mKey{};
        std::filesystem::path mPath{};
        Asset::FDecodedGif mDecoded{};
        Core::FString mError{};
        bool mDecodeSucceeded{};
        std::shared_ptr<const Asset::FAnimatedTexture> mResult{};
        bool mFinished{};
        std::atomic<bool> mDecodeDone{};
        std::jthread mWorker{};
    };

}
