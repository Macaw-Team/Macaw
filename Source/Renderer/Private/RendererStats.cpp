/**
 * @file RendererStats.cpp
 * @brief 렌더링과 그림자 패스의 드로·바인딩·메모리 통계 항목입니다.
 * @ingroup Renderer
 */

#include "RendererStats.h"

namespace Renderer {

    /**
     * @brief 렌더링과 그림자 패스의 드로·바인딩·메모리 통계 항목입니다.
     */
    namespace RendererStats {
        Core::FStat Triangles{"render", "Scene/editor triangles"};
        Core::FStat PipelineBinds{"render", "Mesh pipeline binds"};
        Core::FStat MaterialBinds{"render", "Mesh material binds"};
        Core::FStat MeshBinds{"render", "Mesh buffer binds"};
        Core::FStat ShadowMaps{"shadow", "Shadow maps (sum of views)"};
        Core::FStat ShadowDrawCalls{"shadow", "Shadow draw calls"};
        Core::FStat ShadowReducedLights{"shadow", "Reduced lights (sum of views)"};
        Core::FStat ShadowDroppedLights{"shadow", "Unallocated lights (sum of views)"};
        Core::FStat ShadowSkippedLights{"shadow", "Skipped lights (sum of views)"};
        Core::FStat ShadowCachedTiles{"shadow", "Cached tiles (sum of views)"};
        Core::FStat ShadowAtlasBytes{"shadow", "Atlas resources (last view)", Core::EStatUnit::Bytes, Core::EStatMode::Gauge};
        Core::FStat ShadowAllocatedBytes{"shadow", "Allocated tiles (last view)", Core::EStatUnit::Bytes, Core::EStatMode::Gauge};
        Core::FStat DirectionalLights{"shadow", "Directional lights (sum of views)"};
        Core::FStat PointLights{"shadow", "Point lights (sum of views)"};
        Core::FStat SpotLights{"shadow", "Spot lights (sum of views)"};
        Core::FStat SkinUploadTime{"skinning", "Skin upload CPU (inclusive)", Core::EStatUnit::Milliseconds};
        Core::FStat SkinUploads{"skinning", "Skin uploads"};
        Core::FStat SkinUploadBytes{"skinning", "Skin upload bytes", Core::EStatUnit::Bytes};
        Core::FStat MeshCommandBuildTime{"skinning", "Mesh command build CPU (cull+sort, sum of passes)", Core::EStatUnit::Milliseconds};
        Core::FStat BatInstances{"crowd", "BAT instances drawn (main view)"};
        Core::FStat BatDrawCalls{"crowd", "BAT draw calls (main view)"};
        Core::FStat BatTriangles{"crowd", "BAT triangles (main view)"};
        Core::FStat BatShadowInstances{"crowd", "BAT instances drawn (shadow, sum of views)"};
        Core::FStat BatShadowDrawCalls{"crowd", "BAT draw calls (shadow, sum of views)"};
        Core::FStat BatUploadBytes{"crowd", "BAT instance upload bytes (all passes)", Core::EStatUnit::Bytes};
    }

}
