#include "FEscapeSettingsEditorToolkit.h"
#include "Asset/FAssetManager.h"
#include "Core/FilePath.h"
#include "Core/ReflectionMacros.h"
#include "CoreUObject/Reflection/UClass.h"
#include "Editor/FEditorContext.h"
#include "Editor/FEditorToolkitHost.h"
#include "Editor/Widget/FEditorButtonWidget.h"
#include "EditorStyle.h"
#include "Engine/FProject.h"
#include "Engine/GameLogic/UEscapeCharacterSettings.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <cmath>
#include <optional>
#include <utility>

using namespace Editor;

namespace {

	// mRunSpeed / RunSpeed 같은 속성 이름을 "Run Speed" 로 바꿈
	Core::FString MakeLabel(const Core::FString& Name) {
		Core::FString Label{};
		std::size_t Start{(Name.size() > 1 && Name[0] == 'm' && std::isupper(static_cast<unsigned char>(Name[1]))) ? 1u : 0u};

		for (std::size_t Index{Start}; Index < Name.size(); ++Index) {
			if (Index > Start && std::isupper(static_cast<unsigned char>(Name[Index])) && !std::isupper(static_cast<unsigned char>(Name[Index - 1]))) {
				Label.push_back(' ');
			}

			Label.push_back(Name[Index]);
		}

		return Label;
	}

}

FEscapeSettingsEditorToolkit::FEscapeSettingsEditorToolkit(FEditorContext& Context, const std::filesystem::path& Path, FMessageBox& Messages)
	: FAssetEditorToolkit{Path, Asset::EAssetType::EscapeSettings, "###EscapeSettingsEditor:" + Core::FilePath::ToGenericUtf8(Path)},
	  mContext{Context},
	  mAssets{*Context.GetProject()->GetAssets()},
	  mMessages{Messages} {
	GetTab().SetIcon(EEditorIcon::Component, IM_COL32(240, 150, 90, 255));

	Editor::FEditorToolkitHost& Host{GetToolkitHost()};
	Host.SetDockSpaceName("EscapeSettingsWorkspace");
	Host.SetLayoutBuilder([this](Uint32 DockSpace) {
		BuildLayout(DockSpace);
	});
	Host.SetToolbar([this]() {
		DrawToolbar();
	});
	Host.AddWidget("Settings", "Escape Character Settings", [this](float) {
		DrawDetails();
	}, EEditorDockRegion::Center, false);

	GetTab().SetCanCloseHandler([this]() {
		return RequestClose();
	});
	UpdateTitle();
}

FEscapeSettingsEditorToolkit::~FEscapeSettingsEditorToolkit() = default;

bool FEscapeSettingsEditorToolkit::Open(Engine::UEscapeCharacterSettings& Asset, Core::FString&) {
	mAsset = &Asset;
	mDirty = false;
	mError.clear();
	UpdateTitle();

	return true;
}

void FEscapeSettingsEditorToolkit::CloseRetired(const std::filesystem::path& Absolute) {
	Core::FString Error{};
	const std::filesystem::path OwnPath{Core::FilePath::ToLower(mAssets.ResolvePath(GetAssetPath(), Error))};
	const std::filesystem::path Relative{OwnPath.lexically_relative(Core::FilePath::ToLower(Absolute))};

	if (!Relative.empty() && *Relative.begin() != L"..") {
		mAsset = nullptr;
		GetTab().SetVisible(false);
	}
}

std::optional<FMessageBox::FSavePrompt> FEscapeSettingsEditorToolkit::GetClosePrompt() {
	if (!mDirty || !GetTab().IsVisible()) {
		return {};
	}

	std::function<bool()> SaveAction{[this]() {
		return Save();
	}};
	std::function<bool()> DiscardAction{[this]() {
		mDirty = false;
		UpdateTitle();

		return true;
	}};

	return FMessageBox::FSavePrompt{"Escape Settings", "Save changes to " + Core::FilePath::ToUtf8(GetAssetPath().filename()) + "?", std::move(SaveAction), std::move(DiscardAction)};
}

void FEscapeSettingsEditorToolkit::UpdateEditor(float) {
}

void FEscapeSettingsEditorToolkit::HandleCommands() {
	if (mDirty && mContext.CanEditWorld() && GetTab().IsFocused() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
		Save();
	}
}

bool FEscapeSettingsEditorToolkit::RequestClose() {
	std::optional<FMessageBox::FSavePrompt> Prompt{GetClosePrompt()};

	if (!Prompt) {
		return true;
	}

	mMessages.ConfirmSave({std::move(*Prompt)}, [this]() {
		GetTab().SetVisible(false);
	});

	return false;
}

bool FEscapeSettingsEditorToolkit::Save() {
	if (mAsset == nullptr) {
		return false;
	}

	mError.clear();

	if (!mAssets.SaveRegisteredAsset(GetAssetPath(), Asset::EAssetType::EscapeSettings, *mAsset, mError)) {
		mContext.AddLog(mError);

		return false;
	}

	mDirty = false;
	UpdateTitle();
	NotifyChanged();

	return true;
}

void FEscapeSettingsEditorToolkit::UpdateTitle() {
	const Core::FString Id{Core::FilePath::ToGenericUtf8(GetAssetPath())};
	const Core::FString Stem{Core::FilePath::ToUtf8(GetAssetPath().stem())};
	// SetIcon 이 이름 앞에 붙인 아이콘 자리(패딩)를 SetName 이 지우지 않도록 다시 붙임
	GetTab().SetName(Core::FString{EditorStyle::TabIconPadding} + (mDirty ? "* " : "") + Stem + "###EscapeSettingsEditor:" + Id);
}

void FEscapeSettingsEditorToolkit::MarkDirty() {
	mError.clear();

	if (!mDirty) {
		mDirty = true;
		UpdateTitle();
	}
}

void FEscapeSettingsEditorToolkit::BuildLayout(Uint32 DockSpace) {
	GetToolkitHost().GetTabManager().ApplyLayout(DockSpace, DockSpace, DockSpace, DockSpace, DockSpace);
}

void FEscapeSettingsEditorToolkit::DrawToolbar() {
	EditorStyle::PushViewportToolbar();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().ItemSpacing.y);

	ImGui::BeginDisabled(!mContext.CanEditWorld() || !mDirty);

	if (FEditorButtonWidget::Press("Save")) {
		Save();
	}

	ImGui::EndDisabled();

	if (!mError.empty()) {
		ImGui::SameLine();
		ImGui::TextColored(ImVec4{0.96f, 0.42f, 0.42f, 1.0f}, "%s", mError.c_str());
	}

	EditorStyle::PopViewportToolbar();
}

void FEscapeSettingsEditorToolkit::DrawDetails() {
	if (mAsset == nullptr) {
		ImGui::TextDisabled("No settings asset loaded");

		return;
	}

	ImGui::BeginDisabled(!mContext.CanEditWorld());

	std::optional<Core::FString> Category{};
	bool CategoryOpen{};

	for (const auto* Property : mAsset->GetClass()->GetAllProperties()) {
		if (!Property->HasFlag(Core::EPropertyFlags::Edit) || Property->HasFlag(Core::EPropertyFlags::ReadOnly)) {
			continue;
		}

		const Core::FString Next{Property->GetMetaData("Category")};

		if (Category != Next) {
			Category = Next;
			CategoryOpen = ImGui::CollapsingHeader(Next.empty() ? "Properties" : Next.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
		}

		if (!CategoryOpen) {
			continue;
		}

		ImGui::PushID(Property);

		auto Value{Property->ReadValue(mAsset)};
		bool Changed{};

		EditorStyle::DrawFieldLabel(MakeLabel(Property->GetName()).c_str());

		if (auto* Number{std::get_if<float>(&Value)}) {
			Changed = ImGui::DragFloat("##Value", Number, 0.05f) && std::isfinite(*Number);
		} else if (auto* Unsigned{std::get_if<Uint32>(&Value)}) {
			Changed = ImGui::DragScalar("##Value", ImGuiDataType_U32, Unsigned, 0.1f);
		} else if (auto* Signed{std::get_if<Int32>(&Value)}) {
			Changed = ImGui::DragInt("##Value", Signed, 0.1f);
		} else if (auto* Boolean{std::get_if<bool>(&Value)}) {
			Changed = ImGui::Checkbox("##Value", Boolean);
		} else {
			ImGui::TextDisabled("-");
		}

		if (Changed && Property->WriteValue(mAsset, Value)) {
			MarkDirty();
		}

		ImGui::PopID();
	}

	ImGui::EndDisabled();
}
