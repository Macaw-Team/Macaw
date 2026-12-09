/**
 * @file FCrowdOrbit.h
 * @brief 출구에 도착한 사람들을 허공에 모아 모양을 만드는 "인간 구 / 인간 로고"입니다.
 * @ingroup Engine
 */

#pragma once

#include "Crowd/FCrowdLogoBitmap.h"
#include "Crowd/FCrowdProcessors.h"
#include "Engine/Crowd/FCrowdSettings.h"

#include <algorithm>
#include <cmath>

namespace Engine {

    /**
     * @brief 도착한 사람들로 이루어진 허공의 모양 하나입니다. 걷기 군중(FCrowdAgents)과 따로 들고 있습니다.
     * @details 도착한 사람은 군중에서 지우고(도착 수는 그대로 셉니다) 여기로 옮깁니다. 그래서 걷기 단계(피하기·바닥 검사)를 전혀 받지 않고
     *          사람마다 들어온 순번 k 하나만 가집니다. k번째 사람의 자리는 모양(mOrbitShape)에 따라 정합니다.
     *          - 구: 피보나치 구 배치입니다. 높이는 1 - (2k + 1) / N, 경도는 k × 황금각이라 인원 N이 늘어도 자리가 조금씩만 움직이고,
     *            새로 온 사람은 맨 아래(출구 쪽) 자리를 받습니다. 반지름은 한 사람이 표면에서 차지하는 넓이(mOrbitSpacing²)로 정해 인원이 늘수록 커지고,
     *            구 전체가 세로축으로 돕니다.
     *          - 로고: 로고 비트맵(FCrowdLogoBitmap)을 가로 mLogoColumns칸으로 줄여 칠해진 칸만 자리로 씁니다. 자리는 왼쪽 열부터 위→아래로
     *            정렬해 두어 글씨를 쓰듯 채워집니다. 자리보다 사람이 많으면 평면 뒤로 mLogoLayerDepth만큼 물러난 겹에 같은 순서로 다시 채웁니다.
     *          위치는 회전하지 않는 좌표로 들고 자리 쪽으로 부드럽게 따라가게 하고, 그릴 때만 회전각을 곱합니다. 그래서 날아오는 동안에도,
     *          자리가 바뀔 때도 튀지 않습니다.
     */
    struct FCrowdOrbit {
        Core::TArray<float> mLocalX{};   ///< 기준점 기준 발 위치 X (회전 전 좌표)
        Core::TArray<float> mLocalY{};   ///< 기준점 기준 발 위치 Y
        Core::TArray<float> mLocalZ{};   ///< 기준점 기준 발 위치 Z
        Core::TArray<float> mAge{};      ///< 들어온 뒤 흐른 시간(초). 몸을 세우는 방향을 바꾸는 데 씁니다
        Core::TArray<float> mStartYaw{}; ///< 도착할 때 바라보던 방향(라디안). 날아오르는 처음에 씁니다
        Core::TArray<float> mAnimTime{}; ///< 낙하 클립 시작 시점. 사람마다 박자를 흩뜨립니다
        Core::TArray<Uint8> mVariant{};  ///< 캐릭터 종류 번호
        Core::TArray<float> mFacing{};   ///< 머리 축을 기준으로 돌리는 각(라디안). 들어올 때 무작위로 정합니다
        Core::TArray<float> mUpX{};      ///< 무작위 자세일 때 머리 방향 X (회전 전 좌표, 단위 벡터). 들어올 때 무작위로 정합니다
        Core::TArray<float> mUpY{};      ///< 무작위 자세일 때 머리 방향 Y
        Core::TArray<float> mUpZ{};      ///< 무작위 자세일 때 머리 방향 Z
        Core::TArray<float> mRemain{};   ///< 자기 자리까지 남은 거리(m). 날아가는 동안 빛과 꼬리에 씁니다
        Core::TArray<Uint8> mSeated{};   ///< 자리에 박혔으면 1 (mOrbitSeatDistance 안으로 들어온 적이 있음)

        bool mHasCenter{};   ///< 첫 도착으로 자리를 정했으면 true
        float mCenterX{};    ///< 기준점 X (첫 도착 출구 칸 중심)
        float mCenterY{};    ///< 기준점 Y
        float mFloorZ{};     ///< 첫 도착 출구 칸 바닥 높이. 모양의 바닥은 이보다 mOrbitLift 위에 뜹니다
        float mRadius{};     ///< 구의 지금 반지름(m). 목표 반지름을 부드럽게 따라갑니다
        float mSpin{};       ///< 구 전체 회전각(라디안, 세로축 기준). 로고에서는 0입니다
        Uint32 mAddCount{};  ///< 지금까지 넣은 인원. 무작위 값을 고르는 씨앗입니다
        Uint32 mSeatedTotal{}; ///< 자리에 박힌 누적 인원

        Core::TArray<float> mLogoU{};  ///< 로고 자리의 가로 위치(칸 단위, 가운데가 0, 오른쪽이 +). 채우는 순서입니다
        Core::TArray<float> mLogoV{};  ///< 로고 자리의 세로 위치(칸 단위, 맨 아래 줄이 0)
        Uint32 mLogoRows{};            ///< 로고 자리의 세로 줄 수
        Uint32 mLogoBuiltColumns{};    ///< 로고 자리를 만든 가로 칸 수
        float mLogoBuiltThreshold{};   ///< 로고 자리를 만든 문턱값. 둘 중 하나라도 설정이 바뀌면 다시 만듭니다
        bool mLogoBuiltRandom{};       ///< 로고 자리를 무작위 순서로 만들었으면 true
        Core::TArray<Uint32> mLogoOrder{}; ///< 채우는 순번 → 로고 자리 번호. 무작위 순서가 아니면 0, 1, 2, ...

        /** @brief 들어 있는 인원입니다. */
        Uint32 Num() const {
            return static_cast<Uint32>(mLocalX.size());
        }

        /** @brief 모두 비웁니다. */
        void Clear() {
            *this = FCrowdOrbit{};
        }

        /** @brief 로고 모양으로 그리는지 봅니다. 로고 자리가 하나도 없으면 구로 그립니다. */
        bool IsLogo(const Engine::FCrowdSettings& Settings) const {
            return Settings.mOrbitShape == Engine::ECrowdOrbitShape::Logo && !mLogoU.empty();
        }

        /** @brief 로고 평면이 향하는 쪽(보는 사람 쪽) 단위 벡터의 X, Y입니다. */
        static void LogoNormal(const Engine::FCrowdSettings& Settings, float& OutX, float& OutY) {
            constexpr float DegreesToRadians{3.14159265358979f / 180.0f};
            OutX = std::cos(Settings.mLogoYawDegrees * DegreesToRadians);
            OutY = std::sin(Settings.mLogoYawDegrees * DegreesToRadians);
        }

        /** @brief 인원 N일 때 구의 목표 반지름입니다. 4πR² = N × 간격² 에서 나옵니다. */
        static float TargetRadius(Uint32 Count, const Engine::FCrowdSettings& Settings) {
            constexpr float FourPi{12.5663706f};
            const float Spacing{std::max(Settings.mOrbitSpacing, 0.05f)};
            return std::max(Settings.mOrbitMinRadius, Spacing * std::sqrt(static_cast<float>(Count) / FourPi));
        }

        /** @brief 기준점 높이입니다. 구는 바닥이 출구보다 mOrbitLift 위에 있도록 반지름만큼 올리고, 로고는 맨 아래 줄이 mOrbitLift에 놓입니다. */
        float CenterZ(const Engine::FCrowdSettings& Settings) const {
            return mFloorZ + Settings.mOrbitLift + (IsLogo(Settings) ? 0.0f : mRadius);
        }

        /** @brief k번째 구 자리의 단위 방향입니다(피보나치 구). k = N - 1이 맨 아래입니다. */
        static void SlotDirection(Uint32 Slot, Uint32 Count, float& OutX, float& OutY, float& OutZ) {
            constexpr float GoldenAngle{2.39996323f};
            const float Z{1.0f - (2.0f * static_cast<float>(Slot) + 1.0f) / static_cast<float>(std::max(Count, 1u))};
            const float Ring{std::sqrt(std::max(1.0f - Z * Z, 0.0f))};
            const float Angle{static_cast<float>(Slot) * GoldenAngle};
            OutX = Ring * std::cos(Angle);
            OutY = Ring * std::sin(Angle);
            OutZ = Z;
        }

        /**
         * @brief 로고 비트맵을 가로 mLogoColumns칸으로 줄여 자리를 만듭니다.
         * @details 세로 칸 수는 원본 비율로 정합니다. 칸 하나가 덮는 원본 픽셀 중 칠해진 비율이 mLogoFillThreshold 이상이면 자리입니다.
         *          순서는 왼쪽 열부터, 열 안에서는 위에서 아래입니다.
         */
        void BuildLogo(const Engine::FCrowdSettings& Settings) {
            const Uint32 Columns{std::clamp(Settings.mLogoColumns, 4u, CrowdLogoBitmap::Width)};
            const float Threshold{std::clamp(Settings.mLogoFillThreshold, 0.01f, 1.0f)};

            if (Columns == mLogoBuiltColumns && Threshold == mLogoBuiltThreshold && Settings.mLogoRandomOrder == mLogoBuiltRandom) {
                return;
            }

            mLogoBuiltColumns = Columns;
            mLogoBuiltThreshold = Threshold;
            mLogoBuiltRandom = Settings.mLogoRandomOrder;
            mLogoU.clear();
            mLogoV.clear();
            mLogoOrder.clear();

            const float CellWidth{static_cast<float>(CrowdLogoBitmap::Width) / static_cast<float>(Columns)};
            const Uint32 Rows{std::max(1u, static_cast<Uint32>(std::lround(static_cast<float>(CrowdLogoBitmap::Height) / CellWidth)))};
            const float CellHeight{static_cast<float>(CrowdLogoBitmap::Height) / static_cast<float>(Rows)};
            mLogoRows = Rows;

            for (Uint32 Column{}; Column < Columns; ++Column) {
                const Uint32 X0{static_cast<Uint32>(static_cast<float>(Column) * CellWidth)};
                const Uint32 X1{std::min(CrowdLogoBitmap::Width, std::max(X0 + 1u, static_cast<Uint32>(std::ceil(static_cast<float>(Column + 1) * CellWidth))))};

                for (Uint32 Row{}; Row < Rows; ++Row) {
                    const Uint32 Y0{static_cast<Uint32>(static_cast<float>(Row) * CellHeight)};
                    const Uint32 Y1{std::min(CrowdLogoBitmap::Height, std::max(Y0 + 1u, static_cast<Uint32>(std::ceil(static_cast<float>(Row + 1) * CellHeight))))};
                    Uint32 Filled{};
                    Uint32 Total{};

                    for (Uint32 Y{Y0}; Y < Y1; ++Y) {
                        for (Uint32 X{X0}; X < X1; ++X) {
                            Filled += CrowdLogoBitmap::Rows[Y][X] == '#' ? 1u : 0u;
                            ++Total;
                        }
                    }

                    if (Total != 0 && static_cast<float>(Filled) >= Threshold * static_cast<float>(Total)) {
                        mLogoU.push_back(static_cast<float>(Column) - static_cast<float>(Columns - 1) * 0.5f);
                        mLogoV.push_back(static_cast<float>(Rows - 1 - Row));
                    }
                }
            }

            // 채우는 순서: 무작위면 정수 해시로 고정된 순서를 섞습니다(Fisher-Yates). 매번 같은 순서라 다시 만들어도 자리가 튀지 않습니다.
            const Uint32 Pixels{static_cast<Uint32>(mLogoU.size())};
            mLogoOrder.resize(Pixels);

            for (Uint32 Index{}; Index < Pixels; ++Index) {
                mLogoOrder[Index] = Index;
            }

            if (mLogoBuiltRandom) {
                for (Uint32 Index{Pixels}; Index > 1; --Index) {
                    const Uint32 Pick{std::min(static_cast<Uint32>(HashUnit(Index * 7919u + 17u) * static_cast<float>(Index)), Index - 1)};
                    std::swap(mLogoOrder[Index - 1], mLogoOrder[Pick]);
                }
            }
        }

        /**
         * @brief 모양의 기준점을 직접 정합니다. 출구가 없는 연출 맵(천국)에서 씁니다. 첫 도착으로 기준점을 정하는 것보다 먼저 부릅니다.
         * @param[in] X 기준점 X
         * @param[in] Y 기준점 Y
         * @param[in] FloorZ 모양 바닥 기준 높이. 모양은 이보다 mOrbitLift 위에 뜹니다
         */
        void SetAnchor(float X, float Y, float FloorZ, const Engine::FCrowdSettings& Settings) {
            mHasCenter = true;
            mCenterX = X;
            mCenterY = Y;
            mFloorZ = FloorZ;
            mRadius = TargetRadius(std::max(Num(), 1u), Settings);
        }

        /**
         * @brief 종료 카메라가 볼 모양의 가운데(월드)와 너비·높이(m)입니다. 인원이 없으면 false입니다.
         */
        bool GetFocus(const Engine::FCrowdSettings& Settings, float& OutX, float& OutY, float& OutZ, float& OutWidth, float& OutHeight) const {
            if (!mHasCenter || Num() == 0) {
                return false;
            }

            OutX = mCenterX;
            OutY = mCenterY;

            if (IsLogo(Settings)) {
                const float Spacing{std::max(Settings.mLogoSpacing, 0.05f)};
                OutWidth = static_cast<float>(mLogoBuiltColumns) * Spacing;
                OutHeight = static_cast<float>(mLogoRows) * Spacing;
                OutZ = CenterZ(Settings) + static_cast<float>(mLogoRows > 0 ? mLogoRows - 1 : 0) * Spacing * 0.5f;
                return true;
            }

            // 구는 사람 키만큼 바깥으로 튀어나오므로 지름에 2 m를 더해 잡습니다.
            OutWidth = mRadius * 2.0f + 2.0f;
            OutHeight = OutWidth;
            OutZ = CenterZ(Settings);
            return true;
        }

        /** @brief k번째 사람의 목표 자리(기준점 기준, 회전 전 좌표)입니다. */
        void SlotTarget(Uint32 Slot, Uint32 Count, const Engine::FCrowdSettings& Settings, float& OutX, float& OutY, float& OutZ) const {
            if (IsLogo(Settings)) {
                // 평면의 오른쪽 = (N.y, -N.x). 왼손 좌표계에서 N 쪽에 서서 평면을 볼 때 오른쪽입니다.
                float NormalX{};
                float NormalY{};
                LogoNormal(Settings, NormalX, NormalY);
                const Uint32 Pixels{static_cast<Uint32>(mLogoU.size())};
                const Uint32 Order{Slot % Pixels};
                const Uint32 Pixel{Order < mLogoOrder.size() ? mLogoOrder[Order] : Order};
                const float Layer{static_cast<float>(Slot / Pixels)};
                const float Spacing{std::max(Settings.mLogoSpacing, 0.05f)};
                const float Right{mLogoU[Pixel] * Spacing};
                const float Back{Layer * std::max(Settings.mLogoLayerDepth, 0.0f)};
                OutX = NormalY * Right - NormalX * Back;
                OutY = -NormalX * Right - NormalY * Back;
                OutZ = mLogoV[Pixel] * Spacing;
                return;
            }

            SlotDirection(Slot, Count, OutX, OutY, OutZ);
            OutX *= mRadius;
            OutY *= mRadius;
            OutZ *= mRadius;
        }

        /** @brief 순번을 섞어 0..1 난수를 만듭니다(정수 해시). 같은 순서면 매번 같은 값입니다. */
        static float HashUnit(Uint32 Seed) {
            Uint32 Hash{Seed * 0x9E3779B9u};
            Hash ^= Hash >> 16;
            Hash *= 0x85EBCA6Bu;
            Hash ^= Hash >> 13;
            Hash *= 0xC2B2AE35u;
            Hash ^= Hash >> 16;
            return static_cast<float>(Hash & 0xFFFFFFu) / 16777216.0f;
        }

        /**
         * @brief 출구에 도착한 사람 하나를 넣습니다. 가득 찼으면 넣지 않습니다(그냥 사라집니다).
         * @param[in] Arrival 도착한 사람의 위치, 방향, 출구 칸 중심입니다.
         */
        void Add(const Engine::FCrowdStats::FArrival& Arrival, const Engine::FCrowdSettings& Settings) {
            if (Num() >= Settings.mOrbitMaxMembers) {
                return;
            }

            if (Settings.mOrbitShape == Engine::ECrowdOrbitShape::Logo) {
                BuildLogo(Settings);
            }

            if (!mHasCenter) {
                mHasCenter = true;
                mCenterX = Arrival.mExitCenter.x;
                mCenterY = Arrival.mExitCenter.y;
                mFloorZ = Arrival.mExitCenter.z;
                mRadius = TargetRadius(1, Settings);
            }

            // 지금 발 위치를 회전 전 좌표로 바꿔 둡니다. 거기서부터 자리로 날아갑니다.
            const float DX{Arrival.mPosition.x - mCenterX};
            const float DY{Arrival.mPosition.y - mCenterY};
            const float Cos{std::cos(-mSpin)};
            const float Sin{std::sin(-mSpin)};
            mLocalX.push_back(DX * Cos - DY * Sin);
            mLocalY.push_back(DX * Sin + DY * Cos);
            mLocalZ.push_back(Arrival.mPosition.z - CenterZ(Settings));
            mAge.push_back(0.0f);
            mStartYaw.push_back(Arrival.mYaw);
            mAnimTime.push_back(Arrival.mAnimTime);
            mVariant.push_back(Arrival.mVariant);

            // 머리 방향(모든 방향에 고르게 퍼진 무작위 방향)과 그 축으로 돌리는 각을 사람마다 무작위로 정합니다.
            constexpr float TwoPi{6.28318530717959f};
            const Uint32 Seed{++mAddCount * 3u};
            const float UpZ{HashUnit(Seed) * 2.0f - 1.0f};
            const float UpRing{std::sqrt(std::max(1.0f - UpZ * UpZ, 0.0f))};
            const float UpAngle{HashUnit(Seed + 1u) * TwoPi};
            mUpX.push_back(UpRing * std::cos(UpAngle));
            mUpY.push_back(UpRing * std::sin(UpAngle));
            mUpZ.push_back(UpZ);
            mFacing.push_back(HashUnit(Seed + 2u) * TwoPi);
            mRemain.push_back(1.0e6f);
            mSeated.push_back(0);
        }

        /** @brief 모양을 돌리고, 사람마다 자기 자리 쪽으로 따라가게 합니다. */
        void Update(const Engine::FCrowdSettings& Settings, float DeltaTime) {
            const Uint32 Count{Num()};

            if (Count == 0) {
                return;
            }

            if (Settings.mOrbitShape == Engine::ECrowdOrbitShape::Logo) {
                BuildLogo(Settings);
            }

            constexpr float DegreesToRadians{3.14159265358979f / 180.0f};
            constexpr float TwoPi{6.28318530717959f};
            // 로고는 돌지 않습니다. 회전 전 좌표 = 월드 방향이 되도록 회전각을 0에 둡니다.
            mSpin = IsLogo(Settings) ? 0.0f : std::fmod(mSpin + Settings.mOrbitSpinDegrees * DegreesToRadians * DeltaTime, TwoPi);

            // 지수 감쇠로 따라갑니다. 프레임 속도가 달라도 같은 빠르기입니다.
            const float Follow{1.0f - std::exp(-std::max(Settings.mOrbitFollowSpeed, 0.0f) * DeltaTime)};
            const float OldCenterZ{CenterZ(Settings)};
            mRadius += (TargetRadius(Count, Settings) - mRadius) * Follow;
            // 반지름이 커지면 구 중심이 올라갑니다. 좌표는 중심 기준이라 그만큼 빼야 사람들이 같이 튀어 오르지 않습니다.
            const float CenterRise{CenterZ(Settings) - OldCenterZ};
            const float SeatDistance{std::max(Settings.mOrbitSeatDistance, 0.01f)};

            for (Uint32 Index{}; Index < Count; ++Index) {
                float TargetX{};
                float TargetY{};
                float TargetZ{};
                SlotTarget(Index, Count, Settings, TargetX, TargetY, TargetZ);

                mLocalZ[Index] -= CenterRise;
                mLocalX[Index] += (TargetX - mLocalX[Index]) * Follow;
                mLocalY[Index] += (TargetY - mLocalY[Index]) * Follow;
                mLocalZ[Index] += (TargetZ - mLocalZ[Index]) * Follow;
                mAge[Index] += DeltaTime;

                // 자리까지 남은 거리. 빛·꼬리와 "자리에 박힘" 판정에 씁니다.
                const float DX{TargetX - mLocalX[Index]};
                const float DY{TargetY - mLocalY[Index]};
                const float DZ{TargetZ - mLocalZ[Index]};
                mRemain[Index] = std::sqrt(DX * DX + DY * DY + DZ * DZ);

                if (mSeated[Index] == 0 && mRemain[Index] < SeatDistance) {
                    mSeated[Index] = 1;
                    ++mSeatedTotal;
                }
            }
        }
    };

}
