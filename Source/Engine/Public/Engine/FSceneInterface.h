/**
 * @file FSceneInterface.h
 * @brief 엔진이 렌더 장면의 프리미티브를 추가, 갱신, 제거하는 추상 인터페이스입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Guid.h"
#include "Core/FRevision.h"
#include "Core/Types.h"
#include <memory>

struct FMatrix;
struct FBox;

namespace Engine {

    struct FPrimitiveSceneProxy;
    struct FBatRenderData;
    struct FLightSceneProxy;
    struct FHeightFogSceneProxy;
    struct FSkyAtmosphereSceneProxy;
    struct FSkyDomeSceneProxy;
    struct FDecalSceneProxy;

    /**
     * @brief 엔진이 렌더 장면의 프리미티브를 추가, 갱신, 제거하는 추상 인터페이스입니다.
     * @ingroup Engine
     */
    class FSceneInterface {
    public:

        /**
         * @brief 객체의 수명을 끝내고 소유한 리소스를 정리합니다.
         */
        virtual ~FSceneInterface();

    public:

        /**
         * @brief 광원 프록시의 GUID로 렌더 장면에 광원을 추가하거나 교체합니다.
         * @param[in] Proxy 장면에 복사할 광원 상태입니다.
         */
        virtual void AddLight(const Engine::FLightSceneProxy& Proxy);

        /**
         * @brief 지정한 GUID의 광원을 렌더 장면에서 제거합니다.
         * @param[in] Id 제거할 광원의 GUID입니다.
         */
        virtual void RemoveLight(const Core::FGuid& Id);

        /**
         * @brief 컴포넌트 GUID를 키로 높이 안개 프록시를 렌더 장면에 추가하거나 교체합니다.
         * @param[in] Proxy 장면에 복사할 높이 안개 프록시입니다.
         */
        virtual void AddHeightFog(const Engine::FHeightFogSceneProxy& Proxy);

        /**
         * @brief 지정한 GUID의 높이 안개 프록시를 렌더 장면에서 제거합니다.
         * @param[in] Id 제거할 안개 컴포넌트의 GUID입니다.
         */
        virtual void RemoveHeightFog(const Core::FGuid& Id);

        virtual void AddSkyAtmosphere(const Engine::FSkyAtmosphereSceneProxy& Proxy);
        virtual void RemoveSkyAtmosphere(const Core::FGuid& Id);

        virtual void AddSkyDome(const Engine::FSkyDomeSceneProxy& Proxy);
        virtual void RemoveSkyDome(const Core::FGuid& Id);

        /**
         * @brief GUID가 같은 데칼 프록시를 갱신하거나 새로 등록합니다.
         * @param Proxy 등록·갱신할 데칼 렌더 프록시입니다.
         */
        virtual void AddDecal(const Engine::FDecalSceneProxy& Proxy);

        /**
         * @brief GUID로 장면의 데칼 프록시를 제거합니다.
         * @param Id 조회 또는 변경할 항목 ID입니다.
         */
        virtual void RemoveDecal(const Core::FGuid& Id);

        /**
         * @brief 프록시의 GUID로 렌더 장면에 프리미티브를 추가하거나 교체합니다.
         * @param[in] Proxy 장면이 소유할 렌더 프록시입니다.
         */
        virtual void AddPrimitive(std::unique_ptr<Engine::FPrimitiveSceneProxy> Proxy) = 0;

        /**
         * @brief 지정한 프리미티브의 월드 행렬과 경계 상자를 갱신합니다.
         * @param[in] Id 장면 프리미티브의 식별자입니다.
         * @param[in] World 프리미티브의 새 월드 변환 행렬입니다.
         * @param[in] Bounds 프리미티브의 새 월드 경계 상자입니다.
         */
        virtual void UpdatePrimitiveTransform(const Core::FGuid& Id, const FMatrix& World, const FBox& Bounds) = 0;

        /**
         * @brief 프록시를 다시 만들지 않고 스켈레탈 프리미티브의 스키닝 행렬, 월드 행렬, 경계 상자를 갱신합니다.
         * @param[in] Id 장면 프리미티브의 식별자입니다.
         * @param[in] World 프리미티브의 현재 월드 변환 행렬입니다.
         * @param[in] Bounds 프리미티브의 현재 월드 경계 상자입니다.
         * @param[in] SkinMatrices 새 포즈의 스키닝 행렬입니다.
         * @param[in] Revision 새 포즈의 변경 번호입니다. 유효해야 합니다.
         * @return 갱신했으면 true입니다. 프리미티브가 없거나 스키닝 프록시가 아니면 false이며, 호출자는 프록시를 다시 만들어야 합니다.
         */
        virtual bool UpdateSkeletalPose(const Core::FGuid&, const FMatrix&, const FBox&, const Core::TArray<FMatrix>&, Core::FRevision) {
            return false;
        }

        /**
         * @brief 식별자에 해당하는 프리미티브와 관련 GPU 리소스를 제거합니다.
         * @param[in] Id 장면 프리미티브의 식별자입니다.
         */
        /**
         * @brief BAT 배치 프리미티브의 인스턴스 목록과 경계를 프록시 교체 없이 바꿉니다.
         * @param[in] Id 배치 프록시의 식별자입니다.
         * @param[in] Data 이번 프레임에 그릴 인스턴스입니다.
         * @param[in] Bounds 모든 인스턴스를 감싸는 경계입니다.
         * @return 갱신했으면 true이며, 해당 프리미티브가 BAT 배치가 아니면 false입니다.
         */
        virtual bool UpdateBatInstances(const Core::FGuid&, std::shared_ptr<const Engine::FBatRenderData>, const FBox&) {
            return false;
        }

        /**
         * @brief 프록시를 다시 만들지 않고 가림 페이드 정도와 외곽선 여부만 바꿉니다.
         * @param[in] Id 장면 프리미티브의 식별자입니다.
         * @param[in] OcclusionFade 0이면 불투명, 1에 가까울수록 많이 비워 그립니다.
         * @param[in] RenderOutline 외곽선과 가려진 실루엣을 덧그릴지 여부입니다.
         */
        virtual void UpdatePrimitiveHighlight(const Core::FGuid&, float, bool) {
        }

        virtual void RemovePrimitive(const Core::FGuid& Id) = 0;

        /**
         * @brief 현재 장면에 등록된 프리미티브 개수를 반환합니다.
         * @return 현재 장면에 등록된 프리미티브 개수입니다.
         */
        virtual std::size_t GetPrimitiveCount() const = 0;
    };

}
