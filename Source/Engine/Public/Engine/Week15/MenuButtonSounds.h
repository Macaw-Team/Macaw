#pragma once

namespace Engine {
	class UButton;
	class USlider;
	class UUserWidget;
	class UWorld;

	// Week15 효과음 경로(Content 기준). 소리를 바꿀 때는 여기만 고친다
	// Generated/ 의 소리는 GameJam/Week15/Tools/BuildGeneratedSounds.py 로 만든다
	namespace Week15Sound {
		// 명령 확정: 강아지 짖는 소리 중 하나를 골라 낸다
		constexpr const char* CommandPlace[]{
			"Audio/Week15/Dog/dog_bark_01.wav",
			"Audio/Week15/Dog/dog_bark_02.wav",
			"Audio/Week15/Dog/dog_bark_03.wav",
		};
		constexpr const char* CommandRemove{"Audio/Week15/Generated/command_remove.wav"};
		constexpr const char* CommandRotate{"Audio/Week15/Generated/command_rotate.wav"};
		constexpr const char* CommandCycle{"Audio/Week15/Generated/command_cycle.wav"};
		// 스테이지 첫 출구 도착: 화려한 불꽃놀이
		constexpr const char* CrowdRescue{"Audio/Week15/Generated/crowd_rescue.wav"};
		// 스테이지 클리어 연출이 시작될 때: 첫 도착보다 큰 불꽃놀이
		constexpr const char* StageClearFireworks{"Audio/Week15/Generated/stage_clear_fireworks.wav"};
		// 탈출할 때마다 울리는 종소리. 탈출 비율이 높을수록 음높이를 올려 낸다
		constexpr const char* CrowdEscapePing{"Audio/Week15/Generated/crowd_escape_ping.wav"};
		// 추락과 용암에 빠짐: 끊기지 않고 이어지는 치이이익 반복음. 빠지는 사람이 있는 동안 커지고 없으면 잦아든다
		constexpr const char* CrowdSizzleLoop{"Audio/Week15/Generated/crowd_sizzle_loop.wav"};
		// 군중 이동 반복음
		constexpr const char* CrowdWalkLoop{"Audio/Week15/Generated/crowd_walk_loop.wav"};
		constexpr const char* PickupCollect{"Audio/Week15/Generated/pickup_collect.wav"};
		constexpr const char* SwitchPress{"Audio/Week15/Generated/switch_press.wav"};
		constexpr const char* VipJoin{"Audio/Week15/Generated/vip_join.wav"};
		constexpr const char* VipRescue{"Audio/Week15/Generated/vip_rescue.wav"};
		constexpr const char* VipFall{"Audio/Week15/Generated/vip_fall.wav"};
		constexpr const char* PlayerRespawn{"Audio/Week15/Generated/player_respawn.wav"};
		// 플레이어 점프(공중 점프는 같은 소리를 높여 낸다)와 착지
		constexpr const char* PlayerJump{"Audio/Week15/Generated/player_jump.wav"};
		constexpr const char* PlayerLand{"Audio/Week15/Player/player_land.wav"};
		// 플레이어 발소리: 걸은 거리마다 하나를 골라 낸다
		constexpr const char* PlayerFootstep[]{
			"Audio/Kenney/ImpactSounds/footstep_concrete_000.ogg",
			"Audio/Kenney/ImpactSounds/footstep_concrete_001.ogg",
			"Audio/Kenney/ImpactSounds/footstep_concrete_002.ogg",
			"Audio/Kenney/ImpactSounds/footstep_concrete_003.ogg",
			"Audio/Kenney/ImpactSounds/footstep_concrete_004.ogg",
		};
		// 용암 부글거림 반복음. 다른 후보는 Audio/Week15/Ambient/lava_bubbles_loop.wav
		constexpr const char* LavaAmbientLoop{"Audio/Week15/Ambient/lava_boiling_loop.ogg"};
		// 컨베이어 반복음. 다른 후보는 Audio/Week15/Ambient/conveyor_machine_01~11.ogg
		constexpr const char* ConveyorLoop{"Audio/Week15/Ambient/conveyor_rolling.ogg"};
		// 배경 음악: 시작 화면과 스테이지
		constexpr const char* MenuMusic{"Audio/Week15/Music/menu_carnival_rides.ogg"};
		constexpr const char* GameplayMusic{"Audio/Week15/Music/gameplay_fast_fight.wav"};
	}

	// World의 게임 인스턴스 오디오 서브시스템으로 Path(Content 기준)의 소리를 한 번 재생한다. Volume은 0~1
	// World나 오디오 서브시스템이 없으면 아무것도 하지 않는다
	void PlayWeek15Sound(const Engine::UWorld* World, const char* Path, float Volume = 1.0f);

	// Week15 메뉴 버튼에 호버·클릭 효과음을 연결한다
	// Owner는 버튼을 위젯 트리에 소유한 위젯이며, 소리를 낼 때 Owner의 HUD를 거쳐 오디오 서브시스템을 찾는다
	void BindMenuButtonSounds(Engine::UButton& Button, const Engine::UUserWidget& Owner);

	// 슬라이더에 호버 효과음을 연결하고, 끌기를 놓을 때 클릭 효과음을 내 바뀐 볼륨을 들려준다
	void BindMenuSliderSounds(Engine::USlider& Slider, const Engine::UUserWidget& Owner);
}
