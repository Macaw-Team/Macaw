/**
 * @file FHumanityReimport.h
 * @brief Humanity 캐릭터 FBX(군중 10종, VIP 4종, 애니메이션)를 이미 임포트된 에셋 위에 다시 읽어 BAT까지 다시 굽습니다.
 * @ingroup Editor
 */

#pragma once

#include "Core/Types.h"

#include <filesystem>
#include <functional>

namespace Asset {
    class FAssetManager;
}

namespace Editor {

    /**
     * @brief Humanity 폴더의 FBX로 임포트된 에셋 전체를 제자리에서 갱신하고 BAT를 다시 굽습니다.
     * @details 에셋은 경로 문자열뿐 아니라 GUID로도 참조되므로 새로 만들지 않고, 이미 있는 객체를 같은 경로·같은 GUID로 고쳐 씁니다.
     *          대상 목록은 코드에 적어 두지 않고 Content/Characters/BAT 아래의 `.bat.json` 레시피에서 읽습니다.
     *          - 스켈레톤: 레시피의 SkeletonPath를 `<메시이름>.fbx`의 본으로 교체합니다.
     *          - 메시: 같은 폴더 구조의 `SK_*.fbx` 14개(군중 10 + VIP 4)를 정점·스킨 가중치만 교체합니다(머티리얼 유지).
     *            체형(Adult/Child × Male/Female)별 스켈레톤과 본 이름·순서·부모가 같아야 합니다. VIP는 AdultMale 체형입니다.
     *          - 애니메이션: 레시피의 클립 경로마다 Idle/Walk는 메시 FBX의 스택, 나머지는 `Animations/<체형>_Anim_<클립>.fbx`로 교체합니다.
     *          - BAT: 레시피를 읽어 다시 굽고 같은 텍스처에 덮어씁니다.
     *          Apply가 false이면 아무것도 쓰지 않고 위 검사(본 일치, 트랙 일치, 크기 변화)와 계획만 로그로 보여 줍니다. 항상 먼저 이렇게 확인하세요.
     * @param[in] Assets 대상 프로젝트의 에셋 관리자입니다.
     * @param[in] SourceRoot FBX가 있는 폴더입니다(예: C:\Jungle_4\Resource\FBX\Humanity).
     * @param[in] Apply true이면 실제로 씁니다. 검사에서 막히면 쓰지 않습니다.
     * @param[in] Log 한 줄씩 결과를 받을 콜백입니다.
     * @return 검사와(Apply이면) 쓰기·굽기가 모두 성공하면 true입니다.
     */
    bool ReimportHumanity(Asset::FAssetManager& Assets, const std::filesystem::path& SourceRoot, bool Apply, const std::function<void(const Core::FString&)>& Log);

}
