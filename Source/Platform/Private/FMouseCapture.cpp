/**
 * @file FMouseCapture.cpp
 * @brief Win32 마우스 캡처·커서 제한·숨김과 상대 입력의 등록 및 복원을 관리합니다.
 * @ingroup Platform
 */

#include "FMouseCapture.h"

using namespace Platform;

FMouseCapture::FMouseCapture() = default;

FMouseCapture::~FMouseCapture() {
    Release();
}

bool FMouseCapture::Capture(HWND Window, const RECT& Bounds, bool KeepCursorVisible) {
    RECT Client{};
    RECT Clipped{};

    if (Window == nullptr || GetForegroundWindow() != Window || GetFocus() != Window || !IsWindowVisible(Window) || IsIconic(Window) || !GetClientRect(Window, &Client) || !IntersectRect(&Clipped, &Bounds, &Client)) {
        Release();
        return false;
    }

    // 캡처 중 커서 모드가 바뀌면 이전 모드의 커서 상태를 먼저 복원
    if (mCaptured && mShowCursor != KeepCursorVisible) {
        Release();
    }

    // 커서 표시 모드는 커서를 숨기거나 가두지 않고 캡처 상태만 유지
    if (KeepCursorVisible) {
        mWindow = Window;
        mCaptured = true;
        mShowCursor = true;
        return true;
    }

    POINT Minimum{Clipped.left, Clipped.top};
    POINT Maximum{Clipped.right, Clipped.bottom};

    if (!ClientToScreen(Window, &Minimum) || !ClientToScreen(Window, &Maximum)) {
        Release();
        return false;
    }

    // 다른 코드(ImGui 등)가 풀어 버린 Win32 캡처만 다시 가져옴. 커서 숨김·제한·원시 입력은 그대로라 커서가 움직이지 않음
    if (mCaptured && mWin32CaptureLost) {
        SetCapture(Window);
        mWin32CaptureLost = false;

        if (GetCapture() != Window) {
            Release();
            return false;
        }
    }

    if (!mCaptured) {
        mWindow = Window;
        GetCursorPos(&mRestorePosition);
        mRestoreCursor = GetCursor();
        SetCapture(Window);

        if (GetCapture() != Window) {
            mWindow = nullptr;
            return false;
        }

        mCaptured = true;
        const RAWINPUTDEVICE Mouse{0x01, 0x02, 0, Window};

        if (!RegisterRawInputDevices(&Mouse, 1, sizeof(Mouse))) {
            Release();
            return false;
        }

        mRawInputRegistered = true;

        do {
            ++mHideCount;
        } while (ShowCursor(FALSE) >= 0);
    }

    const RECT ScreenBounds{Minimum.x, Minimum.y, Maximum.x, Maximum.y};
    const POINT Center{Minimum.x + (Maximum.x - Minimum.x) / 2, Minimum.y + (Maximum.y - Minimum.y) / 2};

    if (!ClipCursor(&ScreenBounds) || !SetCursorPos(Center.x, Center.y)) {
        Release();
        return false;
    }

    SetCursor(nullptr);
    return true;
}

bool FMouseCapture::Release() {
    mWin32CaptureLost = false;

    if (!mCaptured) {
        return false;
    }

    if (mShowCursor) {
        mCaptured = false;
        mShowCursor = false;
        mWindow = nullptr;
        return false;
    }

    const bool Restore{GetForegroundWindow() == mWindow && IsWindowVisible(mWindow) && !IsIconic(mWindow)};
    mCaptured = false;

    if (mRawInputRegistered) {
        const RAWINPUTDEVICE Mouse{0x01, 0x02, RIDEV_REMOVE, nullptr};
        RegisterRawInputDevices(&Mouse, 1, sizeof(Mouse));
        mRawInputRegistered = false;
    }

    ClipCursor(nullptr);

    if (GetCapture() == mWindow) {
        ReleaseCapture();
    }

    while (mHideCount > 0) {
        ShowCursor(TRUE);
        --mHideCount;
    }

    if (Restore) {
        SetCursor(mRestoreCursor);
        SetCursorPos(mRestorePosition.x, mRestorePosition.y);
    }

    mWindow = nullptr;
    return true;
}

bool FMouseCapture::IsCaptured() const {
    return mCaptured && (mShowCursor || mWin32CaptureLost || GetCapture() == mWindow);
}

bool FMouseCapture::KeepAfterExternalRelease(HWND NewOwner) {
    // 다른 창이 캡처를 가져갔거나(메뉴·다른 프로그램 등) 커서를 보이는 모드면 원래대로 모두 풂
    if (!mCaptured || mShowCursor || NewOwner != nullptr || GetForegroundWindow() != mWindow) {
        return false;
    }

    mWin32CaptureLost = true;
    return true;
}

bool FMouseCapture::IsHolding() const {
    return mCaptured;
}

void FMouseCapture::ReadInput(LPARAM Handle, Core::FInput& Input) {
    if (!IsCaptured() || !Input.IsFocused()) {
        return;
    }

    RAWINPUT Data{};
    UINT Size{sizeof(Data)};

    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(Handle), RID_INPUT, &Data, &Size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1) || Data.header.dwType != RIM_TYPEMOUSE || (Data.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
        return;
    }

    Input.AddMouseDelta({static_cast<float>(Data.data.mouse.lLastX), static_cast<float>(Data.data.mouse.lLastY)});
}
