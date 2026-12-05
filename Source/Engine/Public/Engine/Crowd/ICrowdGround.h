/**
 * @file ICrowdGround.h
 * @brief 군중이 칸 쪽에 묻는 질문 4개와 명령을 선언합니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/Crowd/CrowdTypes.h"

namespace Engine {

    /**
     * @brief 군중과 칸 쪽을 잇는 인터페이스입니다.
     * @details 군중은 격자의 칸 종류(벽, 계단, 화살표 …)를 직접 모르고 이 질문들만 합니다.
     *          구멍, 맵 밖, 접힌 다리는 모두 IsWalkable()의 "아니오" 하나로 보입니다.
     *          칸이 사람에게 보내지 않고, 사람이 자기 위치로 읽어 갑니다.
     */
    class ICrowdGround {
    public:
        virtual ~ICrowdGround() = default;

        /**
         * @brief 질문 ①: 이 위치는 몇 번 칸인가.
         * @param[in] X 월드 X입니다.
         * @param[in] Y 월드 Y입니다.
         * @param[in] Z 발 높이(월드 Z)입니다. 층이 겹친 격자에서 몇 층인지 가릅니다. 층이 하나인 격자는 무시합니다.
         * @return 칸 번호와 중심, 크기입니다. 맵 밖이어도 번호는 채웁니다.
         */
        virtual Engine::FCrowdCell FindCell(float X, float Y, float Z) const = 0;

        /**
         * @brief 질문 ②: 이 위치를 걸을 수 있나.
         * @return 아니면 군중은 그 사람을 낙하 상태로 바꿉니다.
         */
        virtual bool IsWalkable(float X, float Y, float Z) const = 0;

        /**
         * @brief 질문 ③: 이 위치의 바닥 높이는.
         * @return 바닥 윗면의 월드 Z입니다. 오르막은 위치마다 다릅니다.
         */
        virtual float GetGroundHeight(float X, float Y, float Z) const = 0;

        /**
         * @brief 질문: 이 위치가 지형(벽·블록) 안인가. 점프·낙하로 공중에 뜬 사람이 벽을 뚫고 지나가지 않게 막을 때 씁니다.
         * @return 막힌 칸 안이거나, 발이 그 칸 바닥 윗면보다 아래(옆면에 박힘)거나, 맵 밖(둘레 벽)이면 true입니다.
         */
        virtual bool IsInsideTerrain(float X, float Y, float Z) const = 0;

        /**
         * @brief 질문 ④: 이 칸의 어느 변이 막혔나.
         * @return CrowdEdge 비트의 조합입니다. 군중은 그쪽으로 가려는 움직임을 지웁니다.
         */
        virtual Uint8 GetBlockedEdges(const Engine::FCrowdCell& Cell) const = 0;

        /**
         * @brief 명령: 칸에 들어설 때 한 번 받습니다.
         * @param[in] Cell 들어선 칸입니다.
         * @param[in] Heading 들어설 때의 진행 방향입니다. 난간 자동 꺾기를 방향 명령으로 바꿀 때 씁니다.
         */
        virtual Engine::FCrowdCellInfo GetCellInfo(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading) const = 0;

        /**
         * @brief 사람을 만들 칸 목록입니다. 시작할 때 한 번 묻습니다.
         */
        virtual Core::TArray<Engine::FCrowdCell> GetSpawnCells() const = 0;

        /**
         * @brief 가장 낮은 바닥 높이입니다. 이보다 한참 아래로 떨어진 사람을 지울 때 씁니다.
         */
        virtual float GetLowestHeight() const = 0;
    };

}
