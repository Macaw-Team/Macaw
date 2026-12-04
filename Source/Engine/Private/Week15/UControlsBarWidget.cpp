#include "Engine/Week15/UControlsBarWidget.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/AHUD.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogControlsBar, Log, All);

		// 아래 검은 띠 높이(px)
		constexpr float BarHeight{120.0f};
		// 아이콘 묶음 한 칸의 크기(px), 여러 줄 묶음은 줄 수로 나눠 같은 높이에 맞춘다
		constexpr float IconSize{90.0f};
		// 설명 글자 크기(px)
		constexpr float LabelFontSize{26.0f};
		// 항목 사이 간격(px)
		constexpr float EntryGap{70.0f};
		// 아이콘과 설명 글자 사이 간격(px)
		constexpr float LabelGap{8.0f};

		// 글자 폭을 잴 API가 없어 글자 수 × 글자 크기 × 이 비율로 설명 폭을 추정한다
		constexpr float LabelCharWidthRatio{0.6f};
		constexpr float LabelHeightPerFontSize{1.5f};

		const FVector4 BarColor{0.0f, 0.0f, 0.0f, 1.0f};
		const FVector4 IconColor{1.0f, 1.0f, 1.0f, 1.0f};
		const FVector4 LabelColor{1.0f, 1.0f, 1.0f, 1.0f};

		// 아이콘이 들어 있는 폴더(콘텐츠 루트 기준)
		constexpr const char* IconDirectory{"UI/ControlPrompts/"};

		// 조작법 항목: 아이콘 이름을 줄 단위로 나열하고 위 줄부터 그린다
		struct FControlPromptDesc {
			const char* mLabel;
			Core::TArray<Core::TArray<const char*>> mIconRows;
		};

		// 조작법이 정해지면 이 목록만 고친다
		const Core::TArray<FControlPromptDesc>& GetControlPrompts() {
			static const Core::TArray<FControlPromptDesc> Prompts{
				{"MOVE", {{"keyboard_w"}, {"keyboard_a", "keyboard_s", "keyboard_d"}}},
				{"JUMP", {{"keyboard_space"}}},
				{"SPRINT", {{"keyboard_shift"}}},
				{"MOVE CAMERA", {{"mouse_move"}}},
			};

			return Prompts;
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

		for (const FControlPromptDesc& Desc : GetControlPrompts()) {
			Engine::FControlPromptWidgets& Prompt{mPrompts.emplace_back()};

			for (const Core::TArray<const char*>& Row : Desc.mIconRows) {
				Core::TArray<Engine::UImage*>& RowWidgets{Prompt.mIconRows.emplace_back()};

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

			std::unique_ptr<Engine::UTextBlock> Label{CoreUObject::NewObject<Engine::UTextBlock>()};
			Label->SetName("ControlsBarLabel");
			Label->SetText(Desc.mLabel);
			Label->SetColorAndOpacity(LabelColor);
			Label->SetHorizontalAlignment(Engine::EWidgetHorizontalAlignment::Left);
			Label->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Label->SetZOrder(1);
			Prompt.mLabel = Label.get();
			mRootCanvas->AddChild(std::move(Label));
		}
	}

	void UControlsBarWidget::ApplyLayout() {
		if (mBarBackground != nullptr) {
			// 가로는 화면 전체, 세로는 화면 아래 끝에 붙인다
			mBarBackground->SetAnchors({0.0f, 1.0f}, {1.0f, 1.0f});
			mBarBackground->SetAlignment({0.0f, 1.0f});
			mBarBackground->SetOffsets(0.0f, 0.0f, 0.0f, BarHeight);
		}

		const auto RowIconSize = [](const Engine::FControlPromptWidgets& Prompt) {
			return IconSize / static_cast<float>(std::max<std::size_t>(Prompt.mIconRows.size(), 1));
		};

		const auto ClusterWidth = [&RowIconSize](const Engine::FControlPromptWidgets& Prompt) {
			std::size_t MaxCount{};

			for (const Core::TArray<Engine::UImage*>& Row : Prompt.mIconRows) {
				MaxCount = std::max(MaxCount, Row.size());
			}

			return RowIconSize(Prompt) * static_cast<float>(MaxCount);
		};

		const auto LabelWidth = [](const Engine::FControlPromptWidgets& Prompt) {
			const std::size_t Length{Prompt.mLabel != nullptr ? Prompt.mLabel->GetText().size() : 0};

			return static_cast<float>(Length) * LabelFontSize * LabelCharWidthRatio;
		};

		// 전체 폭을 구해 화면 가로 중앙에 오도록 시작 위치를 정한다
		float TotalWidth{};

		for (const Engine::FControlPromptWidgets& Prompt : mPrompts) {
			TotalWidth += ClusterWidth(Prompt) + LabelGap + LabelWidth(Prompt);
		}

		if (!mPrompts.empty()) {
			TotalWidth += EntryGap * static_cast<float>(mPrompts.size() - 1);
		}

		// 모든 위치는 화면 아래 가운데를 원점으로 한 px 값
		const float BarCenterY{-BarHeight * 0.5f};
		float CursorX{-TotalWidth * 0.5f};

		for (const Engine::FControlPromptWidgets& Prompt : mPrompts) {
			const float RowSize{RowIconSize(Prompt)};
			const float Cluster{ClusterWidth(Prompt)};
			const float ClusterTop{BarCenterY - IconSize * 0.5f};

			for (std::size_t RowIndex{}; RowIndex < Prompt.mIconRows.size(); ++RowIndex) {
				const Core::TArray<Engine::UImage*>& Row{Prompt.mIconRows[RowIndex]};
				// 줄마다 묶음 폭 안에서 가운데 정렬
				const float RowStartX{CursorX + (Cluster - RowSize * static_cast<float>(Row.size())) * 0.5f};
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

			CursorX += Cluster + LabelGap;

			const float Width{LabelWidth(Prompt)};

			if (Prompt.mLabel != nullptr) {
				Prompt.mLabel->SetFontSize(LabelFontSize);
				Prompt.mLabel->SetAnchors({0.5f, 1.0f}, {0.5f, 1.0f});
				Prompt.mLabel->SetAlignment({0.0f, 0.5f});
				Prompt.mLabel->SetOffsets(CursorX, BarCenterY, Width, LabelFontSize * LabelHeightPerFontSize);
			}

			CursorX += Width + EntryGap;
		}
	}
}
