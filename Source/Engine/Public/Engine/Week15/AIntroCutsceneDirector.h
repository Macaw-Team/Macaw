#pragma once

#include "Core/Math/FVector.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/AActor.h"
#include "Engine/Week15/FArrowGhostPreview.h"

#include "AIntroCutsceneDirector.generated.h"

namespace Engine {

	class ACrowdSpawner;
	class ALevelSequenceActor;
	class UCrowdSubsystem;
	class UCutsceneSubtitleWidget;
	enum class EPlayerInputMode : Uint8;

	// Week15 스테이지 시작 컷씬의 진행을 맡는 액터. 맵마다 하나 배치한다
	// 맵의 첫 레벨 시퀀스 액터가 재생하는 시간에 맞춰 군중을 내보내고 카메라를 흔들며, 재생이 끝나면 플레이어 카메라로 부드럽게 돌아간다
	// 맵 설정: 시퀀스 액터는 AutoPlay 켬 / RestoreOnFinish 끔, 군중 스포너는 SpawnOnBeginPlay를 끈다
	// 바닥 스위치를 기다리지 않는 스포너를 모두 내보낸다
	// 컷씬 중에는 조작과 게임 HUD를 막고(Esc 일시정지는 가능), Space·Enter·왼쪽 클릭 한 번으로 건너뛴다
	// 컷씬이 끝나면(건너뛰어도) 잠시 뒤에 명령 배치 안내 창을 띄운다. 게임 실행당 한 번만 띄운다
	UCLASS()
	class AIntroCutsceneDirector final : public Engine::AActor {
		GENERATED_BODY()

	public:
		AIntroCutsceneDirector();
		~AIntroCutsceneDirector() override;

	public:
		void BeginPlay() override;
		void Tick(float DeltaTime) override;
		void EndPlay() override;

	private:
		enum class EPhase : Uint8 {
			// 시퀀스 재생 중
			Playing,
			// 플레이어 카메라로 넘어가는 중
			Returning,
			// 컷씬이 끝나고 명령 배치 안내를 띄우기를 기다리는 중
			WaitingForHelp,
			Finished
		};

		Engine::ALevelSequenceActor* FindSequenceActor() const;
		// 군중을 내보낸다. 나온 뒤 잠시 지나면 UpdateCrowdHold가 제자리에 세운다
		void SpawnCrowds();
		// 군중을 세우고, 서 있는 군중이 있는 칸에 화살표가 놓이면 풀어 걷게 한다
		void UpdateCrowdHold(float DeltaTime);
		// 말풍선 자막을 띄운다. 컷씬 대사는 카메라가 플레이어로 돌아갈 때, 안내 문구는 군중이 풀릴 때 내린다
		void ShowSubtitle(const Core::FString& Text, bool Speech = true);
		// 스테이지 타이머(용암)를 멈추거나 다시 흐르게 한다. 군중이 걷기 시작할 때까지 멈춰 둔다
		void SetStageTimerPaused(bool Paused);
		void ShakeCamera();
		void PlaySound(const Core::FString& Path, float Volume) const;
		void ReturnToPlayerCamera();
		void FinishReturn();
		// 기다린 시간이 지났으면 명령 배치 안내를 띄운다. 지금 띄울 수 없으면 다음 Tick에 다시 시도한다
		void UpdatePlacementHelp(float DeltaTime);
		// 명령 배치 안내의 데모 GIF를 컷씬이 흐르는 동안 미리 읽는다. 안내를 이미 보였거나 다 읽었으면 아무것도 하지 않는다
		void PreloadPlacementHelp();
		void BeginCutscene();
		void EndCutscene();
		bool IsSkipPressed() const;
		// 시퀀스를 끝 상태로 보내고 군중을 내보낸 뒤 바로 플레이어 카메라로 바꾼다
		void Skip();
		void RestoreInput();

	private:
		// 군중을 내보내는 시퀀스 시간(초). 생성 칸이 문에 붙어 있어, 문이 열리기 전에 내보내면 닫힌 문을 뚫고 나온다
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mCrowdSpawnSeconds{3.2f};

		// 열린 문이 끝에 부딪히며 카메라가 흔들리는 시퀀스 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mDoorSlamSeconds{3.4f};

		// 시퀀스가 끝난 뒤 플레이어 카메라까지 넘어가는 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mReturnBlendSeconds{1.0f};

		// 닫힌 문이 두 번 덜컹거리는 시퀀스 시간(초)과 그때 내는 소리. 시퀀스의 문 흔들림에 맞춘다
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mFirstThudSeconds{2.02f};

		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mSecondThudSeconds{2.24f};

		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		Core::FString mThudSoundPath{"Audio/Week15/IntroCutscene/door_thud.wav"};

		// 열린 문이 끝에 부딪히며(mDoorSlamSeconds) 내는 소리
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		Core::FString mSlamSoundPath{"Audio/Week15/IntroCutscene/door_slam.wav"};

		// 컷씬이 끝난 뒤 명령 배치 안내를 띄우기까지의 시간(초)
		UPROPERTY(Edit, Serialize, Category = "Intro Cutscene")
		float mPlacementHelpDelaySeconds{2.0f};

		// 대기 무리 번호. 0이면 세워 둔 군중이 없다
		Uint32 mHoldGroup{};
		float mHoldElapsed{};
		// 군중이 나왔고 아직 세우지 않았는지
		bool mHoldPending{};
		// 플레이어가 조작할 수 있게 된 뒤 군중이 서 있은 시간(초)
		float mHoldHintElapsed{};
		// 시작할 때 타이머를 멈추기로 했고 아직 멈추지 못했는지
		bool mTimerPausePending{};
		// 이 디렉터가 타이머를 멈춰 둔 상태인지
		bool mTimerPaused{};
		CoreUObject::TObjectRef<Engine::UCutsceneSubtitleWidget> mSubtitle{};

		// 안내 창을 띄운 뒤(또는 이미 본 뒤) 첫 화살표를 놓을 때까지 놓일 화살표를 흐리게 미리 보여 준다
		Engine::FArrowGhostPreview mArrowGhost{};

		CoreUObject::TObjectRef<Engine::ALevelSequenceActor> mSequenceActor{};
		float mPlacementHelpWaited{};
		Int32 mThudCount{};
		EPhase mPhase{EPhase::Playing};
		// 안내 데모를 다 읽었거나 읽을 필요가 없어 더 부르지 않아도 되는지
		bool mPlacementDemosReady{};
		bool mCrowdSpawned{};
		bool mShaken{};
		bool mCutsceneActive{};
		Engine::EPlayerInputMode mSavedInputMode{};
	};

}
