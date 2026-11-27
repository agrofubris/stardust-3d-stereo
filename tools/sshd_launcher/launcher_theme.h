#pragma once

#include <windows.h>

#include <memory>

class LauncherTheme {
public:
    explicit LauncherTheme(HINSTANCE instance);
    ~LauncherTheme();

    void initialize(HWND dialog);
    INT_PTR handleMessage(HWND dialog, UINT message, WPARAM parameter, LPARAM data);

private:
    struct Artwork;

    void paintBackground(HWND dialog, HDC target) const;
    INT_PTR drawItem(const DRAWITEMSTRUCT& item) const;
    static LRESULT CALLBACK controlProc(HWND control, UINT message, WPARAM parameter, LPARAM data, UINT_PTR,
                                        DWORD_PTR theme);
    void paintControl(HWND control, HDC target) const;

    std::unique_ptr<Artwork> artwork_;
    HBRUSH panel_brush_;
    HBRUSH list_brush_;
    bool high_contrast_ = false;
};
