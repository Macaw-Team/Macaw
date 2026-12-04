/**
 * @file FCrowdGridGround.cpp
 * @brief 팀원의 격자 데이터(Escape.grid.json)를 읽어 군중의 질문에 답합니다.
 * @ingroup Engine
 */

#include "Crowd/FCrowdGridGround.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>

namespace Engine {

    /** @brief 이 파일에서만 쓰는 보조 함수입니다. */
    namespace {

        /**
         * @brief 격자 데이터의 방향 문자를 진행 방향으로 바꿉니다.
         * @return 해석했으면 true입니다.
         */
        bool ParseHeading(const char* Text, Engine::ECrowdHeading& Heading) {
            if (Text == nullptr) {
                return false;
            }

            switch (Text[0]) {
            case 'E': Heading = Engine::ECrowdHeading::East; return true;
            case 'N': Heading = Engine::ECrowdHeading::North; return true;
            case 'W': Heading = Engine::ECrowdHeading::West; return true;
            case 'S': Heading = Engine::ECrowdHeading::South; return true;
            default: return false;
            }
        }

        /** @brief 정수 칸 번호를 읽습니다. */
        bool ReadInt(const rapidjson::Value& Object, const char* Name, Int32& Value) {
            const auto Found{Object.FindMember(Name)};

            if (Found == Object.MemberEnd() || !Found->value.IsNumber()) {
                return false;
            }

            Value = static_cast<Int32>(std::lround(Found->value.GetDouble()));
            return true;
        }

        /**
         * @brief 임시: 방향 전환 시험용으로 미리 넣어 두는 칸 명령입니다.
         * @details 첫 계단 위 층계참 7행(팀원의 체크포인트 화살표 자리)에서 화살표 쪽(-X)으로 꺾습니다.
         *          격자 데이터에서는 -X가 W(서)입니다. 방향 화살표 액터가 생기면 지웁니다.
         */
        struct FTestCommand {
            Int32 mX{};
            Int32 mY{};
            Engine::ECrowdCommand mCommand{};
        };

        constexpr FTestCommand TestCommands[]{
            {11, 7, Engine::ECrowdCommand::West},
            {12, 7, Engine::ECrowdCommand::West},
        };

        /** @brief 실수 값을 읽습니다. 없으면 기본값을 둡니다. */
        float ReadFloat(const rapidjson::Value& Object, const char* Name, float Default) {
            const auto Found{Object.FindMember(Name)};
            return Found != Object.MemberEnd() && Found->value.IsNumber() ? static_cast<float>(Found->value.GetDouble()) : Default;
        }
    }

    bool FCrowdGridGround::Load(const std::filesystem::path& Path, Core::FString& Error) {
        std::ifstream File{Path, std::ios::binary};

        if (!File) {
            Error = "grid file not found: " + Path.string();
            return false;
        }

        const std::string Text{std::istreambuf_iterator<char>{File}, std::istreambuf_iterator<char>{}};
        rapidjson::Document Document{};
        Document.Parse(Text.c_str());

        if (Document.HasParseError() || !Document.IsObject()) {
            Error = "grid file is not valid JSON: " + Path.string();
            return false;
        }

        const auto CellsMember{Document.FindMember("Cells")};

        if (CellsMember == Document.MemberEnd() || !CellsMember->value.IsArray() || CellsMember->value.Empty()) {
            Error = "grid file has no Cells array.";
            return false;
        }

        mCellSize = ReadFloat(Document, "CellSize", 5.0f);

        if (!(mCellSize > 0.0f)) {
            Error = "CellSize must be positive.";
            return false;
        }

        mOriginX = 0.0f;
        mOriginY = 0.0f;

        if (const auto Origin{Document.FindMember("Origin")}; Origin != Document.MemberEnd() && Origin->value.IsArray() && Origin->value.Size() >= 2 && Origin->value[0].IsNumber() && Origin->value[1].IsNumber()) {
            mOriginX = static_cast<float>(Origin->value[0].GetDouble());
            mOriginY = static_cast<float>(Origin->value[1].GetDouble());
        }

        // 1단계: 표 크기를 정하려고 칸 번호의 범위를 구합니다.
        const rapidjson::Value& Cells{CellsMember->value};
        Int32 MinX{std::numeric_limits<Int32>::max()};
        Int32 MinY{std::numeric_limits<Int32>::max()};
        Int32 MaxX{std::numeric_limits<Int32>::min()};
        Int32 MaxY{std::numeric_limits<Int32>::min()};

        for (const rapidjson::Value& Cell : Cells.GetArray()) {
            Int32 X{};
            Int32 Y{};

            if (!Cell.IsObject() || !ReadInt(Cell, "x", X) || !ReadInt(Cell, "y", Y)) {
                Error = "every cell needs x and y (Escape.grid.json format).";
                return false;
            }

            MinX = std::min(MinX, X);
            MinY = std::min(MinY, Y);
            MaxX = std::max(MaxX, X);
            MaxY = std::max(MaxY, Y);
        }

        mMinX = MinX;
        mMinY = MinY;
        mWidth = MaxX - MinX + 1;
        mHeight = MaxY - MinY + 1;
        mCells.assign(static_cast<std::size_t>(mWidth) * static_cast<std::size_t>(mHeight), FCellData{});
        mLowestHeight = std::numeric_limits<float>::max();
        mCellCount = 0;

        // 2단계: 칸 종류, 높이, 오르막을 옮겨 적습니다.
        for (const rapidjson::Value& Cell : Cells.GetArray()) {
            Int32 X{};
            Int32 Y{};
            ReadInt(Cell, "x", X);
            ReadInt(Cell, "y", Y);

            const auto TypeMember{Cell.FindMember("type")};

            if (TypeMember == Cell.MemberEnd() || !TypeMember->value.IsString() || TypeMember->value.GetStringLength() == 0) {
                continue;
            }

            FCellData* Data{Find(X, Y)};
            Data->mType = TypeMember->value.GetString()[0];
            Data->mHeight = ReadFloat(Cell, "height", 0.0f);
            Data->mRise = ReadFloat(Cell, "rise", 0.0f);

            if (const auto Dir{Cell.FindMember("dir")}; Dir != Cell.MemberEnd() && Dir->value.IsString()) {
                ParseHeading(Dir->value.GetString(), Data->mRiseHeading);
            }

            mLowestHeight = std::min(mLowestHeight, Data->mHeight);
            ++mCellCount;
        }

        // 3단계: 난간 선분을 칸의 막힌 변으로 바꿉니다. 선분은 칸 경계 위에 있고 칸 단위 좌표입니다.
        if (const auto Rails{Document.FindMember("Rails")}; Rails != Document.MemberEnd() && Rails->value.IsArray()) {
            for (const rapidjson::Value& Rail : Rails->value.GetArray()) {
                if (!Rail.IsArray() || Rail.Size() < 4 || !Rail[0].IsNumber() || !Rail[1].IsNumber() || !Rail[2].IsNumber() || !Rail[3].IsNumber()) {
                    continue;
                }

                const Int32 X0{static_cast<Int32>(std::lround(Rail[0].GetDouble()))};
                const Int32 Y0{static_cast<Int32>(std::lround(Rail[1].GetDouble()))};
                const Int32 X1{static_cast<Int32>(std::lround(Rail[2].GetDouble()))};
                const Int32 Y1{static_cast<Int32>(std::lround(Rail[3].GetDouble()))};

                if (Y0 == Y1) {
                    // 가로 선분: 아래 칸의 북쪽 변, 위 칸의 남쪽 변이 막힙니다.
                    for (Int32 X{std::min(X0, X1)}; X < std::max(X0, X1); ++X) {
                        if (FCellData* Below{Find(X, Y0 - 1)}) {
                            Below->mBlocked |= CrowdEdge::North;
                        }
                        if (FCellData* Above{Find(X, Y0)}) {
                            Above->mBlocked |= CrowdEdge::South;
                        }
                    }
                } else if (X0 == X1) {
                    // 세로 선분: 왼쪽 칸의 동쪽 변, 오른쪽 칸의 서쪽 변이 막힙니다.
                    for (Int32 Y{std::min(Y0, Y1)}; Y < std::max(Y0, Y1); ++Y) {
                        if (FCellData* WestCell{Find(X0 - 1, Y)}) {
                            WestCell->mBlocked |= CrowdEdge::East;
                        }
                        if (FCellData* EastCell{Find(X0, Y)}) {
                            EastCell->mBlocked |= CrowdEdge::West;
                        }
                    }
                }
            }
        }

        if (mCellCount == 0) {
            Error = "grid file has no typed cells.";
            return false;
        }

        // 임시: 방향 전환 시험용 칸 명령을 넣습니다.
        for (const FTestCommand& Test : TestCommands) {
            SetCommand(Test.mX, Test.mY, Test.mCommand);
        }

        return true;
    }

    Engine::FCrowdCell FCrowdGridGround::FindCell(float X, float Y) const {
        const Int32 CellX{static_cast<Int32>(std::floor((X - mOriginX) / mCellSize))};
        const Int32 CellY{static_cast<Int32>(std::floor((Y - mOriginY) / mCellSize))};

        return MakeCell(CellX, CellY);
    }

    bool FCrowdGridGround::IsWalkable(float X, float Y) const {
        const Engine::FCrowdCell Cell{FindCell(X, Y)};
        const FCellData* Data{Find(Cell.mX, Cell.mY)};

        return Data != nullptr && IsWalkableCell(*Data);
    }

    float FCrowdGridGround::GetGroundHeight(float X, float Y) const {
        const Engine::FCrowdCell Cell{FindCell(X, Y)};
        const FCellData* Data{Find(Cell.mX, Cell.mY)};

        if (Data == nullptr || Data->mType == 0) {
            return mLowestHeight;
        }

        if (Data->mRise == 0.0f) {
            return Data->mHeight;
        }

        // 오르막: 들어오는 변에서 0, 나가는 변에서 1이 되는 비율만큼 오릅니다.
        const float MinX{Cell.mCenterX - Cell.mHalfSize};
        const float MinY{Cell.mCenterY - Cell.mHalfSize};
        float Ratio{};

        switch (Data->mRiseHeading) {
        case Engine::ECrowdHeading::East: Ratio = (X - MinX) / mCellSize; break;
        case Engine::ECrowdHeading::North: Ratio = (Y - MinY) / mCellSize; break;
        case Engine::ECrowdHeading::West: Ratio = 1.0f - (X - MinX) / mCellSize; break;
        case Engine::ECrowdHeading::South: Ratio = 1.0f - (Y - MinY) / mCellSize; break;
        }

        return Data->mHeight + Data->mRise * std::clamp(Ratio, 0.0f, 1.0f);
    }

    Uint8 FCrowdGridGround::GetBlockedEdges(const Engine::FCrowdCell& Cell) const {
        const FCellData* Data{Find(Cell.mX, Cell.mY)};
        return Data != nullptr ? Data->mBlocked : Uint8{};
    }

    Engine::FCrowdCellInfo FCrowdGridGround::GetCellInfo(const Engine::FCrowdCell& Cell, Engine::ECrowdHeading Heading) const {
        Engine::FCrowdCellInfo Info{};
        const FCellData* Data{Find(Cell.mX, Cell.mY)};

        if (Data == nullptr || Data->mType == 0) {
            return Info;
        }

        Info.mExit = Data->mType == 'G';

        // 플레이어가 놓은 명령이 먼저입니다.
        if (Data->mCommand != Engine::ECrowdCommand::None) {
            Info.mCommand = Data->mCommand;
            return Info;
        }

        // 난간 자동 꺾기: 앞 변이 막혔으면 열린 옆 방향의 명령을 줍니다.
        if ((Data->mBlocked & CrowdHeading::Edge(Heading)) == 0) {
            return Info;
        }

        const bool RightOpen{(Data->mBlocked & CrowdHeading::Edge(CrowdHeading::Right(Heading))) == 0};
        const bool LeftOpen{(Data->mBlocked & CrowdHeading::Edge(CrowdHeading::Left(Heading))) == 0};

        Engine::ECrowdHeading Next{CrowdHeading::Back(Heading)};

        if (RightOpen && LeftOpen) {
            Next = mPreferRight ? CrowdHeading::Right(Heading) : CrowdHeading::Left(Heading);
        } else if (RightOpen) {
            Next = CrowdHeading::Right(Heading);
        } else if (LeftOpen) {
            Next = CrowdHeading::Left(Heading);
        }

        Info.mCommand = CrowdHeading::ToCommand(Next);

        return Info;
    }

    Core::TArray<Engine::FCrowdCell> FCrowdGridGround::GetSpawnCells() const {
        Core::TArray<Engine::FCrowdCell> Result{};

        for (Int32 Y{}; Y < mHeight; ++Y) {
            for (Int32 X{}; X < mWidth; ++X) {
                if (mCells[static_cast<std::size_t>(Y) * static_cast<std::size_t>(mWidth) + static_cast<std::size_t>(X)].mType == 'S') {
                    Result.push_back(MakeCell(X + mMinX, Y + mMinY));
                }
            }
        }

        return Result;
    }

    float FCrowdGridGround::GetLowestHeight() const {
        return mLowestHeight;
    }

    bool FCrowdGridGround::SetCommand(Int32 X, Int32 Y, Engine::ECrowdCommand Command) {
        FCellData* Data{Find(X, Y)};

        if (Data == nullptr || Data->mType == 0) {
            return false;
        }

        Data->mCommand = Command;
        return true;
    }

    bool FCrowdGridGround::SetBridgeOpen(Int32 X, Int32 Y, bool Open) {
        FCellData* Data{Find(X, Y)};

        if (Data == nullptr || Data->mType != 'K') {
            return false;
        }

        Data->mBridgeOpen = Open;
        return true;
    }

    void FCrowdGridGround::SetPreferRightTurn(bool PreferRight) {
        mPreferRight = PreferRight;
    }

    float FCrowdGridGround::GetCellSize() const {
        return mCellSize;
    }

    Uint32 FCrowdGridGround::GetCellCount() const {
        return mCellCount;
    }

    const FCrowdGridGround::FCellData* FCrowdGridGround::Find(Int32 X, Int32 Y) const {
        const Int32 LocalX{X - mMinX};
        const Int32 LocalY{Y - mMinY};

        if (LocalX < 0 || LocalY < 0 || LocalX >= mWidth || LocalY >= mHeight) {
            return nullptr;
        }

        return &mCells[static_cast<std::size_t>(LocalY) * static_cast<std::size_t>(mWidth) + static_cast<std::size_t>(LocalX)];
    }

    FCrowdGridGround::FCellData* FCrowdGridGround::Find(Int32 X, Int32 Y) {
        return const_cast<FCellData*>(static_cast<const FCrowdGridGround&>(*this).Find(X, Y));
    }

    bool FCrowdGridGround::IsWalkableCell(const FCellData& Cell) {
        if (Cell.mType == 0 || Cell.mType == 'X') {
            return false;
        }

        return Cell.mType != 'K' || Cell.mBridgeOpen;
    }

    Engine::FCrowdCell FCrowdGridGround::MakeCell(Int32 X, Int32 Y) const {
        Engine::FCrowdCell Cell{};
        Cell.mX = X;
        Cell.mY = Y;
        Cell.mCenterX = mOriginX + (static_cast<float>(X) + 0.5f) * mCellSize;
        Cell.mCenterY = mOriginY + (static_cast<float>(Y) + 0.5f) * mCellSize;
        Cell.mHalfSize = mCellSize * 0.5f;

        const FCellData* Data{Find(X, Y)};
        Cell.mExists = Data != nullptr && Data->mType != 0;

        return Cell;
    }

}
