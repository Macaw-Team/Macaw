#include "Engine/Week15/ControlPrompts.h"

#include "Asset/FAssetManager.h"
#include "Asset/UTexture2D.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/UI/UCanvasPanel.h"
#include "Engine/UI/UImage.h"
#include "Engine/UI/UTextBlock.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace Engine {
	namespace {
		DEFINE_LOG_CATEGORY_STATIC(LogControlPrompts, Log, All);

		// 함께 쓰는 입력의 아이콘 묶음 사이에 넣는 글자와 그 양옆의 눈에 보이는 간격(px)
		constexpr const char* JoinerText{"+"};
		constexpr float JoinerGap{14.0f};

		// 폭 표에 없는 글자의 폭은 글자 크기 × 이 비율로 어림한다
		constexpr float UnknownCharWidthRatio{0.6f};
		// 한글 음절은 글자마다 다음 글자까지의 거리가 같고 그려지는 부분의 좌우 끝도 비슷해 한 값으로 어림한다
		constexpr char32_t HangulFirst{U'가'};
		constexpr char32_t HangulLast{U'힣'};
		constexpr float TextHeightPerFontSize{1.5f};

		const FVector4 PromptColor{1.0f, 1.0f, 1.0f, 1.0f};

		// 글자 하나의 가로 치수(글자 크기에 곱하는 값): 다음 글자까지의 거리와 그려지는 부분의 좌우 끝
		struct FGlyphWidth {
			char32_t mCharacter;
			float mAdvance;
			float mLeft;
			float mRight;
		};

		// 위젯에서 글자 폭을 잴 API가 없어 Engine/Content/Fonts/Default.json 의 값을 옮겨 둔다. 폰트를 바꾸면 함께 고친다
		constexpr FGlyphWidth GlyphWidths[]{
			{U'A', 0.6455f, -0.0522f, 0.6978f},
			{U'B', 0.6191f, 0.0127f, 0.6377f},
			{U'C', 0.6934f, -0.0254f, 0.7246f},
			{U'D', 0.6855f, 0.0127f, 0.7002f},
			{U'E', 0.5674f, 0.0137f, 0.5762f},
			{U'F', 0.5566f, 0.0098f, 0.5723f},
			{U'G', 0.7090f, -0.0220f, 0.7280f},
			{U'H', 0.7061f, 0.0098f, 0.6973f},
			{U'I', 0.2441f, 0.0127f, 0.2314f},
			{U'J', 0.5156f, -0.0308f, 0.5005f},
			{U'K', 0.6211f, 0.0132f, 0.6694f},
			{U'L', 0.5332f, 0.0049f, 0.5674f},
			{U'M', 0.8525f, 0.0044f, 0.8481f},
			{U'N', 0.7178f, 0.0151f, 0.7026f},
			{U'O', 0.7266f, -0.0117f, 0.7383f},
			{U'P', 0.6045f, 0.0063f, 0.6313f},
			{U'Q', 0.7266f, -0.0117f, 0.7383f},
			{U'R', 0.6084f, 0.0044f, 0.6606f},
			{U'S', 0.6074f, -0.0244f, 0.6318f},
			{U'T', 0.6113f, -0.0381f, 0.6494f},
			{U'U', 0.7070f, 0.0098f, 0.6973f},
			{U'V', 0.6455f, -0.0522f, 0.6978f},
			{U'W', 0.9150f, -0.0581f, 0.9731f},
			{U'X', 0.6123f, -0.0537f, 0.6650f},
			{U'Y', 0.6338f, -0.0576f, 0.6924f},
			{U'Z', 0.5947f, -0.0151f, 0.6099f},
			{U' ', 0.2510f, 0.0000f, 0.0000f},
			{U'+', 0.6270f, 0.0166f, 0.6104f},
		};

		constexpr FGlyphWidth HangulWidth{HangulFirst, 0.8643f, -0.0150f, 0.8650f};

		const FGlyphWidth* FindGlyphWidth(char32_t Character) {
			if (Character >= HangulFirst && Character <= HangulLast) {
				return &HangulWidth;
			}

			for (const FGlyphWidth& Glyph : GlyphWidths) {
				if (Glyph.mCharacter == Character) {
					return &Glyph;
				}
			}

			return nullptr;
		}

		// UTF-8 문자열에서 Index 위치의 글자를 읽고 Index를 다음 글자로 옮긴다. 입력은 올바른 UTF-8로 본다
		char32_t ReadCodepoint(const Core::FString& Text, std::size_t& Index) {
			const unsigned char First{static_cast<unsigned char>(Text[Index++])};

			if (First < 0x80) {
				return First;
			}

			const int Following{First >= 0xF0 ? 3 : First >= 0xE0 ? 2 : 1};
			char32_t Codepoint{static_cast<char32_t>(First & (0x3F >> Following))};

			for (int Count{}; Count < Following && Index < Text.size(); ++Count) {
				Codepoint = (Codepoint << 6) | (static_cast<unsigned char>(Text[Index++]) & 0x3F);
			}

			return Codepoint;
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

		float RowIconSize(const Engine::FControlIconClusterWidgets& Cluster, float IconSize) {
			return IconSize / static_cast<float>(std::max<std::size_t>(Cluster.mRows.size(), 1));
		}

		float ClusterWidth(const Engine::FControlIconClusterWidgets& Cluster, float IconSize) {
			std::size_t MaxCount{};

			for (const Core::TArray<Engine::UImage*>& Row : Cluster.mRows) {
				MaxCount = std::max(MaxCount, Row.size());
			}

			return RowIconSize(Cluster, IconSize) * static_cast<float>(MaxCount);
		}

		// 묶음 좌우 끝의 투명 여백(px, 한쪽)
		float ClusterPadding(const Engine::FControlIconClusterWidgets& Cluster, float IconSize) {
			return RowIconSize(Cluster, IconSize) * Cluster.mSidePadding;
		}

		Engine::UTextBlock* AddPromptText(Engine::UCanvasPanel& Canvas, const char* Name, const char* Text, Engine::EWidgetHorizontalAlignment Alignment, Int32 ZOrder) {
			std::unique_ptr<Engine::UTextBlock> Block{CoreUObject::NewObject<Engine::UTextBlock>()};
			Block->SetName(Name);
			Block->SetText(Text);
			Block->SetColorAndOpacity(PromptColor);
			Block->SetHorizontalAlignment(Alignment);
			Block->SetVerticalAlignment(Engine::EWidgetVerticalAlignment::Center);
			Block->SetZOrder(ZOrder);
			Engine::UTextBlock* RawBlock{Block.get()};
			Canvas.AddChild(std::move(Block));

			return RawBlock;
		}
	}

	const Core::TArray<Engine::FControlPromptDesc>& GetPlayControlPrompts() {
		static const Engine::FControlIconClusterDesc Wasd{{"keyboard_w"}, {"keyboard_a", "keyboard_s", "keyboard_d"}};
		static const Core::TArray<Engine::FControlPromptDesc> Controls{
			{"이동", {Wasd}},
			{"점프", {{{"keyboard_space"}}}},
			{"달리기", {{{"keyboard_shift"}}}},
			{"명령 배치", {{{"mouse_left"}}, Wasd}},
			{"명령 전환", {{{"keyboard_q", "keyboard_e"}}}},
			{"카메라 이동", {{{"mouse_move"}}}},
		};

		return Controls;
	}

	// 한 줄 글자가 실제로 그려지는 폭(px)
	float MeasureControlTextWidth(const Core::FString& Text, float FontSize) {
		float Pen{};
		float Left{};
		float Right{};

		for (std::size_t Index{}; Index < Text.size();) {
			const bool IsFirst{Index == 0};
			const FGlyphWidth* Glyph{FindGlyphWidth(ReadCodepoint(Text, Index))};
			const float Advance{Glyph != nullptr ? Glyph->mAdvance : UnknownCharWidthRatio};

			if (IsFirst) {
				Left = Glyph != nullptr ? Glyph->mLeft : 0.0f;
			}

			Right = Pen + (Glyph != nullptr ? Glyph->mRight : Advance);
			Pen += Advance;
		}

		return std::max(Right - Left, 0.0f) * FontSize;
	}

	Engine::FControlPromptWidgets BuildControlPromptWidgets(Engine::UCanvasPanel& Canvas, Asset::FAssetManager* Assets, const Engine::FControlPromptDesc& Desc, Int32 ZOrder) {
		Engine::FControlPromptWidgets Prompt{};

		for (const Engine::FControlIconClusterDesc& ClusterDesc : Desc.mClusters) {
			if (!Prompt.mClusters.empty()) {
				Prompt.mJoiners.push_back(AddPromptText(Canvas, "ControlPromptJoiner", JoinerText, Engine::EWidgetHorizontalAlignment::Center, ZOrder));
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
					Icon->SetName("ControlPromptIcon");
					Icon->SetColorAndOpacity(PromptColor);
					Icon->SetZOrder(ZOrder);

					if (Assets != nullptr) {
						const Core::FString IconPath{Core::FString{Engine::ControlIconDirectory} + IconName + ".png"};
						Core::FString Error{};

						if (Asset::UTexture2D* Texture{Assets->LoadTexture(Core::FilePath::FromUtf8(IconPath), Error)}) {
							Icon->SetTexture(Texture);
						} else {
							// 텍스처가 없으면 빈 칸 대신 투명하게 숨겨 흰 사각형이 보이지 않게 한다
							Icon->SetColorAndOpacity({0.0f, 0.0f, 0.0f, 0.0f});
							MACAW_LOG(LogControlPrompts, Warning, "[ControlPrompts] Cannot load icon '{}': {}", IconPath, Error);
						}
					}

					RowWidgets.push_back(Icon.get());
					Canvas.AddChild(std::move(Icon));
				}
			}
		}

		Prompt.mLabel = AddPromptText(Canvas, "ControlPromptLabel", Desc.mLabel, Engine::EWidgetHorizontalAlignment::Left, ZOrder);

		return Prompt;
	}

	float MeasureControlIconsWidth(const Engine::FControlPromptWidgets& Prompt, const Engine::FControlPromptMetrics& Metrics) {
		float Width{static_cast<float>(Prompt.mJoiners.size()) * (MeasureControlTextWidth(JoinerText, Metrics.mFontSize) + JoinerGap * 2.0f)};

		for (const Engine::FControlIconClusterWidgets& Cluster : Prompt.mClusters) {
			Width += ClusterWidth(Cluster, Metrics.mIconSize) - ClusterPadding(Cluster, Metrics.mIconSize) * 2.0f;
		}

		return Width;
	}

	void PlaceControlIcons(const Engine::FControlPromptWidgets& Prompt, const FVector2& Anchor, float Left, float CenterY, const Engine::FControlPromptMetrics& Metrics, float Scale) {
		const float JoinerWidth{MeasureControlTextWidth(JoinerText, Metrics.mFontSize)};
		float CursorX{Left};

		for (std::size_t ClusterIndex{}; ClusterIndex < Prompt.mClusters.size(); ++ClusterIndex) {
			if (ClusterIndex > 0) {
				CursorX += JoinerGap;
				PlaceControlText(Prompt.mJoiners[ClusterIndex - 1], Anchor, CursorX, CenterY, JoinerWidth, Metrics.mFontSize, Scale);
				CursorX += JoinerWidth + JoinerGap;
			}

			const Engine::FControlIconClusterWidgets& Cluster{Prompt.mClusters[ClusterIndex]};
			const float RowSize{RowIconSize(Cluster, Metrics.mIconSize)};
			const float Width{ClusterWidth(Cluster, Metrics.mIconSize)};
			const float Padding{ClusterPadding(Cluster, Metrics.mIconSize)};
			// CursorX는 보이는 왼쪽 끝이므로 칸은 여백만큼 왼쪽에서 시작한다
			const float ClusterLeft{CursorX - Padding};
			// 줄 수가 달라도 묶음은 모두 mIconSize 높이를 차지한다
			const float ClusterTop{CenterY - Metrics.mIconSize * 0.5f};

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

					Icon->SetAnchors(Anchor, Anchor);
					Icon->SetAlignment({0.0f, 0.0f});
					Icon->SetOffsets((RowStartX + RowSize * static_cast<float>(Column)) * Scale, RowTop * Scale, RowSize * Scale, RowSize * Scale);
				}
			}

			CursorX += Width - Padding * 2.0f;
		}
	}

	void PlaceControlText(Engine::UTextBlock* Block, const FVector2& Anchor, float Left, float CenterY, float Width, float FontSize, float Scale) {
		if (Block == nullptr) {
			return;
		}

		Block->SetFontSize(FontSize * Scale);
		Block->SetAnchors(Anchor, Anchor);
		Block->SetAlignment({0.0f, 0.5f});
		Block->SetOffsets(Left * Scale, CenterY * Scale, Width * Scale, FontSize * TextHeightPerFontSize * Scale);
	}
}
