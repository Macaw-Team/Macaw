/**
 * @file EngineStats.h
 * @brief 엔진·월드 처리의 시간과 개수를 측정하는 통계 항목입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Stats.h"

namespace Engine {

    namespace EngineStats {
        /**
         * @brief 엔진 Tick 처리 시간를 측정하는 통계 항목입니다.
         */
        extern Core::FStat EngineTick;

        /**
         * @brief 월드 렌더 장면 동기화 시간를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Synchronize;

        /**
         * @brief 월드 Tick 처리 시간를 측정하는 통계 항목입니다.
         */
        extern Core::FStat WorldTick;

        /**
         * @brief 프리미티브 렌더 갱신 처리 시간를 측정하는 통계 항목입니다.
         */
        extern Core::FStat RenderUpdates;

        /**
         * @brief 월드 레이캐스트 처리 시간를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Raycast;

        /**
         * @brief 호출한 액터 Tick 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ActorTicks;

        /**
         * @brief 호출한 컴포넌트 Tick 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat ComponentTicks;

        /**
         * @brief 호출한 월드 Tick 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat WorldTicks;

        /**
         * @brief 엔진에 등록된 월드 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Worlds;

        /**
         * @brief 등록 월드의 액터 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Actors;

        /**
         * @brief 등록 월드의 컴포넌트 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat Components;

        /**
         * @brief 공유 CPU 메시 지오메트리의 바이트 수를 측정하는 통계 항목입니다.
         */
        extern Core::FStat SharedGeometry;

        /**
         * @brief 스켈레탈 메시 TickAnimation CPU 시간입니다. 애니메이션 평가와 포즈 적용(스키닝 행렬 계산)을 포함하며 컴포넌트마다 합산합니다.
         */
        extern Core::FStat AnimEvaluate;

        /**
         * @brief 스켈레탈 애니메이션 평가를 수행한 컴포넌트 수입니다.
         */
        extern Core::FStat AnimEvaluations;

        /**
         * @brief 씬 프록시 전체 재생성(CreateSceneProxy + AddPrimitive) 횟수입니다.
         */
        extern Core::FStat ProxyRebuilds;

        /**
         * @brief 씬 프록시 전체 재생성 CPU 시간입니다. 스키닝 업로드를 포함합니다.
         */
        extern Core::FStat ProxyRebuildTime;

        /**
         * @brief 변환 전용 갱신(UpdatePrimitiveTransform) 횟수입니다.
         */
        extern Core::FStat TransformUpdates;

        /**
         * @brief 변환 전용 갱신 CPU 시간입니다. 월드 경계 계산을 포함합니다.
         */
        extern Core::FStat TransformUpdateTime;

        /**
         * @brief 포즈 전용 갱신(UpdateSkeletalPose) 횟수입니다. 프록시를 다시 만들지 않고 스키닝 행렬만 바꾼 횟수입니다.
         */
        extern Core::FStat PoseUpdates;

        /**
         * @brief 포즈 전용 갱신 CPU 시간입니다. 월드 경계 계산과 스키닝 업로드를 포함합니다.
         */
        extern Core::FStat PoseUpdateTime;

        /**
         * @brief 스켈레탈 메시 월드 경계 계산 CPU 시간입니다. 프록시 재생성과 포즈 전용 갱신 양쪽에서 호출되어 여기에 중첩됩니다.
         */
        extern Core::FStat SkeletalBoundsTime;

    }

}
