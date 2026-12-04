/**
 * @file FCrowdDebugBoxes.h
 * @brief 박스 테스트용 그리기 연결입니다. 사람 위치에 큐브 액터를 놓습니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdAgents.h"
#include "CoreUObject/TObjectRef.h"

namespace Engine {

    class AActor;
    class UWorld;

    /**
     * @brief 군중 데이터를 큐브 액터로 보여 줍니다. 움직임을 눈으로 보기 위한 임시 그리기 연결입니다.
     * @details UE Mass의 Representation 자리입니다. 렌더링 팀원의 인스턴싱(BAT)이 준비되면 이 클래스만 바꿉니다.
     *          큐브는 같은 메시라 엔진의 자동 인스턴싱을 받습니다. 그래도 액터라서 최대 수를 둡니다.
     */
    class FCrowdDebugBoxes {
    public:
        /**
         * @brief 큐브 수를 사람 수에 맞추고 위치·방향을 옮깁니다.
         * @param[in] World 플레이 중인 월드입니다.
         * @param[in] Agents 군중 데이터입니다.
         * @param[in] MaxBoxes 그릴 최대 인원입니다.
         */
        void Sync(Engine::UWorld& World, const Engine::FCrowdAgents& Agents, Uint32 MaxBoxes);

        /**
         * @brief 큐브를 모두 지웁니다.
         * @param[in] World 큐브를 만든 월드입니다.
         */
        void Clear(Engine::UWorld& World);

        /**
         * @brief 큐브를 지우지 않고 목록만 비웁니다. 월드가 이미 정리 중일 때 씁니다.
         */
        void Forget();

        /** @brief 지금 놓인 큐브 수입니다. */
        Uint32 Num() const;

    private:
        Core::TArray<CoreUObject::TObjectRef<Engine::AActor>> mBoxes{}; ///< 큐브 액터 참조. 번호 i는 사람 i를 그립니다
        Uint32 mSerial{};                                                 ///< 큐브 이름 일련번호
    };

}
