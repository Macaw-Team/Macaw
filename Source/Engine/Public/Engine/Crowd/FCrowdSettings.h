/**
 * @file FCrowdSettings.h
 * @brief 군중 움직임의 조정 변수를 모읍니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/Reflection/TNativeEnum.h"

#include "FCrowdSettings.generated.h"

namespace Engine {

    /**
     * @brief 군중을 화면에 그리는 방식입니다. 박스 코드는 지우지 않고 선택으로 둡니다.
     */
    UENUM()
    enum class ECrowdRenderMode : Uint8 {
        Boxes, ///< 사람마다 큐브 액터를 놓습니다. 시뮬레이션 확인용입니다.
        Bat,   ///< BAT 인스턴싱으로 캐릭터를 그립니다. 액터를 만들지 않습니다.
        Both   ///< 둘 다 그립니다. 위치 비교와 디버깅용입니다.
    };

    /**
     * @brief 출구에 도착한 사람들이 허공에 만드는 모양입니다.
     */
    UENUM()
    enum class ECrowdOrbitShape : Uint8 {
        Sphere, ///< 도는 구. 인원이 늘수록 커집니다
        Logo    ///< 로고 비트맵 모양의 세로 평면. 자리보다 많으면 뒤로 한 겹씩 더 쌓습니다
    };

    /**
     * @brief 군중 움직임의 조정 변수입니다. 값은 코드에 박지 않고 여기서 바꿉니다.
     * @details 리플렉션 구조체라 ACrowdSpawner의 디테일 패널에서 바로 고치고 맵에 저장할 수 있습니다.
     *          스포너가 플레이를 시작할 때 이 값을 군중 서브시스템에 넘깁니다.
     * @note 기본값은 걷기 3 m/s 기준입니다. 걷기 속도를 k배로 바꾸면 초당 값(TurnRateDegrees, MaxPushSpeed, PushStrength)도 k배로 바꾸고,
     *       길이(m)와 비율 값은 그대로 둡니다. 그러면 같은 길을 k배 빠르게 걸어 모퉁이 전후 밀도가 그대로 유지됩니다.
     */
    USTRUCT()
    struct FCrowdSettings {
        GENERATED_BODY()

        // 최대 인원
        UPROPERTY(Edit, Serialize, Category = "Crowd Spawn")
        Uint32 mMaxAgents{5000};

        // 1초에 만드는 인원(스포너마다). 프레임 속도와 상관없이 같은 빠르기로 나옵니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Spawn")
        float mSpawnPerSecond{15.0f};

        // 몸 반경(m). 캐릭터 캡슐과 같습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Walk")
        float mAgentRadius{0.2f};

        // 걷기 속도(m/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Walk")
        float mWalkSpeed{4.0f};

        // 사람마다 걷기 속도를 이 비율만큼 다르게 줍니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Walk")
        float mWalkSpeedJitter{0.15f};

        // 계단을 오를 때 걷기 속도 비율
        UPROPERTY(Edit, Serialize, Category = "Crowd Walk")
        float mStairsUpSpeedScale{0.7f};

        // 계단을 내려갈 때 걷기 속도 비율
        UPROPERTY(Edit, Serialize, Category = "Crowd Walk")
        float mStairsDownSpeedScale{0.85f};

        // 회전 속도 상한(도/초). 꺾을 때 곡선을 만듭니다. 곡선 반지름 = 걷기 속도 ÷ 회전 속도
        UPROPERTY(Edit, Serialize, Category = "Crowd Turn")
        float mTurnRateDegrees{236.0f};

        // 사람마다 회전 속도를 이 비율만큼 다르게 줍니다. 모두 같은 곡선을 그리지 않게 합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Turn")
        float mTurnRateJitter{0.2f};

        // 꺾는 동안 줄이는 속도의 하한 비율. 남은 각도가 클수록 느리게 걷다가 방향이 맞으면 원래 속도로 돌아옵니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Turn")
        float mTurnSlowdown{0.45f};

        // 이보다 가까우면 서로 밀어내는 중심 간 거리(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mPersonalSpace{0.7f};

        // 이웃 찾기용 격자 칸 크기(m). 맵 칸과 따로 둡니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mNeighborCellSize{1.0f};

        // 한 사람이 보는 이웃 수 상한
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        Uint32 mMaxNeighbors{4};

        // 겹친 거리 1m당 밀어내는 속도(1/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mPushStrength{8.6f};

        // 밀어내는 속도의 상한(m/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mMaxPushSpeed{4.3f};

        // 앞사람을 보고 감속하기 시작하는 거리(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mLookAhead{1.0f};

        // 속도 비율이 이보다 낮으면 막힘 대기로 봅니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mBlockedThreshold{0.15f};

        // 막혀도 이 비율만큼은 앞으로 밉니다. 0이면 마주 선 사람끼리 영영 멈춥니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        float mMinSpeedScale{0.15f};

        // 이웃에게 밀려서도 가장자리 밖으로 떨어질 수 있는지. 벽 앞에 멈춘 무리에서 가장자리 사람이 밀려 떨어지게 합니다. 끄면 스스로 걸어 나갈 때만 떨어집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Spacing")
        bool mAllowPushOffEdges{true};

        // 플레이어 캡슐과 겹친 거리 1m당 사람을 밀어내는 속도(1/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerPushStrength{4.0f};

        // 플레이어가 다가오는 속도 중 사람에게 실어 주는 비율. 클수록 옆으로 비켜나기보다 앞으로 밀쳐집니다. 1보다 크면 플레이어보다 빨리 튕겨 나갑니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerCarryRatio{0.9f};

        // 플레이어가 사람을 밀어내는 속도의 상한(m/s). 사람끼리 밀어내기 상한(mMaxPushSpeed)과 따로 둡니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerMaxPushSpeed{6.0f};

        // 앞에 플레이어가 있을 때 비켜 가기 시작하는 거리(m, 캡슐 표면까지). 비켜 가는 동안 걷는 속도는 줄이지 않습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerAvoidDistance{2.0f};

        // 앞의 플레이어를 옆으로 비켜 가는 속도(m/s). 가까울수록 이 값에 가까워집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerAvoidSpeed{1.5f};

        // 넉백 세기. 플레이어가 다가오는 속도 × 이 값이 밀쳐진 사람이 받는 넉백 속도입니다(mPlayerMaxPushSpeed로 자름). 0이면 넉백이 없습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mKnockbackRatio{0.6f};

        // 플레이어가 달려와 밀칠 때의 전체 세기 배율. 다가오는 속도를 싣는 양(mPlayerCarryRatio), 넉백(mKnockbackRatio), 밀어내는 속도 상한(mPlayerMaxPushSpeed)에 함께 곱합니다. 1이면 예전 세기, 0.5면 절반입니다. 맵마다 저장된 위 값들은 그대로 두고 이것 하나로 줄입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mPlayerShoveScale{0.05f};

        // 넉백이 0으로 줄어드는 시간(초). 길수록 플레이어와 떨어진 뒤에도 멀리 밀려갑니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mKnockbackDuration{0.5f};

        // 넉백 중인 사람이 이웃에게 부딪혀 넘겨주는 넉백 비율. 0이면 연쇄가 없습니다. 1보다 작아야 연쇄가 저절로 잦아듭니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mKnockbackChainRatio{0.5f};

        // 넉백 중에 가장자리 밖으로 나가 떨어지기 시작할 때 위로 튀는 속도(m/s). 붕 떴다가 떨어지게 합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        float mFallPopSpeed{2.5f};

        // 플레이어에게 밀린 사람은 가장자리 밖으로 떨어질 수 있는지. mAllowPushOffEdges(사람끼리 밀기)와 따로 정합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Player")
        bool mPlayerPushOffEdges{true};

        // 낙하·점프 중력(m/s²)
        UPROPERTY(Edit, Serialize, Category = "Crowd Fall")
        float mGravity{9.8f};

        // 가장 낮은 바닥보다 이만큼 떨어지면 지웁니다(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Fall")
        float mFallRemoveDepth{20.0f};

        // 떨어지다 아래 바닥에 착지한 뒤 제자리에 멈춰 있는 시간(초). 착지 애니메이션 길이에 맞춥니다. 0이면 바로 걷습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Fall")
        float mLandPauseDuration{0.3f};

        // 용암에 빠진 뒤 타서 사라질 때까지 걸리는 시간(초). 이 동안 Fall 동작으로 허우적거리며 몸이 주황→빨강→검정으로 타고 가라앉습니다. 0이면 바로 사라집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnDuration{1.6f};

        // 다 탈 때까지 용암 속으로 가라앉는 깊이(m). 키(약 1.7m)보다 조금 작게 두면 마지막에 머리만 남았다가 사라집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnSinkDepth{1.2f};

        // 불꽃·연기 이펙트를 묶는 바닥 칸 크기(m). 같은 칸에서 여러 명이 빠져도 쿨다운 안에는 이펙트를 한 번만 터뜨립니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnEffectCellSize{2.0f};

        // 같은 칸에서 이펙트를 다시 터뜨리기까지 기다리는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnEffectCooldown{0.25f};

        // 동시에 타오르는 불 자리 최대 개수. 넘으면 가장 먼저 붙은 자리를 끕니다. 0이면 이펙트를 끕니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnEffectMaxActive{24};

        // 불 자리에 뿌릴 파티클 시스템. 에미터 순서는 0 연기, 1 불꽃, 2 튀는 불씨, 3 떠오르는 불똥이어야 하고, 에미터는 스스로 뿜지 않아야 합니다(Rate 0, Burst 없음, EmitterLoops 0). 비우면 이펙트를 끕니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava", Meta = (AssetType = "ParticleSystem", EmptyLabel = "None"))
        Core::FString mBurnEffectTemplate{"Particles/LavaBurn/P_LavaBurn.masset"};

        // 불 자리를 용암 표면보다 띄우는 높이(m). 물결 마루에 묻히지 않게 합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnEffectLift{0.15f};

        // 불 자리가 처음 생길 때 한꺼번에 뿌리는 연기 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnSmokeBurst{4};

        // 불 자리가 처음 생길 때 한꺼번에 뿌리는 불꽃 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnFlameBurst{14};

        // 불 자리가 처음 생길 때 사방으로 터지는 불씨 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnSparkBurst{120};

        // 불 자리가 처음 생길 때 떠오르는 불똥 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnRisingBurst{36};

        // 타는 동안 연기를 뿌리는 간격(초)과 한 번에 뿌리는 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnSmokeInterval{0.2f};
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnSmokePuff{2};

        // 타는 동안 불꽃을 뿌리는 간격(초)과 한 번에 뿌리는 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnFlameInterval{0.07f};
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnFlamePuff{3};

        // 타는 동안 불씨를 터뜨리는 간격(초)과 한 번에 터뜨리는 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnSparkInterval{0.15f};
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnSparkPuff{18};

        // 타는 동안 떠오르는 불똥을 뿌리는 간격(초)과 한 번에 뿌리는 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        float mBurnRisingInterval{0.08f};
        UPROPERTY(Edit, Serialize, Category = "Crowd Lava")
        Uint32 mBurnRisingPuff{9};

        // 점프를 시작하고 발이 땅에서 떨어질 때까지 제자리에서 Jump_Start를 재생하는 시간(초). Jump_Start에서 발이 떨어지는 시점에 맞춥니다. 0이면 바로 뜁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpTakeoffDelay{0.3f};

        // Jump_End 클립에서 발이 땅에 닿는 시각(초). 착지 이만큼 전에 Jump_End를 시작합니다. 클립 안 접촉 프레임 / 30fps입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpEndLeadTime{0.167f};

        // Jump_End 클립에서 발이 닿은 뒤 남은 길이(초). 착지 후 이 시간 동안 Jump_End 나머지를 재생하며 속도를 줄입니다. 클립 길이 - mJumpEndLeadTime입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpEndTailDuration{0.33f};

        // 점프 착지 후 Jump_End 나머지를 재생하는 동안의 이동 속도 배율(0~1). 0이면 멈추고, 1이면 줄이지 않습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpLandSpeedScale{0.4f};

        // 점프 수평 거리(칸). 점프 칸 중심에서 뛰어 이만큼 앞 칸 중심에 내려앉습니다. 2면 1칸짜리 구멍이나 1×1 블록을 넘습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpDistanceCells{2.0f};

        // 점프 최고 높이(m, 도약 발 높이 기준). 4면 그리드 층(2m) 2칸 높이까지 솟는 높은 포물선입니다. 건너는 블록이나 착지 바닥이 더 높으면 그보다 0.5m 높게 자동으로 올립니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mJumpHeight{4.0f};

        // 높이 점프 수평 거리(칸). 3이면 점프 칸 중심에서 3칸 앞 칸 중심에 내려앉아 사이의 2칸을 건너뜁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mHighJumpDistanceCells{3.0f};

        // 높이 점프 최고 높이(m, 도약 발 높이 기준). 일반 점프의 2배인 8(층 4칸)입니다. 건너는 블록이나 착지 바닥이 더 높으면 그보다 0.5m 높게 자동으로 올립니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Jump")
        float mHighJumpHeight{8.0f};

        // 디버그 박스로 그릴 최대 인원. 그 이상은 시간만 잽니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Debug")
        Uint32 mMaxDebugBoxes{1000};

        // 그리는 방식. 박스(시뮬레이션 확인용), BAT(캐릭터), 둘 다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        Engine::ECrowdRenderMode mRenderMode{Engine::ECrowdRenderMode::Bat};

        // 생성할 때 고르는 캐릭터 종류 수. 종류 목록은 FCrowdBatRenderer가 가진 표의 앞에서부터 쓰며 표보다 크면 표 크기로 줄입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        Uint32 mVariantCount{4};

        // 걷기 클립이 한 걸음씩 자연스럽게 보이는 이동 속도(m/s). 애니메이션 시간을 이 값으로 나눠 발이 미끄러지지 않게 합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatWalkNativeSpeed{1.4f};

        // 달리기 클립이 한 걸음씩 자연스럽게 보이는 이동 속도(m/s)입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatRunNativeSpeed{4.0f};

        // 사람 자신의 걷기 속도 대비 현재 속도가 이 비율 이상이면 달리기 동작을 씁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatRunSpeedRatio{0.6f};

        // 사람 자신의 걷기 속도 대비 현재 속도가 이 비율 미만이면 서 있는 동작을 씁니다. 그 사이는 걷기입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatIdleSpeedRatio{0.08f};

        // 클립(서기/걷기/달리기)을 고르는 속도 비율을 이 시간(초)으로 부드럽게 합니다. 0이면 매 프레임 순간 속도를 씁니다. 병목에서 클립이 번갈아 바뀌는 것을 줄입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatSpeedSmoothing{0.25f};

        // 클립이 바뀔 때 이전 클립에서 새 클립으로 포즈를 섞는 시간(초)입니다. 0이면 섞지 않고 바로 바꿉니다. 전환 중인 사람만 BAT 텍셀을 두 배 읽습니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatBlendTime{0.2f};

        // 캐릭터가 바라보는 방향을 진행 방향에 맞추는 보정 각도(도). 메시의 앞쪽 축이 +X가 아니면 맞춥니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Render")
        float mBatYawOffsetDegrees{0.0f};

        // 켜면 출구에 도착한 사람이 사라지지 않고 출구 위 허공의 구 표면에 모여 돕니다(인간 구). 도착 수는 그대로 셉니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        bool mOrbitEnabled{false};

        // 구에 모을 최대 인원. 넘으면 예전처럼 그냥 사라집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        Uint32 mOrbitMaxMembers{5000};

        // 구 표면에서 사람 사이 간격(m). 반지름 = 간격 × √(인원 ÷ 4π)라 인원이 늘수록 구가 커집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitSpacing{0.6f};

        // 구의 최소 반지름(m). 처음 몇 명일 때 너무 작게 뭉치지 않게 합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitMinRadius{1.0f};

        // 구 바닥이 출구 바닥보다 떠 있는 높이(m). 구가 커지면 중심이 올라가 바닥은 이 높이에 머뭅니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitLift{2.5f};

        // 구 전체가 세로축으로 도는 속도(도/초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitSpinDegrees{30.0f};

        // 사람이 자기 자리로 따라가는 빠르기(1/초). 클수록 빨리 붙습니다. 날아오르는 속도도 이것으로 정해집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitFollowSpeed{2.0f};

        // 도착 뒤 몸을 똑바로 선 자세에서 구 바깥쪽을 향하는 자세로 바꾸는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitTurnTime{1.0f};

        // 도착한 사람들이 만드는 모양. 구 또는 로고
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        Engine::ECrowdOrbitShape mOrbitShape{Engine::ECrowdOrbitShape::Sphere};

        // 켜면 구·로고 위 사람마다 머리 방향과 바라보는 방향이 무작위입니다. 끄면 머리가 구 바깥쪽(로고는 보는 쪽)을 향합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        bool mOrbitRandomPose{true};

        // 로고 가로 칸 수(해상도). 세로 칸 수는 비트맵 비율로 정해집니다. 이름 글씨는 160칸에 맞춰 그렸습니다(160칸이면 64줄, 1942자리)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        Uint32 mLogoColumns{160};

        // 로고를 이루는 사람 사이 간격(m). 로고 크기도 이것으로 바뀝니다. 너비 = 가로 칸 수 × 간격(160칸 × 0.5 = 80 m, 높이 32 m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mLogoSpacing{0.5f};

        // 로고가 향하는 방향(도). 0이면 +X 쪽에서 똑바로 읽히고, 90이면 +Y 쪽에서 읽힙니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mLogoYawDegrees{0.0f};

        // 자리보다 사람이 많을 때 뒤로 쌓는 겹 사이 거리(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mLogoLayerDepth{0.6f};

        // 로고 칸 하나에서 원본 픽셀이 이 비율 이상 칠해져 있으면 자리로 씁니다. 낮추면 글씨가 굵어집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mLogoFillThreshold{0.4f};

        // 로고에 들어간 사람을 그리는 크기 비율(1 = 원래 크기). 사람 키(약 1.8 m)가 칸 간격보다 크면 이웃과 겹쳐 글자가 뭉개집니다. 0.35면 키가 약 0.6 m로 간격 0.5와 비슷해집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mLogoPersonScale{0.35f};

        // 클리어 카메라 연동. 구·로고(OrbitEnabled)를 켠 맵에서만 동작합니다. 스테이지 클리어(UStageClearSubsystem) 카메라가 구·로고 정면을 잡고 휠로 줌인·줌아웃합니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        bool mShowcaseEnabled{true};

        // 구를 볼 때 카메라가 구 둘레를 도는 속도(도/초). 로고는 돌지 않고 정면에서 봅니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcaseSpinDegrees{8.0f};

        // 카메라가 내려다보는 각(도). 0이면 수평입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcasePitchDegrees{10.0f};

        // 휠 한 칸에 바뀌는 거리 비율. 0.12면 한 칸에 12%씩 다가가거나 멀어집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcaseZoomStep{0.12f};

        // 가장 가까이 줌인했을 때 거리 비율(모양이 화면에 꽉 차는 거리 = 1)
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcaseMinZoom{0.25f};

        // 가장 멀리 줌아웃했을 때 거리 비율
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcaseMaxZoom{3.0f};

        // 휠로 정한 거리로 따라가는 빠르기(1/초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Showcase")
        float mShowcaseZoomSmooth{6.0f};

        // 켜면 로고 자리를 무작위 순서로 채웁니다. 사람이 자리보다 적어도 로고 전체가 흐리게 보이고, 많을수록 진해집니다. 끄면 왼쪽 열부터 글씨를 쓰듯 채웁니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        bool mLogoRandomOrder{false};

        // 구·로고로 날아가는 동안 몸이 흰빛으로 빛나는 세기(0 = 끔, 1 = 가장 밝음). 자리에 가까워질수록 원래 색으로 돌아옵니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitFlightGlow{0.0f};

        // 자리까지 남은 거리가 이보다 멀면 가장 밝게 빛납니다(m). 가까워질수록 빛이 줄어듭니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitGlowDistance{8.0f};

        // 자리까지 남은 거리가 이보다 가까워지면 "자리에 박힘"으로 셉니다(m). 천국 연출이 이때 소리를 냅니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitSeatDistance{0.4f};

        // 켜면 구·로고로 날아가는 사람 뒤에 빛 꼬리 파티클을 남깁니다(상한·간격·에셋은 "Crowd Ascend"의 꼬리 설정을 같이 씁니다)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        bool mOrbitFlightTrail{false};

        // 0보다 크면 날아가는 동안은 원래 크기로 똑바로 서서(Idle 클립) 오고, 자리까지 이 거리(m) 안에 들어와서야 로고 자세·크기로 바뀝니다.
        // 0이면 예전처럼 들어온 뒤 OrbitTurnTime 동안 바로 바뀝니다(멀리서 작은 점처럼 보임)
        UPROPERTY(Edit, Serialize, Category = "Crowd Orbit")
        float mOrbitArriveBlendDistance{0.0f};

        // 켜면 출구에 도착한 사람이 그 자리에서 흰빛으로 밝아지며 하늘로 솟아올라 사라집니다(인간 구를 켜면 구가 먼저입니다). 도착 수는 그대로 셉니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        bool mAscendEnabled{false};

        // 솟기 전에 살짝 웅크리는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendCrouchTime{0.3f};

        // 웅크릴 때 몸이 내려가는 깊이(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendCrouchDepth{0.15f};

        // 튀어오르는 처음 속도(m/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendStartSpeed{1.2f};

        // 솟는 가속도(m/s²). 클수록 빠르게 빠집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendAcceleration{2.5f};

        // 가장 빠른 상승 속도(m/s)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendMaxSpeed{8.0f};

        // 출구 바닥보다 이만큼 올라가면 사라집니다(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendVanishHeight{45.0f};

        // 솟는 사람의 흰빛 세기(0 = 끔, 1 = 가장 밝음). 크면 사람 대신 빛 덩어리로 보입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendGlow{0.2f};

        // 도착한 순간부터 가장 밝아질 때까지 걸리는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendGlowTime{1.0f};

        // 빛 꼬리를 동시에 다는 최대 인원. 나머지는 몸만 빛납니다. 0이면 꼬리 없음
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mAscendTrailMax{150};

        // 꼬리 파티클을 한 사람에게 뿌리는 간격(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendTrailInterval{0.08f};

        // 한 번에 뿌리는 꼬리 파티클 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mAscendTrailBurst{1};

        // 꼬리를 다는 사람마다 몸 전체를 감싸는 빛기둥(에셋의 에미터 3 Beam)을 꼬리 간격마다 이만큼씩 뿌립니다. 0이면 끔.
        // 짧게 살아 사람을 따라 오르므로, 빛기둥 안에 든 채 승천하는 것처럼 보입니다(동시 인원은 꼬리 상한과 같습니다)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mAscendBeamBurst{10};

        // 켜면 솟는 사람을 Idle 클립(똑바로 선 채 들려 올라감)으로 그립니다. 끄면 Fall 클립(팔다리를 휘저음)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        bool mAscendIdlePose{true};

        // 사람이 솟는 출구 위에 내려오는 빛줄기(옅은 빛 안개 + 떠오르는 금빛 알갱이). 0이면 끔. 한 번에 뿌리는 빛 안개 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mAscendColumnHaze{3};

        // 빛줄기에서 한 번에 뿌리는 금빛 알갱이 수
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mAscendColumnMotes{8};

        // 빛줄기를 뿌리는 간격(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendColumnInterval{0.12f};

        // 빛줄기 반지름(m). 출구 가운데 둘레에 뿌립니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mAscendColumnRadius{3.0f};

        // 꼬리 파티클 에셋(에미터 0 꼬리, 1 금빛 알갱이, 2 빛 안개, 스스로 뿜지 않음). 모양은 에셋에서 고칩니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend", Meta = (AssetType = "ParticleSystem", EmptyLabel = "None"))
        Core::FString mAscendTrailTemplate{"Particles/Heaven/P_AscendTrail.masset"};

        // 켜면 스테이지 클리어 뒤 천국(WorldSettings의 DefaultTargetMap)으로 자동으로 넘어갑니다. 남은 게임은 흰 화면 뒤에서 빨리 끝까지 돌려 구출 인원을 셉니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        bool mHeavenTransitionEnabled{false};

        // 클리어(배너) 뒤 맵을 보여 주는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenDelaySeconds{4.0f};

        // 흰 화면으로 덮는 시간(초)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenFadeSeconds{1.0f};

        // 흰 화면 뒤에서 남은 게임을 돌리는 배속(월드 시간 배율)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenFinishTimeScale{30.0f};

        // 남은 게임을 돌리는 최대 실제 시간(초). 넘으면 그때 살아 있는 사람도 구출로 셉니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenFinishMaxSeconds{8.0f};

        // 배속 중 한 프레임에 군중을 나눠 돌리는 최대 횟수(한 번 = 최대 0.05초). 클수록 정확하지만 프레임이 무거워집니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        Uint32 mHeavenFinishMaxSubsteps{30};

        // 켜면 흰 화면 전에 카메라가 맵(지옥)을 내려다보다가 하늘로 고개를 듭니다. 구원받아 올라간다는 걸 보여 줍니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        bool mHeavenLookEnabled{true};

        // 맵을 내려다보는 시간(초)과 그때 고개 숙인 각도(도, 음수 = 아래)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookDownSeconds{2.5f};

        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookDownPitch{-50.0f};

        // 하늘로 고개를 드는 시간(초)과 마지막 각도(도, 양수 = 위). 흰 화면은 고개를 다 든 뒤 덮입니다
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookUpSeconds{3.5f};

        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookUpPitch{70.0f};

        // 내려다보는 동안 뒤로 물러나며 올라가는 높이(m)와, 고개를 들며 함께 솟는 높이(m)
        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookPullBack{15.0f};

        UPROPERTY(Edit, Serialize, Category = "Crowd Ascend")
        float mHeavenLookRise{30.0f};
    };

}
