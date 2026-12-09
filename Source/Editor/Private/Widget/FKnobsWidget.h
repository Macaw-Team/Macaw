/**
 * @file FKnobsWidget.h
 * @brief 코드에 선언된 임시 노브를 모아 에디터 모드와 PIE에서 조정하는 위젯입니다.
 * @ingroup Editor
 */

#pragma once

#include "Editor/Widget/FEditorWidget.h"

namespace Editor {

    /**
     * @brief 전역 노브 레지스트리의 노브를 종류별 입력 위젯으로 표시하고 조정합니다.
     */
    class FKnobsWidget final : public Editor::FEditorWidget {
    public:
        /**
         * @brief 노브 위젯을 만듭니다.
         */
        FKnobsWidget();

    private:
        /**
         * @brief 노브 개수 요약과 노브별 입력 위젯을 그립니다.
         * @param[in] DeltaTime 이전 프레임 이후 경과 시간입니다.
         */
        void DrawContent(float DeltaTime) override;
    };

}
