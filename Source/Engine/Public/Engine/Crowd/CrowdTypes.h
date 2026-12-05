/**
 * @file CrowdTypes.h
 * @brief 군중 제어가 칸 쪽과 주고받는 명령, 상태, 방향, 칸 정보를 정의합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"

namespace Engine {

    /**
     * @brief 칸에 놓인 명령입니다. 칸 쪽은 명령만 주고, 명령을 어떤 상태 전환으로 바꿀지는 군중이 정합니다.
     * @details 방향 명령은 동서남북 절대 방향입니다. 이미 그 방향으로 가는 사람에게는 아무 일도 없어서,
     *          2칸 폭 길에서 옆 칸 명령을 한 번 더 받아 다시 꺾이는 일이 없습니다.
     */
    enum class ECrowdCommand : Uint8 {
        None,   ///< 명령 없음. 가던 방향을 유지합니다.
        East,   ///< 동쪽(+X)으로 갑니다.
        North,  ///< 북쪽(+Y)으로 갑니다.
        West,   ///< 서쪽(-X)으로 갑니다.
        South,  ///< 남쪽(-Y)으로 갑니다.
        Jump,     ///< 진행 방향으로 포물선을 그리며 1칸을 건너뜁니다 (mJumpDistanceCells칸 앞에 내려앉음)
        HighJump  ///< 진행 방향으로 더 높고 길게 뛰어 2칸을 건너뜁니다 (mHighJumpDistanceCells칸 앞에 내려앉음)
    };

    /**
     * @brief 사람 한 명의 상태입니다. 사람마다 상태 번호 하나를 배열에 두고 모두 같은 규칙으로 바꿉니다.
     */
    enum class ECrowdAgentState : Uint8 {
        Walk,     ///< 걷기
        Blocked,     ///< 앞이 막혀 거의 멈춰 선 걷기 대기
        StairsUp,    ///< 계단을 오르는 중. 계단 칸에서 오르는 방향으로 걸을 때입니다
        StairsDown,  ///< 계단을 내려가는 중. 계단 칸에서 내려가는 방향으로 걸을 때입니다
        Jump,        ///< 점프 중. 공중에서 포물선을 그리고, 착지할 바닥에 닿으면 걷기로 돌아갑니다
        Fall      ///< 바닥이 없어 떨어지는 중
    };

    /**
     * @brief 표식(Tag)이 붙은 사람이 군중에서 사라진 결과입니다.
     */
    enum class ECrowdTagOutcome : Uint8 {
        None,     ///< 아직 사라지지 않았거나 그런 표식이 없음
        Arrived,  ///< 출구에 도착해 사라짐
        Fell      ///< 떨어져 사라짐
    };

    /**
     * @brief 진행 방향 4개입니다. 격자 액터(AEscapeGrid)의 동서남북과 같습니다.
     * @note East = +X, North = +Y입니다. 엔진은 UE처럼 왼손 좌표계라 +X를 볼 때 +Y가 오른쪽입니다(FCrowdBench의 Right 계산과 같음).
     */
    enum class ECrowdHeading : Uint8 {
        East,
        North,
        West,
        South
    };

    /**
     * @brief 칸의 막힌 변을 나타내는 비트입니다.
     */
    namespace CrowdEdge {
        inline constexpr Uint8 East{1u << 0};
        inline constexpr Uint8 North{1u << 1};
        inline constexpr Uint8 West{1u << 2};
        inline constexpr Uint8 South{1u << 3};
    }

    /**
     * @brief 위치가 속한 칸의 번호와 모양입니다. 질문 ① "이 위치는 몇 번 칸인가"의 답입니다.
     */
    struct FCrowdCell {
        Int32 mX{};          ///< 칸 X 번호
        Int32 mY{};          ///< 칸 Y 번호
        Int32 mZ{};          ///< 칸 층 번호. 층이 하나인 격자는 0입니다
        float mCenterX{};    ///< 칸 중심의 월드 X
        float mCenterY{};    ///< 칸 중심의 월드 Y
        float mCenterZ{};    ///< 칸 중심의 바닥 높이(월드 Z)
        float mHalfSize{};   ///< 칸 한 변의 절반 길이(m)
        bool mExists{};      ///< 걸을 수 있는 칸이면 true입니다. 맵 밖이나 빈 칸이면 false입니다.
        bool mStairs{};      ///< 계단 칸이면 true입니다
        Engine::ECrowdHeading mRiseHeading{Engine::ECrowdHeading::North}; ///< 계단이 올라가는 방향. mStairs일 때만 뜻이 있습니다
        float mFlowX{};      ///< 컨베이어가 이 칸 위의 사람을 미는 속도의 X 성분(m/s). 컨베이어가 없으면 0
        float mFlowY{};      ///< 컨베이어가 이 칸 위의 사람을 미는 속도의 Y 성분(m/s). 컨베이어가 없으면 0
    };

    /**
     * @brief 칸에 들어설 때 한 번 받는 정보입니다.
     */
    struct FCrowdCellInfo {
        Engine::ECrowdCommand mCommand{Engine::ECrowdCommand::None}; ///< 이 칸의 명령 (난간 자동 꺾기도 방향 명령으로 옵니다)
        bool mExit{};                                                ///< 출구 칸이면 true입니다
    };

    /**
     * @brief 표식이 붙은 사람(VIP 합류 인원) 한 명의 지금 모습입니다. 그 사람을 따로 그리는 액터가 매 프레임 읽습니다.
     */
    struct FCrowdAgentSnapshot {
        float mX{};                                                  ///< 발 위치 X
        float mY{};                                                  ///< 발 위치 Y
        float mZ{};                                                  ///< 발 위치 Z
        float mYaw{};                                                ///< 바라보는 방향(라디안). +X에서 +Y로 도는 방향이 양수
        float mSpeed{};                                              ///< 지금 수평 속도(m/s)
        Engine::ECrowdAgentState mState{Engine::ECrowdAgentState::Walk}; ///< 상태
    };

    /**
     * @brief 진행 방향 계산을 묶습니다.
     */
    namespace CrowdHeading {

        /** @brief 방향의 X 성분입니다. */
        inline float DirX(Engine::ECrowdHeading Heading) {
            constexpr float Values[]{1.0f, 0.0f, -1.0f, 0.0f};
            return Values[static_cast<Uint8>(Heading) & 3u];
        }

        /** @brief 방향의 Y 성분입니다. */
        inline float DirY(Engine::ECrowdHeading Heading) {
            constexpr float Values[]{0.0f, 1.0f, 0.0f, -1.0f};
            return Values[static_cast<Uint8>(Heading) & 3u];
        }

        /** @brief 오른쪽으로 90도 꺾은 방향입니다. 왼손 좌표계에서 E의 오른쪽은 N입니다. */
        inline Engine::ECrowdHeading Right(Engine::ECrowdHeading Heading) {
            return static_cast<Engine::ECrowdHeading>((static_cast<Uint8>(Heading) + 1u) & 3u);
        }

        /** @brief 왼쪽으로 90도 꺾은 방향입니다. */
        inline Engine::ECrowdHeading Left(Engine::ECrowdHeading Heading) {
            return static_cast<Engine::ECrowdHeading>((static_cast<Uint8>(Heading) + 3u) & 3u);
        }

        /** @brief 반대 방향입니다. */
        inline Engine::ECrowdHeading Back(Engine::ECrowdHeading Heading) {
            return static_cast<Engine::ECrowdHeading>((static_cast<Uint8>(Heading) + 2u) & 3u);
        }

        /** @brief 이 방향 앞쪽에 있는 칸의 변 비트입니다. */
        inline Uint8 Edge(Engine::ECrowdHeading Heading) {
            return static_cast<Uint8>(1u << (static_cast<Uint8>(Heading) & 3u));
        }

        /**
         * @brief 방향 명령을 진행 방향으로 바꿉니다.
         * @return 방향 명령이면 true입니다. None과 Jump는 false입니다.
         */
        inline bool FromCommand(Engine::ECrowdCommand Command, Engine::ECrowdHeading& Heading) {
            switch (Command) {
            case Engine::ECrowdCommand::East: Heading = Engine::ECrowdHeading::East; return true;
            case Engine::ECrowdCommand::North: Heading = Engine::ECrowdHeading::North; return true;
            case Engine::ECrowdCommand::West: Heading = Engine::ECrowdHeading::West; return true;
            case Engine::ECrowdCommand::South: Heading = Engine::ECrowdHeading::South; return true;
            default: return false;
            }
        }

        /** @brief 진행 방향을 같은 방향의 명령으로 바꿉니다. */
        inline Engine::ECrowdCommand ToCommand(Engine::ECrowdHeading Heading) {
            constexpr Engine::ECrowdCommand Values[]{Engine::ECrowdCommand::East, Engine::ECrowdCommand::North, Engine::ECrowdCommand::West, Engine::ECrowdCommand::South};
            return Values[static_cast<Uint8>(Heading) & 3u];
        }

        /** @brief 방향의 월드 yaw(라디안)입니다. +X에서 +Y로 도는 방향이 양수입니다. */
        inline float Yaw(Engine::ECrowdHeading Heading) {
            constexpr float HalfPi{1.57079632679f};
            return HalfPi * static_cast<float>(static_cast<Uint8>(Heading) & 3u);
        }
    }

}
