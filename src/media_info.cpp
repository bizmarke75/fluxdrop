#include "media_info.h"

namespace flux {

namespace {

struct MediaScanCtx {
    std::string bestTitle;
    int bestPriority = 0;
};

bool EndsWithNoCase(const std::wstring& s, const std::wstring& suf) {
    if (s.size() < suf.size()) return false;
    return _wcsicmp(s.c_str() + (s.size() - suf.size()), suf.c_str()) == 0;
}

BOOL CALLBACK EnumMediaWindowsProc(HWND hwnd, LPARAM lp) {
    if (!IsWindowVisible(hwnd)) return TRUE;
    int len = GetWindowTextLengthW(hwnd);
    if (len < 4 || len > 240) return TRUE;

    std::wstring title(len + 1, L'\0');
    GetWindowTextW(hwnd, title.data(), len + 1);
    title.resize(len);

    wchar_t cls[128]{};
    GetClassNameW(hwnd, cls, 128);

    auto* ctx = reinterpret_cast<MediaScanCtx*>(lp);
    std::wstring extracted;
    int prio = 0;

    // 1. YouTube Music / YouTube in Chrome/Edge/Brave/Firefox
    size_t ytmPos = title.find(L" - YouTube Music");
    if (ytmPos != std::wstring::npos && ytmPos > 1) {
        extracted = title.substr(0, ytmPos);
        prio = 10;
    } else if (EndsWithNoCase(title, L" - VLC media player")) {
        extracted = title.substr(0, title.size() - 19);
        prio = 9;
    } else if (EndsWithNoCase(title, L" - MusicBee")) {
        extracted = title.substr(0, title.size() - 11);
        prio = 9;
    } else if (title.find(L"[foobar2000]") != std::wstring::npos) {
        extracted = title.substr(0, title.find(L"[foobar2000]"));
        prio = 9;
    } else if (EndsWithNoCase(title, L" - Winamp")) {
        extracted = title.substr(0, title.size() - 9);
        prio = 8;
    } else if (_wcsicmp(cls, L"Chrome_WidgetWin_0") == 0 || _wcsicmp(cls, L"Chrome_WidgetWin_1") == 0) {
        // Spotify desktop uses "Artist - Track" directly as its Chrome_WidgetWin title!
        if (title.find(L" - ") != std::wstring::npos &&
            title.find(L"Google Chrome") == std::wstring::npos &&
            title.find(L"Microsoft Edge") == std::wstring::npos &&
            title.find(L"Visual Studio") == std::wstring::npos &&
            title.find(L"Antigravity") == std::wstring::npos &&
            title.find(L"FluxDrop") == std::wstring::npos &&
            title != L"Spotify Premium" && title != L"Spotify Free") {
            extracted = title;
            prio = 8;
        }
    }

    if (prio > ctx->bestPriority && !extracted.empty()) {
        // Clean trailing whitespace
        while (!extracted.empty() && (extracted.back() == L' ' || extracted.back() == L'-')) {
            extracted.pop_back();
        }
        if (extracted.size() >= 3) {
            ctx->bestTitle = WideToUtf8(extracted);
            ctx->bestPriority = prio;
        }
    }
    return TRUE;
}

} // namespace

bool MediaInfoWatcher::Poll(float dt, std::string& outTrackTitle) {
    pollTimer_ += dt;
    if (pollTimer_ < 1.5f) return false;
    pollTimer_ = 0.0f;

    MediaScanCtx ctx;
    EnumWindows(EnumMediaWindowsProc, reinterpret_cast<LPARAM>(&ctx));

    if (!ctx.bestTitle.empty() && ctx.bestTitle != currentTrack_) {
        currentTrack_ = ctx.bestTitle;
        outTrackTitle = currentTrack_;
        return true;
    }
    return false;
}

} // namespace flux
