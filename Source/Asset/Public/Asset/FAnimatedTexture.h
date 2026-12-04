/**
 * @file FAnimatedTexture.h
 * @brief 여러 프레임과 프레임별 표시 시간을 가진 움직이는 텍스처의 선언입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Types.h"

#include <filesystem>
#include <memory>

namespace Asset {

    class UTexture2D;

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

}
