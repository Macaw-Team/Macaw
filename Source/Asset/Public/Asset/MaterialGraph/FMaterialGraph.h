#pragma once

#include "Core/Guid.h"
#include "Core/Math/FVector4.h"
#include "Core/Types.h"

namespace Asset {
    enum class EMaterialExpression : Uint32 {
        Constant,
        ScalarParameter,
        VectorParameter,
        TextureCoordinate,
        TextureSample,
        Add,
        Multiply,
        ComponentMask,
        TextureObject,
        TextureObjectParameter,
        // 렌더러가 시작된 뒤 흐른 시간(초, TimeWrapSeconds 마다 0 으로 돌아감). UV 를 흘리는 등 시간에 따라 변하는 효과에 씀
        Time
    };

    enum class EMaterialMipMode : Uint32 {
        Automatic,
        Level,
        Bias,
        Derivative
    };

    enum class EMaterialSamplerSource : Uint32 {
        TextureAsset,
        Wrap,
        Clamp
    };

    enum class EMaterialSamplerType : Uint32 {
        Auto,
        Color,
        LinearColor,
        Grayscale,
        Masks,
        Normal
    };

    struct FMaterialExpressionInput {
        Uint32 mExpression{};
        Uint32 mOutput{};
    };

    struct FMaterialExpression {
        static constexpr Uint32 TextureInputIndex{4};
        static constexpr Uint32 MaxInputs{TextureInputIndex + 1};

        Uint32 GetInputMask() const;
        bool IsParameter() const;
        bool IsTextureObject() const;
        Core::FGuid GetParameterId() const;

        Uint32 mId{};
        Asset::EMaterialExpression mType{};
        Core::TStaticArray<Asset::FMaterialExpressionInput, MaxInputs> mInputs{};
        FVector4 mValue{1.0f, 1.0f, 1.0f, 1.0f};
        Uint32 mComponents{1};
        Uint32 mMask{1};
        Core::FString mName{};
        Core::FGuid mParameterId{Core::FGuid::Null()};
        Core::FGuid mTexture{Core::FGuid::Null()};
        float mX{};
        float mY{};
        Asset::EMaterialMipMode mMipMode{};
        Asset::EMaterialSamplerSource mSamplerSource{};
        Asset::EMaterialSamplerType mSamplerType{};
        float mMipValue{};
    };

    struct FMaterialGraphOperation {
        Asset::EMaterialExpression mType{};
        Uint32 mWidth{};
        Uint32 mA{};
        Uint32 mB{};
        Uint32 mArgument{};
        FVector4 mLiteral{};
        Uint32 mExpression{};
        Uint32 mC{};
        Asset::EMaterialMipMode mMipMode{};
        Asset::EMaterialSamplerSource mSamplerSource{};
        Asset::EMaterialSamplerType mSamplerType{};
    };

    struct FMaterialGraphTexture {
        bool SupportsColorSpace(bool SRGB) const;

        Core::FGuid mGuid{Core::FGuid::Null()};
        Uint32 mExpression{};
        Asset::EMaterialSamplerType mSamplerType{};
        bool mRequiresTexture{};
        Core::FGuid mParameterId{Core::FGuid::Null()};
        Core::FString mParameterName{};
    };

    struct FMaterialGraphParameter {
        Core::FGuid mId{Core::FGuid::Null()};
        Core::FString mName{};
        Asset::EMaterialExpression mType{};
        FVector4 mDefaultValue{};
    };

    struct FMaterialGraphProgram {
        Core::TArray<Asset::FMaterialGraphOperation> mOperations{};
        Core::TArray<Asset::FMaterialGraphParameter> mParameters{};
        Core::TArray<Asset::FMaterialGraphTexture> mTextures{};
        Core::FString mCodeKey{};
        Uint32 mBaseColor{};
        Uint32 mEmissive{};
        Uint32 mNormal{};
    };

    struct FMaterialGraph {
        static constexpr Uint32 OutputId{0};
        static constexpr Uint32 MaxExpressions{128};
        static constexpr Uint32 MaxParameters{16};
        static constexpr Uint32 MaxTextures{8};
        static constexpr Uint32 ParameterSlot{7};
        // Time 표현식이 읽는 프레임 상수 버퍼(float4, x = 초) 슬롯
        static constexpr Uint32 FrameSlot{10};
        // 시간이 커져 float 정밀도가 떨어지지 않도록 이 주기(초)로 되돌림
        static constexpr float TimeWrapSeconds{3600.0f};
        static constexpr Uint32 TextureSlot{24};
        static constexpr Uint32 ClampSamplerSlot{2};
        static constexpr Uint32 TextureSamplerSlot{ClampSamplerSlot + 1};

        bool Build(Asset::FMaterialGraphProgram& Program, Core::FString& Error, Uint32& ErrorExpression) const;
        const Asset::FMaterialExpression* GetTextureSource(const Asset::FMaterialExpression& Expression) const;

        Core::TArray<Asset::FMaterialExpression> mExpressions{};
        Asset::FMaterialExpressionInput mBaseColor{};
        Asset::FMaterialExpressionInput mEmissive{};
        Asset::FMaterialExpressionInput mNormal{};
        float mOutputX{450.0f};
        float mOutputY{100.0f};
        bool mTwoSided{};
    };
}
