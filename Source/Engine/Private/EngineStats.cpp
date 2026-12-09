/**
 * @file EngineStats.cpp
 * @brief 엔진·월드 처리의 시간과 개수를 측정하는 통계 항목입니다.
 * @ingroup Engine
 */

#include "Engine/EngineStats.h"

namespace Engine {

    /**
     * @brief 엔진·월드 처리의 시간과 개수를 측정하는 통계 항목입니다.
     */
    namespace EngineStats {
        Core::FStat EngineTick{"unit", "Engine tick CPU", Core::EStatUnit::Milliseconds};
        Core::FStat Synchronize{"unit", "Scene synchronization CPU", Core::EStatUnit::Milliseconds};
        Core::FStat WorldTick{"world", "World tick CPU (inclusive)", Core::EStatUnit::Milliseconds};
        Core::FStat RenderUpdates{"world", "Render updates CPU", Core::EStatUnit::Milliseconds};
        Core::FStat Raycast{"world", "Raycast CPU", Core::EStatUnit::Milliseconds};
        Core::FStat ActorTicks{"game", "Actor ticks"};
        Core::FStat ComponentTicks{"game", "Component ticks"};
        Core::FStat WorldTicks{"game", "World ticks"};
        Core::FStat Worlds{"scene", "Worlds (engine)", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat Actors{"scene", "Actors (engine worlds)", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat Components{"scene", "Components (engine worlds)", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat AnimEvaluate{"skinning", "TickAnimation CPU (evaluate + pose apply)", Core::EStatUnit::Milliseconds};
        Core::FStat AnimEvaluations{"skinning", "Anim evaluations"};
        Core::FStat ProxyRebuilds{"skinning", "Proxy rebuilds"};
        Core::FStat ProxyRebuildTime{"skinning", "Proxy rebuild CPU (inclusive)", Core::EStatUnit::Milliseconds};
        Core::FStat TransformUpdates{"skinning", "Transform-only updates"};
        Core::FStat TransformUpdateTime{"skinning", "Transform-only update CPU", Core::EStatUnit::Milliseconds};
        Core::FStat PoseUpdates{"skinning", "Pose-only updates"};
        Core::FStat PoseUpdateTime{"skinning", "Pose-only update CPU (inclusive)", Core::EStatUnit::Milliseconds};
        Core::FStat SkeletalBoundsTime{"skinning", "Skeletal bounds CPU (nested)", Core::EStatUnit::Milliseconds};
        Core::FStat CrowdAgents{"crowd", "Crowd agents (simulated)", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat CrowdSimulation{"crowd", "Crowd simulation CPU", Core::EStatUnit::Milliseconds};
        Core::FStat BatSync{"crowd", "BAT sync CPU (clip select + instance build)", Core::EStatUnit::Milliseconds};
        Core::FStat BatAgents{"crowd", "BAT instances submitted", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat BatBlending{"crowd", "BAT instances crossfading", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat BatBatches{"crowd", "BAT batches in use (character types)", Core::EStatUnit::Count, Core::EStatMode::Gauge};
        Core::FStat SharedGeometry{"memory", "Shared CPU meshes", Core::EStatUnit::Bytes, Core::EStatMode::Gauge};
    }

}
