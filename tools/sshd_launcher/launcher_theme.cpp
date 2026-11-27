#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "launcher_theme.h"

#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <initializer_list>

#include "launcher_resource.h"

namespace {

constexpr auto kPanel = RGB(13, 26, 37);
constexpr auto kField = RGB(8, 18, 29);
constexpr auto kBorder = RGB(51, 80, 97);
constexpr auto kText = RGB(232, 244, 249);
constexpr auto kMuted = RGB(156, 183, 197);
constexpr auto kDisabled = RGB(96, 121, 134);
constexpr auto kCyan = RGB(112, 224, 236);
constexpr auto kAmber = RGB(255, 188, 84);

int scaled(HWND window, int pixels) { return MulDiv(pixels, static_cast<int>(GetDpiForWindow(window)), 96); }

RECT dialogRect(HWND dialog, int x, int y, int width, int height) {
    RECT rect{x, y, x + width, y + height};
    MapDialogRect(dialog, &rect);
    return rect;
}

void fill(HDC target, const RECT& rect, COLORREF color) {
    SetDCBrushColor(target, color);
    FillRect(target, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void frame(HDC target, const RECT& rect, COLORREF color) {
    SetDCBrushColor(target, color);
    FrameRect(target, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

Gdiplus::Color color(COLORREF value) { return Gdiplus::Color(GetRValue(value), GetGValue(value), GetBValue(value)); }

void drawLabel(HDC target, const wchar_t* label, RECT rect, COLORREF ink, UINT format) {
    SetBkMode(target, TRANSPARENT);
    SetTextColor(target, ink);
    DrawTextW(target, label, -1, &rect, format);
}

void drawEmphasis(HWND dialog, HDC target, const wchar_t* label, RECT rect, int size, COLORREF ink, UINT format) {
    HFONT font = CreateFontW(-scaled(dialog, size), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    const HGDIOBJ previous = SelectObject(target, font);
    drawLabel(target, label, rect, ink, DT_SINGLELINE | DT_VCENTER | format);
    SelectObject(target, previous);
    DeleteObject(font);
}

template <std::size_t PointCount>
void addOutline(Gdiplus::GraphicsPath& path, float x, const Gdiplus::PointF (&contour)[PointCount]) {
    std::array<Gdiplus::PointF, PointCount> points;
    for (std::size_t index = 0; index < PointCount; ++index) points[index] = {contour[index].X + x, contour[index].Y};
    path.AddPolygon(points.data(), static_cast<INT>(PointCount));
}

void drawWordmark(Gdiplus::Graphics& graphics, const RECT& rect) {
    Gdiplus::GraphicsPath word;
    const auto add_s = [&word](float x) {
        addOutline(word, x,
                   {{52, 0}, {8, 0},   {0, 8},   {0, 21},  {7, 28},  {37, 28}, {41, 31}, {41, 34}, {37, 37}, {0, 37},
                    {0, 46}, {44, 46}, {52, 38}, {52, 25}, {45, 18}, {15, 18}, {11, 15}, {11, 12}, {15, 9},  {52, 9}});
    };
    const auto add_t = [&word](float x) {
        addOutline(word, x, {{0, 0}, {52, 0}, {52, 10}, {32, 10}, {32, 46}, {20, 46}, {20, 10}, {0, 10}});
    };
    add_s(0);
    add_t(58);
    addOutline(word, 116,
               {{0, 46}, {0, 12}, {12, 0}, {40, 0}, {52, 12}, {52, 46}, {41, 46}, {41, 34}, {11, 34}, {11, 46}});
    addOutline(word, 116, {{11, 24}, {11, 16}, {18, 9}, {34, 9}, {41, 16}, {41, 24}});
    addOutline(
            word, 174,
            {{0, 0}, {44, 0}, {52, 8}, {52, 22}, {43, 30}, {54, 46}, {40, 46}, {29, 31}, {11, 31}, {11, 46}, {0, 46}});
    addOutline(word, 174, {{11, 9}, {37, 9}, {41, 13}, {41, 18}, {37, 22}, {11, 22}});
    addOutline(word, 232, {{0, 0}, {39, 0}, {52, 12}, {52, 34}, {39, 46}, {0, 46}});
    addOutline(word, 232, {{11, 10}, {34, 10}, {40, 16}, {40, 30}, {34, 36}, {11, 36}});
    addOutline(word, 290,
               {{0, 0},
                {11, 0},
                {11, 30},
                {17, 36},
                {35, 36},
                {41, 30},
                {41, 0},
                {52, 0},
                {52, 35},
                {41, 46},
                {11, 46},
                {0, 35}});
    add_s(348);
    add_t(406);
    const float scale = static_cast<float>(rect.right - rect.left) / 469.0f;
    Gdiplus::Matrix shear(scale, 0, -scale * 0.20f, scale, static_cast<float>(rect.left) + 10.0f * scale,
                          static_cast<float>(rect.top));
    word.Transform(&shear);

    const float top = static_cast<float>(rect.top);
    const Gdiplus::RectF sheen_area(static_cast<float>(rect.left), top, static_cast<float>(rect.right - rect.left),
                                    46.0f * scale);
    const Gdiplus::Color stops[] = {Gdiplus::Color(254, 254, 255), Gdiplus::Color(150, 203, 217),
                                    Gdiplus::Color(54, 111, 137), Gdiplus::Color(215, 238, 244),
                                    Gdiplus::Color(136, 183, 197)};
    const Gdiplus::REAL positions[] = {0.0f, 0.43f, 0.49f, 0.62f, 1.0f};
    Gdiplus::LinearGradientBrush chrome(sheen_area, stops[0], stops[4], Gdiplus::LinearGradientModeVertical);
    chrome.SetInterpolationColors(stops, positions, static_cast<INT>(std::size(stops)));
    Gdiplus::Pen shadow(Gdiplus::Color(150, 3, 13, 20), 4.5f * scale);
    Gdiplus::Pen edge(Gdiplus::Color(204, 244, 248), scale);
    graphics.DrawPath(&shadow, &word);
    graphics.FillPath(&chrome, &word);
    graphics.DrawPath(&edge, &word);
}

void drawIndicator(HDC target, const POINT* points, int count, COLORREF ink) {
    SetDCPenColor(target, ink);
    const HGDIOBJ old = SelectObject(target, GetStockObject(DC_PEN));
    Polyline(target, points, count);
    SelectObject(target, old);
}

void drawDropArrow(HWND control, HDC target, const RECT& rect, bool enabled) {
    const int x = rect.right - scaled(control, 17);
    const int y = rect.bottom / 2 - scaled(control, 2);
    const int half_width = scaled(control, 4);
    const POINT arrow[] = {{x - half_width, y}, {x, y + half_width}, {x + half_width, y}};
    drawIndicator(target, arrow, static_cast<int>(std::size(arrow)), enabled ? kCyan : kDisabled);
}

void drawCheckbox(HWND control, HDC target, RECT rect, const wchar_t* label) {
    fill(target, rect, kPanel);
    const int size = scaled(control, 16);
    const int top = (rect.bottom - size) / 2;
    const RECT box{0, top, size, top + size};
    const bool checked = SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool focused = GetFocus() == control;
    const bool pressed = (SendMessageW(control, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
    fill(target, box, pressed ? RGB(24, 56, 66) : kField);
    frame(target, box, focused ? kAmber : (checked ? kCyan : kBorder));
    if (checked) {
        const POINT tick[] = {{scaled(control, 3), top + scaled(control, 8)},
                              {scaled(control, 6), top + scaled(control, 11)},
                              {scaled(control, 12), top + scaled(control, 5)}};
        drawIndicator(target, tick, static_cast<int>(std::size(tick)), kCyan);
    }
    rect.left += scaled(control, 25);
    const UINT hide_prefix = (SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0;
    drawLabel(target, label, rect, kText, DT_SINGLELINE | DT_VCENTER | hide_prefix);
}

}  // namespace

struct LauncherTheme::Artwork {
    explicit Artwork(HINSTANCE instance) {
        const Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return;
        const HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(IDR_ORBITAL_ART), RT_RCDATA);
        if (!resource) return;
        const HGLOBAL data = LoadResource(instance, resource);
        const auto* bytes = static_cast<const BYTE*>(LockResource(data));
        if (!bytes) return;
        stream = SHCreateMemStream(bytes, SizeofResource(instance, resource));
        if (stream) image.reset(Gdiplus::Image::FromStream(stream));
    }

    ~Artwork() {
        image.reset();
        if (stream) stream->Release();
        if (token) Gdiplus::GdiplusShutdown(token);
    }

    ULONG_PTR token = 0;
    IStream* stream = nullptr;
    std::unique_ptr<Gdiplus::Image> image;
};

LauncherTheme::LauncherTheme(HINSTANCE instance)
    : artwork_(std::make_unique<Artwork>(instance)),
      panel_brush_(CreateSolidBrush(kPanel)),
      list_brush_(CreateSolidBrush(kField)) {}

LauncherTheme::~LauncherTheme() {
    DeleteObject(panel_brush_);
    DeleteObject(list_brush_);
}

void LauncherTheme::initialize(HWND dialog) {
    HIGHCONTRASTW settings{};
    settings.cbSize = sizeof(settings);
    high_contrast_ = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(settings), &settings, 0) &&
                     (settings.dwFlags & HCF_HIGHCONTRASTON) != 0;
    const int item_height = scaled(dialog, 26);
    for (const int id : {IDC_STEREO_OUTPUT, IDC_WINDOW_SIZE, IDC_RESOLUTION_SCALE}) {
        const HWND combo = GetDlgItem(dialog, id);
        SendMessageW(combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), item_height);
        SendMessageW(combo, CB_SETITEMHEIGHT, 0, item_height);
    }
    SendMessageW(dialog, DM_SETDEFID, IDOK, 0);
    if (high_contrast_) return;

    for (const int id : {IDC_STEREO_OUTPUT, IDC_WINDOW_SIZE, IDC_RESOLUTION_SCALE, IDC_FULLSCREEN}) {
        SetWindowSubclass(GetDlgItem(dialog, id), controlProc, 0, reinterpret_cast<DWORD_PTR>(this));
    }
}

void LauncherTheme::paintBackground(HWND dialog, HDC target) const {
    RECT client{};
    GetClientRect(dialog, &client);
    FillRect(target, &client, high_contrast_ ? GetSysColorBrush(COLOR_WINDOW) : panel_brush_);
    const RECT hero_cut = dialogRect(dialog, 0, 0, 282, 0);

    if (artwork_->token != 0) {
        Gdiplus::Graphics graphics(target);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const Gdiplus::Rect hero(0, 0, hero_cut.right, client.bottom);
        if (!high_contrast_ && artwork_->image && artwork_->image->GetLastStatus() == Gdiplus::Ok) {
            const int width = static_cast<int>(artwork_->image->GetWidth());
            const int height = static_cast<int>(artwork_->image->GetHeight());
            if (width > 0 && height > 0 && hero.Width > 0 && hero.Height > 0) {
                const int crop_width = std::min(width, MulDiv(height, hero.Width, hero.Height));
                const int crop_height = std::min(height, MulDiv(width, hero.Height, hero.Width));
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                graphics.DrawImage(artwork_->image.get(), hero, (width - crop_width) / 2, (height - crop_height) / 2,
                                   crop_width, crop_height, Gdiplus::UnitPixel);
            }
        }
        if (!high_contrast_) drawWordmark(graphics, dialogRect(dialog, 21, 47, 240, 0));
    }
    if (high_contrast_) {
        drawEmphasis(dialog, target, L"Project Stardust", dialogRect(dialog, 21, 23, 240, 24), 29,
                     GetSysColor(COLOR_WINDOWTEXT), DT_NOPREFIX);
    } else {
        drawEmphasis(dialog, target, L"P  R  O  J  E  C  T", dialogRect(dialog, 23, 25, 237, 16), 13, kCyan,
                     DT_NOPREFIX);
        const int x = hero_cut.right;
        fill(target, RECT{x, 0, x + 1, client.bottom}, kBorder);
        RECT line = dialogRect(dialog, 303, 49, 177, 1);
        fill(target, line, kBorder);
        line.right = dialogRect(dialog, 303, 49, 32, 1).right;
        fill(target, line, kCyan);
    }
    drawEmphasis(dialog, target, L"Display settings", dialogRect(dialog, 303, 22, 177, 24), 24,
                 high_contrast_ ? GetSysColor(COLOR_WINDOWTEXT) : kText, DT_NOPREFIX);
    frame(target, client, high_contrast_ ? GetSysColor(COLOR_WINDOWTEXT) : kBorder);
}

INT_PTR LauncherTheme::drawItem(const DRAWITEMSTRUCT& item) const {
    if (item.CtlType == ODT_COMBOBOX) {
        const bool selected = (item.itemState & ODS_SELECTED) != 0;
        const auto background = high_contrast_ ? GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW)
                                               : (selected ? RGB(24, 64, 77) : kField);
        const auto ink = high_contrast_ ? GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) : kText;
        fill(item.hDC, item.rcItem, background);
        if (item.itemID != static_cast<UINT>(-1)) {
            wchar_t label[128]{};
            SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID, reinterpret_cast<LPARAM>(label));
            RECT text_rect = item.rcItem;
            text_rect.left += scaled(item.hwndItem, 9);
            drawLabel(item.hDC, label, text_rect, ink, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        return TRUE;
    }
    if (item.CtlType != ODT_BUTTON) return FALSE;

    const bool play = item.CtlID == IDOK;
    const bool focused = (item.itemState & ODS_FOCUS) != 0;
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    const RECT bounds = item.rcItem;
    if (item.CtlID == IDC_LAUNCHER_CLOSE) {
        fill(item.hDC, bounds, high_contrast_ ? GetSysColor(COLOR_WINDOW) : kPanel);
        const COLORREF ink = high_contrast_ ? GetSysColor(COLOR_WINDOWTEXT) : (pressed ? kAmber : kMuted);
        const int x = (bounds.left + bounds.right) / 2;
        const int y = (bounds.top + bounds.bottom) / 2;
        const int radius = scaled(item.hwndItem, 5);
        const POINT descending[] = {{x - radius, y - radius}, {x + radius, y + radius}};
        const POINT ascending[] = {{x - radius, y + radius}, {x + radius, y - radius}};
        drawIndicator(item.hDC, descending, 2, ink);
        drawIndicator(item.hDC, ascending, 2, ink);
        if (focused) frame(item.hDC, bounds, ink);
        return TRUE;
    }
    if (high_contrast_) {
        RECT native_bounds = bounds;
        DrawFrameControl(item.hDC, &native_bounds, DFC_BUTTON, DFCS_BUTTONPUSH | (pressed ? DFCS_PUSHED : 0));
        if (focused) {
            RECT inset = bounds;
            InflateRect(&inset, -3, -3);
            DrawFocusRect(item.hDC, &inset);
        }
    } else {
        if (play && artwork_->token != 0) {
            fill(item.hDC, bounds, kPanel);
            Gdiplus::Graphics graphics(item.hDC);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            const Gdiplus::Rect rect(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top);
            const COLORREF amber_top = pressed ? RGB(227, 145, 54) : RGB(255, 202, 111);
            const COLORREF amber_bottom = pressed ? RGB(249, 172, 76) : RGB(222, 128, 45);
            Gdiplus::LinearGradientBrush gradient(rect, color(amber_top), color(amber_bottom),
                                                  Gdiplus::LinearGradientModeVertical);
            const int cut = scaled(item.hwndItem, 9);
            const Gdiplus::Point shape[] = {{bounds.left, bounds.top},
                                            {bounds.right - cut, bounds.top},
                                            {bounds.right - 1, bounds.top + cut},
                                            {bounds.right - 1, bounds.bottom - 1},
                                            {bounds.left + cut, bounds.bottom - 1},
                                            {bounds.left, bounds.bottom - cut}};
            graphics.FillPolygon(&gradient, shape, static_cast<INT>(std::size(shape)));
            const Gdiplus::Pen outline(color(focused ? kText : kAmber));
            graphics.DrawPolygon(&outline, shape, static_cast<INT>(std::size(shape)));
        } else {
            fill(item.hDC, bounds, play ? kAmber : (pressed ? RGB(29, 55, 73) : kField));
            frame(item.hDC, bounds, focused ? kText : (play ? kAmber : kBorder));
        }
    }
    wchar_t label[32]{};
    GetWindowTextW(item.hwndItem, label, static_cast<int>(std::size(label)));
    const UINT hide_prefix = (item.itemState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0;
    const COLORREF ink = high_contrast_ ? GetSysColor(COLOR_BTNTEXT) : (play ? kField : kText);
    if (play) {
        drawEmphasis(item.hwndItem, item.hDC, label, bounds, 15, ink, DT_CENTER | hide_prefix);
    } else {
        drawLabel(item.hDC, label, bounds, ink, DT_CENTER | DT_SINGLELINE | DT_VCENTER | hide_prefix);
    }
    return TRUE;
}

void LauncherTheme::paintControl(HWND control, HDC target) const {
    RECT rect{};
    GetClientRect(control, &rect);
    wchar_t label[128]{};
    GetWindowTextW(control, label, static_cast<int>(std::size(label)));
    const HGDIOBJ previous = SelectObject(target, reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0)));
    if (GetDlgCtrlID(control) == IDC_FULLSCREEN) {
        drawCheckbox(control, target, rect, label);
    } else {
        const bool enabled = IsWindowEnabled(control) != FALSE;
        const bool active = GetFocus() == control || SendMessageW(control, CB_GETDROPPEDSTATE, 0, 0) != 0;
        fill(target, rect, kField);
        frame(target, rect, active && enabled ? kCyan : kBorder);
        drawDropArrow(control, target, rect, enabled);
        rect.left += scaled(control, 9);
        rect.right -= scaled(control, 32);
        drawLabel(target, label, rect, enabled ? kText : kDisabled,
                  DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    SelectObject(target, previous);
}

LRESULT CALLBACK LauncherTheme::controlProc(HWND control, UINT message, WPARAM parameter, LPARAM data, UINT_PTR id,
                                            DWORD_PTR reference) {
    const auto* theme = reinterpret_cast<const LauncherTheme*>(reference);
    switch (message) {
        case WM_ERASEBKGND: return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC target = BeginPaint(control, &paint);
            theme->paintControl(control, target);
            EndPaint(control, &paint);
            return 0;
        }
        case WM_PRINTCLIENT: theme->paintControl(control, reinterpret_cast<HDC>(parameter)); return 0;
        case WM_NCDESTROY: RemoveWindowSubclass(control, controlProc, id); break;
        case WM_ENABLE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_UPDATEUISTATE:
        case BM_SETCHECK:
        case BM_SETSTATE:
        case CB_SETCURSEL: {
            const LRESULT result = DefSubclassProc(control, message, parameter, data);
            InvalidateRect(control, nullptr, FALSE);
            return result;
        }
        default: break;
    }
    return DefSubclassProc(control, message, parameter, data);
}

INT_PTR LauncherTheme::handleMessage(HWND dialog, UINT message, WPARAM parameter, LPARAM data) {
    switch (message) {
        case WM_NCHITTEST: {
            POINT point{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
            ScreenToClient(dialog, &point);
            const RECT hero_header = dialogRect(dialog, 0, 0, 282, 94);
            const RECT top_gutter = dialogRect(dialog, 282, 0, 190, 20);
            if (!PtInRect(&hero_header, point) && !PtInRect(&top_gutter, point)) return FALSE;
            SetWindowLongPtrW(dialog, DWLP_MSGRESULT, HTCAPTION);
            return TRUE;
        }
        case WM_ERASEBKGND: return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC target = BeginPaint(dialog, &paint);
            paintBackground(dialog, target);
            EndPaint(dialog, &paint);
            return TRUE;
        }
        case WM_PRINTCLIENT: paintBackground(dialog, reinterpret_cast<HDC>(parameter)); return TRUE;
        case WM_MEASUREITEM: {
            auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(data);
            if (item.CtlType != ODT_COMBOBOX) return FALSE;
            item.itemHeight = static_cast<UINT>(scaled(dialog, 26));
            return TRUE;
        }
        case WM_DRAWITEM: return drawItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(data));
        case WM_CTLCOLORLISTBOX:
            if (!high_contrast_) return reinterpret_cast<INT_PTR>(list_brush_);
            break;
        case WM_CTLCOLORSTATIC: {
            const auto target = reinterpret_cast<HDC>(parameter);
            SetBkColor(target, high_contrast_ ? GetSysColor(COLOR_WINDOW) : kPanel);
            const bool hint = GetDlgCtrlID(reinterpret_cast<HWND>(data)) == IDC_START_HINT;
            SetTextColor(target, high_contrast_ ? GetSysColor(COLOR_WINDOWTEXT) : (hint ? kMuted : kText));
            return reinterpret_cast<INT_PTR>(high_contrast_ ? GetSysColorBrush(COLOR_WINDOW) : panel_brush_);
        }
        default: break;
    }
    return FALSE;
}
