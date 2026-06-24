#include <windows.h>
#include <gdiplus.h>
#include <commctrl.h>
#include "TodoWindow.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int showCmd) {
    Gdiplus::GdiplusStartupInput gdiInput;
    ULONG_PTR gdiToken;
    if (Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr) != Gdiplus::Ok)
        return 1;

    INITCOMMONCONTROLSEX icex{ sizeof(icex), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icex);

    TodoWindow window;
    if (!window.Create(hInst, showCmd)) {
        Gdiplus::GdiplusShutdown(gdiToken);
        return 1;
    }

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    Gdiplus::GdiplusShutdown(gdiToken);
    return (int)msg.wParam;
}
