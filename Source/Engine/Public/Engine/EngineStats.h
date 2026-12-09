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

        /**
         * @brief 시뮬레이션 중인 군중 수입니다. BAT로 그리는 수와 달리 VIP 같은 표식 에이전트도 포함합니다.
         */
        extern Core::FStat CrowdAgents;

        /**
         * @brief 군중 시뮬레이션 CPU 시간입니다. 처리 단계 합계이며 그리기 연결(BAT 동기화)은 포함하지 않습니다.
         */
        extern Core::FStat CrowdSimulation;

        /**
         * @brief BAT 동기화 CPU 시간입니다. 클립 선택, 크로스페이드 계산, 인스턴스 목록 생성과 월드 전달을 포함합니다.
         */
        extern Core::FStat BatSync;

        /**
         * @brief 이번 프레임에 BAT 인스턴스로 만들어 월드에 넘긴 수입니다. 화면 밖 선별은 렌더러에서 일어나므로 그리는 수는 render 쪽 통계를 봅니다.
         */
        extern Core::FStat BatAgents;

        /**
         * @brief 클립 전환 크로스페이드 중이라 BAT 텍셀을 두 배 읽는 인스턴스 수입니다.
         */
        extern Core::FStat BatBlending;

        /**
         * @brief 인스턴스가 하나 이상 있는 BAT 배치 수입니다. 캐릭터 종류 수이며 같은 수만큼 드로가 갈라집니다.
         */
        extern Core::FStat BatBatches;

    }

}
