/**
 * @file FCrowdDebugBoxes.cpp
 * @brief 박스 테스트용 그리기 연결입니다. 사람 위치에 큐브 액터를 놓습니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdDebugBoxes.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "Engine/AActor.h"
#include "Engine/AStaticMeshActor.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <string>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 값입니다. */
    namespace {
        constexpr const char* BoxPrefix{"CrowdBox_"};
        constexpr float BoxWidth{0.5f};    ///< 어깨 너비(m)
        constexpr float BoxDepth{0.3f};    ///< 몸 두께(m)
        constexpr float BoxHeight{1.7f};   ///< 키(m)
    }

    void FCrowdDebugBoxes::Sync(Engine::UWorld& World, const Engine::FCrowdAgents& Agents, Uint32 MaxBoxes) {
        const Uint32 Target{std::min(Agents.Num(), MaxBoxes)};

        // 사람 수가 늘면 큐브를 더 만듭니다.
        while (mBoxes.size() < Target) {
            Engine::AStaticMeshActor* Box{World.SpawnPrimitive(Engine::EPrimitiveType::Cube)};

            if (Box == nullptr) {
                break;
            }

            // 큐브끼리, 플레이어와 부딪히지 않게 충돌을 끕니다. 군중은 물리를 쓰지 않습니다.
            Box->GetStaticMeshComponent()->SetCollisionEnabled(false);
            Box->SetName(std::string{BoxPrefix} + std::to_string(++mSerial));
            mBoxes.push_back(CoreUObject::MakeObjectRef<Engine::AActor>(Box));
        }

        // 사람 수가 줄면 남는 큐브를 지웁니다.
        while (mBoxes.size() > Target) {
            World.DestroyActor(mBoxes.back());
            mBoxes.pop_back();
        }

        const FVector UpAxis{0.0f, 0.0f, 1.0f};
        const FVector Scale{BoxDepth, BoxWidth, BoxHeight};

        for (Uint32 Index{}; Index < static_cast<Uint32>(mBoxes.size()); ++Index) {
            Engine::AActor* Box{mBoxes[Index].Get()};

            if (Box == nullptr) {
                continue;
            }

            // 큐브 원점은 가운데라서 키의 절반만큼 올립니다. 큐브의 X축이 바라보는 방향입니다.
            const FVector Location{Agents.mPosX[Index], Agents.mPosY[Index], Agents.mPosZ[Index] + BoxHeight * 0.5f};
            Box->SetActorTransform(FTransform{Location, FQuat{UpAxis, Agents.mYaw[Index]}, Scale});
        }
    }

    void FCrowdDebugBoxes::Clear(Engine::UWorld& World) {
        for (const auto& Box : mBoxes) {
            World.DestroyActor(Box);
        }

        mBoxes.clear();
    }

    void FCrowdDebugBoxes::Forget() {
        mBoxes.clear();
    }

    Uint32 FCrowdDebugBoxes::Num() const {
        return static_cast<Uint32>(mBoxes.size());
    }

}
