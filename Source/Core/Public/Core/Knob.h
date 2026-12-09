/**
 * @file Knob.h
 * @brief 개발 중 값을 에디터에서 실시간으로 조정하기 위한 임시 노브와 전역 노브 레지스트리입니다.
 * @details 노브는 값을 정하는 동안만 사용하는 임시 항목입니다. 네임스페이스 범위의 정적 객체로 선언하면 프로그램 시작 시 등록되고,
 *          에디터의 Knobs 탭에서 에디터 모드와 PIE 모두 조정할 수 있습니다. 값은 메모리에만 있으며 확정한 값은 상수로 옮기고 노브를 지웁니다.
 * @code
 * static Core::TKnob<float> FadeDuration{"Fade.Duration", 0.5f, 0.0f, 3.0f}; // KNOB:
 * const float Duration{FadeDuration.Get()};
 * @endcode
 * @ingroup Core
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FVector4.h"

#include <type_traits>

namespace Core {

    /**
     * @brief 노브 값의 종류이며 에디터가 표시할 입력 위젯을 결정합니다.
     */
    enum class EKnobType : Uint8 {
        /**
         * @brief 범위가 있는 실수 슬라이더입니다.
         */
        Float,

        /**
         * @brief 범위가 있는 정수 슬라이더입니다.
         */
        Int,

        /**
         * @brief 체크박스입니다.
         */
        Bool,

        /**
         * @brief RGBA 색상 입력입니다. 값은 FVector4의 x·y·z·w에 R·G·B·A로 저장합니다.
         */
        Color
    };

    /**
     * @brief 타입별 노브 값을 에디터가 다룰 수 있도록 이름·종류·범위를 노출하는 공통 기반입니다.
     */
    class FKnob {
    public:
        /**
         * @brief 전역 노브 레지스트리에서 이 노브를 등록 해제합니다.
         */
        virtual ~FKnob();

        FKnob(const Core::FKnob& Other) = delete;

        Core::FKnob& operator=(const Core::FKnob& Other) = delete;

        FKnob(Core::FKnob&& Other) = delete;

        Core::FKnob& operator=(Core::FKnob&& Other) = delete;

    public:
        /**
         * @brief 에디터에 표시할 노브 이름을 반환합니다.
         * @return 선언할 때 지정한 이름입니다.
         */
        const Core::FString& GetName() const;

        /**
         * @brief 노브 값의 종류를 반환합니다.
         * @return 입력 위젯을 결정하는 값 종류입니다.
         */
        Core::EKnobType GetType() const;

        /**
         * @brief 슬라이더 최솟값을 반환합니다. Float·Int 노브에만 의미가 있습니다.
         * @return 슬라이더 최솟값입니다.
         */
        float GetMinimum() const;

        /**
         * @brief 슬라이더 최댓값을 반환합니다. Float·Int 노브에만 의미가 있습니다.
         * @return 슬라이더 최댓값입니다.
         */
        float GetMaximum() const;

        /**
         * @brief 에디터 입력 위젯이 직접 수정할 값의 주소를 반환합니다.
         * @return 종류에 맞는 값(float·Int32·bool·FVector4)의 비소유 주소입니다.
         */
        virtual void* GetData() = 0;

        /**
         * @brief 값을 선언할 때 지정한 기본값으로 되돌립니다.
         */
        virtual void ResetToDefault() = 0;

        /**
         * @brief 현재 값이 기본값과 다른지 확인합니다.
         * @return 기본값과 다르면 true입니다.
         */
        virtual bool IsModified() const = 0;

    protected:
        /**
         * @brief 이름·종류·범위를 설정하고 전역 노브 레지스트리에 등록합니다.
         * @param[in] Name 에디터에 표시할 노브 이름입니다.
         * @param[in] Type 노브 값의 종류입니다.
         * @param[in] Minimum 슬라이더 최솟값입니다.
         * @param[in] Maximum 슬라이더 최댓값입니다.
         */
        FKnob(Core::FString Name, Core::EKnobType Type, float Minimum, float Maximum);

    private:
        /**
         * @brief 에디터에 표시할 노브 이름입니다.
         */
        Core::FString mName{};

        /**
         * @brief 노브 값의 종류입니다.
         */
        Core::EKnobType mType{};

        /**
         * @brief 슬라이더 최솟값입니다.
         */
        float mMinimum{};

        /**
         * @brief 슬라이더 최댓값입니다.
         */
        float mMaximum{};
    };

    /**
     * @brief C++ 타입에 대응하는 노브 값 종류를 반환합니다.
     * @tparam T float·Int32·bool·FVector4 중 하나입니다.
     * @return 대응하는 노브 값 종류입니다.
     */
    template <typename T>
    consteval Core::EKnobType GetKnobType() {
        if constexpr (std::is_same_v<T, float>) {
            return Core::EKnobType::Float;
        } else if constexpr (std::is_same_v<T, Int32>) {
            return Core::EKnobType::Int;
        } else if constexpr (std::is_same_v<T, bool>) {
            return Core::EKnobType::Bool;
        } else {
            static_assert(std::is_same_v<T, FVector4>, "TKnob은 float, Int32, bool, FVector4(색상)만 지원합니다.");
            return Core::EKnobType::Color;
        }
    }

    /**
     * @brief 에디터 Knobs 탭에서 조정할 수 있는 타입이 있는 임시 노브입니다.
     * @tparam T float·Int32·bool·FVector4(색상) 중 하나입니다.
     */
    template <typename T>
    class TKnob final : public Core::FKnob {
    public:
        /**
         * @brief 기본값과 슬라이더 범위로 노브를 만들고 등록합니다.
         * @param[in] Name 에디터에 표시할 노브 이름입니다.
         * @param[in] Default 시작 값이자 되돌릴 기본값입니다.
         * @param[in] Minimum 슬라이더 최솟값이며 Float·Int 노브에만 사용합니다.
         * @param[in] Maximum 슬라이더 최댓값이며 Float·Int 노브에만 사용합니다.
         */
        TKnob(Core::FString Name, T Default, float Minimum = 0.0f, float Maximum = 1.0f)
            : Core::FKnob{std::move(Name), Core::GetKnobType<T>(), Minimum, Maximum},
              mValue{Default},
              mDefault{Default} {
        }

    public:
        /**
         * @brief 현재 값을 반환합니다.
         * @return 에디터에서 조정한 현재 값입니다.
         */
        const T& Get() const {
            return mValue;
        }

        /**
         * @brief 현재 값을 반환합니다.
         * @return 에디터에서 조정한 현재 값입니다.
         */
        operator const T&() const {
            return mValue;
        }

        /**
         * @brief 코드에서 현재 값을 바꿉니다.
         * @param[in] Value 새 값입니다.
         */
        void Set(const T& Value) {
            mValue = Value;
        }

        void* GetData() override {
            return &mValue;
        }

        void ResetToDefault() override {
            mValue = mDefault;
        }

        bool IsModified() const override {
            if constexpr (std::is_same_v<T, FVector4>) {
                return mValue.x != mDefault.x || mValue.y != mDefault.y || mValue.z != mDefault.z || mValue.w != mDefault.w;
            } else {
                return mValue != mDefault;
            }
        }

    private:
        /**
         * @brief 에디터에서 조정한 현재 값입니다.
         */
        T mValue{};

        /**
         * @brief 선언할 때 지정한 기본값입니다.
         */
        T mDefault{};
    };

    /**
     * @brief 프로세스 전역에 선언된 노브를 등록 순서대로 보관하는 레지스트리입니다.
     */
    class FKnobs {
    private:
        FKnobs() = default;

        FKnobs(const Core::FKnobs& Other) = delete;

        Core::FKnobs& operator=(const Core::FKnobs& Other) = delete;

    public:
        /**
         * @brief 권장하는 동시 노브 개수의 상한입니다. 넘으면 에디터가 경고를 표시합니다.
         */
        static constexpr Index_t RecommendedLimit{5};

    public:
        /**
         * @brief 프로세스 전역의 노브 레지스트리를 반환합니다.
         * @return 전역 노브 레지스트리입니다.
         */
        static Core::FKnobs& Get();

        /**
         * @brief 등록된 노브 목록을 등록 순서대로 반환합니다.
         * @return 노브의 비소유 주소 목록입니다.
         */
        const Core::TArray<Core::FKnob*>& GetKnobs() const;

    private:
        friend class FKnob;

        /**
         * @brief 노브를 목록 끝에 추가합니다.
         * @param[in] Knob 등록할 노브입니다.
         */
        void Register(Core::FKnob* Knob);

        /**
         * @brief 노브를 목록에서 제거합니다.
         * @param[in] Knob 제거할 노브입니다.
         */
        void Unregister(Core::FKnob* Knob);

    private:
        /**
         * @brief 등록된 노브의 비소유 주소 목록입니다.
         */
        Core::TArray<Core::FKnob*> mKnobs{};
    };

}
