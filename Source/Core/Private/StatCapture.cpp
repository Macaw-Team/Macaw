/**
 * @file StatCapture.cpp
 * @brief 통계를 프레임마다 모아 CSV 파일로 저장하는 캡처 세션을 구현합니다.
 * @ingroup Core
 */

#include "Core/Types.h"
#include "Core/StatCapture.h"
#include "Core/Log/Log.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <ctime>
#include <format>
#include <fstream>
#include <limits>

namespace Core {

    DEFINE_LOG_CATEGORY_STATIC(LogStatCapture, Log, All);

    /**
     * @brief 이 파일에서 사용하는 내부 보조 기능과 상태를 묶습니다.
     */
    namespace {
        constexpr Uint32 MaxFrames{20000};

        /**
         * @brief 기본으로 기록하는 그룹입니다. 프레임 시간 해석에 필요한 그룹만 모았습니다.
         */
        const char* const DefaultGroups[]{"fps", "unit", "render", "shadow", "world", "game", "scene", "crowd", "skinning", "memory", "assets"};

        /**
         * @brief 쉼표나 따옴표가 있는 값을 CSV 필드로 감쌉니다.
         * @param[in] Text 원문입니다.
         * @return CSV에 쓸 수 있는 문자열입니다.
         */
        Core::FString Csv(const Core::FString& Text) {
            if (Text.find_first_of(",\"\n\r") == Core::FString::npos) {
                return Text;
            }

            Core::FString Quoted{"\""};

            for (const char Character : Text) {
                if (Character == '"') {
                    Quoted += '"';
                }

                Quoted += Character;
            }

            Quoted += '"';

            return Quoted;
        }

        /**
         * @brief 단위 이름을 반환합니다.
         * @param[in] Unit 통계 단위입니다.
         * @return 짧은 단위 이름입니다.
         */
        const char* UnitName(Core::EStatUnit Unit) {
            switch (Unit) {
            case Core::EStatUnit::Milliseconds:
                return "ms";
            case Core::EStatUnit::Bytes:
                return "bytes";
            case Core::EStatUnit::Hertz:
                return "hz";
            case Core::EStatUnit::Percent:
                return "percent";
            default:
                return "count";
            }
        }

        /**
         * @brief 정렬된 값에서 선형 보간으로 백분위를 구합니다.
         * @param[in] Sorted 오름차순으로 정렬된 값입니다. 비어 있지 않아야 합니다.
         * @param[in] Fraction 0에서 1 사이의 비율입니다.
         * @return 백분위 값입니다.
         */
        double Percentile(const Core::TArray<double>& Sorted, double Fraction) {
            const double Position{Fraction * static_cast<double>(Sorted.size() - 1)};
            const Index_t Lower{static_cast<Index_t>(std::floor(Position))};
            const Index_t Upper{std::min(Lower + 1, Sorted.size() - 1)};

            return Sorted[Lower] + (Sorted[Upper] - Sorted[Lower]) * (Position - static_cast<double>(Lower));
        }

        /**
         * @brief 현재 지역 시각을 파일 이름에 쓸 문자열로 만듭니다.
         * @return YYYYMMDD_HHMMSS 형식의 문자열입니다.
         */
        Core::FString Timestamp() {
            const std::time_t Now{std::chrono::system_clock::to_time_t(std::chrono::system_clock::now())};
            std::tm Local{};
            localtime_s(&Local, &Now);
            char Buffer[32]{};
            std::strftime(Buffer, sizeof(Buffer), "%Y%m%d_%H%M%S", &Local);

            return Buffer;
        }

        /**
         * @brief 파일 이름에 쓸 수 없는 문자를 밑줄로 바꿉니다.
         * @param[in] Name 원래 이름입니다.
         * @return 안전한 이름입니다.
         */
        Core::FString SafeName(Core::FString Name) {
            for (char& Character : Name) {
                if (!(std::isalnum(static_cast<unsigned char>(Character)) || Character == '-' || Character == '_')) {
                    Character = '_';
                }
            }

            return Name.empty() ? Core::FString{"capture"} : Name;
        }
    }

    /**
     * @brief 프로세스 전체에서 공유하는 캡처 세션을 반환합니다.
     */
    Core::FStatCapture& Core::FStatCapture::Get() {
        static Core::FStatCapture Instance{};

        return Instance;
    }

    /**
     * @brief 새 캡처를 시작합니다.
     */
    bool Core::FStatCapture::Start(const Core::FStatCaptureOptions& Options, Core::FString& Error) {
        Error.clear();

        if (mActive) {
            Error = "A stat capture is already running (" + GetStatus() + ").";

            return false;
        }

        if (Options.mDirectory.empty()) {
            Error = "Capture directory is not set.";

            return false;
        }

        if (Options.mFrameCount == 0 || Options.mFrameCount > MaxFrames || Options.mWarmupFrames > MaxFrames) {
            Error = "frames must be between 1 and " + std::to_string(MaxFrames) + ", warmup at most " + std::to_string(MaxFrames) + ".";

            return false;
        }

        mOptions = Options;
        mOptions.mName = SafeName(Options.mName);
        mColumns.clear();
        mRows.clear();
        mRows.reserve(Options.mFrameCount);
        mWarmupRemaining = Options.mWarmupFrames;
        mTimestamp = Timestamp();
        mActive = true;
        mLastResult = "capturing (warmup " + std::to_string(mWarmupRemaining) + " frames, then " + std::to_string(Options.mFrameCount) + ")";

        MACAW_LOG(LogStatCapture, Log, "Stat capture '{}' started: warmup {} frames, record {} frames.", mOptions.mName, mWarmupRemaining, Options.mFrameCount);

        return true;
    }

    /**
     * @brief 진행 중인 캡처를 저장하지 않고 버립니다.
     */
    bool Core::FStatCapture::Cancel() {
        if (!mActive) {
            return false;
        }

        mActive = false;
        mColumns.clear();
        mRows.clear();
        mLastResult = "cancelled (nothing saved)";

        return true;
    }

    /**
     * @brief 캡처가 진행 중인지 반환합니다.
     */
    bool Core::FStatCapture::IsActive() const {
        return mActive;
    }

    /**
     * @brief 진행 상황 또는 마지막 캡처의 결과를 한 줄로 설명합니다.
     */
    Core::FString Core::FStatCapture::GetStatus() const {
        if (!mActive) {
            return mLastResult;
        }

        if (mWarmupRemaining > 0) {
            return "warming up, " + std::to_string(mWarmupRemaining) + " frames left, then recording " + std::to_string(mOptions.mFrameCount);
        }

        return "recording " + std::to_string(mRows.size()) + "/" + std::to_string(mOptions.mFrameCount) + " frames";
    }

    /**
     * @brief 한 프레임의 통계가 확정된 뒤 값을 한 줄로 저장합니다.
     */
    void Core::FStatCapture::OnFrameEnd(const Core::TArray<Core::FStatSnapshot>& Snapshots) {
        if (!mActive) {
            return;
        }

        if (mWarmupRemaining > 0) {
            --mWarmupRemaining;

            return;
        }

        if (mColumns.empty()) {
            const bool All{std::find(mOptions.mGroups.begin(), mOptions.mGroups.end(), "all") != mOptions.mGroups.end()};

            for (Index_t Index{}; Index < Snapshots.size(); ++Index) {
                const Core::FStatSnapshot& Snapshot{Snapshots[Index]};
                const Core::FString& Group{Snapshot.GetGroup()};
                bool Selected{All};

                if (!Selected && !mOptions.mGroups.empty()) {
                    Selected = std::find(mOptions.mGroups.begin(), mOptions.mGroups.end(), Group) != mOptions.mGroups.end();
                } else if (!Selected) {
                    Selected = std::any_of(std::begin(DefaultGroups), std::end(DefaultGroups), [&Group](const char* Default) {
                        return Group == Default;
                    });
                }

                if (Selected) {
                    mColumns.push_back({Group, Snapshot.GetName(), Snapshot.GetUnit(), Index});
                }
            }

            if (mColumns.empty()) {
                mActive = false;
                mLastResult = "failed: no statistics matched the selected groups";
                MACAW_LOG(LogStatCapture, Warning, "Stat capture failed: no statistics matched the selected groups.");

                return;
            }
        }

        Core::TArray<double> Row{};
        Row.reserve(mColumns.size());

        for (FColumn& Column : mColumns) {
            const auto Matches{[&Column](const Core::FStatSnapshot& Snapshot) {
                return Snapshot.GetName() == Column.mName && Snapshot.GetGroup() == Column.mGroup;
            }};

            // 통계가 도중에 새로 등록되면 정렬된 스냅샷의 위치가 밀리므로 이름으로 다시 찾습니다.
            if (Column.mSourceIndex >= Snapshots.size() || !Matches(Snapshots[Column.mSourceIndex])) {
                const auto Found{std::find_if(Snapshots.begin(), Snapshots.end(), Matches)};

                Column.mSourceIndex = Found != Snapshots.end() ? static_cast<Index_t>(Found - Snapshots.begin()) : Snapshots.size();
            }

            Row.push_back(Column.mSourceIndex < Snapshots.size() ? Snapshots[Column.mSourceIndex].GetValue() : std::numeric_limits<double>::quiet_NaN());
        }

        mRows.push_back(std::move(Row));

        if (mRows.size() >= mOptions.mFrameCount) {
            Finish();
        }
    }

    /**
     * @brief 모아 둔 프레임을 프레임 CSV와 요약 CSV로 저장하고 세션을 끝냅니다.
     */
    void Core::FStatCapture::Finish() {
        mActive = false;

        std::error_code Code{};
        std::filesystem::create_directories(mOptions.mDirectory, Code);

        const Core::FString Base{mOptions.mName + "_" + mTimestamp};
        const std::filesystem::path FramesPath{mOptions.mDirectory / (Base + ".frames.csv")};
        const std::filesystem::path SummaryPath{mOptions.mDirectory / (Base + ".summary.csv")};

        std::ofstream Frames{FramesPath, std::ios::binary};
        std::ofstream Summary{SummaryPath, std::ios::binary};

        if (Code || !Frames || !Summary) {
            mLastResult = "failed: cannot write to " + mOptions.mDirectory.string();
            MACAW_LOG(LogStatCapture, Error, "Stat capture failed: cannot write to {}.", mOptions.mDirectory.string());
            mRows.clear();

            return;
        }

#ifdef _DEBUG
        const char* const Build{"Debug"};
#else
        const char* const Build{"Release (non-debug build)"};
#endif

        Frames << "frame";

        for (const FColumn& Column : mColumns) {
            Frames << ',' << Csv(Column.mGroup + "/" + Column.mName + " [" + UnitName(Column.mUnit) + "]");
        }

        Frames << '\n';

        for (Index_t Row{}; Row < mRows.size(); ++Row) {
            Frames << Row;

            for (const double Value : mRows[Row]) {
                if (std::isfinite(Value)) {
                    Frames << ',' << std::format("{}", Value);
                } else {
                    Frames << ',';
                }
            }

            Frames << '\n';
        }

        Summary << "# name: " << mOptions.mName << '\n';
        Summary << "# timestamp: " << mTimestamp << '\n';
        Summary << "# build: " << Build << '\n';
        Summary << "# warmup_frames: " << mOptions.mWarmupFrames << '\n';
        Summary << "# recorded_frames: " << mRows.size() << '\n';
        Summary << "# note: " << mOptions.mNote << '\n';
        Summary << "group,name,unit,avg,min,p1,p5,p50,p95,p99,max,stddev\n";

        for (Index_t Column{}; Column < mColumns.size(); ++Column) {
            Core::TArray<double> Values{};
            Values.reserve(mRows.size());

            for (const auto& Row : mRows) {
                if (std::isfinite(Row[Column])) {
                    Values.push_back(Row[Column]);
                }
            }

            if (Values.empty()) {
                continue;
            }

            double Sum{};

            for (const double Value : Values) {
                Sum += Value;
            }

            const double Average{Sum / static_cast<double>(Values.size())};
            double Variance{};

            for (const double Value : Values) {
                Variance += (Value - Average) * (Value - Average);
            }

            std::sort(Values.begin(), Values.end());

            Summary << Csv(mColumns[Column].mGroup) << ',' << Csv(mColumns[Column].mName) << ',' << UnitName(mColumns[Column].mUnit) << ','
                    << std::format("{},{},{},{},{},{},{},{},{}", Average, Values.front(), Percentile(Values, 0.01), Percentile(Values, 0.05), Percentile(Values, 0.5), Percentile(Values, 0.95), Percentile(Values, 0.99), Values.back(), std::sqrt(Variance / static_cast<double>(Values.size()))) << '\n';
        }

        const Core::FString Saved{"saved " + std::to_string(mRows.size()) + " frames to " + SummaryPath.string() + " (+ .frames.csv)"};

        mLastResult = Saved;
        MACAW_LOG(LogStatCapture, Log, "Stat capture '{}': {}", mOptions.mName, Saved);

        mColumns.clear();
        mRows.clear();
    }

}
