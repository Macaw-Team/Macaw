#include "Engine/Week15/UControlsBarWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Knob.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/Subsystem/UScreenTransitionSubsystem.h"
#include "Engine/UGameInstance.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogControlsBar, Log, All);

		// 띠가 올라오는/내려가는 시간(초)
		constexpr float SlideInSeconds{0.5f};
		constexpr float SlideOutSeconds{0.35f};
		// 첫 프레임처럼 긴 프레임이 연출을 건너뛰지 않게 한 프레임 시간을 제한한다
		constexpr float MaxStepSeconds{1.0f / 30.0f};

		// 아래 검은 띠 높이(px)
		constexpr float BarHeight{100.0f};
		// 아이콘 묶음 한 칸의 크기(px), 여러 줄 묶음은 줄 수로 나눠 같은 높이에 맞춘다
		constexpr float IconSize{70.0f};
		// 설명 글자 크기(px)
		constexpr float LabelFontSize{26.0f};
		// 아래 간격들은 아이콘의 투명 여백을 뺀, 눈에 보이는 가장자리끼리의 거리다
		// 항목 사이 간격(px)
		constexpr float EntryGap{70.0f};
		// 아이콘과 설명 글자 사이 간격(px)
		constexpr float LabelGap{16.0f};
		// 함께 쓰는 입력의 아이콘 묶음 사이에 넣는 글자와 그 양옆 간격(px)
		constexpr const char* JoinerText{"+"};
		constexpr float JoinerGap{14.0f};

		// 폭 표에 없는 글자의 폭은 글자 크기 × 이 비율로 어림한다
		constexpr float UnknownCharWidthRatio{0.6f};
		constexpr float LabelHeightPerFontSize{1.5f};

		// H 안내: 화면 왼쪽 아래 끝에서의 여백(px)
		constexpr float HintMargin{20.0f};
		constexpr const char* HintText{"HELP"};
		constexpr const char* HintIconName{"keyboard_h"};
		// 글자 크기와 아이콘-글자 간격은 아이콘 크기에 비례한다
		constexpr float HintFontPerIconSize{0.4f};
		constexpr float HintGapPerIconSize{0.02f};
		Core::TKnob<float> HintIconSize{"HelpHint.IconSize", 48.0f, 24.0f, 80.0f}; // KNOB:
		Core::TKnob<float> HintOpacity{"HelpHint.Opacity", 0.5f, 0.0f, 1.0f}; // KNOB:

		const FVector4 BarColor{0.0f, 0.0f, 0.0f, 1.0f};
		const FVector4 IconColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};

		// 아이콘이 들어 있는 폴더(콘텐츠 루트 기준)
		constexpr const char* IconDirectory{"UI/ControlPrompts/"};

		// 글자 하나의 가로 치수(글자 크기에 곱하는 값): 다음 글자까지의 거리와 그려지는 부분의 좌우 끝
		struct FGlyphWidth {
			char mCharacter;
			float mAdvance;
			float mLeft;
			float mRight;
		};

		// 위젯에서 글자 폭을 잴 API가 없어 Engine/Content/Fonts/Default.json 의 값을 옮겨 둔다. 폰트를 바꾸면 함께 고친다
		constexpr FGlyphWidth GlyphWidths[]{
			{'A', 0.6455f, -0.0522f, 0.6978f},
			{'B', 0.6191f, 0.0127f, 0.6377f},
			{'C', 0.6934f, -0.0254f, 0.7246f},
			{'D', 0.6855f, 0.0127f, 0.7002f},
			{'E', 0.5674f, 0.0137f, 0.5762f},
			{'F', 0.5566f, 0.0098f, 0.5723f},
			{'G', 0.7090f, -0.0220f, 0.7280f},
			{'H', 0.7061f, 0.0098f, 0.6973f},
			{'I', 0.2441f, 0.0127f, 0.2314f},
			{'J', 0.5156f, -0.0308f, 0.5005f},
			{'K', 0.6211f, 0.0132f, 0.6694f},
			{'L', 0.5332f, 0.0049f, 0.5674f},
			{'M', 0.8525f, 0.0044f, 0.8481f},
			{'N', 0.7178f, 0.0151f, 0.7026f},
			{'O', 0.7266f, -0.0117f, 0.7383f},
			{'P', 0.6045f, 0.0063f, 0.6313f},
			{'Q', 0.7266f, -0.0117f, 0.7383f},
			{'R', 0.6084f, 0.0044f, 0.6606f},
			{'S', 0.6074f, -0.0244f, 0.6318f},
			{'T', 0.6113f, -0.0381f, 0.6494f},
			{'U', 0.7070f, 0.0098f, 0.6973f},
			{'V', 0.6455f, -0.0522f, 0.6978f},
			{'W', 0.9150f, -0.0581f, 0.9731f},
			{'X', 0.6123f, -0.0537f, 0.6650f},
			{'Y', 0.6338f, -0.0576f, 0.6924f},
			{'Z', 0.5947f, -0.0151f, 0.6099f},
			{' ', 0.2510f, 0.0000f, 0.0000f},
			{'+', 0.6270f, 0.0166f, 0.6104f},
		};

		const FGlyphWidth* FindGlyphWidth(char Character) {
			for (const FGlyphWidth& Glyph : GlyphWidths) {
				if (Glyph.mCharacter == Character) {
					return &Glyph;
				}
			}

			return nullptr;
		}

		// 한 줄 글자가 실제로 그려지는 폭(px)
		float MeasureTextWidth(const Core::FString& Text) {
			float Pen{};
			float Left{};
			float Right{};

			for (std::size_t Index{}; Index < Text.size(); ++Index) {
				const FGlyphWidth* Glyph{FindGlyphWidth(Text[Index])};
				const float Advance{Glyph != nullptr ? Glyph->mAdvance : UnknownCharWidthRatio};

				if (Index == 0) {
					Left = Glyph != nullptr ? Glyph->mLeft : 0.0f;
				}

				Right = Pen + (Glyph != nullptr ? Glyph->mRight : Advance);
				Pen += Advance;
			}

			return std::max(Right - Left, 0.0f) * LabelFontSize;
		}

		// 아이콘 그림 좌우의 투명 여백 비율(한쪽). 128px 원본에서 잰 값이며 아이콘을 바꾸면 함께 고친다
		float FindIconSidePadding(std::string_view IconName) {
			if (IconName == "mouse_left") {
				return 30.0f / 128.0f;
			}

			if (IconName == "mouse_move") {
				return 18.0f / 128.0f;
			}

			// 키보드 아이콘
			return 16.0f / 128.0f;
		}

		// 아이콘 묶음 하나: 아이콘 이름을 줄 단위로 나열하고 위 줄부터 그린다
		using FIconClusterDesc = Core::TArray<Core::TArray<const char*>>;

		// 조작법 항목: 아이콘 묶음이 여럿이면 함께 쓰는 입력으로 보고 사이에 "+"를 넣는다
		struct FControlPromptDesc {
			const char* mLabel;
			Core::TArray<FIconClusterDesc> mClusters;
		};

		// 조작법이 정해지면 이 목록만 고친다
		const Core::TArray<FControlPromptDesc>& GetControlPrompts(Engine::EControlsPromptSet Set) {
			static const FIconClusterDesc Wasd{{"keyboard_w"}, {"keyboard_a", "keyboard_s", "keyboard_d"}};
			static const Core::TArray<FControlPromptDesc> Controls{
				{"MOVE", {Wasd}},
				{"JUMP", {{{"keyboard_space"}}}},
				{"SPRINT", {{{"keyboard_shift"}}}},
				{"PLACE COMMAND", {{{"mouse_left"}}, Wasd}},
				{"CHANGE COMMAND", {{{"keyboard_q", "keyboard_e"}}}},
				{"MOVE CAMERA", {{{"mouse_move"}}}},
			};
			static const Core::TArray<FControlPromptDesc> StageClear{
				{"NEXT", {{{"mouse_left"}}}},
			};

			static const Core::TArray<FControlPromptDesc> LevelSelect{
				{"MOVE", {{{"keyboard_a", "keyboard_d"}}}},
				{"SELECT", {{{"mouse_left"}}}},
			};

			switch (Set) {
				case Engine::EControlsPromptSet::StageClear:
					return StageClear;

				case Engine::EControlsPromptSet::LevelSelect:
					return LevelSelect;

				default:
					return Controls;
			}
		}
	}

	UControlsBarWidget::UControlsBarWidget() = default;

	UControlsBarWidget::~UControlsBarWidget() = default;

	void UControlsBarWidget::NativeConstruct() {
		Engine::UUserWidget::NativeConstruct();

		if (mRootCanvas == nullptr) {
			BuildWidgetTree();
		}

		ApplyLayout();
	}

	void UControlsBarWidget::NativeTick(float DeltaTime) {
		Engine::UUserWidget::NativeTick(DeltaTime);

		UpdateSlide(DeltaTime);
		ApplyLayout();
	}

	void UControlsBarWidget::SlideIn() {
		BeginSlide(true);
	}

	void UControlsBarWidget::SlideOut() {
		BeginSlide(false);
	}

	bool UControlsBarWidget::IsSlidDown() const {
		return !mShowTarget && mShownAmount <= 0.0f;
	}

	bool UControlsBarWidget::IsShowing() const {
		return mShowTarget || mIntroPending;
	}

	void UControlsBarWidget::RestartIntro() {
		mShownAmount = 0.0f;
		mStartAmount = 0.0f;
		mSlideElapsed = 0.0f;
		mShowTarget = false;
		mIntroPending = true;
		mIntroWaited = 0.0f;
		ApplyLayout();
	}

	void UControlsBarWidget::SetIntroDelay(float Seconds) {
		mIntroDelay = std::isfinite(Seconds) ? std::max(Seconds, 0.0f) : 0.0f;
	}

	void UControlsBarWidget::SetPromptSet(Engine::EControlsPromptSet Set) {
		if (Set == mPromptSet || Set >= Engine::EControlsPromptSet::Count) {
			return;
		}

		mPromptSet = Set;
		ApplyPromptSetVisibility();
		ApplyLayout();
	}

	Engine::EControlsPromptSet UControlsBarWidget::GetPromptSet() const {
		return mPromptSet;
	}

	void UControlsBarWidget::SetControlsKeys(Uint32 KeyMask) {
		if (KeyMask == mControlsKeys) {
			return;
		}

		mControlsKeys = KeyMask;
		ApplyPromptSetVisibility();
		ApplyLayout();
	}

	Uint32 UControlsBarWidget::GetControlsKeys() const {
		return mControlsKeys;
	}

	bool UControlsBarWidget::IsPromptEnabled(Index_t SetIndex, Index_t Index) const {
		if (SetIndex != static_cast<Index_t>(mPromptSet)) {
			return false;
		}

		return mPromptSet != Engine::EControlsPromptSet::Controls || (mControlsKeys & (1u << Index)) != 0;
	}

	void UControlsBarWidget::SetHelpHintAllowed(bool Allowed) {
		mHintAllowed = Allowed;
		ApplyHelpHintLayout();
	}

	void UControlsBarWidget::ApplyHelpHintLayout() {
		if (mHintIcon == nullptr || mHintLabel == nullptr) {
			return;
		}

		// 시작 연출을 기다리는 동안에는 곧 띠가 올라오므로 보이지 않는다
		const float Alpha{mHintAllowed && !mIntroPending ? HintOpacity.Get() * (1.0f - mShownAmount) : 0.0f};
		const Engine::ESlateVisibility Visibility{Alpha > 0.0f ? Engine::ESlateVisibility::HitTestInvisible : Engine::ESlateVisibility::Collapsed};
		const float Size{HintIconSize.Get()};
		const float FontSize{Size * HintFontPerIconSize};
		const float CenterY{-HintMargin - Size * 0.5f};

		mHintIcon->SetVisibility(mHintIconLoaded ? Visibility : Engine::ESlateVisibility::Collapsed);
		mHintIcon->SetColorAndOpacity({IconColor.x, IconColor.y, IconColor.z, Alpha});
		mHintIcon->SetAnchors({0.0f, 1.0f}, {0.0f, 1.0f});
		mHintIcon->SetAlignment({0.0f, 0.5f});
		mHintIcon->SetOffsets(HintMargin, CenterY, Size, Size);

		mHintLabel->SetVisibility(Visibility);
		mHintLabel->SetColorAndOpacity({LabelColor.x, LabelColor.y, LabelColor.z, Alpha});
		mHintLabel->SetFontSize(FontSize);
		mHintLabel->SetAnchors({0.0f, 1.0f}, {0.0f, 1.0f});
		mHintLabel->SetAlignment({0.0f, 0.5f});
		mHintLabel->SetOffsets(HintMargin + Size * (1.0f + HintGapPerIconSize), CenterY, FontSize * 5.0f, FontSize * LabelHeightPerFontSize);
	}

	void UControlsBarWidget::ApplyPromptSetVisibility() {
		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			for (std::size_t PromptIndex{}; PromptIndex < mPromptSets[SetIndex].size(); ++PromptIndex) {
				const Engine::FControlPromptWidgets& Prompt{mPromptSets[SetIndex][PromptIndex]};
				const Engine::ESlateVisibility Visibility{IsPromptEnabled(SetIndex, static_cast<Index_t>(PromptIndex)) ? Engine::ESlateVisibility::Visible : Engine::ESlateVisibility::Collapsed};

				for (const Engine::FControlIconClusterWidgets& Cluster : Prompt.mClusters) {
					for (const Core::TArray<Engine::UImage*>& Row : Cluster.mRows) {
						for (Engine::UImage* Icon : Row) {
							Icon->SetVisibility(Visibility);
						}
					}
				}

				for (Engine::UTextBlock* Joiner : Prompt.mJoiners) {
					Joiner->SetVisibility(Visibility);
				}

				Prompt.mLabel->SetVisibility(Visibility);
			}
		}
	}

	void UControlsBarWidget::BeginSlide(bool Show) {
		mIntroPending = false;

		if (Show == mShowTarget) {
			return;
		}

		mShowTarget = Show;
		mStartAmount = mShownAmount;
		mSlideElapsed = 0.0f;
	}

	void UControlsBarWidget::UpdateSlide(float DeltaTime) {
		const float Step{std::isfinite(DeltaTime) ? std::clamp(DeltaTime, 0.0f, MaxStepSeconds) : 0.0f};

		if (mIntroPending) {
			if (IsScreenTransitioning()) {
				return;
			}

			mIntroWaited += Step;

			if (mIntroWaited >= mIntroDelay) {
				SlideIn();
			}

			return;
		}

		mSlideElapsed += Step;

		const float Duration{mShowTarget ? SlideInSeconds : SlideOutSeconds};
		const float Alpha{std::clamp(mSlideElapsed / Duration, 0.0f, 1.0f)};
		// 올라올 때는 ease-out cubic, 내려갈 때는 ease-in cubic
		const float Inverse{1.0f - Alpha};
		const float Eased{mShowTarget ? 1.0f - Inverse * Inverse * Inverse : Alpha * Alpha * Alpha};

		mShownAmount = std::lerp(mStartAmount, mShowTarget ? 1.0f : 0.0f, Eased);
	}

	bool UControlsBarWidget::IsScreenTransitioning() const {
		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		const Engine::UGameInstance* GameInstance{World != nullptr ? World->GetGameInstance() : nullptr};
		const Engine::UScreenTransitionSubsystem* ScreenTransition{GameInstance != nullptr ? GameInstance->GetSubsystem<Engine::UScreenTransitionSubsystem>() : nullptr};

		return ScreenTransition != nullptr && ScreenTransition->IsTransitioning();
	}

	void UControlsBarWidget::BuildWidgetTree() {
		std::unique_ptr<Engine::UCanvasPanel> Canvas{CoreUObject::NewObject<Engine::UCanvasPanel>()};
		Canvas->SetName("ControlsBarCanvas");
		Canvas->SetAnchors({0.0f, 0.0f}, {1.0f, 1.0f});
		Canvas->SetOffsets(0.0f, 0.0f, 0.0f, 0.0f);
		mRootCanvas = Canvas.get();
		SetRootWidget(std::move(Canvas));

		std::unique_ptr<Engine::UImage> Bar{CoreUObject::NewObject<Engine::UImage>()};
		Bar->SetName("ControlsBarBackground");
		Bar->SetColorAndOpacity(BarColor);
		Bar->SetZOrder(0);
		mBarBackground = Bar.get();
		mRootCanvas->AddChild(std::move(Bar));

		const Engine::AHUD* Hud{GetOwningHUD()};
		const Engine::UWorld* World{Hud != nullptr ? Hud->GetWorld() : nullptr};
		Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

		if (Assets == nullptr) {
			MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] No asset manager: icons will not be shown");
		}

		const auto AddText = [this](const char* Name, const char* Text, Engine::EWidgetHorizontalAlignment Alignment) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(LabelColor);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(1);
			Engine::UTextBlock* RawBlock{Block.get()};
			mRootCanvas->AddChild(std::move(Block));

			return RawBlock;
		};

		for (Index_t SetIndex{}; SetIndex < PromptSetCount; ++SetIndex) {
			for (const FControlPromptDesc& Desc : GetControlPrompts(static_cast<Engine::EControlsPromptSet>(SetIndex))) {
				Engine::FControlPromptWidgets& Prompt{mPromptSets[SetIndex].emplace_back()};

				for (const FIconClusterDesc& ClusterDesc : Desc.mClusters) {
					if (!Prompt.mClusters.empty()) {
						Prompt.mJoiners.push_back(AddText("ControlsBarJoiner", JoinerText, Engine::EWidgetHorizontalAlignment::Center));
					}

					Engine::FControlIconClusterWidgets& Cluster{Prompt.mClusters.emplace_back()};

					// 한 묶음의 아이콘은 여백이 같으므로 첫 아이콘의 값을 쓴다
					if (!ClusterDesc.empty() && !ClusterDesc.front().empty()) {
						Cluster.mSidePadding = FindIconSidePadding(ClusterDesc.front().front());
					}

					for (const Core::TArray<const char*>& Row : ClusterDesc) {
						Core::TArray<Engine::UImage*>& RowWidgets{Cluster.mRows.emplace_back()};

						for (const char* IconName : Row) {
							std::unique_ptr<Engine::UImage> Icon{CoreUObject::NewObject<Engine::UImage>()};
							Icon->SetName("ControlsBarIcon");
							Icon->SetColorAndOpacity(IconColor);
							Icon->SetZOrder(1);

							if (Assets != nullptr) {
								const Core::FString IconPath{Core::FString{IconDirectory} + IconName + ".png"};
								Core::FString Error{};

								if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
									Icon->SetTexture(Texture);
								} else {
									// 텍스처가 없으면 빈 칸 대신 투명하게 숨겨 흰 사각형이 보이지 않게 한다
									Icon->SetColorAndOpacity({0.0f, 0.0f, 0.0f, 0.0f});
									MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] Cannot load icon '{}': {}", IconPath, Error);
								}
							}

							RowWidgets.push_back(Icon.get());
							mRootCanvas->AddChild(std::move(Icon));
						}
					}
				}

				Prompt.mLabel = AddText("ControlsBarLabel", Desc.mLabel, Engine::EWidgetHorizontalAlignment::Left);
			}
		}

		std::unique_ptr<Engine::UImage> HintIcon{CoreUObject::NewObject<Engine::UImage>()};
		HintIcon->SetName("ControlsHintIcon");
		HintIcon->SetZOrder(1);

		if (Assets != nullptr) {
			const Core::FString IconPath{Core::FString{IconDirectory} + HintIconName + ".png"};
			Core::FString Error{};

			if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
				HintIcon->SetTexture(Texture);
				mHintIconLoaded = true;
			} else {
				MACAW_LOG(LogControlsBar, Warning, "[ControlsBar] Cannot load icon '{}': {}", IconPath, Error);
			}
		}

		mHintIcon = HintIcon.get();
		mRootCanvas->AddChild(std::move(HintIcon));
		mHintLabel = AddText("ControlsHintLabel", HintText, Engine::EWidgetHorizontalAlignment::Left);

		ApplyPromptSetVisibility();
	}

	void UControlsBarWidget::ApplyLayout() {
		ApplyHelpHintLayout();

		// 다 내려가면 띠 높이만큼 아래로 밀려 화면 밖에 있다
		const float SlideOffset{(1.0f - mShownAmount) * BarHeight};

		if (mBarBackground != nullptr) {
			// 가로는 화면 전체, 세로는 화면 아래 끝에 붙인다
			mBarBackground->SetAnchors({0.0f, 1.0f}, {1.0f, 1.0f});
			mBarBackground->SetAlignment({0.0f, 1.0f});
			mBarBackground->SetOffsets(0.0f, SlideOffset, 0.0f, BarHeight);
		}

		const Index_t CurrentSet{static_cast<Index_t>(mPromptSet)};
		// 보이는 항목만 배치한다
		Core::TArray<const Engine::FControlPromptWidgets*> Prompts{};

		for (std::size_t Index{}; Index < mPromptSets[CurrentSet].size(); ++Index) {
			if (IsPromptEnabled(CurrentSet, static_cast<Index_t>(Index))) {
				Prompts.push_back(&mPromptSets[CurrentSet][Index]);
			}
		}

		const auto RowIconSize = [](const Engine::FControlIconClusterWidgets& Cluster) {
			return IconSize / static_cast<float>(std::max<std::size_t>(Cluster.mRows.size(), 1));
		};

		const auto ClusterWidth = [&RowIconSize](const Engine::FControlIconClusterWidgets& Cluster) {
			std::size_t MaxCount{};

			for (const Core::TArray<Engine::UImage*>& Row : Cluster.mRows) {
				MaxCount = std::max(MaxCount, Row.size());
			}

			return RowIconSize(Cluster) * static_cast<float>(MaxCount);
		};

		// 묶음 좌우 끝의 투명 여백(px, 한쪽)
		const auto ClusterPadding = [&RowIconSize](const Engine::FControlIconClusterWidgets& Cluster) {
			return RowIconSize(Cluster) * Cluster.mSidePadding;
		};

		const float JoinerWidth{MeasureTextWidth(JoinerText)};

		const auto IconsWidth = [&ClusterWidth, &ClusterPadding, JoinerWidth](const Engine::FControlPromptWidgets& Prompt) {
			float Width{static_cast<float>(Prompt.mJoiners.size()) * (JoinerWidth + JoinerGap * 2.0f)};

			for (const Engine::FControlIconClusterWidgets& Cluster : Prompt.mClusters) {
				Width += ClusterWidth(Cluster) - ClusterPadding(Cluster) * 2.0f;
			}

			return Width;
		};

		const auto LabelWidth = [](const Engine::FControlPromptWidgets& Prompt) {
			return Prompt.mLabel != nullptr ? MeasureTextWidth(Prompt.mLabel->GetText()) : 0.0f;
		};

		// 전체 폭을 구해 화면 가로 중앙에 오도록 시작 위치를 정한다
		float TotalWidth{};

		for (const Engine::FControlPromptWidgets* Prompt : Prompts) {
			TotalWidth += IconsWidth(*Prompt) + LabelGap + LabelWidth(*Prompt);
		}

		if (!Prompts.empty()) {
			TotalWidth += EntryGap * static_cast<float>(Prompts.size() - 1);
		}

		// 모든 위치는 화면 아래 가운데를 원점으로 한 px 값
		const float BarCenterY{-BarHeight * 0.5f + SlideOffset};
		float CursorX{-TotalWidth * 0.5f};

		const auto PlaceText = [BarCenterY](Engine::UTextBlock* Block, float Left, float Width) {
			Block->SetFontSize(LabelFontSize);
			Block->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
			Block->SetAlignment({0.0f, 0.5f});
			Block->SetOffsets(Left, BarCenterY, Width, LabelFontSize * LabelHeightPerFontSize);
		};

		for (const Engine::FControlPromptWidgets* PromptPointer : Prompts) {
			const Engine::FControlPromptWidgets& Prompt{*PromptPointer};

			for (std::size_t ClusterIndex{}; ClusterIndex < Prompt.mClusters.size(); ++ClusterIndex) {
				if (ClusterIndex > 0) {
					CursorX += JoinerGap;
					PlaceText(Prompt.mJoiners[ClusterIndex - 1], CursorX, JoinerWidth);
					CursorX += JoinerWidth + JoinerGap;
				}

				const Engine::FControlIconClusterWidgets& Cluster{Prompt.mClusters[ClusterIndex]};
				const float RowSize{RowIconSize(Cluster)};
				const float Width{ClusterWidth(Cluster)};
				const float Padding{ClusterPadding(Cluster)};
				// CursorX는 보이는 왼쪽 끝이므로 칸은 여백만큼 왼쪽에서 시작한다
				const float ClusterLeft{CursorX - Padding};
				// 줄 수가 달라도 묶음은 모두 IconSize 높이를 차지한다
				const float ClusterTop{BarCenterY - IconSize * 0.5f};

				for (std::size_t RowIndex{}; RowIndex < Cluster.mRows.size(); ++RowIndex) {
					const Core::TArray<Engine::UImage*>& Row{Cluster.mRows[RowIndex]};
					// 줄마다 묶음 폭 안에서 가운데 정렬
					const float RowStartX{ClusterLeft + (Width - RowSize * static_cast<float>(Row.size())) * 0.5f};
					const float RowTop{ClusterTop + RowSize * static_cast<float>(RowIndex)};

					for (std::size_t Column{}; Column < Row.size(); ++Column) {
						Engine::UImage* Icon{Row[Column]};

						if (Icon == nullptr) {
							continue;
						}

						Icon->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
						Icon->SetAlignment({0.0f, 0.0f});
						Icon->SetOffsets(RowStartX + RowSize * static_cast<float>(Column), RowTop, RowSize, RowSize);
					}
				}

				CursorX += Width - Padding * 2.0f;
			}

			CursorX += LabelGap;

			const float Width{LabelWidth(Prompt)};

			if (Prompt.mLabel != nullptr) {
				PlaceText(Prompt.mLabel, CursorX, Width);
			}

			CursorX += Width + EntryGap;
		}
	}
}
