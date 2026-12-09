#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Subsystem/UGameInstanceSubsystem.h"

#include "UVipRecordSubsystem.generated.h"

namespace Engine {
	class UWorld;

	// VIP 한 명의 결과. 뒤로 갈수록 좋은 결과이며 기록을 합칠 때 더 좋은 쪽을 남긴다
	enum class EVipStatus : Uint8 {
		// 아직 클리어 기록이 없음
		Unknown,
		// 구조를 기다림(합류하지 않았거나 아직 출구에 닿지 못함)
		Waiting,
		// 떨어짐
		Dead,
		// 출구에 도착함
		Saved
	};

	// 이번 판 VIP 한 명의 상태
	struct FVipRunEntry {
		Engine::EVipStatus mStatus{Engine::EVipStatus::Unknown};
		// 화면에 보일 이름(스테이지 목록의 이름, 없으면 "VIP 1"처럼 순번)
		Core::FString mName{};
	};

	// VIP 상태를 모아 두는 게임 인스턴스 서브시스템. 맵이 바뀌어도 남는다(파일에는 저장하지 않음)
	// 이번 판: 지금 월드의 VIP(AEscapeRecruit)가 시작할 때와 구출·추락할 때 알린다. 인게임 HUD(UVipStatusWidget)가 읽는다
	// 최고 기록: 스테이지를 클리어하면(UStageClearSubsystem) 이번 판 결과를 스테이지별 최고 기록에 합친다. 스테이지 선택 메뉴가 읽는다
	// 스테이지 진행: 열린 스테이지 중 가장 뒤의 목록 위치도 함께 둔다. 처음에는 첫 스테이지(튜토리얼)만 열려 있고, 클리어하면 다음 스테이지가 열린다
	// 스테이지는 Week15::GetLevels()의 목록 위치로 구분한다
	UCLASS()
	class UVipRecordSubsystem final : public Engine::UGameInstanceSubsystem {
		GENERATED_BODY()

	public:
		UVipRecordSubsystem();
		~UVipRecordSubsystem() override;

	public:
		// World의 Slot번째 VIP가 판을 시작했음을 알린다(구조 대기). 다른 월드가 알리면 이번 판을 새로 시작한다. Slot이 음수면 무시한다
		// 이름은 스테이지 목록(Week15Levels)에서 가져온다
		void BeginRunVip(const Engine::UWorld* World, Int32 Slot);

		// World의 Slot번째 VIP의 이번 판 상태를 바꾼다. 이번 판 월드가 아니거나 Slot이 음수면 무시한다
		void ReportRunStatus(const Engine::UWorld* World, Int32 Slot, Engine::EVipStatus Status);

		// World의 이번 판 VIP 목록(순번 순서). 이번 판 월드가 아니면 빈 목록
		// 맵에 없는 순번은 상태가 Unknown이다
		const Core::TArray<Engine::FVipRunEntry>& GetRun(const Engine::UWorld* World) const;

		// World 스테이지의 이번 판 결과를 최고 기록에 합친다. 이번 판 목록은 그대로 둔다(HUD가 계속 보인다)
		// 스테이지가 끝난 것이므로 그때까지 구출하지 못한(대기 중인) VIP는 먼저 사망으로 바꾼다
		void CommitRun(const Engine::UWorld* World);

		// 스테이지가 끝났을 때(클리어·실패) 아직 구출하지 못한(대기 중인) World의 VIP를 모두 사망으로 바꾼다
		void MarkUnrescuedDead(const Engine::UWorld* World);

		// LevelIndex보다 뒤 스테이지들의 VIP 최고 기록을 지운다(앞 스테이지를 다시 해 기록이 바뀜). 진행(열린 스테이지)은 그대로 둔다
		void ResetLevelsAfter(Int32 LevelIndex);

		// LevelIndex번째 스테이지의 Slot번째 VIP 최고 기록. 기록이 없으면 Unknown
		Engine::EVipStatus GetVipStatus(Int32 LevelIndex, Int32 Slot) const;

		// LevelIndex번째 스테이지에 그릴 VIP 수. 목록의 VIP 수와 기록된 VIP 수 중 큰 값
		Int32 GetVipCount(Int32 LevelIndex) const;

		// LevelIndex번째 스테이지까지 연다. 이미 더 뒤까지 열려 있으면 그대로 둔다. 목록 밖이면 마지막 스테이지까지 연다
		void UnlockLevel(Int32 LevelIndex);

		// 모든 스테이지를 연다(디버그용)
		void UnlockAllLevels();

		// 열린 스테이지 중 가장 뒤의 목록 위치. 최소 0(첫 스테이지)
		Int32 GetLastUnlockedLevelIndex() const;

	private:
		Engine::FVipRunEntry* FindRunEntry(const Engine::UWorld* World, Int32 Slot);

	private:
		// 목록 위치마다 VIP 순번별 최고 기록
		Core::TArray<Core::TArray<Engine::EVipStatus>> mBest{};
		// 이번 판 월드와 그 VIP 목록. 월드 주소는 구분에만 쓰고 따라가지 않는다
		const Engine::UWorld* mRunWorld{};
		Core::TArray<Engine::FVipRunEntry> mRun{};
		// 열린 스테이지 중 가장 뒤의 목록 위치
		Int32 mLastUnlockedLevelIndex{};
	};

}
