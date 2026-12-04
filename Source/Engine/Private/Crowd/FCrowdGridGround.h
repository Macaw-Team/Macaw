/**
 * @file FCrowdGridGround.h
 * @brief 팀원의 격자 데이터(Escape.grid.json)를 읽어 군중의 질문에 답합니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/Crowd/ICrowdGround.h"

#include <filesystem>

namespace Engine {

    /**
     * @brief 격자 데이터 파일을 표로 옮겨 두고 군중의 질문에 답하는 클래스입니다.
     * @details 칸 종류(S, F, T, X …)는 이 클래스 안에서만 씁니다.
     *          시작할 때 파일을 한 번 굽고, 게임 중 명령을 놓거나 다리가 펴지면 그 칸만 고칩니다.
     *          난간 자동 꺾기도 여기서 방향 명령으로 바꿔 줍니다.
     */
    class FCrowdGridGround final : public Engine::ICrowdGround {
    public:
        /**
         * @brief 격자 데이터 파일을 읽어 칸 표를 만듭니다.
         * @param[in] Path 파일 경로입니다.
         * @param[out] Error 실패 원인입니다.
         * @return 읽었으면 true입니다.
         */
        bool Load(const std::filesystem::path& Path, Core::FString& Error);

        Engine::FCrowdCell FindCell(float X, float Y) const override;
        bool IsWalkable(float X, float Y) const override;
        float GetGroundHeight(float X, float Y) const override;
        Uint8 GetBlockedEdges(const Engine::FCrowdCell& Cell) const override;
        Engine::FCrowdCellInfo GetCellInfo(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading) const override;
        Core::TArray<Engine::FCrowdCell> GetSpawnCells() const override;
        float GetLowestHeight() const override;

        /**
         * @brief 칸에 명령을 놓거나 지웁니다. 게임 로직(플레이어의 명령 배치)이 부릅니다.
         * @return 칸이 있으면 true입니다.
         */
        bool SetCommand(Int32 X, Int32 Y, Engine::ECrowdCommand Command);

        /**
         * @brief 스위치 다리(K) 칸을 펴거나 접습니다. 게임 로직이 부릅니다.
         * @return 다리 칸이면 true입니다.
         */
        bool SetBridgeOpen(Int32 X, Int32 Y, bool Open);

        /**
         * @brief 앞이 난간이고 양옆이 다 열렸을 때 오른쪽으로 꺾을지 정합니다. 팀이 정할 값이라 변수로 둡니다.
         */
        void SetPreferRightTurn(bool PreferRight);

        /** @brief 칸 한 변의 길이(m)입니다. */
        float GetCellSize() const;

        /** @brief 읽은 칸 수입니다. */
        Uint32 GetCellCount() const;

    private:
        /** @brief 칸 하나의 데이터입니다. mType이 0이면 칸이 없는 자리입니다. */
        struct FCellData {
            char mType{};                                                ///< 격자 데이터의 종류 문자
            float mHeight{};                                             ///< 바닥 윗면 높이. 오르막은 들어오는 쪽 높이
            float mRise{};                                               ///< 오르막이 칸을 지나며 오르는 높이
            Engine::ECrowdHeading mRiseHeading{Engine::ECrowdHeading::North}; ///< 오르막이 오르는 방향
            Uint8 mBlocked{};                                            ///< 난간으로 막힌 변 비트
            Engine::ECrowdCommand mCommand{Engine::ECrowdCommand::None}; ///< 플레이어가 놓은 명령
            bool mBridgeOpen{};                                          ///< 다리 칸이 펴졌는지
        };

        /** @brief 칸 번호의 데이터를 찾습니다. 표 밖이면 nullptr입니다. */
        const FCellData* Find(Int32 X, Int32 Y) const;
        FCellData* Find(Int32 X, Int32 Y);

        /** @brief 칸 종류가 걸을 수 있는 종류인지 봅니다. */
        static bool IsWalkableCell(const FCellData& Cell);

        /** @brief 칸 번호로 칸 모양을 만듭니다. */
        Engine::FCrowdCell MakeCell(Int32 X, Int32 Y) const;

    private:
        float mCellSize{5.0f};          ///< 칸 한 변(m)
        float mOriginX{};               ///< 격자 원점 X
        float mOriginY{};               ///< 격자 원점 Y
        Int32 mMinX{};                  ///< 표의 가장 작은 칸 X 번호
        Int32 mMinY{};                  ///< 표의 가장 작은 칸 Y 번호
        Int32 mWidth{};                 ///< 표의 가로 칸 수
        Int32 mHeight{};                ///< 표의 세로 칸 수
        float mLowestHeight{};          ///< 가장 낮은 바닥 높이
        bool mPreferRight{true};        ///< 양옆이 다 열렸을 때 오른쪽 우선
        Uint32 mCellCount{};            ///< 읽은 칸 수
        Core::TArray<FCellData> mCells{}; ///< mWidth × mHeight 칸 표
    };

}
