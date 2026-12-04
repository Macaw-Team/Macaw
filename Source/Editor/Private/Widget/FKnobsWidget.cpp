#include "Widget/FKnobsWidget.h"
#include "Core/Knob.h"

#include <imgui.h>

#include <algorithm>
#include <format>

namespace Editor {

    namespace {
        /**
         * @brief 노브 하나의 현재 값을 "이름 = 값" 한 줄 텍스트로 만듭니다.
         */
        Core::FString FormatKnobLine(Core::FKnob& Knob) {
            switch (Knob.GetType()) {
                case Core::EKnobType::Float:
                    return std::format("{} = {}", Knob.GetName(), *static_cast<const float*>(Knob.GetData()));
                case Core::EKnobType::Int:
                    return std::format("{} = {}", Knob.GetName(), *static_cast<const Int32*>(Knob.GetData()));
                case Core::EKnobType::Bool:
                    return std::format("{} = {}", Knob.GetName(), *static_cast<const bool*>(Knob.GetData()));
                case Core::EKnobType::Color: {
                    const FVector4& Color{*static_cast<const FVector4*>(Knob.GetData())};
                    return std::format("{} = ({}, {}, {}, {})", Knob.GetName(), Color.x, Color.y, Color.z, Color.w);
                }
            }

            return Knob.GetName();
        }
    }

    /**
     * @brief 노브 위젯을 만듭니다.
     */
    FKnobsWidget::FKnobsWidget()
        : Editor::FEditorWidget{"Knobs"} {
    }

    /**
     * @brief 노브 개수 요약과 노브별 입력 위젯을 그립니다.
     */
    void FKnobsWidget::DrawContent(float DeltaTime) {
        (void)DeltaTime;

        const Core::TArray<Core::FKnob*>& Knobs{Core::FKnobs::Get().GetKnobs()};

        if (Knobs.empty()) {
            ImGui::TextDisabled("No knobs. Declare a Core::TKnob in code to tune a value here.");
            return;
        }

        if (Knobs.size() > Core::FKnobs::RecommendedLimit) {
            ImGui::TextColored(ImVec4{0.95f, 0.72f, 0.25f, 1.0f}, "Knobs: %zu / %zu (over limit - remove settled knobs)", Knobs.size(), Core::FKnobs::RecommendedLimit);
        } else {
            ImGui::TextDisabled("Knobs: %zu / %zu", Knobs.size(), Core::FKnobs::RecommendedLimit);
        }

        // 확정할 값을 코드로 옮기기 쉽도록 모든 노브의 현재 값을 클립보드에 복사
        ImGui::SameLine();
        if (ImGui::SmallButton("Copy values")) {
            Core::FString Text{};

            for (Core::FKnob* Knob : Knobs) {
                Text += FormatKnobLine(*Knob);
                Text += '\n';
            }

            ImGui::SetClipboardText(Text.c_str());
        }

        ImGui::Separator();

        for (Core::FKnob* Knob : Knobs) {
            ImGui::PushID(Knob);

            const bool Modified{Knob->IsModified()};
            ImGui::BeginDisabled(!Modified);
            if (ImGui::SmallButton("Reset")) {
                Knob->ResetToDefault();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();

            const char* Label{Knob->GetName().c_str()};

            switch (Knob->GetType()) {
                case Core::EKnobType::Float:
                    ImGui::SliderFloat(Label, static_cast<float*>(Knob->GetData()), Knob->GetMinimum(), Knob->GetMaximum(), "%.3f");
                    break;
                case Core::EKnobType::Int: {
                    Int32* Value{static_cast<Int32*>(Knob->GetData())};
                    const Int32 Minimum{static_cast<Int32>(Knob->GetMinimum())};
                    const Int32 Maximum{static_cast<Int32>(Knob->GetMaximum())};

                    // 누르고 있으면 반복 입력되도록 버튼 반복 모드 사용
                    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
                    ImGui::BeginDisabled(*Value <= Minimum);
                    if (ImGui::SmallButton("-")) {
                        *Value = std::max(*Value - 1, Minimum);
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    ImGui::BeginDisabled(*Value >= Maximum);
                    if (ImGui::SmallButton("+")) {
                        *Value = std::min(*Value + 1, Maximum);
                    }
                    ImGui::EndDisabled();
                    ImGui::PopItemFlag();
                    ImGui::SameLine();

                    ImGui::SliderInt(Label, Value, Minimum, Maximum);
                    break;
                }
                case Core::EKnobType::Bool:
                    ImGui::Checkbox(Label, static_cast<bool*>(Knob->GetData()));
                    break;
                case Core::EKnobType::Color:
                    ImGui::ColorEdit4(Label, &static_cast<FVector4*>(Knob->GetData())->x, ImGuiColorEditFlags_Float);
                    break;
            }

            ImGui::PopID();
        }

        ImGui::Separator();
        ImGui::TextDisabled("Ctrl+Click a slider to type a value.");
    }

}
