/**
 * @file FCrowdEscapeGround.h
 * @brief 팀원의 격자 액터(AEscapeGrid)로 군중의 질문에 답합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Engine/Crowd/ICrowdGround.h"

namespace Engine {

    class AEscapeGrid;
    struct FEscapeCellIndex;
    struct FEscapeGridCell;

    /**
     * @brief 골 볼륨 하나의 월드 범위입니다. 이 안에 바닥 중심이 있는 칸이 출구입니다.
     */
    struct FCrowdGoalBox {
        float mMinX{};
        float mMinY{};
        float mMinZ{};
        float mMaxX{};
        float mMaxY{};
        float mMaxZ{};
    };

    /**
     * @brief AEscapeGrid를 군중의 질문 창구(ICrowdGround)로 바꿔 주는 어댑터입니다.
     * @details 군중 본체는 그대로 두고, 이 클래스만 격자 액터를 압니다.
     *          - 칸·높이·걸을 수 있는지: 격자의 WorldToCell, GetFloorHeight와 같은 계산을 구운 칸 표(mCells)로 합니다. 층이 겹쳐도 발 높이로 가립니다.
     *            5000명이 프레임마다 여러 번 묻는 질문이라, 격자 함수를 여러 번 부르는 대신 배열 하나에서 꺼냅니다.
     *          - 막힌 변: 격자의 QueryNeighborhood가 "벽"이라고 답한 이웃 쪽 변입니다. 계단 옆면도 벽으로 옵니다.
     *            벽은 게임 중에 바뀌지 않으므로 격자가 칸을 다 만든 뒤 한 번 구워 둡니다.
     *          - 명령: 플레이어가 놓은 명령은 매번 격자에서 읽습니다. 게임 중에 놓고 지우는 것이 바로 보입니다.
     *          격자는 자기 BeginPlay에서 칸을 만들므로, 칸이 생길 때까지 IsReady()가 false입니다.
     */
    class FCrowdEscapeGround final : public Engine::ICrowdGround {
    public:
        /**
         * @param[in] SpawnLocation 스포너 위치입니다. 이 위치의 칸과 반경 안의 칸에서 사람이 생깁니다.
         * @param[in] SpawnRadius 사람을 만들 칸을 고르는 수평 반경(m)입니다. 0이면 스포너가 선 칸만 씁니다.
         */
        FCrowdEscapeGround(const FVector& SpawnLocation, float SpawnRadius);

        /**
         * @brief 이번 프레임의 격자를 붙입니다. 매 프레임 부릅니다.
         * @details 격자가 바뀌었거나 칸을 처음 만들었으면 막힌 변과 출구 표를 다시 굽습니다.
         *          격자가 없어지면 준비 안 됨으로 돌아갑니다. 지워진 액터를 붙잡고 있지 않기 위해서입니다.
         * @param[in] Grid 월드의 격자 액터입니다. 없으면 nullptr입니다.
         * @param[in] Goals 골 볼륨 범위입니다. 표를 구울 때만 씁니다.
         * @return 이번 호출로 처음 준비되었으면 true입니다.
         */
        bool Bind(const Engine::AEscapeGrid* Grid, const Core::TArray<Engine::FCrowdGoalBox>& Goals);

        /** @brief 격자에 칸이 있고 표를 구웠으면 true입니다. */
        bool IsReady() const;

        /** @brief 표를 다시 구워야 하는지 봅니다. 골 볼륨을 모을지 정할 때 씁니다. */
        bool NeedsPrepare(const Engine::AEscapeGrid* Grid) const;

        Engine::FCrowdCell FindCell(float X, float Y, float Z) const override;
        bool IsWalkable(float X, float Y, float Z) const override;
        float GetGroundHeight(float X, float Y, float Z) const override;
        Uint8 GetBlockedEdges(const Engine::FCrowdCell& Cell) const override;
        Engine::FCrowdCellInfo GetCellInfo(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading) const override;
        Core::TArray<Engine::FCrowdCell> GetSpawnCells() const override;

        /**
         * @brief 스포너 하나의 생성 칸 목록입니다. 스포너가 여러 개면 스포너마다 부릅니다.
         * @param[in] Location 스포너 위치입니다. 바닥보다 떠 있으면 아래로 내려가며 처음 만나는 바닥 칸을 씁니다.
         * @param[in] Radius 생성 칸을 고르는 수평 반경(m)입니다. 0이면 스포너가 선 칸만 씁니다.
         */
        Core::TArray<Engine::FCrowdCell> GetSpawnCellsAt(const FVector& Location, float Radius) const;
        float GetLowestHeight() const override;

        /**
         * @brief 앞이 벽이고 양옆이 다 열렸을 때 오른쪽으로 꺾을지 정합니다. 팀이 정할 값이라 변수로 둡니다.
         */
        void SetPreferRightTurn(bool PreferRight);

        /** @brief 걸을 수 있는 칸 수입니다. 상태 문자열에 씁니다. */
        Uint32 GetWalkableCount() const;

        /** @brief 출구(골 볼륨 안) 칸 수입니다. 0이면 아무도 도착하지 못합니다. */
        Uint32 GetExitCount() const;

    private:
        /** @brief 칸 번호를 표의 순번으로 바꿉니다. 표 밖이면 false입니다. */
        bool ToIndex(Int32 X, Int32 Y, Int32 Z, std::size_t& OutIndex) const;

        /** @brief 월드 위치가 든 칸 번호입니다. 격자의 WorldToCell에서 아래 칸 보정만 뺀 계산입니다. */
        Engine::FEscapeCellIndex ToCellIndex(float X, float Y, float Z) const;

        /** @brief 구운 표에서 그 칸이 걸을 수 있는지 봅니다. 표 밖이면 false입니다. */
        bool IsWalkableAt(Int32 X, Int32 Y, Int32 Z) const;

        /** @brief 구운 표에서 그 칸의 벽으로 막힌 변 비트(CrowdEdge)입니다. 표 밖이면 0입니다. */
        Uint8 GetBlockedAt(Int32 X, Int32 Y, Int32 Z) const;

        /** @brief 칸 번호로 칸 모양을 만듭니다. */
        Engine::FCrowdCell MakeCell(const Engine::FEscapeCellIndex& Index, bool Valid) const;

        /**
         * @brief 발 위치가 선 칸을 찾습니다. 격자의 WorldToCell에 계단 보정을 더합니다.
         * @details 계단 메시는 계단참처럼 층이 져 있어서, 계단 칸마다 중심에서 잰 경사로 높이를 이으면 칸 경계에서 높이가 끊깁니다.
         *          아래 계단 칸 끝(약 2.0m)에서 위 계단 칸에 들어서면 위 칸 경사가 더 낮게(약 1.6m) 시작해서, 발이 그 층 바닥 아래로 내려가
         *          아래층의 막힌 칸으로 잡히고 떨어집니다. 그래서 막힌 칸이 잡히면 바로 위 칸이 걸을 수 있고 그 바닥이 발과 가까울 때 위 칸으로 봅니다.
         * @return 격자 안의 칸이면 true입니다.
         */
        bool LocateCell(float X, float Y, float Z, Engine::FEscapeCellIndex& OutIndex) const;

        /**
         * @brief 군중 칸에 해당하는 격자 칸을 격자에서 바로 읽습니다.
         * @details 게임 중에 바뀌는 플레이어 명령(mCommand, mDirection)을 읽을 때만 씁니다. 나머지는 모두 구운 표에서 답합니다.
         */
        const Engine::FEscapeGridCell* GetLiveCell(const Engine::FCrowdCell& Cell) const;

        /** @brief 칸에서 Direction 쪽으로 한 칸 간 뒤에도 같은 방향으로 길이 이어지는지 봅니다. 벽 자동 꺾기에서 막다른 쪽을 피할 때 씁니다. */
        bool GoesOn(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Direction) const;

        /** @brief Side 쪽 옆 칸의 뒤(Heading 반대) 변이 열려 있고 그 뒤 칸이 걸을 수 있는지 봅니다. 넓은 곳의 벽과 통로 모퉁이·T자 길을 가를 때 씁니다. */
        bool IsOpenBehind(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Side, Engine::ECrowdHeading Heading) const;

        /**
         * @brief 2칸 폭 이상 길의 모퉁이에서 안쪽 차선이 한 칸 먼저 꺾을 방향을 찾습니다.
         * @details 벽 자동 꺾기는 앞 변이 벽인 칸에서만 일어나서, 2칸 폭 길에서는 안쪽 차선도 바깥 칸까지 가서 꺾고
         *          두 차선이 바깥 한 줄로 합쳐져 병목이 됩니다. 바로 앞 칸이 벽 앞이라 Direction으로 꺾을 칸이고,
         *          이 칸의 Direction 쪽 이웃이 들어오는 길이 아니라 나가는 길의 시작이면, 이 칸에서 미리 꺾어 차선을 지킵니다.
         * @return 미리 꺾어야 하면 true입니다.
         */
        bool FindEarlyTurn(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading, Engine::ECrowdHeading& OutDirection) const;

        /** @brief 막힌 변, 출구, 바닥 모양 표를 굽습니다. */
        void Prepare(const Core::TArray<Engine::FCrowdGoalBox>& Goals);

        /**
         * @brief 칸 하나를 구워 둔 값입니다. 군중이 격자 대신 묻는 칸 정보는 모두 여기 있습니다.
         * @details 바닥 모양(걸을 수 있음, 높이, 계단, 컨베이어), 벽으로 막힌 변, 출구는 격자가 BeginPlay에서 만든 뒤
         *          게임 중에 바뀌지 않으므로 Prepare()에서 한 번 굽습니다. 격자에 직접 묻는 것은 두 가지뿐입니다:
         *          표를 굽는 Prepare()와, 게임 중에 바뀌는 플레이어 명령을 읽는 GetLiveCell()입니다.
         */
        struct FCellData {
            float mHeight{};       ///< 걸을 수 있으면 칸 중심 바닥 높이, 아니면 층 바닥 높이
            float mRise{};         ///< 계단이 칸 한 변을 지나며 오르는 높이(m)
            float mRiseX{};        ///< 계단이 올라가는 방향 X (격자 기준)
            float mRiseY{};        ///< 계단이 올라가는 방향 Y (격자 기준)
            float mFlowX{};        ///< 컨베이어 흐름 X(m/s)
            float mFlowY{};        ///< 컨베이어 흐름 Y(m/s)
            bool mSolid{};         ///< 지형이 칸을 채움
            bool mWalkable{};      ///< 디딜 바닥이 있음
            bool mStairs{};        ///< 격자가 본 계단. 바닥 높이 계산에 씁니다
            bool mCrowdStairs{};   ///< 군중이 쓰는 계단 표시. 올라가는 방향이 동서남북 중 하나일 때만 true
            Engine::ECrowdHeading mRiseHeading{Engine::ECrowdHeading::North}; ///< mCrowdStairs일 때 올라가는 방향
            Uint8 mBlocked{};      ///< 벽으로 막힌 변 비트 (CrowdEdge). 걸을 수 있는 칸에만 굽습니다
            bool mExit{};          ///< 바닥 중심이 골 볼륨 안이면 true
        };

        /** @brief 구운 칸입니다. 격자 밖이면 nullptr입니다. */
        const FCellData* GetCellData(const Engine::FEscapeCellIndex& Index) const;

        /** @brief 칸의 층 바닥 높이입니다. 격자의 GetLayerBottom과 같은 계산입니다. */
        float GetLayerBottom(Int32 Z) const;

        /** @brief 칸 안 (X, Y)의 바닥 높이입니다. 격자의 GetFloorHeight와 같은 계산을 구운 표로 합니다. */
        float GetFloorHeight(const Engine::FEscapeCellIndex& Index, float X, float Y) const;

    private:
        const Engine::AEscapeGrid* mGrid{};     ///< 이번 프레임의 격자. 표를 구운 격자와 같아야 준비된 것입니다
        bool mReady{};                          ///< 표를 구웠는지
        FVector mSpawnLocation{};               ///< 스포너 위치
        float mSpawnRadius{};                   ///< 생성 칸 반경(m)
        bool mPreferRight{true};                ///< 양옆이 다 열렸을 때 오른쪽 우선
        Int32 mWidth{};                         ///< 구울 때의 격자 가로 칸 수
        Int32 mHeight{};                        ///< 구울 때의 격자 세로 칸 수
        Int32 mDepth{};                         ///< 구울 때의 격자 층 수
        Uint32 mWalkableCount{};                ///< 걸을 수 있는 칸 수
        Uint32 mExitCount{};                    ///< 출구 칸 수
        Core::TArray<FCellData> mCells{};       ///< 칸마다 구운 값 (바닥 모양, 막힌 변, 출구). 칸 정보는 격자 대신 여기서 답합니다
        float mOriginX{};                       ///< 구울 때의 격자 원점 X
        float mOriginY{};                       ///< 구울 때의 격자 원점 Y
        float mOriginZ{};                       ///< 구울 때의 격자 원점 Z
        float mCellSize{1.0f};                  ///< 구울 때의 칸 한 변(m)
        float mLayerHeight{1.0f};               ///< 구울 때의 층 높이(m)
        float mMaxStepHeight{};                 ///< 구울 때의 격자 한 걸음 높이(m). 생성 칸을 같은 층으로 묶을 때 씁니다
    };

}
