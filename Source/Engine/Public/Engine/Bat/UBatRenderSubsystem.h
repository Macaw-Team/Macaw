/**
 * @file UBatRenderSubsystem.h
 * @brief 본 행렬 텍스처(BAT)로 스켈레탈 메시를 인스턴싱해 그리는 배치를 월드마다 관리합니다. 군중에 한정되지 않는 입력 창구입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Guid.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Crowd/FCrowdAnimationBaker.h"
#include "Engine/FBatRenderData.h"
#include "Engine/Subsystem/UWorldSubsystem.h"

#include <memory>

#include "UBatRenderSubsystem.generated.h"

namespace Asset {
    class USkeletalMesh;
    class UTexture2D;
    class UMaterial;
}

namespace Engine {

    UCLASS()
    class UBatRenderSubsystem final : public Engine::UWorldSubsystem {
        GENERATED_BODY()

    public:
        UBatRenderSubsystem();
        ~UBatRenderSubsystem() override;

    public:
        void Deinitialize() override;
        void Tick(float DeltaTime) override;

        /**
         * @brief 메시와 BAT 한 쌍의 배치를 찾거나 만듭니다.
         * @param[in] MeshPath 스켈레탈 메시의 콘텐츠 기준 경로입니다.
         * @param[in] BatPath BAT 텍스처 에셋의 콘텐츠 기준 경로이며 옆에 `.bat.json`이 있어야 합니다.
         * @param[out] Error 실패 사유입니다.
         * @return 배치 번호이며 실패하면 InvalidIndex입니다.
         */
        Index_t AcquireBatch(const Core::FString& MeshPath, const Core::FString& BatPath, Core::FString& Error);

        /**
         * @brief 클립 이름으로 클립 번호를 찾습니다.
         * @return 클립 번호이며 없으면 -1입니다.
         */
        Int32 FindClip(Index_t Batch, const Core::FString& ClipName) const;

        /**
         * @brief 클립이 한 번 재생되는 길이(초)입니다.
         */
        float GetClipDuration(Index_t Batch, Int32 Clip) const;

        /**
         * @brief 월드 변환과 클립 시간으로 인스턴스를 만듭니다.
         * @param[in] Batch 배치 번호입니다.
         * @param[in] World 월드 변환입니다. 회전과 균일 배율, 이동만 지원합니다.
         * @param[in] Clip 클립 번호입니다.
         * @param[in] Seconds 클립 시작부터의 시간(초)입니다. 반복 클립은 길이로 나눈 나머지를 씁니다.
         * @param[out] Instance 채울 인스턴스입니다.
         * @return 만들었으면 true입니다.
         */
        bool MakeInstance(Index_t Batch, const FMatrix& World, Int32 Clip, float Seconds, Engine::FBatInstance& Instance) const;

        /**
         * @brief 클립이 바뀌는 중인 인스턴스에 이전 클립의 포즈를 섞도록 지정합니다(크로스페이드).
         * @param[in] Batch 배치 번호입니다.
         * @param[in] Clip 이전 클립 번호입니다.
         * @param[in] Seconds 이전 클립의 시간(초)입니다. 계속 재생 중인 것처럼 갱신해서 넘기세요.
         * @param[in] Weight 이전 클립이 섞이는 비중(0..1)입니다.
         * @param[in,out] Instance MakeInstance로 만든 인스턴스입니다. 월드와 현재 클립은 바꾸지 않습니다.
         * @return 지정했으면 true입니다. 실패하면 인스턴스는 그대로(크로스페이드 없음)입니다.
         */
        bool SetBlendFrom(Index_t Batch, Int32 Clip, float Seconds, float Weight, Engine::FBatInstance& Instance) const;

        /**
         * @brief 배치가 이번 프레임에 그릴 인스턴스 전체를 교체합니다.
         * @param[in] Batch 배치 번호입니다.
         * @param[in] Instances 새 목록입니다. 이동됩니다.
         */
        void SetInstances(Index_t Batch, Core::TArray<Engine::FBatInstance> Instances);

        /**
         * @brief 격자 배치한 걷기 인스턴스를 측정용으로 만들어 매 프레임 재생합니다.
         * @param[in] Locations 인스턴스 위치입니다.
         * @param[in] Message 결과 설명입니다.
         * @return 시작했으면 true입니다.
         */
        bool StartBench(const Core::TArray<FVector>& Locations, Core::FString& Message);

        /**
         * @brief 측정용 인스턴스를 멈추고 지웁니다.
         */
        void StopBench();

        /**
         * @brief 측정용 인스턴스 수를 반환합니다.
         */
        Uint32 GetBenchCount() const;

    private:
        struct FBatch;
        struct FBenchAgent;

        void RemoveBatchPrimitives();

    private:
        Core::TArray<std::unique_ptr<FBatch>> mBatches;
        Core::TArray<FBenchAgent> mBench;
        Index_t mBenchBatch{InvalidIndex};
        Int32 mBenchClip{-1};
    };

}
