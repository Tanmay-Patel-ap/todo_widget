#include "TodoWindow.h"
#include "Storage.h"
#include <algorithm>
#include <cstdlib>
#include <commctrl.h>
#include <windowsx.h>

static const wchar_t* CLASS_NAME = L"TodoListWindow";

static void FillRoundRect(Gdiplus::Graphics& g, const Gdiplus::Rect& r, int radius, const Gdiplus::Brush& brush) {
    int d = radius * 2;
    Gdiplus::GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
    g.FillPath(&brush, &path);
}

static void DrawRoundRect(Gdiplus::Graphics& g, const Gdiplus::Rect& r, int radius, const Gdiplus::Pen& pen) {
    int d = radius * 2;
    Gdiplus::GraphicsPath path;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
    g.DrawPath(&pen, &path);
}

// ============================================================
//  Lifetime
// ============================================================
TodoWindow::~TodoWindow() {
    delete m_font;
    delete m_fontBold;
    delete m_fontSmall;
    if (m_editBrush) DeleteObject(m_editBrush);
}

bool TodoWindow::Create(HINSTANCE hInst, int showCmd) {
    LoadData();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = CLASS_NAME;
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    m_editBrush = CreateSolidBrush(RGB(60, 60, 64));
    UpdateFontAndSize();

    int w = WIDTH;
    int h = GetContentHeight();
    int x = m_settings.window_x;
    int y = m_settings.window_y;

    // Center on monitor if no saved position
    if (x < 0 || y < 0) {
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        x = (sw - w) / 2;
        y = (sh - h) / 2;
        m_settings.window_x = x;
        m_settings.window_y = y;
    }

    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        CLASS_NAME, L"Todo List", WS_POPUP,
        x, y, w, h, nullptr, nullptr, hInst, this
    );
    if (!m_hwnd) return false;

    // Rounded window corners
    HRGN rgn = CreateRoundRectRgn(0, 0, w, h, 12, 12);
    SetWindowRgn(m_hwnd, rgn, TRUE);

    m_settingsHwnd = nullptr;
    m_hoverRow = -1;
    m_hoverDelete = -1;
    m_hoverDrag = false;
    m_hoverMore = 0;
    m_hoverAddMore = false;

    UpdateAppearance();
    ShowWindow(m_hwnd, showCmd);
    SetFocus(m_hwnd);
    SetTimer(m_hwnd, 1, 200, nullptr);
    return true;
}

void TodoWindow::UpdateFontAndSize() {
    delete m_font;
    delete m_fontBold;
    delete m_fontSmall;
    m_font = new Gdiplus::Font(L"Segoe UI", (float)m_settings.font_size, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    m_fontBold = new Gdiplus::Font(L"Segoe UI", (float)(m_settings.font_size + 1), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    int smallSz = m_settings.font_size - 2;
    if (smallSz < 8) smallSz = 8;
    m_fontSmall = new Gdiplus::Font(L"Segoe UI", (float)smallSz, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    ROW_H = m_settings.font_size * 5 / 2;
    INPUT_H = m_settings.font_size * 3;
}

// ============================================================
//  Layout helpers
// ============================================================
int TodoWindow::GetContentHeight() const {
    int h = TITLE_H;
    h += GetVisibleCount() * ROW_H;
    h += INPUT_H;
    return h;
}

int TodoWindow::GetVisibleCount() const {
    int total = (int)m_mgr.Count();
    if (total <= 5 || m_settings.expanded) return total;
    return 5;
}

int TodoWindow::GetInputY() const {
    return GetContentHeight() - INPUT_H;
}

int TodoWindow::GetRowFromY(int y) const {
    int row = (y - TITLE_H) / ROW_H;
    int visible = GetVisibleCount();
    if (row < 0 || row >= visible) return -1;
    return row;
}

RECT TodoWindow::GetTaskRect(int index) const {
    RECT rc{ 0, TITLE_H + index * ROW_H, WIDTH, TITLE_H + (index + 1) * ROW_H };
    return rc;
}

// ============================================================
//  Static window proc
// ============================================================
LRESULT CALLBACK TodoWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TodoWindow* self = nullptr;
    if (msg == WM_CREATE) {
        self = (TodoWindow*)((CREATESTRUCT*)lParam)->lpCreateParams;
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)self);
    } else {
        self = (TodoWindow*)GetWindowLongPtr(hwnd, GWLP_USERDATA);
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

LRESULT TodoWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        return 0;

    case WM_DESTROY:
        SaveData();
        KillTimer(m_hwnd, 1);
        PostQuitMessage(0);
        return 0;

    case WM_CLOSE:
        SaveData();
        DestroyWindow(m_hwnd);
        return 0;

    case WM_PAINT:
        OnPaint();
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(m_hwnd, &pt);
        if (pt.y < TITLE_H) {
            if (pt.x >= WIDTH - 30) return HTCLIENT;
            if (pt.x >= WIDTH - 56 && pt.x < WIDTH - 30) return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }

    case WM_LBUTTONDOWN:
        OnLButtonDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_LBUTTONUP:
        OnLButtonUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_MOUSEMOVE:
        OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_MOUSELEAVE:
        m_hoverRow = -1;
        m_hoverDelete = -1;
        m_hoverDrag = false;
        m_hoverMore = 0;
        m_hoverAdd = false;
        m_hoverAddMore = false;
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;

    case WM_SETFOCUS:
        CreateCaret(m_hwnd, nullptr, 1, 18);
        UpdateCaretPos();
        ShowCaret(m_hwnd);
        return 0;

    case WM_KILLFOCUS:
        DestroyCaret();
        return 0;

    case WM_CHAR:
        if (wParam == VK_RETURN) {
            AddTask();
        } else if (wParam == VK_BACK) {
            if (!m_inputText.empty()) {
                m_inputText.pop_back();
                InvalidateRect(m_hwnd, nullptr, FALSE);
                UpdateCaretPos();
            }
        } else if (wParam >= 32) {
            m_inputText += (wchar_t)wParam;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateCaretPos();
        }
        return 0;

    case WM_ACTIVATE:
        if ((wParam == WA_ACTIVE || wParam == WA_CLICKACTIVE))
            SetFocus(m_hwnd);
        return 0;

    case WM_MOUSEACTIVATE:
        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        return MA_ACTIVATE;

    case WM_SETCURSOR:
        if (m_hoverDrag) {
            SetCursor(LoadCursor(nullptr, IDC_SIZENS));
            return TRUE;
        }
        return DefWindowProc(m_hwnd, msg, wParam, lParam);

    case WM_TIMER:
        OnTimer();
        return 0;

    case WM_WINDOWPOSCHANGED: {
        auto* wp = (WINDOWPOS*)lParam;
        if (!(wp->flags & SWP_NOMOVE)) {
            m_settings.window_x = wp->x;
            m_settings.window_y = wp->y;
        }
        return 0;
    }

    case WM_KEYDOWN:
        if (wParam == VK_DELETE && m_selRow >= 0) {
            DeleteTask(m_selRow);
            m_selRow = -1;
        }
        return 0;
    }
    return DefWindowProc(m_hwnd, msg, wParam, lParam);
}

// ============================================================
//  Paint
// ============================================================
void TodoWindow::OnPaint() {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(m_hwnd, &ps);

    // Double-buffer: draw to offscreen bitmap, then blit
    int w = WIDTH;
    int h = GetContentHeight();
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    {
        Gdiplus::Graphics g(memDC);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    // Background
    Gdiplus::SolidBrush bg(Gdiplus::Color(45, 45, 48));
    g.FillRectangle(&bg, Gdiplus::Rect(0, 0, w, h));

    DrawTitle(g, w);

    auto& tasks = m_mgr.GetAll();
    int visible = GetVisibleCount();
    int y = TITLE_H;

    int firstCompleted = -1;
    for (int i = 0; i < (int)tasks.size(); ++i) {
        if (tasks[i].done) { firstCompleted = i; break; }
    }

    for (int i = 0; i < visible; ++i) {
        if (i == firstCompleted && firstCompleted > 0) {
            DrawSeparator(g, y, w);
        }
        DrawTaskRow(g, i, tasks[i], y);
        y += ROW_H;
    }

    DrawInput(g, w, h);
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(m_hwnd, &ps);
}

void TodoWindow::DrawTitle(Gdiplus::Graphics& g, int w) {
    Gdiplus::SolidBrush bg(Gdiplus::Color(35, 35, 38));
    g.FillRectangle(&bg, Gdiplus::Rect(0, 0, w, TITLE_H));

    // Border bottom
    Gdiplus::Pen borderPen(Gdiplus::Color(55, 55, 60));
    g.DrawLine(&borderPen, Gdiplus::Point(0, TITLE_H), Gdiplus::Point(w, TITLE_H));

    Gdiplus::SolidBrush textBrush(Gdiplus::Color(200, 200, 200));
    Gdiplus::StringFormat sf;
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(L"Todo List", -1, m_fontBold, Gdiplus::PointF(12, TITLE_H / 2.0f), &sf, &textBrush);

    // Settings gear (text)
    Gdiplus::SolidBrush gearBrush(m_hoverMore == 2 ? Gdiplus::Color(255, 255, 255) : Gdiplus::Color(140, 140, 140));
    g.DrawString(L"\u2699", -1, m_font, Gdiplus::PointF((float)(w - 54), TITLE_H / 2.0f), &sf, &gearBrush);

    // Close ×
    Gdiplus::SolidBrush closeBrush(m_hoverMore == 3 ? Gdiplus::Color(255, 100, 100) : Gdiplus::Color(140, 140, 140));
    g.DrawString(L"\u00D7", -1, m_fontBold, Gdiplus::PointF((float)(w - 28), TITLE_H / 2.0f - 1), &sf, &closeBrush);
}

void TodoWindow::DrawTaskRow(Gdiplus::Graphics& g, int idx, const Task& task, int y) {
    int pad = 2;
    bool hovered = (idx == m_hoverRow);
    bool active = IsActive();

    // Row background (only when active)
    if (hovered && active) {
        Gdiplus::SolidBrush hoverBg(Gdiplus::Color(55, 55, 60));
        FillRoundRect(g, Gdiplus::Rect(pad, y + pad, WIDTH - pad * 2, ROW_H - pad * 2), 6, hoverBg);
    }

    int cx = 10;
    int cbSize = 18;

    // Checkbox
    Gdiplus::Rect cbRect(cx, y + (ROW_H - cbSize) / 2, cbSize, cbSize);
    if (task.done) {
        Gdiplus::SolidBrush fill(Gdiplus::Color(80, 160, 80));
        FillRoundRect(g, cbRect, 4, fill);
        Gdiplus::Pen checkPen(Gdiplus::Color(255, 255, 255), 2.0f);
        Gdiplus::Point pts[] = {
            Gdiplus::Point(cbRect.X + 3, cbRect.Y + cbRect.Height / 2),
            Gdiplus::Point(cbRect.X + cbRect.Width / 3, cbRect.Y + cbRect.Height - 4),
            Gdiplus::Point(cbRect.X + cbRect.Width - 3, cbRect.Y + 4)
        };
        g.DrawLines(&checkPen, pts, 3);
    } else {
        Gdiplus::SolidBrush empty(Gdiplus::Color(50, 50, 54));
        FillRoundRect(g, cbRect, 4, empty);
        Gdiplus::Pen border(Gdiplus::Color(150, 150, 150));
        DrawRoundRect(g, cbRect, 4, border);
    }

    // Rounded text area box
    int textX = cx + cbSize + 8;
    int textBoxRight = WIDTH - 60;
    Gdiplus::Rect textBox = Gdiplus::Rect(textX, y + pad, textBoxRight - textX, ROW_H - pad * 2);
    if (hovered && active) {
        Gdiplus::SolidBrush textBg(Gdiplus::Color(48, 48, 52));
        FillRoundRect(g, textBox, 5, textBg);
    } else {
        Gdiplus::SolidBrush textBg(Gdiplus::Color(42, 42, 46));
        FillRoundRect(g, textBox, 5, textBg);
    }

    // Task text
    int textW = textBoxRight - textX - 6;
    Gdiplus::SolidBrush textBrush(task.done ? Gdiplus::Color(120, 120, 120) : Gdiplus::Color(220, 220, 220));
    Gdiplus::StringFormat sf;
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

    g.DrawString(task.text.c_str(), -1, m_font,
        Gdiplus::RectF((float)(textX + 4), (float)y, (float)(textW), (float)ROW_H), &sf, &textBrush);

    // Strikethrough for completed
    if (task.done) {
        Gdiplus::Pen strikePen(Gdiplus::Color(100, 100, 100), 1.0f);
        int midY = y + ROW_H / 2;
        g.DrawLine(&strikePen, Gdiplus::Point(textX + 4, midY), Gdiplus::Point(textBoxRight - 2, midY));
    }

    // Hover elements (only when active)
    if (hovered && !m_dragging && active) {
        int sqSize = 18;
        int sqY = y + (ROW_H - sqSize) / 2;

        // Drag handle square
        int dhLeft = WIDTH - 53;
        Gdiplus::Rect dhRect(dhLeft, sqY, sqSize, sqSize);
        bool dragHov = m_hoverDrag;
        if (dragHov) {
            Gdiplus::SolidBrush dhBg(Gdiplus::Color(60, 60, 68));
            FillRoundRect(g, dhRect, 4, dhBg);
        }
        Gdiplus::Pen dhBorder(dragHov ? Gdiplus::Color(140, 140, 150) : Gdiplus::Color(80, 80, 88), 1.0f);
        DrawRoundRect(g, dhRect, 4, dhBorder);

        int hCx = dhLeft + sqSize / 2;
        int hCy = sqY + sqSize / 2;
        Gdiplus::Pen hPen(dragHov ? Gdiplus::Color(200, 200, 200) : Gdiplus::Color(140, 140, 140), 1.5f);
        for (int i = -2; i <= 2; i += 2) {
            g.DrawLine(&hPen, Gdiplus::Point(hCx - 3, hCy + i), Gdiplus::Point(hCx + 3, hCy + i));
        }

        // Delete cross square
        int delLeft = WIDTH - 27;
        Gdiplus::Rect delRect(delLeft, sqY, sqSize, sqSize);
        bool delHov = (m_hoverDelete == idx);
        if (delHov) {
            Gdiplus::SolidBrush delBg(Gdiplus::Color(70, 50, 50));
            FillRoundRect(g, delRect, 4, delBg);
        }
        Gdiplus::Pen delBorder(delHov ? Gdiplus::Color(200, 100, 100) : Gdiplus::Color(100, 80, 80), 1.0f);
        DrawRoundRect(g, delRect, 4, delBorder);

        int delX = delLeft + sqSize / 2;
        int delY = sqY + (sqSize - 14) / 2;
        Gdiplus::SolidBrush delBrush(delHov ? Gdiplus::Color(255, 120, 120) : Gdiplus::Color(100, 100, 100));
        g.DrawString(L"\u00D7", -1, m_fontBold,
            Gdiplus::PointF((float)delX, (float)delY), &sf, &delBrush);
    }

    // Drag indicator line
    if (m_dragging && m_dropIndex == idx) {
        Gdiplus::Pen dropPen(Gdiplus::Color(0, 120, 215), 2.0f);
        g.DrawLine(&dropPen, Gdiplus::Point(0, y), Gdiplus::Point(WIDTH, y));
    }
}

void TodoWindow::DrawSeparator(Gdiplus::Graphics& g, int y, int w) {
    Gdiplus::Pen sepPen(Gdiplus::Color(60, 60, 65));
    g.DrawLine(&sepPen, Gdiplus::Point(10, y), Gdiplus::Point(w - 10, y));
}

void TodoWindow::DrawInput(Gdiplus::Graphics& g, int w, int h) {
    int inputY = h - INPUT_H;
    Gdiplus::SolidBrush inputBg(Gdiplus::Color(50, 50, 54));
    g.FillRectangle(&inputBg, Gdiplus::Rect(0, inputY, w, INPUT_H));

    Gdiplus::Pen topPen(Gdiplus::Color(60, 60, 65));
    g.DrawLine(&topPen, Gdiplus::Point(0, inputY), Gdiplus::Point(w, inputY));

    int total = (int)m_mgr.Count();
    bool hasMore = (total > 5);

    // Right-side buttons layout
    int btnY = inputY + 5;
    int btnH = 30;
    int addW = 66;
    int moreW = 40;
    int gap = 6;
    int rightPad = 10;

    int addRight, addLeft, moreLeft, editW;
    if (hasMore) {
        moreLeft = WIDTH - rightPad - moreW;
        addRight = moreLeft - gap;
        addLeft = addRight - addW;
        editW = addLeft - 8 - 9; // 8=text-add gap, 9=left pad
    } else {
        addRight = WIDTH - rightPad;
        addLeft = addRight - addW;
        editW = addLeft - 8 - 9;
    }

    // Edit field area — visible rounded border
    int editX = 9;
    int editY = inputY + 5;
    int editH = INPUT_H - 10;
    Gdiplus::Rect editRect(editX, editY, editW + 2, editH);
    Gdiplus::SolidBrush editBg(Gdiplus::Color(42, 42, 46));
    FillRoundRect(g, editRect, 5, editBg);
    Gdiplus::Pen editBorder(Gdiplus::Color(80, 80, 85));
    DrawRoundRect(g, editRect, 5, editBorder);

    // Input text
    Gdiplus::SolidBrush textBrush(Gdiplus::Color(220, 220, 220));
    Gdiplus::StringFormat sf;
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(m_inputText.c_str(), -1, m_font,
        Gdiplus::RectF(13.0f, (float)inputY, (float)(editW - 4), (float)INPUT_H), &sf, &textBrush);

    Gdiplus::StringFormat sfBtn;
    sfBtn.SetAlignment(Gdiplus::StringAlignmentCenter);
    sfBtn.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    // Custom "Add" button
    Gdiplus::Rect addRect(addLeft, btnY, addW, btnH);
    bool addHover = m_hoverAdd && IsActive();
    Gdiplus::SolidBrush addBrush(addHover ? Gdiplus::Color(0, 150, 240) : Gdiplus::Color(0, 120, 215));
    FillRoundRect(g, addRect, 5, addBrush);
    Gdiplus::Pen addBorder(addHover ? Gdiplus::Color(100, 210, 255) : Gdiplus::Color(40, 180, 250), 2.0f);
    DrawRoundRect(g, addRect, 5, addBorder);
    Gdiplus::SolidBrush addText(Gdiplus::Color(255, 255, 255));
    g.DrawString(L"Add", -1, m_fontBold, Gdiplus::RectF((float)addLeft, (float)btnY, (float)addW, (float)btnH), &sfBtn, &addText);

    // More/Less button
    if (hasMore) {
        bool moreHover = m_hoverAddMore && IsActive();
        Gdiplus::SolidBrush moreBrush(moreHover ? Gdiplus::Color(95, 95, 105) : Gdiplus::Color(60, 60, 68));
        Gdiplus::Rect moreRect(moreLeft, btnY, moreW, btnH);
        FillRoundRect(g, moreRect, 5, moreBrush);
        Gdiplus::Pen moreBorder(moreHover ? Gdiplus::Color(150, 150, 160) : Gdiplus::Color(105, 105, 115), 2.0f);
        DrawRoundRect(g, moreRect, 5, moreBorder);

        int remaining = m_settings.expanded ? 0 : total - 5;
        std::wstring moreLabel;
        if (remaining > 0)
            moreLabel = L"\u25BC " + std::to_wstring(remaining);
        else
            moreLabel = L"\u25B2";

        Gdiplus::SolidBrush moreText(moreHover ? Gdiplus::Color(220, 220, 220) : Gdiplus::Color(180, 180, 180));
        g.DrawString(moreLabel.c_str(), -1, m_fontSmall,
            Gdiplus::RectF((float)moreLeft, (float)btnY, (float)moreW, (float)btnH), &sfBtn, &moreText);
    }
}

// ============================================================
//  Mouse handlers
// ============================================================
void TodoWindow::OnLButtonDown(int x, int y) {
    // Title bar
    if (y < TITLE_H) {
        if (x >= WIDTH - 30) {
            CloseSettingsPopup();
            SaveData();
            DestroyWindow(m_hwnd);
            return;
        }
        if (x >= WIDTH - 56 && x < WIDTH - 30) {
            ShowSettingsPopup();
            return;
        }
        return;
    }

    // Input bar
    {
        int inputY = GetContentHeight() - INPUT_H;
        if (y >= inputY) {
            int total = (int)m_mgr.Count();
            bool hasMore = (total > 5);
            int addW = 66;
            int moreW = 40;
            int gap = 6;
            int rightPad = 10;

            int addLeft, moreLeft;
            if (hasMore) {
                moreLeft = WIDTH - rightPad - moreW;
                addLeft = moreLeft - gap - addW;
                // More button hit
                if (x >= moreLeft && x < moreLeft + moreW &&
                    y >= inputY + 5 && y < inputY + 35) {
                    ToggleMore();
                    return;
                }
            } else {
                addLeft = WIDTH - rightPad - addW;
            }

            // Add button hit
            if (x >= addLeft && x < addLeft + addW &&
                y >= inputY + 5 && y < inputY + 35) {
                AddTask();
                return;
            }
            SetFocus(m_hwnd);
            return;
        }
    }

    // Task rows
    int idx = GetRowFromY(y);
    if (idx < 0 || idx >= (int)m_mgr.GetAll().size()) return;

    auto& tasks = m_mgr.GetAll();
    RECT rc = GetTaskRect(idx);

    // Checkbox hit
    int cbX = 10;
    int cbSize = 18;
    int cbY = rc.top + (ROW_H - cbSize) / 2;
    if (x >= cbX && x <= cbX + cbSize && y >= cbY && y <= cbY + cbSize) {
        ToggleTask(idx);
        return;
    }

    // Delete hit
    if (x >= WIDTH - 27 && x < WIDTH - 9 && idx == m_hoverRow) {
        DeleteTask(idx);
        return;
    }

    // Drag handle hit
    if (x >= WIDTH - 53 && x < WIDTH - 35 && idx == m_hoverRow) {
        m_dragging = true;
        m_dragIndex = idx;
        m_dropIndex = idx;
        m_dragOffsetY = y - rc.top;
        SetCapture(m_hwnd);
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    m_selRow = idx;
}

void TodoWindow::OnLButtonUp(int x, int y) {
    if (m_dragging) {
        if (m_dropIndex >= 0 && m_dropIndex != m_dragIndex) {
            MoveTask(m_dragIndex, m_dropIndex);
        }
        m_dragging = false;
        m_dragIndex = -1;
        m_dropIndex = -1;
        ReleaseCapture();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void TodoWindow::OnMouseMove(int x, int y) {
    TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, m_hwnd, 0 };
    TrackMouseEvent(&tme);

    if (m_dragging) {
        int row = GetRowFromY(y);
        if (row >= 0 && row < (int)m_mgr.Count()) {
            m_dropIndex = row;
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return;
    }

    // Compute desired hover state
    int newHoverMore = 0;
    int newHoverRow = -1;
    int newHoverDelete = -1;
    bool newHoverDrag = false;
    bool newHoverAdd = false;
    bool newHoverAddMore = false;

    if (!IsActive()) {
        // No hover effects when inactive
        goto apply_hover;
    }

    if (y < TITLE_H) {
        if (x >= WIDTH - 30) newHoverMore = 3;
        else if (x >= WIDTH - 56 && x < WIDTH - 30) newHoverMore = 2;
    } else if (y >= GetInputY()) {
        int inputY = GetInputY();
        int total = (int)m_mgr.Count();
        bool hasMore = (total > 5);
        int addW = 66;
        int moreW = 40;
        int gap = 6;
        int rightPad = 10;

        int addLeft, moreLeft;
        if (hasMore) {
            moreLeft = WIDTH - rightPad - moreW;
            addLeft = moreLeft - gap - addW;
            newHoverAddMore = (x >= moreLeft && x < moreLeft + moreW &&
                              y >= inputY + 5 && y < inputY + 35);
        } else {
            addLeft = WIDTH - rightPad - addW;
        }

        newHoverAdd = (x >= addLeft && x < addLeft + addW &&
                      y >= inputY + 5 && y < inputY + 35);
    } else if (y >= TITLE_H) {
        int total = (int)m_mgr.Count();
        int idx = GetRowFromY(y);
        if (idx >= 0 && idx < total) {
            newHoverRow = idx;
            if (x >= WIDTH - 27 && x < WIDTH - 9) newHoverDelete = idx;
            if (x >= WIDTH - 53 && x < WIDTH - 35) newHoverDrag = true;
        }
    }

apply_hover:
    // Only invalidate if state actually changed
    if (newHoverMore != m_hoverMore ||
        newHoverRow != m_hoverRow ||
        newHoverDelete != m_hoverDelete ||
        newHoverDrag != m_hoverDrag ||
        newHoverAdd != m_hoverAdd ||
        newHoverAddMore != m_hoverAddMore)
    {
        m_hoverMore = newHoverMore;
        m_hoverRow = newHoverRow;
        m_hoverDelete = newHoverDelete;
        m_hoverDrag = newHoverDrag;
        m_hoverAdd = newHoverAdd;
        m_hoverAddMore = newHoverAddMore;
        m_lastMousePos = { x, y };
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

// ============================================================
//  Timer / Opacity
// ============================================================
bool TodoWindow::IsForegroundFullscreen() const {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == m_hwnd) return false;

    RECT fgRc;
    if (!GetWindowRect(fg, &fgRc)) return false;

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfo(mon, &mi)) return false;

    return fgRc.left == mi.rcMonitor.left &&
           fgRc.top == mi.rcMonitor.top &&
           fgRc.right == mi.rcMonitor.right &&
           fgRc.bottom == mi.rcMonitor.bottom;
}

void TodoWindow::OnTimer() {
    HWND fg = GetForegroundWindow();

    if (fg == m_hwnd) {
        if (!m_visible) {
            ShowWindow(m_hwnd, SW_SHOW);
            m_visible = true;
        }
        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        return;
    }

    if (IsForegroundFullscreen()) {
        if (m_visible) {
            ShowWindow(m_hwnd, SW_HIDE);
            m_visible = false;
        }
        return;
    }

    // Normal window on top: reduced opacity
    if (!m_visible) {
        ShowWindow(m_hwnd, SW_SHOW);
        m_visible = true;
        // Re-apply topmost after show
        SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    BYTE opacity = (BYTE)(m_settings.idle_opacity * 255 / 100);
    SetLayeredWindowAttributes(m_hwnd, 0, opacity, LWA_ALPHA);
}

void TodoWindow::UpdateAppearance() {
    if (!m_hwnd) return;
    HWND fg = GetForegroundWindow();
    if (fg == m_hwnd) {
        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
    } else {
        BYTE opacity = (BYTE)(m_settings.idle_opacity * 255 / 100);
        SetLayeredWindowAttributes(m_hwnd, 0, opacity, LWA_ALPHA);
    }
}

void TodoWindow::UpdateCaretPos() {
    if (GetFocus() != m_hwnd) return;
    HDC hdc = GetDC(m_hwnd);
    HFONT hf = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT old = (HFONT)SelectObject(hdc, hf);
    SIZE sz{};
    GetTextExtentPoint32W(hdc, m_inputText.c_str(), (int)m_inputText.size(), &sz);
    SelectObject(hdc, old);
    DeleteObject(hf);
    ReleaseDC(m_hwnd, hdc);
    int inputY = GetContentHeight() - INPUT_H;
    SetCaretPos(13 + sz.cx, inputY + 8);
}

// ============================================================
//  Actions
// ============================================================
void TodoWindow::AddTask() {
    // Trim
    if (m_inputText.find_first_not_of(L' ') == std::wstring::npos) return;

    m_mgr.Add(m_inputText);
    m_dataDirty = true;
    m_inputText.clear();
    SizeToContent();
    SaveData();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    if (GetFocus() != m_hwnd) SetFocus(m_hwnd);
}

void TodoWindow::ToggleTask(int index) {
    if (m_mgr.Toggle(index)) {
        m_dataDirty = true;
        SizeToContent();
        SaveData();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void TodoWindow::DeleteTask(int index) {
    if (m_mgr.Remove(index)) {
        m_dataDirty = true;
        m_selRow = -1;
        SizeToContent();
        SaveData();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void TodoWindow::MoveTask(int from, int to) {
    if (m_mgr.Swap(from, to)) {
        m_dataDirty = true;
        SaveData();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void TodoWindow::ToggleMore() {
    m_settings.expanded = !m_settings.expanded;
    m_dataDirty = true;
    SizeToContent();
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void TodoWindow::SizeToContent() {
    if (!m_hwnd) return;
    int h = GetContentHeight();
    SetWindowPos(m_hwnd, nullptr, 0, 0, WIDTH, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    if (GetFocus() == m_hwnd)
        UpdateCaretPos();

    // Update window region for rounded corners
    HRGN rgn = CreateRoundRectRgn(0, 0, WIDTH, h, 12, 12);
    SetWindowRgn(m_hwnd, rgn, TRUE);
}

// ============================================================
//  Persistence
// ============================================================
void TodoWindow::SaveData() {
    if (!m_dataDirty) return;
    m_mgr.PurgeOld(m_settings.auto_purge_days);
    AppData d{ m_mgr.GetAll(), m_settings };
    Storage::Save(d);
    m_dataDirty = false;
}

void TodoWindow::LoadData() {
    AppData d = Storage::Load();
    m_mgr.SetTasks(std::move(d.tasks));
    m_settings = d.settings;
    m_settings.ApplyDefaults();

    if (m_settings.auto_purge_days > 0)
        m_mgr.PurgeOld(m_settings.auto_purge_days);

    // Sync auto-start state
    bool regState = AutoStart::IsEnabled();
    if (regState != m_settings.auto_start)
        AutoStart::SetEnabled(m_settings.auto_start);
}

// ============================================================
//  Settings Popup
// ============================================================
void TodoWindow::ShowSettingsPopup() {
    if (m_settingsHwnd) {
        SetForegroundWindow(m_settingsHwnd);
        return;
    }

    // Create a small modeless settings window
    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtr(m_hwnd, GWLP_HINSTANCE);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SettingsProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(45, 45, 48));
    wc.lpszClassName = L"TodoListSettings";
    RegisterClassExW(&wc);

    RECT prc;
    GetWindowRect(m_hwnd, &prc);
    int sw = 280;
    int sh = 300;
    int sx = prc.left + (prc.right - prc.left - sw) / 2;
    int sy = prc.top + (prc.bottom - prc.top - sh) / 2;

    m_settingsHwnd = CreateWindowExW(
        0, L"TodoListSettings", L"Settings",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        sx, sy, sw, sh, m_hwnd, nullptr, hInst, this);

    if (!m_settingsHwnd) return;

    char buffer[32];

    // Opacity slider
    CreateWindowExW(0, L"STATIC", L"Opacity:", WS_CHILD | WS_VISIBLE,
        10, 20, 80, 20, m_settingsHwnd, nullptr, hInst, nullptr);
    CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS | TBS_ENABLESELRANGE,
        90, 18, 120, 25, m_settingsHwnd, (HMENU)IDC_OPACITY_SLIDER, hInst, nullptr);
    SendMessage(GetDlgItem(m_settingsHwnd, IDC_OPACITY_SLIDER), TBM_SETRANGE, TRUE, MAKELPARAM(5, 100));
    SendMessage(GetDlgItem(m_settingsHwnd, IDC_OPACITY_SLIDER), TBM_SETPOS, TRUE, m_settings.idle_opacity);
    std::wstring valStr = std::to_wstring(m_settings.idle_opacity) + L"%";
    CreateWindowExW(0, L"STATIC", valStr.c_str(), WS_CHILD | WS_VISIBLE,
        215, 20, 50, 20, m_settingsHwnd, (HMENU)IDC_OPACITY_VAL, hInst, nullptr);
    // Update label on scroll
    SetWindowLongPtr(GetDlgItem(m_settingsHwnd, IDC_OPACITY_SLIDER), GWLP_USERDATA, (LONG_PTR)m_settingsHwnd);

    // Auto-purge days
    CreateWindowExW(0, L"STATIC", L"Purge (days):", WS_CHILD | WS_VISIBLE,
        10, 55, 90, 20, m_settingsHwnd, nullptr, hInst, nullptr);
    std::wstring defDays = std::to_wstring(m_settings.auto_purge_days);
    CreateWindowExW(0, L"EDIT", defDays.c_str(),
        WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_LEFT | WS_BORDER,
        105, 53, 50, 22, m_settingsHwnd, (HMENU)IDC_PURGE_EDIT, hInst, nullptr);

    // Auto-start checkbox
    CreateWindowExW(0, L"BUTTON", L"Start with Windows",
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        10, 85, 200, 24, m_settingsHwnd, (HMENU)IDC_AUTOSTART_CHK, hInst, nullptr);
    Button_SetCheck(GetDlgItem(m_settingsHwnd, IDC_AUTOSTART_CHK),
        m_settings.auto_start ? BST_CHECKED : BST_UNCHECKED);

    // Show completed checkbox
    CreateWindowExW(0, L"BUTTON", L"Show completed tasks",
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        10, 115, 200, 24, m_settingsHwnd, (HMENU)IDC_SHOWCOMPLETED_CHK, hInst, nullptr);
    Button_SetCheck(GetDlgItem(m_settingsHwnd, IDC_SHOWCOMPLETED_CHK),
        m_settings.show_completed ? BST_CHECKED : BST_UNCHECKED);

    // Font size slider
    CreateWindowExW(0, L"STATIC", L"Font size:", WS_CHILD | WS_VISIBLE,
        10, 148, 80, 20, m_settingsHwnd, nullptr, hInst, nullptr);
    CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS | TBS_ENABLESELRANGE,
        90, 143, 120, 25, m_settingsHwnd, (HMENU)IDC_FONT_SLIDER, hInst, nullptr);
    SendMessage(GetDlgItem(m_settingsHwnd, IDC_FONT_SLIDER), TBM_SETRANGE, TRUE, MAKELPARAM(8, 20));
    SendMessage(GetDlgItem(m_settingsHwnd, IDC_FONT_SLIDER), TBM_SETPOS, TRUE, m_settings.font_size);
    std::wstring fontValStr = std::to_wstring(m_settings.font_size);
    CreateWindowExW(0, L"STATIC", fontValStr.c_str(), WS_CHILD | WS_VISIBLE,
        215, 148, 50, 20, m_settingsHwnd, (HMENU)IDC_FONT_VAL, hInst, nullptr);

    // Close button
    CreateWindowExW(0, L"BUTTON", L"Close",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        100, 190, 80, 28, m_settingsHwnd, (HMENU)IDC_SETTINGS_CLOSE, hInst, nullptr);
}

void TodoWindow::CloseSettingsPopup() {
    if (m_settingsHwnd) {
        ApplySettingsFromPopup();
        DestroyWindow(m_settingsHwnd);
        m_settingsHwnd = nullptr;
    }
}

void TodoWindow::ApplySettingsFromPopup() {
    if (!m_settingsHwnd) return;

    // Read slider
    HWND slider = GetDlgItem(m_settingsHwnd, IDC_OPACITY_SLIDER);
    if (slider) {
        int val = (int)SendMessage(slider, TBM_GETPOS, 0, 0);
        m_settings.idle_opacity = val;
    }

    // Read purge days
    HWND purgeEdit = GetDlgItem(m_settingsHwnd, IDC_PURGE_EDIT);
    if (purgeEdit) {
        wchar_t buf[16];
        GetWindowTextW(purgeEdit, buf, 16);
        m_settings.auto_purge_days = std::wcstol(buf, nullptr, 10);
        if (m_settings.auto_purge_days < 0) m_settings.auto_purge_days = 0;
    }

    // Read auto-start
    HWND asChk = GetDlgItem(m_settingsHwnd, IDC_AUTOSTART_CHK);
    if (asChk) {
        bool newVal = Button_GetCheck(asChk) == BST_CHECKED;
        if (newVal != m_settings.auto_start) {
            m_settings.auto_start = newVal;
            AutoStart::SetEnabled(newVal);
        }
    }

    // Read show completed
    HWND scChk = GetDlgItem(m_settingsHwnd, IDC_SHOWCOMPLETED_CHK);
    if (scChk) {
        m_settings.show_completed = Button_GetCheck(scChk) == BST_CHECKED;
    }

    // Read font size
    HWND fontSlider = GetDlgItem(m_settingsHwnd, IDC_FONT_SLIDER);
    if (fontSlider) {
        int newFontSize = (int)SendMessage(fontSlider, TBM_GETPOS, 0, 0);
        if (newFontSize != m_settings.font_size) {
            m_settings.font_size = newFontSize;
            UpdateFontAndSize();
        }
    }

    m_settings.ApplyDefaults();
    m_dataDirty = true;
    UpdateAppearance();
    SizeToContent();
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK TodoWindow::SettingsProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = (TodoWindow*)GetWindowLongPtr(GetParent(hwnd), GWLP_USERDATA);

    static HBRUSH settingsBgBrush = CreateSolidBrush(RGB(45, 45, 48));

    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_SETTINGS_CLOSE && HIWORD(wParam) == BN_CLICKED) {
            if (self) self->CloseSettingsPopup();
        }
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(220, 220, 220));
        SetBkColor(hdc, RGB(45, 45, 48));
        return (LRESULT)settingsBgBrush;
    }

    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(220, 220, 220));
        SetBkColor(hdc, RGB(60, 60, 64));
        return (LRESULT)settingsBgBrush;
    }

    case WM_HSCROLL: {
        HWND slider = (HWND)lParam;
        if (!slider || !self) return 0;
        int val = (int)SendMessage(slider, TBM_GETPOS, 0, 0);
        int id = GetDlgCtrlID(slider);
        HWND label = nullptr;
        std::wstring s;
        if (id == IDC_OPACITY_SLIDER) {
            label = GetDlgItem(hwnd, IDC_OPACITY_VAL);
            s = std::to_wstring(val) + L"%";
        } else if (id == IDC_FONT_SLIDER) {
            label = GetDlgItem(hwnd, IDC_FONT_VAL);
            s = std::to_wstring(val);
        }
        if (label) SetWindowTextW(label, s.c_str());
        return 0;
    }

    case WM_CLOSE:
        if (self) self->CloseSettingsPopup();
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
