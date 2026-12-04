#pragma once

namespace Engine {
	class UButton;
	class USlider;
	class UUserWidget;

	// Week15 메뉴 버튼에 호버·클릭 효과음을 연결한다
	// Owner는 버튼을 위젯 트리에 소유한 위젯이며, 소리를 낼 때 Owner의 HUD를 거쳐 오디오 서브시스템을 찾는다
	void BindMenuButtonSounds(Engine::UButton& Button, const Engine::UUserWidget& Owner);

	// 슬라이더에 호버 효과음을 연결하고, 끌기를 놓을 때 클릭 효과음을 내 바뀐 볼륨을 들려준다
	void BindMenuSliderSounds(Engine::USlider& Slider, const Engine::UUserWidget& Owner);
}
