#pragma once
#include <windows.h>
#include <gdiplus.h>
#include "TaskManager.h"
#include "Settings.h"

#define ID_EDIT           102

#define IDC_OPACITY_SLIDER 201
#define IDC_PURGE_EDIT     202
#define IDC_AUTOSTART_CHK  203
#define IDC_SHOWCOMPLETED_CHK 204
#define IDC_SETTINGS_CLOSE 205
#define IDC_OPACITY_VAL    206
#define IDC_FONT_SLIDER    207
#define IDC_FONT_VAL       208

class TodoWindow {
    HWND m_hwnd = nullptr;
    std::wstring m_inputText;
    HBRUSH m_editBrush = nullptr;

    TaskManager m_mgr;
    Settings m_settings;
    bool m_dataDirty = false;

    Gdiplus::Font* m_font = nullptr;
    Gdiplus::Font* m_fontBold = nullptr;
    Gdiplus::Font* m_fontSmall = nullptr;

    bool m_visible = true;
    int m_hoverRow = -1;
    int m_hoverDelete = -1;
    bool m_hoverDrag = false;
    int m_hoverMore = 0; // 0=none, 1=more, 2=settings, 3=close

    bool m_hoverAdd = false;
    bool m_hoverAddMore = false;
    int m_selRow = -1;
    bool m_dragging = false;
    POINT m_lastMousePos = { -1, -1 };
    int m_dragIndex = -1;
    int m_dropIndex = -1;
    int m_dragOffsetY = 0;

    HWND m_settingsHwnd = nullptr;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    static constexpr int WIDTH = 350;
    static constexpr int TITLE_H = 32;
    int ROW_H = 30;
    int INPUT_H = 36;

    int GetContentHeight() const;
    int GetVisibleCount() const;
    int GetInputY() const;
    int GetRowFromY(int y) const;
    RECT GetTaskRect(int index) const;

    void OnPaint();
    void DrawTitle(Gdiplus::Graphics& g, int w);
    void DrawTaskRow(Gdiplus::Graphics& g, int idx, const Task& task, int y);
    void DrawDragHandle(Gdiplus::Graphics& g, int x, int y, int h);
    void DrawDeleteBtn(Gdiplus::Graphics& g, int x, int y);
    void DrawInput(Gdiplus::Graphics& g, int w, int h);
    void DrawSeparator(Gdiplus::Graphics& g, int y, int w);

    void OnLButtonDown(int x, int y);
    void OnLButtonUp(int x, int y);
    void OnMouseMove(int x, int y);
    void OnTimer();

    void AddTask();
    void ToggleTask(int index);
    void DeleteTask(int index);
    void MoveTask(int from, int to);
    void ToggleMore();
    void UpdateAppearance();
    void UpdateCaretPos();
    void UpdateFontAndSize();
    void SizeToContent();
    void SaveData();
    void LoadData();

    bool IsActive() const { return GetForegroundWindow() == m_hwnd; }
    bool IsForegroundFullscreen() const;
    void ShowSettingsPopup();
    void CloseSettingsPopup();
    void ApplySettingsFromPopup();

    static LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

public:
    TodoWindow() = default;
    ~TodoWindow();
    bool Create(HINSTANCE hInst, int showCmd);
};
