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
            return Agents.mRemove[Index] == Engine::ECrowdRemoveReason::None
                && (State == Engine::ECrowdAgentState::Walk || State == Engine::ECrowdAgentState::Blocked || State == Engine::ECrowdAgentState::StairsUp || State == Engine::ECrowdAgentState::StairsDown);
        }

        constexpr float KnockChainMinSpeed{0.5f};  ///< 연쇄로 넘겨줄 넉백이 이보다 느리면 넘기지 않습니다(m/s). 연쇄가 끝없이 번지지 않게 합니다

        /**
         * @brief 용암에 빠진 사람을 타는 상태로 바꿉니다.
         * @details 용암 표면 높이에 세우고 모든 속도와 대기 중인 회전·점프를 버립니다. 상태는 낙하로 두어 땅 위 단계(조향·회피)에서 빠지고
         *          BAT 렌더러가 Fall 클립을 고르게 합니다. 타기 시작한 위치는 불꽃·연기 이펙트용으로 남깁니다.
         */
        void BeginBurn(Engine::FCrowdAgents& Agents, Uint32 Index, Engine::FCrowdContext& Context) {
            const float SurfaceZ{Context.mKillHeight};

            // 떨어지다가 용암에 닿은 사람은 떨어져 죽은 것으로 칩니다(HUD의 추락 방향 표시). 걸어서 들어간 사람은 아닙니다.
            if (Agents.mState[Index] == Engine::ECrowdAgentState::Fall) {
                Context.mStats.mFallDeaths.push_back(FVector{Agents.mFallOriginX[Index], Agents.mFallOriginY[Index], Agents.mFallOriginZ[Index]});
            }

            Agents.mPosZ[Index] = SurfaceZ;
            Agents.mVelX[Index] = 0.0f;
            Agents.mVelY[Index] = 0.0f;
            Agents.mVelZ[Index] = 0.0f;
            Agents.mKnockTime[Index] = 0.0f;
            Agents.mLandTime[Index] = 0.0f;
            Agents.mHasPendingTurn[Index] = 0;
            Agents.mHasPendingJump[Index] = 0;
            Agents.mState[Index] = Engine::ECrowdAgentState::Fall;
            Context.mStats.mBurnStarts.push_back(FVector{Agents.mPosX[Index], Agents.mPosY[Index], SurfaceZ});

            if (Context.mSettings.mBurnDuration <= 0.0f) {
                // 타는 시간이 0이면 예전처럼 바로 지웁니다.
                Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Burned;
                return;
            }

            // 0보다 큰 아주 작은 값에서 시작해 "타는 중"을 표시합니다. 시간은 다음 Tick의 ApplyMovement부터 흐릅니다.
            Agents.mBurnTime[Index] = 1.0e-4f;
        }

        /** @brief 넉백이 남은 비율(1 = 막 밀쳐짐, 0 = 끝남)입니다. 넉백 속도는 이 비율로 줄어듭니다. */
        float KnockFraction(const Engine::FCrowdAgents& Agents, Uint32 Index, float Duration) {
            return Duration > 0.0f && Agents.mKnockTime[Index] > 0.0f ? std::min(Agents.mKnockTime[Index] / Duration, 1.0f) : 0.0f;
        }

        /** @brief 지금 넉백 속도의 크기입니다. */
        float KnockSpeedNow(const Engine::FCrowdAgents& Agents, Uint32 Index, float Duration) {
            return std::sqrt(Agents.mKnockX[Index] * Agents.mKnockX[Index] + Agents.mKnockY[Index] * Agents.mKnockY[Index]) * KnockFraction(Agents, Index, Duration);
        }

        /** @brief 지금 넉백보다 세면 새 넉백으로 바꿉니다. 시간은 처음부터 다시 셉니다. */
        void ApplyKnock(Engine::FCrowdAgents& Agents, Uint32 Index, float DirX, float DirY, float Speed, float Duration) {
            if (Duration <= 0.0f || Speed <= KnockSpeedNow(Agents, Index, Duration)) {
                return;
            }

            Agents.mKnockX[Index] = DirX * Speed;
            Agents.mKnockY[Index] = DirY * Speed;
            Agents.mKnockTime[Index] = Duration;
        }

        /**
         * @brief 칸의 방향 명령을 "대기 중인 회전"으로 바꿉니다.
         * @details 차선을 지키며 꺾게 합니다. 꺾는 쪽(안쪽)에 있는 사람은 칸 중심보다 일찍,
         *          바깥쪽 사람은 늦게 꺾어서 대열이 엇갈리지 않습니다. 뒤로 돌기는 칸 중심에서 돕니다.
         *          이미 명령 방향으로 가는 사람에게는 아무 일도 하지 않습니다.
         */
        void BeginTurn(Engine::FCrowdAgents& Agents, Uint32 Index, const Engine::FCrowdCell& Cell, Engine::ECrowdCommand Command, float LaneLimit) {
            const Engine::ECrowdHeading Old{Agents.mHeading[Index]};
            Engine::ECrowdHeading Next{Old};

            // None은 할 일이 없고, Jump·HighJump는 BeginJump가 따로 받습니다.
            if (!CrowdHeading::FromCommand(Command, Next) || Next == Old) {
                return;
            }

            float Offset{};

            if (Next != CrowdHeading::Back(Old)) {
                // 꺾는 쪽으로 칸 중심에서 얼마나 떨어져 있나. 양수면 안쪽 차선입니다.
                const float Inner{(Agents.mPosX[Index] - Cell.mCenterX) * CrowdHeading::DirX(Next) + (Agents.mPosY[Index] - Cell.mCenterY) * CrowdHeading::DirY(Next)};
                // 꺾는 지점을 칸 끝에서 LaneLimit 안쪽까지로 묶습니다. 앞이 열린 가장자리면 1m 안쪽(밀려 떨어지지 않게),
                // 앞이 벽이면 몸 반경만큼 안쪽까지 허용해서 바깥 차선이 안쪽으로 몰리지 않고 자기 차선 그대로 꺾습니다.
                const float Limit{std::max(LaneLimit, 0.0f)};
                Offset = std::clamp(-Inner, -Limit, Limit);
            }

            // 옛 방향 축 위에서 "칸 중심 + Offset"에 닿으면 꺾습니다.
            Agents.mTurnPoint[Index] = Cell.mCenterX * CrowdHeading::DirX(Old) + Cell.mCenterY * CrowdHeading::DirY(Old) + Offset;
            Agents.mPendingHeading[Index] = Next;
            Agents.mHasPendingTurn[Index] = 1;
        }
    }

    namespace {

        constexpr float JumpClearance{0.5f};   ///< 점프 꼭대기가 건너는 칸·착지 바닥보다 이만큼은 높게 (m)
        constexpr float JumpSearchStep{1.0f};  ///< 착지 바닥을 찾을 때 위아래로 훑는 간격 (m)
        constexpr Int32 MinJumpSearchSteps{4}; ///< 위아래로 적어도 몇 번 훑나. 4 × 1m = 위아래 4m. 점프 높이(mJumpHeight)가 더 크면 그만큼 더 훑습니다

        /**
         * @brief 낙하 중 이번 프레임에 지나친 바닥을 찾습니다. 이전 발 높이(PrevZ)와 지금 발 높이(NewZ) 사이에 바닥이 있으면 그 높이를 줍니다.
         * @details 지금 높이로 한 번(바닥 바로 아래로 내려온 경우는 격자가 위 칸으로 올려 줌), 이전 높이로 한 번(한 프레임에 많이 떨어진 경우) 묻고 더 높은 바닥을 고릅니다.
         */
        bool FindFallFloor(const Engine::ICrowdGround& Ground, float X, float Y, float PrevZ, float NewZ, float& OutHeight) {
            constexpr float Tolerance{0.05f};
            bool Found{};

            for (const float ProbeZ : {NewZ, PrevZ}) {
                if (!Ground.IsWalkable(X, Y, ProbeZ)) {
                    continue;
                }

                const float Height{Ground.GetGroundHeight(X, Y, ProbeZ)};

                if (Height >= NewZ - Tolerance && Height <= PrevZ + Tolerance && (!Found || Height > OutHeight)) {
                    OutHeight = Height;
                    Found = true;
                }
            }

            return Found;
        }

        /**
         * @brief 공중(점프·낙하)에 뜬 사람을 수평 속도만큼 옮깁니다. 지형 안으로 들어가는 축은 움직이지 않고 그 축 속도를 지웁니다.
         * @details 벽·블록 옆면에 부딪히면 뚫고 지나가지 않고 그 면을 따라 떨어집니다. 이번 프레임 시작 높이(Z)로 봐서,
         *          위에서 내려오며 턱 윗면을 지나는 사람은 막지 않고 착지 판정에 맡깁니다.
         */
        void MoveAirborne(Engine::FCrowdAgents& Agents, Uint32 Index, const Engine::ICrowdGround& Ground, float Z, float DeltaTime) {
            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            const float NextX{X + Agents.mVelX[Index] * DeltaTime};
            const float NextY{Y + Agents.mVelY[Index] * DeltaTime};

            // 이미 지형 안에서 시작했으면(밀려 들어간 경우 등) 막지 않고 빠져나가게 둡니다.
            if (Ground.IsInsideTerrain(X, Y, Z) || !Ground.IsInsideTerrain(NextX, NextY, Z)) {
                Agents.mPosX[Index] = NextX;
                Agents.mPosY[Index] = NextY;
                return;
            }

            if (Ground.IsInsideTerrain(NextX, Y, Z)) {
                Agents.mVelX[Index] = 0.0f;
            } else {
                Agents.mPosX[Index] = NextX;
            }

            if (Ground.IsInsideTerrain(Agents.mPosX[Index], NextY, Z)) {
                Agents.mVelY[Index] = 0.0f;
            } else {
                Agents.mPosY[Index] = NextY;
            }
        }

        /**
         * @brief (X, Y)에서 발 높이 Z에 가까운 걸을 수 있는 바닥을 찾습니다.
         * @param[in] SearchSteps 위아래로 JumpSearchStep 간격으로 몇 번 훑나. 층이 높은 맵은 점프 높이에 맞춰 늘립니다.
         * @param[in] PreferHighest true면 가까운 바닥 대신 찾은 바닥 중 가장 높은 것을 고릅니다. 건너는 칸의 장애물 높이를 볼 때 씁니다.
         * @return 찾았으면 true입니다.
         */
        bool FindFloorNear(const Engine::ICrowdGround& Ground, float X, float Y, float Z, Int32 SearchSteps, bool PreferHighest, float& OutHeight) {
            bool Found{};

            for (Int32 Step{-SearchSteps}; Step <= SearchSteps; ++Step) {
                const float ProbeZ{Z + static_cast<float>(Step) * JumpSearchStep};

                if (!Ground.IsWalkable(X, Y, ProbeZ)) {
                    continue;
                }

                const float Height{Ground.GetGroundHeight(X, Y, ProbeZ)};

                if (std::abs(Height - ProbeZ) > JumpSearchStep) {
                    continue;
                }

                if (!Found || (PreferHighest ? Height > OutHeight : std::abs(Height - Z) < std::abs(OutHeight - Z))) {
                    OutHeight = Height;
                    Found = true;
                }
            }

            return Found;
        }

        /**
         * @brief 점프를 시작합니다. 진행 방향으로 칸 mJumpDistanceCells개(높이 점프는 mHighJumpDistanceCells개)만큼 떨어진 곳에 내려앉는 포물선을 만듭니다.
         * @details 꼭대기 높이는 mJumpHeight(높이 점프는 mHighJumpHeight)를 기본으로, 건너는 칸의 장애물(1×1 블록 위 바닥)이나 더 높은 착지 바닥보다
         *          JumpClearance만큼 높게 올립니다. 올라가는 시간 + 내려오는 시간 = 공중 시간이고, 그동안 수평 거리를 일정한 속도로 갑니다.
         */
        void BeginJump(Engine::FCrowdAgents& Agents, Uint32 Index, const Engine::ICrowdGround& Ground, const Engine::FCrowdSettings& Settings, float CellSize) {
            const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
            const float DirX{CrowdHeading::DirX(Heading)};
            const float DirY{CrowdHeading::DirY(Heading)};
            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            const float Z{Agents.mPosZ[Index]};
            const float Gravity{std::max(Settings.mGravity, 0.1f)};
            const bool IsHigh{Agents.mJumpIsHigh[Index] != 0};
            const float Cells{std::max(IsHigh ? Settings.mHighJumpDistanceCells : Settings.mJumpDistanceCells, 0.0f)};
            const float Distance{Cells * CellSize};

            // 착지할 바닥. 못 찾으면 같은 높이로 뛰고, 내려앉을 바닥이 없으면 착지 때 낙하로 바뀝니다.
            float LandZ{Z};
            // 착지 바닥은 위아래 점프 높이(층 높이에 맞춘 값)까지 찾습니다. 기본값(4m)이면 위아래 4m입니다.
            const Int32 SearchSteps{std::max(MinJumpSearchSteps, static_cast<Int32>(std::ceil(std::max(Settings.mJumpHeight, 0.0f) / JumpSearchStep)))};
            FindFloorNear(Ground, X + DirX * Distance, Y + DirY * Distance, Z, SearchSteps, false, LandZ);

            // 건너는 칸들(도약 칸과 착지 칸 사이)의 가장 높은 바닥. 1×1 블록이면 블록 윗면이 잡힙니다.
            float Apex{std::max(IsHigh ? Settings.mHighJumpHeight : Settings.mJumpHeight, LandZ - Z + JumpClearance)};

            // 포물선이 넘어야 하는 앞면들: (도약 칸 중심에서 수평 거리, 발 높이 기준 윗면 높이). 건너는 칸은 앞뒤 면, 착지 칸은 앞면
            constexpr Int32 MaxFaces{16};
            float FaceAlong[MaxFaces]{};
            float FaceHeight[MaxFaces]{};
            Int32 FaceCount{};

            for (Int32 Step{1}; static_cast<float>(Step) < Cells && FaceCount + 2 < MaxFaces; ++Step) {
                float Top{};
                const float Along{static_cast<float>(Step) * CellSize};

                if (FindFloorNear(Ground, X + DirX * Along, Y + DirY * Along, Z, SearchSteps, true, Top)) {
                    Apex = std::max(Apex, Top - Z + JumpClearance);
                    FaceAlong[FaceCount] = Along - CellSize * 0.5f;
                    FaceHeight[FaceCount++] = Top - Z;
                    FaceAlong[FaceCount] = Along + CellSize * 0.5f;
                    FaceHeight[FaceCount++] = Top - Z;
                }
            }

            if (Distance > 0.0f) {
                FaceAlong[FaceCount] = Distance - CellSize * 0.5f;
                FaceHeight[FaceCount++] = LandZ - Z;
            }

            // 꼭대기 높이만 맞추면 바로 앞 칸이 높은 턱일 때 다 오르기 전에 앞면에 닿습니다(공중 이동은 벽에 막혀 떨어짐).
            // 수평 속도는 일정하므로 각 앞면을 지나는 시각의 높이를 보고, 모자라면 꼭대기를 조금씩 올립니다.
            constexpr float FaceClearance{0.1f};
            constexpr float ApexStep{0.5f};
            constexpr Int32 MaxApexRaises{32};

            for (Int32 Raise{}; Raise < MaxApexRaises && Distance > 0.0f; ++Raise) {
                const float Rise{std::sqrt(2.0f * Gravity * Apex)};
                const float Flight{Rise / Gravity + std::sqrt(2.0f * std::max(Apex - (LandZ - Z), 0.0f) / Gravity)};
                bool Clears{true};

                for (Int32 Face{}; Face < FaceCount && Clears; ++Face) {
                    const float Time{Flight * std::clamp(FaceAlong[Face] / Distance, 0.0f, 1.0f)};
                    Clears = Rise * Time - 0.5f * Gravity * Time * Time >= FaceHeight[Face] + FaceClearance;
                }

                if (Clears) {
                    break;
                }

                Apex += ApexStep;
            }

            const float RiseSpeed{std::sqrt(2.0f * Gravity * Apex)};
            const float FlightTime{RiseSpeed / Gravity + std::sqrt(2.0f * std::max(Apex - (LandZ - Z), 0.0f) / Gravity)};
            const float Speed{FlightTime > 0.0f ? Distance / FlightTime : 0.0f};

            Agents.mState[Index] = Engine::ECrowdAgentState::Jump;
            Agents.mHasPendingJump[Index] = 0;
            Agents.mJumpTime[Index] = 0.0f;
            Agents.mHasPendingTurn[Index] = 0;
            Agents.mJumpLandZ[Index] = LandZ;
            Agents.mYaw[Index] = CrowdHeading::Yaw(Heading);
            Agents.mVelX[Index] = DirX * Speed;
            Agents.mVelY[Index] = DirY * Speed;
            Agents.mVelZ[Index] = RiseSpeed;
            Agents.mForceX[Index] = 0.0f;
            Agents.mForceY[Index] = 0.0f;
        }
    }

    void FCrowdSpawnProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::FCrowdSettings& Settings{Context.mSettings};

        if (Context.mPendingSpawn == 0 || Context.mSpawnCells.empty()) {
            return;
        }

        const Uint32 Room{Settings.mMaxAgents > Agents.Num() ? Settings.mMaxAgents - Agents.Num() : 0u};

        if (Room == 0) {
            Context.mPendingSpawn = 0;
            return;
        }

        // 1초에 mSpawnPerSecond명이 나오게 이번 프레임 몫을 계산합니다. 60fps에서 초당 100명이면 프레임당 1.67명이라,
        // 소수점 아래는 다음 프레임으로 넘겨 쌓습니다. 그래야 프레임 속도가 달라도 초당 인원이 같습니다.
        float Carry{Context.mSpawnCarry != nullptr ? *Context.mSpawnCarry : 0.0f};
        const float Budget{Carry + std::max(Settings.mSpawnPerSecond, 0.0f) * Context.mDeltaTime};
        const Uint32 Allowed{static_cast<Uint32>(std::min(std::floor(Budget), 1.0e6f))};
        const Uint32 Count{std::min({Context.mPendingSpawn, Allowed, Room})};

        // 초당 인원 때문에 못 만든 만큼만 넘깁니다. 남은 인원이나 자리가 모자라서 덜 만든 경우는 넘기지 않습니다.
        Carry = Count == Allowed ? Budget - static_cast<float>(Count) : 0.0f;

        if (Context.mSpawnCarry != nullptr) {
            *Context.mSpawnCarry = Carry;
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
            const float TurnRate{Settings.mTurnRateDegrees * DegreesToRadians * (1.0f + Signed(Context.mRandom) * Settings.mTurnRateJitter)};

            // 캐릭터 종류는 여기서 한 번 고르고 사람과 함께 따라다닙니다. 번호로 계산하지 않는 이유는 RemoveSwap이 순서를 바꾸기 때문입니다.
            const Uint32 VariantCount{std::clamp(Settings.mVariantCount, 1u, 255u)};
            // 종류가 하나일 때는 난수를 뽑지 않아 기존 생성 결과가 그대로입니다.
            const Uint8 Variant{static_cast<Uint8>(VariantCount > 1u ? static_cast<Uint32>(Unit(Context.mRandom) * static_cast<float>(VariantCount)) % VariantCount : 0u)};

            // 애니메이션 시작 시점을 사람마다 다르게 줘서 발이 맞지 않게 합니다.
            Agents.Add(X, Y, Context.mGround.GetGroundHeight(X, Y, Cell.mCenterZ), Context.mSpawnHeading, Speed, std::max(TurnRate, 0.1f), Unit(Context.mRandom), Variant, Context.mSpawnTag);
        }

        Context.mPendingSpawn -= Count;
    }

    void FCrowdGridProcessor::Execute(Engine::FCrowdContext& Context) {
        Context.mNeighbors.Build(Context.mAgents, Context.mSettings.mNeighborCellSize);
    }

    void FCrowdStateProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::ICrowdGround& Ground{Context.mGround};

        // 명령은 칸에 들어설 때 한 번만 받으므로, 칸 정보가 바뀐 칸에 이미 들어와 있는 사람은 바뀐 것을 모릅니다.
        // 회피용 이웃 격자(이번 Tick의 Grid 단계에서 막 만든 것)로 그 칸 둘레의 사람만 꺼내, 마지막으로 들어선 칸이 그 칸인 사람의
        // 대기 중인 회전·점프를 버리고 칸 층 번호를 비웁니다. 그러면 아래 반복에서 "칸에 들어섬"으로 보고 바뀐 명령을 새로 받습니다.
        // 칸 번호 셋 중 층 번호만 비워도 다음 비교에서 칸이 바뀐 것으로 잡힙니다.
        // 지난 State 단계 뒤로 한 번 움직였으므로 칸 경계 밖으로 살짝 나간 사람도 잡도록 범위를 넓혀 찾고, 칸 번호로 거릅니다.
        // 점프·낙하 중인 사람은 이웃 격자에 없지만, 내려앉으며 칸에 새로 들어서므로 그때 바뀐 정보를 받습니다.
        constexpr float ChangedCellMargin{1.0f};

        for (const Engine::FCrowdCell& Changed : Context.mChangedCells) {
            const float Reach{Changed.mHalfSize + ChangedCellMargin};

            Context.mNeighbors.ForEachInBox(Changed.mCenterX - Reach, Changed.mCenterY - Reach, Changed.mCenterX + Reach, Changed.mCenterY + Reach, [&](Uint32 Index) {
                if (Index < Agents.Num() && Agents.mCellX[Index] == Changed.mX && Agents.mCellY[Index] == Changed.mY && Agents.mCellZ[Index] == Changed.mZ) {
                    Agents.mHasPendingTurn[Index] = 0;
                    Agents.mHasPendingJump[Index] = 0;
                    Agents.mCellZ[Index] = Engine::FCrowdAgents::NoCell;
                }

                return true;
            });
        }

        Context.mChangedCells.clear();

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            const float Z{Agents.mPosZ[Index]};

            // 질문 ②: 발밑을 걸을 수 없으면 떨어집니다. 구멍, 맵 밖, 접힌 다리가 모두 여기에 걸립니다.
            if (!Ground.IsWalkable(X, Y, Z)) {
                Agents.mState[Index] = Engine::ECrowdAgentState::Fall;
                Agents.mFallOriginX[Index] = X;
                Agents.mFallOriginY[Index] = Y;
                Agents.mFallOriginZ[Index] = Z;
                // 넉백으로 밀려 나간 사람은 위로 살짝 튀었다가 떨어집니다. 수평 속도는 지난 프레임 속도(넉백 포함)를 그대로 이어 갑니다.
                Agents.mVelZ[Index] = Agents.mKnockTime[Index] > 0.0f ? std::max(Context.mSettings.mFallPopSpeed, 0.0f) : 0.0f;
                Agents.mKnockTime[Index] = 0.0f;
                Agents.mHasPendingTurn[Index] = 0;
                continue;
            }

            // 질문 ①: 칸 번호가 바뀐 순간만 "칸에 들어섬"으로 보고 명령을 한 번 받습니다.
            const Engine::FCrowdCell Cell{Ground.FindCell(X, Y, Z)};

            if (Cell.mX != Agents.mCellX[Index] || Cell.mY != Agents.mCellY[Index] || Cell.mZ != Agents.mCellZ[Index]) {
                // 앞 칸에서 끝내지 못한 회전은 새 칸의 명령을 받기 전에 마칩니다.
                // 단, 뒤에서 밀려 왔던 칸으로 되돌아간 경우는 회전을 버립니다. 그 자리에서 꺾으면 낭떠러지로 걸어 나가고,
                // 다시 명령 칸에 들어서면 명령을 새로 받기 때문입니다.
                if (Agents.mHasPendingTurn[Index] != 0) {
                    const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
                    const bool HadCell{Agents.mCellX[Index] != Engine::FCrowdAgents::NoCell && Agents.mCellY[Index] != Engine::FCrowdAgents::NoCell};
                    const float Moved{HadCell ? static_cast<float>(Cell.mX - Agents.mCellX[Index]) * CrowdHeading::DirX(Heading) + static_cast<float>(Cell.mY - Agents.mCellY[Index]) * CrowdHeading::DirY(Heading) : 0.0f};
                    const bool PushedBack{Moved < 0.0f};

                    if (!PushedBack) {
                        Agents.mHeading[Index] = Agents.mPendingHeading[Index];
                    }

                    Agents.mHasPendingTurn[Index] = 0;
                }

                Agents.mCellX[Index] = Cell.mX;
                Agents.mCellY[Index] = Cell.mY;
                Agents.mCellZ[Index] = Cell.mZ;

                const Engine::FCrowdCellInfo Info{Ground.GetCellInfo(Cell, Agents.mHeading[Index])};

                if (Info.mExit) {
                    Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Arrived;

                    // 인간 구나 승천을 켰으면 도착한 사람을 그쪽으로 넘깁니다. 군중에서는 그대로 지우고 도착 수도 그대로 셉니다.
                    // 표식이 붙은 사람(VIP)은 액터가 따로 그리므로 넘기지 않습니다.
                    if ((Context.mSettings.mOrbitEnabled || Context.mSettings.mAscendEnabled) && Agents.mTag[Index] == 0) {
                        Context.mStats.mArrivals.push_back({FVector{X, Y, Z}, FVector{Cell.mCenterX, Cell.mCenterY, Cell.mCenterZ}, Agents.mYaw[Index], Agents.mAnimTime[Index], Agents.mVariant[Index]});
                    }

                    continue;
                }

                // 꺾는 지점은 칸 끝에서 몸 반경 안쪽까지 둡니다. 앞이 벽이든 열린 가장자리든 같습니다.
                // 열린 가장자리에서도 바깥 차선이 자기 차선 그대로 꺾어야 한 열이 비지 않습니다.
                // 밀려서 떨어지는 것은 ApplyMovement가 막고, 도는 호는 Steering이 꺾는 지점에서 끝나게 맞추므로 따로 여유를 두지 않습니다.
                const float LaneLimit{Cell.mHalfSize - Context.mSettings.mAgentRadius};

                BeginTurn(Agents, Index, Cell, Info.mCommand, LaneLimit);

                // 점프 명령: 칸 중심(진행 방향 축)에 닿으면 뜁니다. 그래서 칸 어디로 들어와도 같은 자리에서 뛰어 같은 칸에 내려앉습니다.
                if (Info.mCommand == Engine::ECrowdCommand::Jump || Info.mCommand == Engine::ECrowdCommand::HighJump) {
                    const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
                    Agents.mJumpPoint[Index] = Cell.mCenterX * CrowdHeading::DirX(Heading) + Cell.mCenterY * CrowdHeading::DirY(Heading);
                    Agents.mJumpIsHigh[Index] = Info.mCommand == Engine::ECrowdCommand::HighJump ? 1 : 0;
                    Agents.mHasPendingJump[Index] = 1;
                }
            }

            // 지난 프레임에 앞이 막힌 정도로 걷기와 막힘 대기를 나눕니다. 막힘이 먼저입니다.
            // 막히지 않았고 계단 칸에서 계단 축을 따라 걸으면 오르기/내려가기 상태입니다. 그 외는 걷기입니다.
            const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};

            if (Agents.mSpeedScale[Index] < Context.mSettings.mBlockedThreshold) {
                Agents.mState[Index] = Engine::ECrowdAgentState::Blocked;
            } else if (Cell.mStairs && Heading == Cell.mRiseHeading) {
                Agents.mState[Index] = Engine::ECrowdAgentState::StairsUp;
            } else if (Cell.mStairs && Heading == CrowdHeading::Back(Cell.mRiseHeading)) {
                Agents.mState[Index] = Engine::ECrowdAgentState::StairsDown;
            } else {
                Agents.mState[Index] = Engine::ECrowdAgentState::Walk;
            }
        }
    }

    void FCrowdSteeringProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::FCrowdSettings& Settings{Context.mSettings};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            // 갇혀 있는 대기 무리: 풀려날 때까지 제자리에 섭니다. 회전·점프도 미룹니다(칸 명령은 이미 받아 두었다가 풀린 뒤 따릅니다).
            if (Agents.mHold[Index] != 0) {
                Agents.mVelX[Index] = 0.0f;
                Agents.mVelY[Index] = 0.0f;
                continue;
            }

            // 곡선 반지름 = 걷기 속도 ÷ 회전 속도. 90도로 꺾을 때는 이 반지름만큼 미리 돌기 시작해야
            // 곡선의 가운데가 꺾는 지점을 지나갑니다. 늦게 돌면 바깥으로 부풀어 가장자리 밖으로 나갑니다.
            const float TurnRate{Agents.mTurnRate[Index]};
            const float TurnRadius{Agents.mWalkSpeed[Index] / TurnRate};

            // 점프 지점에 닿으면 뜁니다. 그 뒤로는 착지할 때까지 걷기 계산을 하지 않습니다.
            if (Agents.mHasPendingJump[Index] != 0) {
                const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
                const float Progress{Agents.mPosX[Index] * CrowdHeading::DirX(Heading) + Agents.mPosY[Index] * CrowdHeading::DirY(Heading)};

                if (Progress >= Agents.mJumpPoint[Index]) {
                    const Engine::FCrowdCell Cell{Context.mGround.FindCell(Agents.mPosX[Index], Agents.mPosY[Index], Agents.mPosZ[Index])};
                    BeginJump(Agents, Index, Context.mGround, Settings, Cell.mHalfSize * 2.0f);
                    continue;
                }
            }

            // 회전 지점에 닿으면 진행 방향을 바꿉니다.
            if (Agents.mHasPendingTurn[Index] != 0) {
                const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};
                const float Progress{Agents.mPosX[Index] * CrowdHeading::DirX(Heading) + Agents.mPosY[Index] * CrowdHeading::DirY(Heading)};
                const bool IsBackTurn{Agents.mPendingHeading[Index] == CrowdHeading::Back(Heading)};
                // 도는 동안 남은 각도만큼 느려지므로(아래 TurnSpeedScale, 하한 mTurnSlowdown) 실제 호는 반지름보다 짧게 나아갑니다.
                // 속도 = 걷기 속도 × max(sin θ, s)로 90도를 돌면 옛 방향으로 반지름 × (1 + s²) / 2만큼 갑니다(s = 0.45면 약 60%).
                // 그만큼만 미리 돌아야 호가 꺾는 지점에서 끝나고, 바깥 차선이 칸 안쪽으로 당겨지지 않습니다.
                const float Slowdown{std::clamp(Settings.mTurnSlowdown, 0.0f, 1.0f)};
                const float TurnAdvance{TurnRadius * (1.0f + Slowdown * Slowdown) * 0.5f};
                const float StartPoint{Agents.mTurnPoint[Index] - (IsBackTurn ? 0.0f : TurnAdvance)};

                if (Progress >= StartPoint) {
                    Agents.mHeading[Index] = Agents.mPendingHeading[Index];
                    Agents.mHasPendingTurn[Index] = 0;
                }
            }

            // 바라보는 방향은 진행 방향을 향해 회전 속도 상한만큼만 돕니다. 그래서 꺾을 때 곡선이 됩니다.
            const float Target{CrowdHeading::Yaw(Agents.mHeading[Index])};
            const float Delta{WrapAngle(Target - Agents.mYaw[Index])};
            const float MaxTurn{TurnRate * Context.mDeltaTime};
            const float Yaw{WrapAngle(Agents.mYaw[Index] + std::clamp(Delta, -MaxTurn, MaxTurn))};

            // 꺾는 동안은 남은 각도만큼 느려졌다가, 방향이 맞으면 원래 속도로 돌아옵니다. 사람이 모퉁이에서 속도를 줄이는 모습입니다.
            const float Remaining{std::abs(WrapAngle(Target - Yaw))};
            const float TurnSpeedScale{std::max(std::cos(std::min(Remaining, Pi * 0.5f)), Settings.mTurnSlowdown)};
            // 계단에서는 오르내리는 상태에 맞춰 천천히 걷습니다.
            float StairsSpeedScale{1.0f};

            if (Agents.mState[Index] == Engine::ECrowdAgentState::StairsUp) {
                StairsSpeedScale = Settings.mStairsUpSpeedScale;
            } else if (Agents.mState[Index] == Engine::ECrowdAgentState::StairsDown) {
                StairsSpeedScale = Settings.mStairsDownSpeedScale;
            }

            // 착지 직후에는 mLandPauseDuration 동안 제자리에 멈춥니다(착지 애니메이션 자리). 방향은 계속 돌 수 있습니다.
            float LandSpeedScale{1.0f};

            if (Agents.mLandTime[Index] > 0.0f) {
                Agents.mLandTime[Index] = std::max(Agents.mLandTime[Index] - Context.mDeltaTime, 0.0f);
                LandSpeedScale = Agents.mLandSpeedScale[Index];
            }

            const float Speed{Agents.mWalkSpeed[Index] * TurnSpeedScale * StairsSpeedScale * LandSpeedScale};

            Agents.mYaw[Index] = Yaw;
            Agents.mVelX[Index] = std::cos(Yaw) * Speed;
            Agents.mVelY[Index] = std::sin(Yaw) * Speed;
        }
    }

    namespace {

        constexpr float ObstacleHeightTolerance{1.0f};  ///< 장애물 발 높이와 이만큼 넘게 차이 나면 다른 층으로 보고 건드리지 않습니다(m)
        constexpr float ObstacleShoveSpeed{0.5f};       ///< 플레이어가 이 속도(m/s)보다 빨리 다가오면 "밀침", 아니면 "서 있는 장애물"로 봅니다

        /** @brief 플레이어가 이 사람 쪽으로 다가오는 속도입니다. Away는 플레이어에서 사람 쪽 단위 방향입니다. */
        float ObstacleApproach(const Engine::FCrowdObstacle& Obstacle, float AwayX, float AwayY) {
            return Obstacle.mVelX * AwayX + Obstacle.mVelY * AwayY;
        }

        /**
         * @brief 서 있는 플레이어를 비켜 갈 쪽입니다. 오른쪽이면 +1, 왼쪽이면 -1입니다.
         * @details 이미 플레이어보다 오른쪽에 있으면 오른쪽으로 지나갑니다. 거의 정면이면 번호로 반반 나눠 양쪽으로 갈라지게 합니다.
         */
        float ObstacleDodgeSide(float Lateral, Uint32 Index) {
            if (std::abs(Lateral) > 0.05f) {
                return Lateral > 0.0f ? 1.0f : -1.0f;
            }

            return (Index & 1u) != 0u ? 1.0f : -1.0f;
        }

        /** @brief 사람이 장애물과 같은 층 바닥에 서 있는지 봅니다. */
        bool IsNearObstacleFloor(const Engine::FCrowdAgents& Agents, Uint32 Index, const Engine::FCrowdObstacle& Obstacle) {
            return std::abs(Agents.mPosZ[Index] - Obstacle.mFootZ) <= ObstacleHeightTolerance;
        }

        /** @brief 장애물 중심과 겹친 사람을 밀 방향입니다. 중심이 거의 같으면 장애물 진행 방향의 오른쪽으로 밉니다. */
        void ObstacleAwayDirection(const Engine::FCrowdObstacle& Obstacle, float OffsetX, float OffsetY, float Distance, float& OutX, float& OutY) {
            if (Distance > 1.0e-4f) {
                OutX = OffsetX / Distance;
                OutY = OffsetY / Distance;
                return;
            }

            const float Speed{std::sqrt(Obstacle.mVelX * Obstacle.mVelX + Obstacle.mVelY * Obstacle.mVelY)};
            OutX = Speed > 1.0e-4f ? -Obstacle.mVelY / Speed : 1.0f;
            OutY = Speed > 1.0e-4f ? Obstacle.mVelX / Speed : 0.0f;
        }
    }

    void FCrowdAvoidanceProcessor::Execute(Engine::FCrowdContext& Context) {
        // 발 높이가 이만큼 넘게 차이 나는 이웃은 다른 층으로 봅니다(m). 같은 층 계단에서 1 m 안 이웃의 높이 차(약 0.5 m)보다 크고 층 간격보다 작게 둡니다.
        constexpr float NeighborHeightTolerance{1.5f};
        Engine::FCrowdAgents& Agents{Context.mAgents};
        const Engine::FCrowdSettings& Settings{Context.mSettings};
        const float MinDistance{Settings.mPersonalSpace};
        const float LookAhead{std::max(Settings.mLookAhead, MinDistance + 0.01f)};
        const float LookAheadSquared{LookAhead * LookAhead};
        constexpr float AheadCosine{0.7071f}; // 바라보는 방향 ±45도 안의 이웃을 "앞사람"으로 봅니다.

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            Agents.mForceX[Index] = 0.0f;
            Agents.mForceY[Index] = 0.0f;
            Agents.mPlayerPushed[Index] = 0;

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
            float ChainSpeed{};    // 넉백 중인 이웃이 나에게 넘겨주는 넉백 속도 (가장 센 것)
            float ChainX{};
            float ChainY{};

            Context.mNeighbors.ForEachNear(X, Y, [&](Uint32 Other) {
                // 공중에 있는 사람(점프·낙하)은 땅 위 사람을 밀지도 막지도 않습니다.
                if (Other == Index || Agents.mState[Other] == Engine::ECrowdAgentState::Jump || Agents.mState[Other] == Engine::ECrowdAgentState::Fall) {
                    return true;
                }

                // 이웃 격자는 X·Y만 봅니다. 위아래로 겹친 길(다리 밑 통로 등)의 사람은 다른 층이므로 밀지도 막지도 않고, 이웃 수에도 세지 않습니다.
                if (std::abs(Agents.mPosZ[Other] - Agents.mPosZ[Index]) > NeighborHeightTolerance) {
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

                // 개인 공간보다 가까우면 겹친 만큼 밀어냅니다. 벽 앞에 멈춘 사람도 뒤에서 밀고 들어오는 사람에게 밀립니다.
                if (Distance < MinDistance) {
                    const float Overlap{(MinDistance - Distance) * Settings.mPushStrength};
                    PushX += OffsetX * Overlap;
                    PushY += OffsetY * Overlap;

                    // 연쇄 넉백: 넉백 중인 이웃이 나를 향해 날아오면 그 속도의 일부를 넘겨받습니다(볼링처럼 퍼짐).
                    // 이번 프레임에 막 받은 넉백(남은 시간 = 전체 시간)은 넘기지 않습니다. 한 프레임에 한 사람씩만 번져서 번호 순서에 따라 한꺼번에 번지지 않게 합니다.
                    if (Settings.mKnockbackChainRatio > 0.0f && Agents.mKnockTime[Other] > 0.0f && Agents.mKnockTime[Other] < Settings.mKnockbackDuration) {
                        const float Fraction{KnockFraction(Agents, Other, Settings.mKnockbackDuration)};
                        const float Toward{(Agents.mKnockX[Other] * OffsetX + Agents.mKnockY[Other] * OffsetY) * Fraction * Settings.mKnockbackChainRatio};

                        if (Toward > ChainSpeed) {
                            ChainSpeed = Toward;
                            ChainX = OffsetX;
                            ChainY = OffsetY;
                        }
                    }
                }

                return Checked < Settings.mMaxNeighbors;
            });

            // 앞 변이 벽이면 벽도 앞사람처럼 봅니다. 몸이 벽에 닿으면 속도 비율이 0이 되어 막힘 대기가 됩니다.
            // 꺾기를 기다리는 사람은 빼서, 모퉁이 바깥 차선이 벽 가까이에서 꺾을 때 느려지지 않게 합니다.
            if (Agents.mHasPendingTurn[Index] == 0) {
                const Engine::FCrowdCell Cell{Context.mGround.FindCell(X, Y, Agents.mPosZ[Index])};
                const Engine::ECrowdHeading Heading{Agents.mHeading[Index]};

                if (Cell.mExists && (Context.mGround.GetBlockedEdges(Cell) & CrowdHeading::Edge(Heading)) != 0) {
                    const float Along{(X - Cell.mCenterX) * CrowdHeading::DirX(Heading) + (Y - Cell.mCenterY) * CrowdHeading::DirY(Heading)};
                    const float WallGap{Cell.mHalfSize - Settings.mAgentRadius - Along};
                    NearestAhead = std::min(NearestAhead, MinDistance + std::max(WallGap, 0.0f));
                }
            }

            const float SpeedScale{std::clamp((NearestAhead - MinDistance) / (LookAhead - MinDistance), 0.0f, 1.0f)};

            if (ChainSpeed > KnockChainMinSpeed) {
                ApplyKnock(Agents, Index, ChainX, ChainY, ChainSpeed, Settings.mKnockbackDuration);
            }

            const float PushLength{std::sqrt(PushX * PushX + PushY * PushY)};

            if (PushLength > Settings.mMaxPushSpeed) {
                PushX *= Settings.mMaxPushSpeed / PushLength;
                PushY *= Settings.mMaxPushSpeed / PushLength;
            }

            Agents.mForceX[Index] = PushX;
            Agents.mForceY[Index] = PushY;
            Agents.mSpeedScale[Index] = SpeedScale;
        }

        // 플레이어(움직이는 장애물): 이웃 격자로 플레이어 둘레의 사람만 꺼내 봅니다. 5000명을 다 보지 않습니다.
        // ① 앞에 플레이어가 있으면 감속하지 않고 옆으로 비켜 갑니다. 서 있는 플레이어 앞에서 멈춰 병목이 생기지 않게 합니다.
        // ② 캡슐과 겹친 사람은 바깥으로 밉니다. 플레이어가 다가오면(밀침) 다가오는 속도의 일부를 실어 줘서 밀쳐지게 하고,
        //    서 있는 플레이어면 뒤로 미는 성분을 빼서 옆으로만 밀어 걷던 속도를 잃지 않게 합니다.
        //    이 힘은 사람끼리 밀어내기 상한과 따로 자릅니다. 가장자리 밖으로 밀리는 것은 mPlayerPushOffEdges가 정합니다(밀침일 때만).
        // 밀린 사람이 옆 사람을 미는 것은 다음 프레임의 사람끼리 밀어내기가 이어 받습니다.
        if (Context.mObstacles == nullptr) {
            return;
        }

        const float AvoidRange{std::max(Settings.mPlayerAvoidDistance, 0.0f)};
        const float ShoveScale{std::max(Settings.mPlayerShoveScale, 0.0f)}; // 밀침 전체 세기 배율(밀어 싣기·넉백·상한)

        for (const Engine::FCrowdObstacle& Obstacle : *Context.mObstacles) {
            const float Contact{Obstacle.mRadius + Settings.mAgentRadius};
            const float Reach{Contact + AvoidRange};

            Context.mNeighbors.ForEachInBox(Obstacle.mX - Reach, Obstacle.mY - Reach, Obstacle.mX + Reach, Obstacle.mY + Reach, [&](Uint32 Index) {
                if (Index >= Agents.Num() || !IsOnGround(Agents, Index) || !IsNearObstacleFloor(Agents, Index, Obstacle)) {
                    return true;
                }

                // 표 번호가 같은 먼 칸의 사람도 섞여 있으므로 거리로 다시 거릅니다.
                const float OffsetX{Agents.mPosX[Index] - Obstacle.mX};
                const float OffsetY{Agents.mPosY[Index] - Obstacle.mY};
                const float Distance{std::sqrt(OffsetX * OffsetX + OffsetY * OffsetY)};

                if (Distance >= Reach) {
                    return true;
                }

                float AwayX{};
                float AwayY{};
                ObstacleAwayDirection(Obstacle, OffsetX, OffsetY, Distance, AwayX, AwayY);

                const float ForwardX{std::cos(Agents.mYaw[Index])};
                const float ForwardY{std::sin(Agents.mYaw[Index])};
                const float RightX{-ForwardY};
                const float RightY{ForwardX};
                const float Approach{ObstacleApproach(Obstacle, AwayX, AwayY)};
                const bool Shove{Approach > ObstacleShoveSpeed};
                float PushX{};
                float PushY{};

                // ① 플레이어가 앞쪽(진행 방향 성분이 양수)에 있고, 옆으로 몸이 닿을 만큼 가까우면 옆으로 비켜 갑니다.
                //    감속(mSpeedScale)은 건드리지 않아 진행 속도는 그대로입니다. 가까울수록 세게 비킵니다.
                const float Along{-(OffsetX * ForwardX + OffsetY * ForwardY)};    // 플레이어가 앞으로 얼마나 떨어져 있나
                const float Lateral{OffsetX * RightX + OffsetY * RightY};         // 나는 플레이어보다 오른쪽으로 얼마나 떨어져 있나

                if (!Shove && AvoidRange > 0.0f && Along > 0.0f && std::abs(Lateral) < Contact) {
                    const float Gap{std::max(Distance - Contact, 0.0f)};
                    const float Weight{1.0f - std::clamp(Gap / AvoidRange, 0.0f, 1.0f)};
                    const float Side{ObstacleDodgeSide(Lateral, Index)};
                    PushX += RightX * Side * Settings.mPlayerAvoidSpeed * Weight;
                    PushY += RightY * Side * Settings.mPlayerAvoidSpeed * Weight;
                }

                // ② 겹친 만큼 바깥으로 밉니다.
                if (Distance < Contact) {
                    PushX += AwayX * (Contact - Distance) * Settings.mPlayerPushStrength;
                    PushY += AwayY * (Contact - Distance) * Settings.mPlayerPushStrength;

                    if (Shove) {
                        // 밀침: 플레이어가 이 사람 쪽으로 다가오는 속도를 실어 줍니다(멀어질 때는 끌고 가지 않습니다).
                        PushX += AwayX * Approach * Settings.mPlayerCarryRatio * ShoveScale;
                        PushY += AwayY * Approach * Settings.mPlayerCarryRatio * ShoveScale;
                    } else {
                        // 서 있는 플레이어: 뒤로 미는 성분을 빼서 옆으로만 밉니다. 걷던 속도를 잃지 않고 미끄러지듯 지나갑니다.
                        const float Backward{PushX * ForwardX + PushY * ForwardY};

                        if (Backward < 0.0f) {
                            PushX -= ForwardX * Backward;
                            PushY -= ForwardY * Backward;
                        }
                    }
                }

                if (PushX == 0.0f && PushY == 0.0f) {
                    return true;
                }

                const float PushLength{std::sqrt(PushX * PushX + PushY * PushY)};
                // 밀침일 때는 상한에도 mPlayerShoveScale을 곱해 넉백까지 함께 약해집니다.
                const float MaxPush{std::max(Settings.mPlayerMaxPushSpeed, 0.0f) * (Shove ? ShoveScale : 1.0f)};

                if (PushLength > MaxPush && PushLength > 0.0f) {
                    PushX *= MaxPush / PushLength;
                    PushY *= MaxPush / PushLength;
                }

                Agents.mForceX[Index] += PushX;
                Agents.mForceY[Index] += PushY;

                // 가장자리 밖으로 밀려 떨어질 수 있는 것은 밀쳐진 사람뿐입니다. 비켜 가는 사람은 가장자리 보호를 그대로 받습니다.
                // 밀쳐진 사람은 넉백도 받습니다. 플레이어와 떨어진 뒤에도 넉백 시간 동안 줄어들며 계속 밀려갑니다.
                if (Shove && Distance < Contact) {
                    Agents.mPlayerPushed[Index] = 1;
                    ApplyKnock(Agents, Index, AwayX, AwayY, std::min(Approach * std::max(Settings.mKnockbackRatio, 0.0f) * ShoveScale, MaxPush), Settings.mKnockbackDuration);
                }

                return true;
            });
        }
    }

    void FCrowdApplyForceProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};

        for (Uint32 Index{}; Index < Agents.Num(); ++Index) {
            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            // 갇혀 있는 대기 무리는 풀려날 때까지 아예 움직이지 않습니다. 좁은 우리에 빽빽이 서 있어 서로 밀어내는 힘만으로도
            // 계속 꿈틀거리며 걸어 다니는 것처럼 보이고, 플레이어에게 밀쳐져 미리 빠져나올 수 있기 때문입니다.
            if (Agents.mHold[Index] != 0) {
                Agents.mVelX[Index] = 0.0f;
                Agents.mVelY[Index] = 0.0f;
                Agents.mKnockTime[Index] = 0.0f;
                continue;
            }

            // 앞이 막힌 만큼 감속해서 뒤에서 줄을 서게 하고, 밀려나는 속도를 더합니다.
            // 완전히 멈추지는 않고 조금씩 밀고 들어갑니다(mMinSpeedScale). 그래서 벽 앞에 쌓인 무리에 압력이 생겨 가장자리 사람이 밀려 떨어질 수 있습니다.
            const float Scale{std::max(Agents.mSpeedScale[Index], Context.mSettings.mMinSpeedScale)};
            // 넉백은 남은 시간 비율만큼 줄어든 속도로 더합니다. 감속(Scale)을 받지 않습니다.
            const float Knock{KnockFraction(Agents, Index, Context.mSettings.mKnockbackDuration)};
            Agents.mVelX[Index] = Agents.mVelX[Index] * Scale + Agents.mForceX[Index] + Agents.mKnockX[Index] * Knock;
            Agents.mVelY[Index] = Agents.mVelY[Index] * Scale + Agents.mForceY[Index] + Agents.mKnockY[Index] * Knock;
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

            if (Agents.mBurnTime[Index] > 0.0f) {
                // 용암에서 타는 중: 용암 표면에 멈춰 시간만 흐릅니다. 색이 타들어 가고 가라앉는 모습은 BAT 렌더러가 이 시간으로 그립니다.
                Agents.mBurnTime[Index] += DeltaTime;

                if (Agents.mBurnTime[Index] >= Settings.mBurnDuration) {
                    Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Burned;
                }

                continue;
            }

            if (Agents.mState[Index] == Engine::ECrowdAgentState::Fall) {
                // 낙하: 물리 엔진 없이 속도에 중력을 더하고 위치에 속도를 더합니다.
                const float PrevZ{Agents.mPosZ[Index]};
                Agents.mVelZ[Index] -= Settings.mGravity * DeltaTime;
                MoveAirborne(Agents, Index, Ground, PrevZ, DeltaTime);
                Agents.mPosZ[Index] += Agents.mVelZ[Index] * DeltaTime;

                // 내려오는 중에 이번 프레임 사이(이전 발 높이 ~ 지금 발 높이)에 걸을 수 있는 바닥을 지났으면 그 바닥에 내려앉습니다.
                // 위층에서 떨어져 아래층 길에 착지하는 경우입니다. 낙하 높이 제한은 없습니다.
                float LandZ{};

                if (Agents.mVelZ[Index] <= 0.0f && FindFallFloor(Ground, Agents.mPosX[Index], Agents.mPosY[Index], PrevZ, Agents.mPosZ[Index], LandZ)) {
                    // 착지. 다음 프레임 State가 새 칸 들어섬(명령 받기)을 처리하고, 걷기 속도는 Steering이 다시 채웁니다.
                    Agents.mPosZ[Index] = LandZ;
                    Agents.mVelZ[Index] = 0.0f;
                    Agents.mVelX[Index] = 0.0f;
                    Agents.mVelY[Index] = 0.0f;
                    Agents.mState[Index] = Engine::ECrowdAgentState::Walk;
                    Agents.mLandTime[Index] = std::max(Settings.mLandPauseDuration, 0.0f);
                    Agents.mLandSpeedScale[Index] = 0.0f;
                    continue;
                }

                if (Agents.mPosZ[Index] < RemoveHeight) {
                    Agents.mRemove[Index] = Engine::ECrowdRemoveReason::Fell;
                    Context.mStats.mFallDeaths.push_back(FVector{Agents.mFallOriginX[Index], Agents.mFallOriginY[Index], Agents.mFallOriginZ[Index]});
                }

                continue;
            }

            if (Agents.mState[Index] == Engine::ECrowdAgentState::Jump) {
                // 점프: 낙하와 같은 포물선입니다. 내려오다가 착지 높이에 닿으면 그 자리 바닥에 서서 걷기로 돌아갑니다.
                Agents.mJumpTime[Index] += DeltaTime;

                // 도약 준비: mJumpTakeoffDelay 동안은 제자리에서 Jump_Start 모션만 재생하고, 지나면 발이 땅에서 떨어지며 포물선이 시작됩니다.
                if (Agents.mJumpTime[Index] < Settings.mJumpTakeoffDelay) {
                    continue;
                }

                // 착지 바닥 옆면에 부딪히면 수평으로는 멈추고, 내려오다 착지 높이에서 바닥이 없으면 낙하로 바뀌어 아래로 떨어집니다.
                const float PrevZ{Agents.mPosZ[Index]};
                Agents.mVelZ[Index] -= Settings.mGravity * DeltaTime;
                MoveAirborne(Agents, Index, Ground, PrevZ, DeltaTime);
                Agents.mPosZ[Index] += Agents.mVelZ[Index] * DeltaTime;

                const float LandZ{Agents.mJumpLandZ[Index]};

                if (Agents.mVelZ[Index] <= 0.0f && Agents.mPosZ[Index] <= LandZ) {
                    const float ProbeZ{LandZ + 0.05f};

                    if (Ground.IsWalkable(Agents.mPosX[Index], Agents.mPosY[Index], ProbeZ)) {
                        // 착지. 다음 프레임 State가 새 칸 들어섬을 처리하고, 걷기 속도는 Steering이 다시 채웁니다.
                        // 점프는 JumpEnd 클립의 착지 후 구간(mJumpEndTailDuration) 동안 mJumpLandSpeedScale배 속도로 움직입니다. 낙하 착지처럼 서지는 않습니다.
                        Agents.mPosZ[Index] = Ground.GetGroundHeight(Agents.mPosX[Index], Agents.mPosY[Index], ProbeZ);
                        Agents.mVelZ[Index] = 0.0f;
                        Agents.mState[Index] = Engine::ECrowdAgentState::Walk;
                        Agents.mLandTime[Index] = std::max(Settings.mJumpEndTailDuration, 0.0f);
                        Agents.mLandSpeedScale[Index] = std::clamp(Settings.mJumpLandSpeedScale, 0.0f, 1.0f);
                    } else {
                        // 내려앉을 바닥이 없으면 그대로 떨어집니다.
                        Agents.mState[Index] = Engine::ECrowdAgentState::Fall;
                        Agents.mFallOriginX[Index] = Agents.mPosX[Index];
                        Agents.mFallOriginY[Index] = Agents.mPosY[Index];
                        Agents.mFallOriginZ[Index] = Agents.mPosZ[Index];
                    }
                }

                const float AirSpeed{std::sqrt(Agents.mVelX[Index] * Agents.mVelX[Index] + Agents.mVelY[Index] * Agents.mVelY[Index])};
                Agents.mAnimTime[Index] += DeltaTime * AirSpeed / std::max(Settings.mWalkSpeed, 0.01f);
                continue;
            }

            if (!IsOnGround(Agents, Index)) {
                continue;
            }

            const float X{Agents.mPosX[Index]};
            const float Y{Agents.mPosY[Index]};
            const float Z{Agents.mPosZ[Index]};

            // 질문 ④: 지금 칸의 막힌 변 너머로는 못 갑니다. 그 축만 막혀서 벽을 따라 미끄러집니다.
            const Engine::FCrowdCell Cell{Ground.FindCell(X, Y, Z)};

            // 컨베이어: 발밑 칸의 흐름 속도를 걸음 속도에 더해 옮깁니다. 진행 방향(mHeading)과 걸음은 그대로라 벨트 위에서도 걷던 방향으로 걷고,
            // 벨트가 몸을 실어 나릅니다. 서 있는(Blocked) 사람도 실려 갑니다. 흐름 때문에 가장자리 밖으로 나가면 떨어집니다.
            const float FlowX{Cell.mFlowX};
            const float FlowY{Cell.mFlowY};
            float NextX{X + (Agents.mVelX[Index] + FlowX) * DeltaTime};
            float NextY{Y + (Agents.mVelY[Index] + FlowY) * DeltaTime};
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

            // 모서리를 비스듬히 건너 칸 하나를 건너뛰지 않게 합니다. 건너뛴 칸에 놓인 명령을 못 받고 엉뚱한 칸으로 들어가기 때문입니다.
            // 두 축의 칸 번호가 한 번에 바뀌면, 진행 방향의 옆 성분만 지금 칸 안에 묶습니다.
            if (const Engine::FCrowdCell NextCell{Ground.FindCell(NextX, NextY, Z)}; NextCell.mX != Cell.mX && NextCell.mY != Cell.mY) {
                if (CrowdHeading::DirX(Agents.mHeading[Index]) != 0.0f) {
                    NextY = std::clamp(NextY, Cell.mCenterY - Margin, Cell.mCenterY + Margin);
                } else {
                    NextX = std::clamp(NextX, Cell.mCenterX - Margin, Cell.mCenterX + Margin);
                }
            }

            // 이웃에게 밀려 가장자리 밖으로 나가게 되면, 미는 성분을 빼고 걸음만으로 다시 옮깁니다.
            // 스스로 걸어 나가는 사람은 그대로 떨어집니다. 플레이어에게 밀린 사람은 mPlayerPushOffEdges가 켜져 있으면 그대로 밀려 떨어집니다.
            // 떨어지면 다음 프레임 State가 낙하로 바꾸고, 낙하는 지금 수평 속도(밀린 속도 포함)를 그대로 이어 가서 튕겨 나가듯 떨어집니다.
            // 넉백 중인 사람(플레이어에게 밀쳐졌거나 연쇄로 받은 사람)도 같은 규칙으로 떨어집니다.
            const float Knock{KnockFraction(Agents, Index, Settings.mKnockbackDuration)};
            const bool PlayerPushOff{Settings.mPlayerPushOffEdges && (Agents.mPlayerPushed[Index] != 0 || Knock > 0.0f)};

            if (!Settings.mAllowPushOffEdges && !PlayerPushOff && !Ground.IsWalkable(NextX, NextY, Z)) {
                const float WalkX{X + (Agents.mVelX[Index] - Agents.mForceX[Index] - Agents.mKnockX[Index] * Knock + FlowX) * DeltaTime};
                const float WalkY{Y + (Agents.mVelY[Index] - Agents.mForceY[Index] - Agents.mKnockY[Index] * Knock + FlowY) * DeltaTime};

                if (Ground.IsWalkable(WalkX, WalkY, Z)) {
                    NextX = WalkX;
                    NextY = WalkY;
                }
            }

            Agents.mPosX[Index] = NextX;
            Agents.mPosY[Index] = NextY;

            // 질문 ③: 바닥 높이에 세웁니다. 걸을 수 없는 곳이면 높이를 두고, 다음 프레임 State가 낙하로 바꿉니다.
            if (Ground.IsWalkable(NextX, NextY, Z)) {
                Agents.mPosZ[Index] = Ground.GetGroundHeight(NextX, NextY, Z);
            }

            // 애니메이션 시간은 실제로 움직인 속도에 맞춰 흐릅니다. (렌더링 연결 때 클립의 원래 속도로 나눕니다)
            const float MovedSpeed{std::sqrt(Agents.mVelX[Index] * Agents.mVelX[Index] + Agents.mVelY[Index] * Agents.mVelY[Index])};
            Agents.mAnimTime[Index] += DeltaTime * MovedSpeed / std::max(Settings.mWalkSpeed, 0.01f);

            // 넉백 시간이 흐릅니다. 다 되면 넉백이 끝납니다.
            if (Agents.mKnockTime[Index] > 0.0f) {
                Agents.mKnockTime[Index] = std::max(Agents.mKnockTime[Index] - DeltaTime, 0.0f);
            }
        }

        // 겹침 풀기: 플레이어는 밀어내는 속도 상한보다 빨리(달리기 8m/s) 달릴 수 있어서 힘만으로는 사람 속으로 파고듭니다.
        // 그래서 이동을 마친 뒤에도 플레이어 캡슐 안에 있는 사람은 캡슐 바깥(플레이어 반경 + 몸 반경)으로 바로 옮깁니다.
        // 옮길 자리도 이동과 같은 규칙을 따릅니다. 지금 칸의 막힌 변(벽) 너머로는 자릅니다.
        // 걸을 수 없는 곳(가장자리 밖)이면, mPlayerPushOffEdges가 켜져 있을 때만 옮겨서 다음 프레임에 떨어지게 하고 꺼져 있으면 옮기지 않습니다.
        if (Context.mObstacles == nullptr) {
            return;
        }

        // 이웃 격자는 이번 프레임 이동 전 위치로 만들었으므로, 한 프레임에 움직일 수 있는 만큼 넓혀 찾습니다.
        constexpr float MovedMargin{1.0f};

        for (const Engine::FCrowdObstacle& Obstacle : *Context.mObstacles) {
            const float Contact{Obstacle.mRadius + Settings.mAgentRadius};
            const float Reach{Contact + MovedMargin};

            Context.mNeighbors.ForEachInBox(Obstacle.mX - Reach, Obstacle.mY - Reach, Obstacle.mX + Reach, Obstacle.mY + Reach, [&](Uint32 Index) {
                if (Index >= Agents.Num() || !IsOnGround(Agents, Index) || !IsNearObstacleFloor(Agents, Index, Obstacle) || Agents.mHold[Index] != 0) {
                    return true;
                }

                const float X{Agents.mPosX[Index]};
                const float Y{Agents.mPosY[Index]};
                const float Z{Agents.mPosZ[Index]};
                const float OffsetX{X - Obstacle.mX};
                const float OffsetY{Y - Obstacle.mY};
                const float DistanceSquared{OffsetX * OffsetX + OffsetY * OffsetY};

                if (DistanceSquared >= Contact * Contact) {
                    return true;
                }

                float AwayX{};
                float AwayY{};
                ObstacleAwayDirection(Obstacle, OffsetX, OffsetY, std::sqrt(DistanceSquared), AwayX, AwayY);

                // 밀침이면 캡슐 중심에서 바깥으로 곧장 옮깁니다.
                float NextX{Obstacle.mX + AwayX * Contact};
                float NextY{Obstacle.mY + AwayY * Contact};

                // 서 있는 플레이어면 진행 방향 위치는 그대로 두고 옆으로만 옮겨 캡슐 표면에 세웁니다. 뒤로 밀려 멈추지 않게 합니다.
                if (ObstacleApproach(Obstacle, AwayX, AwayY) <= ObstacleShoveSpeed) {
                    const float ForwardX{std::cos(Agents.mYaw[Index])};
                    const float ForwardY{std::sin(Agents.mYaw[Index])};
                    const float Along{OffsetX * ForwardX + OffsetY * ForwardY};
                    const float Lateral{OffsetX * -ForwardY + OffsetY * ForwardX};
                    const float Side{ObstacleDodgeSide(Lateral, Index)};
                    const float Sideways{std::sqrt(std::max(Contact * Contact - Along * Along, 0.0f))};
                    NextX = Obstacle.mX + ForwardX * Along - ForwardY * Side * Sideways;
                    NextY = Obstacle.mY + ForwardY * Along + ForwardX * Side * Sideways;
                }

                const Engine::FCrowdCell Cell{Ground.FindCell(X, Y, Z)};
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

                const bool Walkable{Ground.IsWalkable(NextX, NextY, Z)};

                // 걸을 수 없는 곳으로는 밀쳐진 사람만(mPlayerPushOffEdges가 켜져 있을 때) 옮겨 떨어지게 합니다.
                if (!Walkable && (!Settings.mPlayerPushOffEdges || ObstacleApproach(Obstacle, AwayX, AwayY) <= ObstacleShoveSpeed)) {
                    return true;
                }

                Agents.mPosX[Index] = NextX;
                Agents.mPosY[Index] = NextY;

                if (Walkable) {
                    Agents.mPosZ[Index] = Ground.GetGroundHeight(NextX, NextY, Z);
                }

                return true;
            });
        }
    }

    void FCrowdDespawnProcessor::Execute(Engine::FCrowdContext& Context) {
        Engine::FCrowdAgents& Agents{Context.mAgents};

        // 뒤에서부터 지웁니다. 끝 사람을 빈자리로 옮겨 지우므로 앞에서부터 돌면 옮겨 온 사람을 건너뜁니다.
        for (Uint32 Index{Agents.Num()}; Index-- > 0;) {
            // 발이 용암 표면 아래로 내려간 사람은 바로 지우지 않고 타는 상태로 바꿉니다. 걷기·점프·낙하 모두 같습니다.
            // 타는 동안은 낙하 상태(Fall 애니메이션)로 용암 표면에 멈춰 있고, mBurnDuration이 지나면 ApplyMovement가 지울 이유를 붙입니다.
            if (Agents.mRemove[Index] == Engine::ECrowdRemoveReason::None && Agents.mBurnTime[Index] <= 0.0f && Agents.mPosZ[Index] < Context.mKillHeight) {
                BeginBurn(Agents, Index, Context);
            }

            // 표식이 붙은 사람은 액터가 결과(구출/추락)를 알 수 있게 지우기 전에 남깁니다
            if (Agents.mTag[Index] != 0 && Agents.mRemove[Index] != Engine::ECrowdRemoveReason::None) {
                Context.mStats.mTagOutcomes.push_back({Agents.mTag[Index], Agents.mRemove[Index] == Engine::ECrowdRemoveReason::Arrived ? Engine::ECrowdTagOutcome::Arrived : Engine::ECrowdTagOutcome::Fell});
            }

            switch (Agents.mRemove[Index]) {
            case Engine::ECrowdRemoveReason::Arrived:
                ++Context.mStats.mArrived;
                Agents.RemoveSwap(Index);
                break;
            case Engine::ECrowdRemoveReason::Fell:
                ++Context.mStats.mFell;
                Agents.RemoveSwap(Index);
                break;
            case Engine::ECrowdRemoveReason::Burned:
                ++Context.mStats.mBurned;
                Agents.RemoveSwap(Index);
                break;
            case Engine::ECrowdRemoveReason::None:
                break;
            }
        }
    }

}
