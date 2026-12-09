#include "Core/Knob.h"

#include <algorithm>

namespace Core {

    /**
     * @brief 이름·종류·범위를 설정하고 전역 노브 레지스트리에 등록합니다.
     */
    Core::FKnob::FKnob(Core::FString Name, Core::EKnobType Type, float Minimum, float Maximum)
        : mName{std::move(Name)},
          mType{Type},
          mMinimum{Minimum},
          mMaximum{Maximum} {
        Core::FKnobs::Get().Register(this);
    }

    /**
     * @brief 전역 노브 레지스트리에서 이 노브를 등록 해제합니다.
     */
    Core::FKnob::~FKnob() {
        Core::FKnobs::Get().Unregister(this);
    }

    /**
     * @brief 에디터에 표시할 노브 이름을 반환합니다.
     */
    const Core::FString& Core::FKnob::GetName() const {
        return mName;
    }

    /**
     * @brief 노브 값의 종류를 반환합니다.
     */
    Core::EKnobType Core::FKnob::GetType() const {
        return mType;
    }

    /**
     * @brief 슬라이더 최솟값을 반환합니다.
     */
    float Core::FKnob::GetMinimum() const {
        return mMinimum;
    }

    /**
     * @brief 슬라이더 최댓값을 반환합니다.
     */
    float Core::FKnob::GetMaximum() const {
        return mMaximum;
    }

    /**
     * @brief 프로세스 전역의 노브 레지스트리를 반환합니다.
     */
    Core::FKnobs& Core::FKnobs::Get() {
        static Core::FKnobs Instance{};

        return Instance;
    }

    /**
     * @brief 등록된 노브 목록을 등록 순서대로 반환합니다.
     */
    const Core::TArray<Core::FKnob*>& Core::FKnobs::GetKnobs() const {
        return mKnobs;
    }

    /**
     * @brief 노브를 목록 끝에 추가합니다.
     */
    void Core::FKnobs::Register(Core::FKnob* Knob) {
        mKnobs.push_back(Knob);
    }

    /**
     * @brief 노브를 목록에서 제거합니다.
     */
    void Core::FKnobs::Unregister(Core::FKnob* Knob) {
        std::erase(mKnobs, Knob);
    }

}
