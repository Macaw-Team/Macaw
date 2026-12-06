/**
 * @file FAnimatedTexture.cpp
 * @brief GIF를 프레임 텍스처로 푸는 움직이는 텍스처의 구현입니다.
 * @ingroup Asset
 */

#include "Asset/FAnimatedTexture.h"

#include "Asset/UTexture2D.h"
#include "Core/LoadingStatus.h"
#include "CoreUObject/Reflection/NewObject.h"

// 다른 라이브러리에 포함된 stb와 심볼이 겹치지 않게 이 파일 안에서만 쓰는 GIF 디코더를 만듭니다.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#pragma warning(push, 0)
#include <stb_image.h>
#pragma warning(pop)

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <utility>

namespace Asset {

    namespace {
        /**
         * @brief 표시 시간이 없는 프레임에 주는 시간(밀리초)입니다.
         */
        constexpr int DefaultDelayMilliseconds{100};

        /**
         * @brief 읽을 수 있는 GIF 파일의 최대 바이트 수입니다.
         */
        constexpr Uint64 MaximumFileSize{64ULL * 1024 * 1024};
    }

    FAnimatedTexture::FAnimatedTexture() = default;

    FAnimatedTexture::~FAnimatedTexture() = default;

    bool FAnimatedTexture::LoadFromGif(const std::filesystem::path& Path, Core::FString& Error) {
        Core::LoadingStatus::ReportFile("Importing", Path);

        Asset::FDecodedGif Decoded{};

        return DecodeGif(Path, Decoded, Error) && LoadFromDecoded(Decoded, Error);
    }

    bool FAnimatedTexture::DecodeGif(const std::filesystem::path& Path, Asset::FDecodedGif& Decoded, Core::FString& Error) {
        Error.clear();

        std::error_code Code{};
        const auto Size{Path.empty() ? 0 : std::filesystem::file_size(Path, Code)};
        std::ifstream Input{Path, std::ios::binary};

        if (Code || Size == 0 || Size > MaximumFileSize || !Input) {
            Error = "Cannot read the GIF file";
            return false;
        }

        Core::TArray<Uint8> Data(static_cast<std::size_t>(Size));

        if (!Input.read(reinterpret_cast<char*>(Data.data()), static_cast<std::streamsize>(Data.size()))) {
            Error = "Cannot read the GIF file";
            return false;
        }

        int* RawDelays{};
        int Width{};
        int Height{};
        int FrameCount{};
        int Channels{};
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> Pixels{stbi_load_gif_from_memory(Data.data(), static_cast<int>(Data.size()), &RawDelays, &Width, &Height, &FrameCount, &Channels, STBI_rgb_alpha), &stbi_image_free};
        const std::unique_ptr<int, decltype(&stbi_image_free)> Delays{RawDelays, &stbi_image_free};

        if (Pixels == nullptr || Width <= 0 || Height <= 0 || FrameCount <= 0) {
            Error = "Cannot decode the GIF file";
            return false;
        }

        const std::size_t FrameBytes{static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * STBI_rgb_alpha};
        Asset::FDecodedGif Result{};
        Result.mWidth = static_cast<Uint32>(Width);
        Result.mHeight = static_cast<Uint32>(Height);
        Result.mFrameCount = static_cast<Uint32>(FrameCount);
        Result.mPixels.assign(Pixels.get(), Pixels.get() + FrameBytes * static_cast<std::size_t>(FrameCount));
        float Elapsed{};

        for (int Index{}; Index < FrameCount; ++Index) {
            const int Delay{Delays != nullptr && Delays.get()[Index] > 0 ? Delays.get()[Index] : DefaultDelayMilliseconds};
            Elapsed += static_cast<float>(Delay) / 1000.0f;
            Result.mEndSeconds.push_back(Elapsed);
        }

        Decoded = std::move(Result);

        return true;
    }

    bool FAnimatedTexture::LoadFromDecoded(const Asset::FDecodedGif& Decoded, Core::FString& Error) {
        Error.clear();

        const std::size_t FrameBytes{static_cast<std::size_t>(Decoded.mWidth) * static_cast<std::size_t>(Decoded.mHeight) * STBI_rgb_alpha};

        if (Decoded.mFrameCount == 0 || Decoded.mEndSeconds.size() != Decoded.mFrameCount || Decoded.mPixels.size() != FrameBytes * Decoded.mFrameCount) {
            Error = "The decoded GIF is invalid";
            return false;
        }

        Core::TArray<std::unique_ptr<Asset::UTexture2D>> Frames{};

        for (Uint32 Index{}; Index < Decoded.mFrameCount; ++Index) {
            const Uint8* Source{Decoded.mPixels.data() + FrameBytes * Index};
            auto Frame{CoreUObject::NewObject<Asset::UTexture2D>()};

            // UI는 선형이 아닌 화면 값 공간에 그려지므로 sRGB 디코딩 없이 원본 색 그대로 샘플링한다
            if (!Frame->SetSRGB(false) || !Frame->SetPixels(Decoded.mWidth, Decoded.mHeight, Asset::ETextureFormat::RGBA8, Core::TArray<Uint8>{Source, Source + FrameBytes})) {
                Error = "Cannot create a texture for a GIF frame";
                return false;
            }

            Frames.push_back(std::move(Frame));
        }

        mFrames = std::move(Frames);
        mEndSeconds = Decoded.mEndSeconds;

        return true;
    }

    float FAnimatedTexture::GetDurationSeconds() const {
        return mEndSeconds.empty() ? 0.0f : mEndSeconds.back();
    }

    Asset::UTexture2D* FAnimatedTexture::GetFrameAt(float Seconds) const {
        if (mFrames.empty()) {
            return nullptr;
        }

        const float Time{std::isfinite(Seconds) && Seconds > 0.0f ? std::fmod(Seconds, GetDurationSeconds()) : 0.0f};
        const auto Found{std::upper_bound(mEndSeconds.begin(), mEndSeconds.end(), Time)};
        const std::size_t Index{std::min(static_cast<std::size_t>(Found - mEndSeconds.begin()), mFrames.size() - 1)};

        return mFrames[Index].get();
    }

    Index_t FAnimatedTexture::GetFrameCount() const {
        return static_cast<Index_t>(mFrames.size());
    }

    FAnimatedTextureLoad::FAnimatedTextureLoad() = default;

    FAnimatedTextureLoad::~FAnimatedTextureLoad() = default;

    bool FAnimatedTextureLoad::IsDecoded() const {
        return mFinished || mDecodeDone.load(std::memory_order_acquire);
    }

    std::shared_ptr<const Asset::FAnimatedTexture> FAnimatedTextureLoad::GetResult() const {
        return mResult;
    }

    bool FAnimatedTextureLoad::IsFinished() const {
        return mFinished;
    }

}
