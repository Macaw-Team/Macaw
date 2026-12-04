#include "Widget/FKnobsWidget.h"
#include "Core/Knob.h"

#include <imgui.h>

namespace Editor {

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
                case Core::EKnobType::Int:
                    ImGui::SliderInt(Label, static_cast<Int32*>(Knob->GetData()), static_cast<int>(Knob->GetMinimum()), static_cast<int>(Knob->GetMaximum()));
                    break;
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
