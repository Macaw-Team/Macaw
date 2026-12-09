#pragma once

#include "FAssetEditorToolkit.h"

namespace Asset {
	class FAssetManager;
}

namespace Engine {
	class UEscapeCharacterSettings;
}

namespace Editor {

	class FEditorContext;

	// Escape 캐릭터 이동·점프 설정 에셋의 속성을 편집하는 에셋 에디터 툴킷. 캐시된 에셋 객체를 직접 편집하고 Save 로 파일에 기록
	class FEscapeSettingsEditorToolkit final : public Editor::FAssetEditorToolkit {
	public:
		FEscapeSettingsEditorToolkit(Editor::FEditorContext& Context, const std::filesystem::path& Path, Editor::FMessageBox& Messages);
		~FEscapeSettingsEditorToolkit() override;

	public:
		bool Open(Engine::UEscapeCharacterSettings& Asset, Core::FString& Error);
		void CloseRetired(const std::filesystem::path& Absolute) override;
		std::optional<Editor::FMessageBox::FSavePrompt> GetClosePrompt() override;

	private:
		void UpdateEditor(float DeltaTime) override;
		void HandleCommands() override;
		bool RequestClose();
		bool Save();
		void UpdateTitle();
		void MarkDirty();

		void BuildLayout(Uint32 DockSpace);
		void DrawToolbar();
		void DrawDetails();

	private:
		Editor::FEditorContext& mContext;
		Asset::FAssetManager& mAssets;
		Editor::FMessageBox& mMessages;
		Engine::UEscapeCharacterSettings* mAsset{};
		bool mDirty{};
		Core::FString mError{};
	};

}
