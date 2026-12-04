/**
 * @file FCrowdProcessors.cpp
 * @brief 군중의 한 프레임을 이루는 8개 처리 단계를 구현합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdProcessors.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 보조 함수입니다. */
    namespace {

        constexpr float Pi{3.14159265358979f};
        constexpr float TwoPi{Pi * 2.0f};
        constexpr float DegreesToRadians{Pi / 180.0f};

        /** @brief 각도를 [-π, π]로 맞춥니다. */
        float WrapAngle(float Angle) {
            Angle = std::fmod(Angle + Pi, TwoPi);
            return Angle < 0.0f ? Angle + Pi : Angle - Pi;
        }

        /** @brief 걷기·막힘 대기 중인 사람인지 봅니다. 땅 위에서 이 단계의 일을 받는 사람입니다. */
        bool IsOnGround(const Engine::FCrowdAgents& Agents, Uint32 Index) {
            const Engine::ECrowdAgentState State{Agents.mState[Index]};
            return Agents.mRemove[Index] == Engine::ECrowdRemoveReason::None && (State == Engine::ECrowdAgentState::Walk || State == Engine::ECrowdAgentState::Blocked);
        }

        /**
         * @brief 칸의 방향 명령을 "대기 중인 회전"으로 바꿉니다.
         * @details 차선을 지키며 꺾게 합니다. 꺾는 쪽(안쪽)에 있는 사람은 칸 중심보다 일찍,
         *          바깥쪽 사람은 늦게 꺾어서 대열이 엇갈리지 않습니다. 뒤로 돌기는 칸 중심에서 돕니다.
         *          이미 명령 방향으로 가는 사람에게는 아무 일도 하지 않습니다.
         */
        void BeginTurn(Engine::FCrowdAgents& Agents, Uint32 Index, const Engine::FCrowdCell& Cell, Engine::ECrowdCommand Command) {
            const Engine::ECrowdHeading Old{Agents.mHeading[Index]};
            Engine::ECrowdHeading Next{Old};

            // None은 할 일이 없고, Jump는 다음 단계에서 구현합니다.
            if (!CrowdHeading::FromCommand(Command, Next) || Next == Old) {
                return;
            }

            float Offset{};

            if (Next != CrowdHeading::Back(Old)) {
                // 꺾는 쪽으로 칸 중심에서 얼마나 떨어져 있나. 양수면 안쪽 차선입니다.
                const float Inner{(Agents.mPosX[Index] - Cell.mCenterX) * CrowdHeading::DirX(Next) + (Agents.mPosY[Index] - Cell.mCenterY) * CrowdHeading::DirY(Next)};
                // 바깥 차선이 칸 끝에서 꺾다가 열린 가장자리 밖으로 밀려나지 않게, 꺾는 지점을 칸 끝에서 1m 안쪽까지로 묶습니다.
                const float Limit{std::max(Cell.mHalfSize - 1.0f, 0.0f)};
                Offset = std::clamp(-Inner, -Limit, Limit);
            }

            // 옛 방향 축 위에서 "칸 중심 + Offset"에 닿으면 꺾습니다.
            Agents.mTurnPoint[Index] = Cell.mCenterX * CrowdHeading::DirX(Old) + Cell.mCenterY * CrowdHeading::DirY(Old) + Offset;
            Agents.mPendingHeading[Index] = Next;
            Agents.mHasPendingTurn[Index] = 1;
        }
    }

    void FCrowdSpawnProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::FCrowdSettings& Settings{Context.mSettings};

        if (Context.mPendingSpawn == 0 || Context.mSpawnCells.empty()) {
            return;
        }

        const Uint32 Room{Settings.mMaxAgents > Agents.Num() ? Settings.mMaxAgents - Agents.Num() : 0u};
        const Uint32 Count{std::min({Context.mPendingSpawn, Settings.mSpawnPerFrame, Room})};

        if (Room == 0) {
            Context.mPendingSpawn = 0;
            return;
        }

        std::uniform_int_distribution<std::size_t> PickCell{0, Context.mSpawnCells.size() - 1};
        std::uniform_real_distribution<float> Signed{-1.0f, 1.0f};
        std::uniform_real_distribution<float> Unit{0.0f, 1.0f};

        for (Uint32 Created{}; Created < Count; ++Created) {
            const Engine::FCrowdCell& Cell{Context.mSpawnCells[PickCell(Context.mRandom)]};
            const float Inset{std::max(Cell.mHalfSize - Settings.mAgentRadius, 0.0f)};
            const float X{Cell.mCenterX + Signed(Context.mRandom) * Inset};
            const float Y{Cell.mCenterY + Signed(Context.mRandom) * Inset};
            const float Speed{Settings.mWalkSpeed * (1.0f + Signed(Context.mRandom) * Settings.mWalkSpeedJitter)};

            // 애니메이션 시작 시점을 사람마다 다르게 줘서 발이 맞지 않게 합니다.
            Agents.Add(X, Y, Context.mGround.GetGroundHeight(X, Y), Context.mSpawnHeading, Speed, Unit(Context.mRandom));
        }

        Context.mPendingSpawn -= Count;
    }

    void FCrowdGridProcessor::Execute(Engine::FCrowdContext& Context) {
        Context.mNeighbors.Build(Context.mAgents, Context.mSettings.mNeighborCellSize);
    }

    void FCrowdStateProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::ICrowdGround& Ground{Context.mGround};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};

            // 질문 ②: 발밑을 걸을 수 없으면 떨어집니다. 구멍, 맵 밖, 접힌 다리가 모두 여기에 걸립니다.
            if (!Ground.IsWalkable(X, Y)) {
                Agents.mState[Index] = Engine::ECrowdAgentState::Fall;
                Agents.mVelZ[Index] = 0.0f;
                Agents.mHasPendingTurn[Index] = 0;
                continue;
            }

            // 질문 ①: 칸 번호가 바뀐 순간만 "칸에 들어섬"으로 보고 명령을 한 번 받습니다.
            const Engine::FCrowdCell Cell{Ground.FindCell(X, Y)};

            if (Cell.mX != Agents.mCellX[Index] || Cell.mY != Agents.mCellY[Index]) {
                // 앞 칸에서 끝내지 못한 회전은 새 칸의 명령을 받기 전에 마칩니다.
                if (Agents.mHasPendingTurn[Index] != 0) {
                    Agents.mHeading[Index] = Agents.mPendingHeading[Index];
                    Agents.mHasPendingTurn[Index] = 0;
                }

                Agents.mCellX[Index] = Cell.mX;
                Agents.mCellY[Index] = Cell.mY;

                const Engine::FCrowdCellInfo Info{Ground.GetCellInfo(Cell, Agents.mHeading[Index])};

                if (Info.mExit) {
                    Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Arrived;
                    continue;
                }

                BeginTurn(Agents, Index, Cell, Info.mCommand);
            }

            // 지난 프레임에 앞이 막힌 정도로 걷기와 막힘 대기를 나눕니다.
            Agents.mState[Index] = Agents.mSpeedScale[Index] < Context.mSettings.mBlockedThreshold ? Engine::ECrowdAgentState::Blocked : Engine::ECrowdAgentState::Walk;
        }
    }

    void FCrowdSteeringProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const float MaxTurn{Context.mSettings.mTurnRateDegrees * DegreesToRadians * Context.mDeltaTime};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            // 회전 지점에 닿으면 진행 방향을 바꿉니다.
            if (Agents.mHasPendingTurn[Index] != 0) {
                const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
                const float Progress{Agents.mPosX[Index] * CrowdHeading::DirX(Heading) + Agents.mPosY[Index] * CrowdHeading::DirY(Heading)};

                if (Progress >= Agents.mTurnPoint[Index]) {
                    Agents.mHeading[Index] = Agents.mPendingHeading[Index];
                    Agents.mHasPendingTurn[Index] = 0;
                }
            }

            // 바라보는 방향은 진행 방향을 향해 회전 속도 상한만큼만 돕니다. 그래서 꺾을 때 곡선이 됩니다.
            const float Target{CrowdHeading::Yaw(Agents.mHeading[Index])};
            const float Delta{WrapAngle(Target - Agents.mYaw[Index])};
            const float Yaw{WrapAngle(Agents.mYaw[Index] + std::clamp(Delta, -MaxTurn, MaxTurn))};

            Agents.mYaw[Index] = Yaw;
            Agents.mVelX[Index] = std::cos(Yaw) * Agents.mWalkSpeed[Index];
            Agents.mVelY[Index] = std::sin(Yaw) * Agents.mWalkSpeed[Index];
        }
    }

    void FCrowdAvoidanceProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::FCrowdSettings& Settings{Context.mSettings};
        const float MinDistance{Settings.mPersonalSpace};
        const float LookAhead{std::max(Settings.mLookAhead, MinDistance + 0.01f)};
        const float LookAheadSquared{LookAhead * LookAhead};
        constexpr float AheadCosine{0.7071f}; // 바라보는 방향 ±45도 안의 이웃을 "앞사람"으로 봅니다.

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            Agents.mForceX[Index] = 0.0f;
            Agents.mForceY[Index] = 0.0f;

            if (!IsOnGround(Agents, Index)) {
                Agents.mSpeedScale[Index] = 1.0f;
                continue;
            }

            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            const float ForwardX{std::cos(Agents.mYaw[Index])};
            const float ForwardY{std::sin(Agents.mYaw[Index])};
            float PushX{};
            float PushY{};
            float NearestAhead{LookAhead};
            Uint32 Checked{};

            Context.mNeighbors.ForEachNear(X, Y, [&](Uint32 Other) {
                if (Other == Index) {
                    return true;
                }

                float OffsetX{X - Agents.mPosX[Other]};
                float OffsetY{Y - Agents.mPosY[Other]};
                const float DistanceSquared{OffsetX * OffsetX + OffsetY * OffsetY};

                if (DistanceSquared >= LookAheadSquared) {
                    return true;
                }

                ++Checked;
                float Distance{std::sqrt(DistanceSquared)};

                if (Distance < 1.0e-4f) {
                    // 같은 자리에 겹친 두 사람은 번호 순서로 서로 반대 옆으로 밀어냅니다.
                    const float Side{Index < Other ? 1.0f : -1.0f};
                    OffsetX = -ForwardY * Side;
                    OffsetY = ForwardX * Side;
                    Distance = 1.0e-4f;
                } else {
                    OffsetX /= Distance;
                    OffsetY /= Distance;

                    // 바라보는 쪽에 있는 가장 가까운 이웃이 앞사람입니다.
                    if (-(OffsetX * ForwardX + OffsetY * ForwardY) > AheadCosine) {
                        NearestAhead = std::min(NearestAhead, Distance);
                    }
                }

                // 개인 공간보다 가까우면 겹친 만큼 밀어냅니다.
                if (Distance < MinDistance) {
                    const float Overlap{(MinDistance - Distance) * Settings.mPushStrength};
                    PushX += OffsetX * Overlap;
                    PushY += OffsetY * Overlap;
                }

                return Checked < Settings.mMaxNeighbors;
            });

            const float PushLength{std::sqrt(PushX * PushX + PushY * PushY)};

            if (PushLength > Settings.mMaxPushSpeed) {
                PushX *= Settings.mMaxPushSpeed / PushLength;
                PushY *= Settings.mMaxPushSpeed / PushLength;
            }

            Agents.mForceX[Index] = PushX;
            Agents.mForceY[Index] = PushY;
            Agents.mSpeedScale[Index] = std::clamp((NearestAhead - MinDistance) / (LookAhead - MinDistance), 0.0f, 1.0f);
        }
    }

    void FCrowdApplyForceProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            // 앞이 막힌 만큼 감속해서 뒤에서 줄을 서게 하고, 밀려나는 속도를 더합니다.
            // 완전히 멈추지는 않고 조금씩 밀고 들어갑니다. 마주 선 사람끼리 영영 멈추는 교착을 막습니다.
            const float Scale{std::max(Agents.mSpeedScale[Index], Context.mSettings.mMinSpeedScale)};
            Agents.mVelX[Index] = Agents.mVelX[Index] * Scale + Agents.mForceX[Index];
            Agents.mVelY[Index] = Agents.mVelY[Index] * Scale + Agents.mForceY[Index];
        }
    }

    void FCrowdApplyMovementProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::ICrowdGround& Ground{Context.mGround};
        const Engine::FCrowdSettings& Settings{Context.mSettings};
        const float DeltaTime{Context.mDeltaTime};
        const float RemoveHeight{Ground.GetLowestHeight() - Settings.mFallRemoveDepth};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (Agents.mRemove[Index] != Engine::ECrowdRemoveReason::None) {
                continue;
            }

            if (Agents.mState[Index] == Engine::ECrowdAgentState::Fall) {
                // 낙하: 물리 엔진 없이 속도에 중력을 더하고 위치에 속도를 더합니다.
                Agents.mVelZ[Index] -= Settings.mGravity * DeltaTime;
                Agents.mPosX[Index] += Agents.mVelX[Index] * DeltaTime;
                Agents.mPosY[Index] += Agents.mVelY[Index] * DeltaTime;
                Agents.mPosZ[Index] += Agents.mVelZ[Index] * DeltaTime;

                if (Agents.mPosZ[Index] < RemoveHeight) {
                    Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Fell;
                }

                continue;
            }

            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            float NextX{X + Agents.mVelX[Index] * DeltaTime};
            float NextY{Y + Agents.mVelY[Index] * DeltaTime};

            // 질문 ④: 지금 칸의 막힌 변 너머로는 못 갑니다. 그 축만 막혀서 벽을 따라 미끄러집니다.
            const Engine::FCrowdCell Cell{Ground.FindCell(X, Y)};
            const Uint8 Blocked{Ground.GetBlockedEdges(Cell)};
            const float Margin{Cell.mHalfSize - Settings.mAgentRadius};

            if ((Blocked & CrowdEdge::East) != 0) {
                NextX = std::min(NextX, Cell.mCenterX + Margin);
            }
            if ((Blocked & CrowdEdge::West) != 0) {
                NextX = std::max(NextX, Cell.mCenterX - Margin);
            }
            if ((Blocked & CrowdEdge::North) != 0) {
                NextY = std::min(NextY, Cell.mCenterY + Margin);
            }
            if ((Blocked & CrowdEdge::South) != 0) {
                NextY = std::max(NextY, Cell.mCenterY - Margin);
            }

            // 이웃에게 밀려 가장자리 밖으로 나가게 되면, 미는 성분을 빼고 걸음만으로 다시 옮깁니다.
            // 스스로 걸어 나가는 사람은 그대로 떨어집니다.
            if (!Settings.mAllowPushOffEdges && !Ground.IsWalkable(NextX, NextY)) {
                const float WalkX{X + (Agents.mVelX[Index] - Agents.mForceX[Index]) * DeltaTime};
                const float WalkY{Y + (Agents.mVelY[Index] - Agents.mForceY[Index]) * DeltaTime};

                if (Ground.IsWalkable(WalkX, WalkY)) {
                    NextX = WalkX;
                    NextY = WalkY;
                }
            }

            Agents.mPosX[Index] = NextX;
            Agents.mPosY[Index] = NextY;

            // 질문 ③: 바닥 높이에 세웁니다. 걸을 수 없는 곳이면 높이를 두고, 다음 프레임 State가 낙하로 바꿉니다.
            if (Ground.IsWalkable(NextX, NextY)) {
                Agents.mPosZ[Index] = Ground.GetGroundHeight(NextX, NextY);
            }

            // 애니메이션 시간은 실제로 움직인 속도에 맞춰 흐릅니다. (렌더링 연결 때 클립의 원래 속도로 나눕니다)
            const float MovedSpeed{std::sqrt(Agents.mVelX[Index] * Agents.mVelX[Index] + Agents.mVelY[Index] * Agents.mVelY[Index])};
            Agents.mAnimTime[Index] += DeltaTime * MovedSpeed / std::max(Settings.mWalkSpeed, 0.01f);
        }
    }

    void FCrowdDespawnProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};

        // 뒤에서부터 지웁니다. 끝 사람을 빈자리로 옮겨 지우므로 앞에서부터 돌면 옮겨 온 사람을 건너뜁니다.
        for (Uint32 Index{Agents.Num()}; Index-- > 0;) {
            switch (Agents.mRemove[Index]) {
            case Engine::ECrowdRemoveReason::Arrived:
                ++Context.mStats.mArrived;
                Agents.RemoveSwap(Index);
                break;
            case Engine::ECrowdRemoveReason::Fell:
                ++Context.mStats.mFell;
                Agents.RemoveSwap(Index);
                break;
            case Engine::ECrowdRemoveReason::None:
                break;
            }
        }
    }

}
