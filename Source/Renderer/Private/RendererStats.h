/**
 * @file RendererStats.h
 * @brief 렌더링과 그림자 패스의 드로·바인딩·메모리 통계 항목입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/Stats.h"

namespace Renderer {

    namespace RendererStats {
        /**
         * @brief 제출한 메시 삼각형 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Triangles;

        /**
         * @brief 파이프라인 바인딩 횟수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat PipelineBinds;

        /**
         * @brief 머티리얼 바인딩 횟수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat MaterialBinds;

        /**
         * @brief 메시 버퍼 바인딩 횟수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat MeshBinds;

        /**
         * @brief 그림자 맵 면·캐스케이드 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowMaps;

        /**
         * @brief 그림자 깊이 패스의 드로 호출 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowDrawCalls;

        /**
         * @brief 그림자 해상도를 줄인 광원 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowReducedLights;

        /**
         * @brief 그림자 할당을 생략한 광원 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowDroppedLights;

        /**
         * @brief 그림자 맵 생성을 건너뛴 광원 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowSkippedLights;

        /**
         * @brief 깊이를 재사용한 그림자 타일 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowCachedTiles;

        /**
         * @brief 그림자 아틀라스의 전체 바이트 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowAtlasBytes;

        /**
         * @brief 그림자 타일의 할당 바이트 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ShadowAllocatedBytes;

        /**
         * @brief 모든 뷰에 제출한 방향광 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat DirectionalLights;

        /**
         * @brief 모든 뷰에 제출한 점광원 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat PointLights;

        /**
         * @brief 모든 뷰에 제출한 스포트라이트 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat SpotLights;

        /**
         * @brief 스켈레탈 프리미티브의 스키닝 행렬 업로드 CPU 시간입니다. 프록시 재생성 시간에 포함됩니다.
         */
        extern Core::FStat SkinUploadTime;

        /**
         * @brief 스키닝 행렬 업로드 횟수입니다. 포즈 개정이 같아 건너뛴 경우는 세지 않습니다.
         */
        extern Core::FStat SkinUploads;

        /**
         * @brief 스키닝 행렬로 올린 바이트 수입니다. 위치 행렬과 법선 행렬을 합친 값입니다.
         */
        extern Core::FStat SkinUploadBytes;

        /**
         * @brief 메시 패스 명령 목록 생성 CPU 시간입니다. 프러스텀 선별, 명령 추가, 정렬을 포함하며 패스·뷰마다 합산합니다.
         */
        extern Core::FStat MeshCommandBuildTime;

        /**
         * @brief 메인 뷰에서 프러스텀 선별을 통과해 그린 BAT 인스턴스 수입니다.
         */
        extern Core::FStat BatInstances;

        /**
         * @brief 메인 뷰에서 BAT에 쓴 드로 콜 수입니다. 메시 섹션·머티리얼·캐릭터 종류 수로 정해지고 인스턴스 수와는 무관합니다.
         */
        extern Core::FStat BatDrawCalls;

        /**
         * @brief 메인 뷰에서 BAT 인스턴스가 그린 삼각형 수입니다.
         */
        extern Core::FStat BatTriangles;

        /**
         * @brief 그림자 패스에서 그린 BAT 인스턴스 수입니다. 모든 뷰와 라이트를 합산합니다.
         */
        extern Core::FStat BatShadowInstances;

        /**
         * @brief 그림자 패스에서 BAT에 쓴 드로 콜 수입니다. 모든 뷰와 라이트를 합산합니다.
         */
        extern Core::FStat BatShadowDrawCalls;

        /**
         * @brief BAT 인스턴스 데이터를 GPU로 올린 바이트 수입니다. 패스마다 올리므로 모든 패스를 합산합니다.
         */
        extern Core::FStat BatUploadBytes;
    }

}
