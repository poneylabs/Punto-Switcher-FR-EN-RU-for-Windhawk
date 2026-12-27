// Проверка обработки физических клавиш через реальные раскладки Win32.
// Запускается без Windhawk, не устанавливает хуки и не отправляет ввод.
#define WH_MOD
#define WH_EDITING
#include <windows.h>

namespace windhawk_tool_mod {
HMODULE GetCurrentModuleHandle() { return nullptr; }
}

#include "../fr-ru-switcher.wh.cpp"
#include <iostream>

struct LayoutWindow {
    HANDLE ready;
    HWND window = nullptr;
};

DWORD WINAPI RunDelayedLayoutWindow(void* parameter) {
    auto& fixture = *static_cast<LayoutWindow*>(parameter);
    WNDCLASSW cls{};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"FR-RU Switcher Test Layout Window";
    cls.lpfnWndProc = [](HWND window, UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
        if (message == WM_INPUTLANGCHANGEREQUEST) {
            Sleep(50);
        }
        return DefWindowProcW(window, message, wParam, lParam);
    };
    if (RegisterClassW(&cls)) {
        fixture.window = CreateWindowExW(0, cls.lpszClassName, L"", 0, 0, 0, 0, 0,
                                         HWND_MESSAGE, nullptr, cls.hInstance, nullptr);
    }
    SetEvent(fixture.ready);
    MSG message{};
    while (fixture.window && GetMessageW(&message, nullptr, 0, 0) > 0) {
        DispatchMessageW(&message);
    }
    if (fixture.window) {
        DestroyWindow(fixture.window);
    }
    UnregisterClassW(cls.lpszClassName, cls.hInstance);
    return 0;
}

Word FromKeys(std::wstring_view text, HKL hkl, bool caps = false) {
    Word candidate;
    for (wchar_t ch : text) {
        SHORT key = VkKeyScanExW(ch, hkl);
        if (key == -1) {
            candidate.incomplete = true;
            break;
        }
        const UINT vk = LOBYTE(key);
        const UINT scan = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, hkl);
        const bool shifted = (HIBYTE(key) & 1) != 0;
        const wchar_t typed = KeyChar(scan, vk, hkl, shifted, caps);
        if (!typed || (!caps && typed != ch)) {
            candidate.incomplete = true;
            break;
        }
        AppendKey(candidate, scan, typed, OtherLayout(IdentifyLayout(hkl)), shifted, caps);
    }
    return candidate;
}

std::wstring ReplayReplacement(const std::vector<INPUT>& input, std::wstring text,
                               HKL layout, bool caps) {
    bool shifted = false;
    for (const INPUT& event : input) {
        const KEYBDINPUT& key = event.ki;
        if (event.type != INPUT_KEYBOARD || key.dwExtraInfo != kOwnInput ||
            (key.dwFlags & KEYEVENTF_UNICODE)) {
            return L"<invalid input event>";
        }
        if (key.wVk == VK_LSHIFT) {
            shifted = (key.dwFlags & KEYEVENTF_KEYUP) == 0;
        } else if (!(key.dwFlags & KEYEVENTF_KEYUP)) {
            if (key.dwFlags & KEYEVENTF_SCANCODE) {
                const UINT scan = key.wScan | ((key.dwFlags & KEYEVENTF_EXTENDEDKEY) ? 0xE000 : 0);
                const UINT vk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, layout);
                text += KeyChar(key.wScan, vk, layout, shifted, caps);
            } else if (key.wVk == VK_BACK && !text.empty() && !shifted) {
                text.pop_back();
            } else if (key.wVk == VK_SPACE && !shifted) {
                text += L' ';
            } else {
                return L"<unexpected key>";
            }
        }
    }
    return shifted ? L"<Shift still held>" : text;
}

std::vector<DWORD> TrayPixels(int size, SwitcherState state, Layout layout = Layout::Other) {
    HICON icon = CreateSwitcherIcon(size, state, layout);
    if (!icon) {
        return {};
    }
    ICONINFO info{};
    std::vector<DWORD> pixels;
    if (GetIconInfo(icon, &info)) {
        if (HDC dc = GetDC(nullptr)) {
            BITMAPINFO bitmap{};
            bitmap.bmiHeader.biSize = sizeof(bitmap.bmiHeader);
            bitmap.bmiHeader.biWidth = size;
            bitmap.bmiHeader.biHeight = -size;
            bitmap.bmiHeader.biPlanes = 1;
            bitmap.bmiHeader.biBitCount = 32;
            pixels.resize(size * size);
            if (GetDIBits(dc, info.hbmColor, 0, size, pixels.data(), &bitmap, DIB_RGB_COLORS) != size) {
                pixels.clear();
            }
            ReleaseDC(nullptr, dc);
        }
        DeleteObject(info.hbmColor);
        DeleteObject(info.hbmMask);
    }
    DestroyIcon(icon);
    return pixels;
}

int main() {
    frenchHkl = LoadKeyboardLayoutW(L"0000040C", 0);
    russianHkl = LoadKeyboardLayoutW(L"00000419", 0);
    if (!frenchHkl || !russianHkl) {
        std::cerr << "FAIL: missing keyboard layout\n";
        return 1;
    }
    latinWords = ReadWords(kFrenchWords);
    russianWords = ReadWords(kRussianWords);

    int failures = 0;
    auto check = [&](bool ok, const char* label) {
        if (!ok) {
            std::cerr << "FAIL: " << label << '\n';
            ++failures;
        }
    };
    const KernelHandle layoutReady(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    LayoutWindow layoutWindow{layoutReady.get()};
    DWORD layoutThreadId = 0;
    const KernelHandle layoutThread(layoutReady ? CreateThread(nullptr, 0, RunDelayedLayoutWindow,
                                                                &layoutWindow, 0, &layoutThreadId) : nullptr);
    if (!layoutThread || WaitForSingleObject(layoutReady.get(), 5000) != WAIT_OBJECT_0) {
        std::cerr << "FAIL: couldn't start the delayed layout window\n";
        return 1;
    }
    check(layoutWindow.window != nullptr, "delayed layout window created");
    if (layoutWindow.window) {
        const HKL before = GetKeyboardLayout(layoutThreadId);
        const HKL desired = before == russianHkl ? frenchHkl : russianHkl;
        check(SendLayoutChangeRequest(layoutWindow.window, desired) && GetKeyboardLayout(layoutThreadId) == desired,
              "layout switches when the window takes 50 ms to handle the request");
        PostThreadMessageW(layoutThreadId, WM_QUIT, 0, 0);
    }
    WaitForSingleObject(layoutThread.get(), INFINITE);

    auto correction = [&](HKL hkl, std::wstring_view input, std::wstring_view expected,
                          const char* label, bool caps = false) {
        const Word candidate = FromKeys(input, hkl, caps);
        if (candidate.converted != expected) {
            for (wchar_t ch : candidate.converted) {
                std::cerr << std::hex << static_cast<unsigned>(ch) << ' ';
            }
            std::cerr << " (incomplete=" << candidate.incomplete << ")\n";
        }
        check(candidate.converted == expected && IsKnownCorrection(candidate, IdentifyLayout(hkl)), label);
        const HKL destination = OtherLayout(IdentifyLayout(hkl));
        const auto batch = ReplacementKeys(candidate, destination, caps, true);
        check(ReplayReplacement(batch, std::wstring(input), destination, caps) ==
                  std::wstring(expected) + L' ', label);
    };

    correction(frenchHkl, L"ghbdtn", L"привет", "FR->RU greeting");
    correction(frenchHkl, L"cgfcb;j", L"спасибо", "FR->RU punctuation key");
    correction(russianHkl, L"ищтощгк", L"bonjour", "RU->FR greeting");
    correction(russianHkl, L"жуксш", L"merci", "RU->FR m key");
    correction(russianHkl, L"Ищтощгк", L"Bonjour", "initial capital");
    correction(frenchHkl, L"GHBDTN", L"ПРИВЕТ", "Shift capitals");
    correction(frenchHkl, L"cgfcb;j", L"СПАСИБО", "Caps Lock with punctuation", true);
    correction(russianHkl, L"жуксш", L"MERCI", "Caps Lock RU->FR", true);
    check(!IsKnownCorrection(FromKeys(L"bonjour", frenchHkl), Layout::Azerty), "ordinary French");
    check(!IsKnownCorrection(FromKeys(L"привет", russianHkl), Layout::Russian), "ordinary Russian");
    check(!IsKnownCorrection(FromKeys(L"zzqqzz", frenchHkl), Layout::Azerty), "unknown word");
    check(IdentifyLayout(reinterpret_cast<HKL>(0x040C0409)) == Layout::Azerty, "ENG AZERTY");
    check(IdentifyLayout(reinterpret_cast<HKL>(0x04090409)) == Layout::Other, "ENG QWERTY");
    const auto selectedRussian = ConvertSelection(L"Ghbdtn  cgfcb;j 42", frenchHkl, russianHkl);
    check(selectedRussian && selectedRussian->layout == russianHkl &&
              selectedRussian->text == L"Привет  спасибо 42" &&
              ReplayReplacement(ReplacementKeys({}, russianHkl, true, false, selectedRussian->text),
                                L"", russianHkl, true) == selectedRussian->text,
          "selection to Russian preserves repeated spaces, digits and case and emits no backspaces");
    const auto selectedAzerty = ConvertSelection(L"Ищтощгк жуксш", frenchHkl, russianHkl);
    check(selectedAzerty && selectedAzerty->layout == frenchHkl && selectedAzerty->text == L"Bonjour merci" &&
              ReplayReplacement(ReplacementKeys({}, frenchHkl, false, false, selectedAzerty->text),
                                L"", frenchHkl, false) == selectedAzerty->text,
          "selection to AZERTY uses the physical keys of the whole phrase");
    const auto selectedMixed = ConvertSelection(L"ghbdtn\tмир\r\nbonjour жуксш", frenchHkl, russianHkl);
    check(selectedMixed && !selectedMixed->layout && selectedMixed->text == L"привет\tмир\r\nbonjour merci",
          "mixed selection corrects recognized mistakes and preserves the other words and separators");
    const auto selectedLines = ConvertSelection(L"ghbdtn\r\ncgfcb;j", frenchHkl, russianHkl);
    check(selectedLines && selectedLines->layout == russianHkl && selectedLines->text == L"привет\r\nспасибо" &&
              ReplacementKeys({}, russianHkl, false, false, selectedLines->text).empty(),
          "selected lines preserve their newline without sending Enter to the editor");
    check(!ConvertSelection(L"bonjour мир", frenchHkl, russianHkl) &&
              !ConvertSelection(L"123", frenchHkl, russianHkl) &&
              !ConvertSelection(L"ghbdtn\x1f", frenchHkl, russianHkl) &&
              !ConvertSelection(std::wstring(kMaxSelection + 1, L'a'), frenchHkl, russianHkl),
          "selection leaves correct mixed words untouched and rejects unsupported controls and oversized text");
    const auto selectedNotepad = ConvertSelection(L"ghbdtn\r\nghbdtn\r\n\r\nпривет", frenchHkl, russianHkl);
    check(selectedNotepad && selectedNotepad->layout == russianHkl &&
              selectedNotepad->text == L"привет\r\nпривет\r\n\r\nпривет",
          "the reported Notepad selection keeps the blank line and the correctly typed word");
    constexpr wchar_t original[] = L"[ghbdtn\r\nghbdtn\r\n\r\nпривет]";
    HMODULE richEdit = LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HWND edit = richEdit ? CreateWindowExW(0, L"RICHEDIT50W", original, WS_POPUP | ES_MULTILINE,
                                          0, 0, 100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr)
                        : nullptr;
    check(edit != nullptr, "Rich Edit fixture");
    if (edit) {
        wchar_t contents[64]{};
        check(NativeEditHasEmptySelection(edit), "native editor detects the caret without a UI Automation round trip");
        // Rich Edit counts each of the three line endings as one selection position.
        SendMessageW(edit, EM_SETSEL, 1, std::size(original) - 5);
        check(!NativeEditHasEmptySelection(edit) && selectedNotepad &&
                  ReplaceRichEditSelection(edit, selectedNotepad->text) &&
                  GetWindowTextW(edit, contents, std::size(contents)) &&
                  std::wstring_view(contents) == L"[привет\r\nпривет\r\n\r\nпривет]",
              "native replacement keeps unselected text and line breaks intact");
        SendMessageW(edit, EM_UNDO, 0, 0);
        check(GetWindowTextW(edit, contents, std::size(contents)) && std::wstring_view(contents) == original,
              "native selection replacement can be undone");
        SendMessageW(edit, EM_SETREADONLY, TRUE, 0);
        check(!ReplaceRichEditSelection(edit, L"text"), "native replacement rejects a read-only editor");
        DestroyWindow(edit);
    }
    if (richEdit) {
        FreeLibrary(richEdit);
    }
    const Word unknown = FromKeys(L"qwert", frenchHkl);
    check(unknown.converted == L"фяуке" && !IsKnownCorrection(unknown, Layout::Azerty),
          "manual conversion outside dictionaries");
    Word manual = unknown;
    manual.spaces = 2;
    check(ReplayReplacement(ReplacementKeys(manual, russianHkl, false, false),
                            L"qwert  ", russianHkl, false) == L"фяуке  ",
          "manual replacement preserves spaces");
    check(ReplayReplacement(ReplacementKeys(manual, russianHkl, true, false),
                            L"qwert  ", russianHkl, true) == L"фяуке  ",
          "manual lower case while Caps Lock is on");
    const Word unmappable{L"qwert", L"фяуке🙂"};
    check(ReplacementKeys(unmappable, russianHkl, false, true).empty(),
          "abort before deleting input if a target key is unavailable");
    excludedApps = ReadWords(L"Notepad.exe");
    check(ExcludedName(L"enpass.exe") && ExcludedName(L"notepad.exe") &&
          !ExcludedName(L"wordpad.exe"), "application exclusions");

    const Word project = FromKeys(L"ghjtrn", frenchHkl);
    const Word residenceKeys = FromKeys(L"résidence", frenchHkl);
    const Word residence = FromKeys(residenceKeys.converted, russianHkl);
    check(!IsKnownCorrection(project, Layout::Azerty) &&
              !IsKnownCorrection(residence, Layout::Russian), "custom words before adding settings");
    const size_t frenchCount = latinWords.size();
    const size_t russianCount = russianWords.size();
    AddWords(latinWords, L"\tRésidence, BANANE; résidence\r\nbonjour", kCustomWordSeparators);
    AddWords(russianWords, L";; ПРОЕКТ, расписание\r\nпроект привет ", kCustomWordSeparators);
    check(latinWords.size() == frenchCount + 2 && russianWords.size() == russianCount + 2,
          "custom settings preserve built-in words and merge case-insensitive duplicates");
    check(project.converted == L"проект" && IsKnownCorrection(project, Layout::Azerty) &&
              residence.converted == L"résidence" && IsKnownCorrection(residence, Layout::Russian),
          "custom settings enable corrections in both directions");
    check(!IsKnownCorrection(FromKeys(L"projet", frenchHkl), Layout::Azerty) &&
              !IsKnownCorrection(FromKeys(L"проект", russianHkl), Layout::Russian),
          "words in the correct language stay intact");
    AddWords(latinWords, L"ghjtrn", kCustomWordSeparators);
    check(!IsKnownCorrection(project, Layout::Azerty), "ambiguous word stays in its current language");

    latinWords = ReadWords(kFrenchWords);
    russianWords = ReadWords(kRussianWords);
    AddFrequencyWords(latinWords, russianWords);
    check(latinWords.size() >= 9297 && russianWords.size() >= 5000,
          "embedded frequency lists are loaded");
    correction(russianHkl, L"руддщ", L"hello", "RU->AZERTY English word");
    correction(russianHkl, L"ищтощгк", L"bonjour", "RU->AZERTY French word");
    correction(russianHkl, L"жуксш", L"merci", "RU->AZERTY preserved French m key");
    correction(frenchHkl, L"ghjtrn", L"проект", "AZERTY->RU frequency word");
    correction(frenchHkl, L"ghbdtn", L"привет", "AZERTY->RU preserved greeting");
    correction(frenchHkl, L"cgfcb;j", L"спасибо", "AZERTY->RU preserved punctuation key");
    const Word english = FromKeys(L"hello", frenchHkl);
    check(latinWords.contains(english.typed) && !IsKnownCorrection(english, Layout::Azerty),
          "correct English is protected on AZERTY");
    AddWords(russianWords, english.converted);
    check(!IsKnownCorrection(english, Layout::Azerty), "English protected even if Russian also matches");
    check(!IsKnownCorrection(FromKeys(L"zzqqzz", frenchHkl), Layout::Azerty),
          "expanded lists still skip unknown text");
    check(OtherLayout(Layout::Russian) == frenchHkl, "default AZERTY profile is FR");
    lastAzertyHkl = reinterpret_cast<HKL>(0x040C0409);
    check(OtherLayout(Layout::Russian) == lastAzertyHkl, "remember the ENG AZERTY profile");

    const std::wstring releaseUrl = L"https://github.com" + std::wstring(kUpdateRepo) +
        L"download/v0.1.10" + std::wstring(kUpdateAsset);
    check(NewerRelease(releaseUrl, L"0.1.9") == L"0.1.10" &&
              NewerRelease(releaseUrl, L"0.1.10") == L"" &&
              NewerRelease(releaseUrl, L"0.2.0") == L"", "only offer a newer numeric version");
    check(!NewerRelease(L"https://another.example" + releaseUrl.substr(18), L"0.1.9") &&
              !NewerRelease(releaseUrl + L".exe", L"0.1.9") &&
              !ParseUpdateVersion(L"0.1.10-beta") && !ParseUpdateVersion(L"0.1.10.1"),
          "release URL and tag must match the stable project asset");
    const std::string updateSource = "// ==WindhawkMod==\r\n// @id fr-ru-switcher\r\n"
        "// @version 0.1.10\r\n// ==/WindhawkMod==\r\n";
    check(MatchesUpdateSource(updateSource, L"0.1.10") &&
              !MatchesUpdateSource(updateSource, L"0.1.11") &&
              !MatchesUpdateSource("// ==WindhawkMod==\n// @id other-mod\n// @version 0.1.10\n"
                                   "// ==/WindhawkMod==\n", L"0.1.10"),
          "downloaded source must have the expected mod ID and version");

    constexpr ULONGLONG pauseStart = 100 * kTicksPerMinute;
    for (unsigned minutes : UpdateTray::kPauseMinutes) {
        const auto end = pauseStart + minutes * kTicksPerMinute;
        check(SwitcherStateAt(end, end - 1) == SwitcherState::Paused &&
                  SwitcherStateAt(end, end) == SwitcherState::Enabled,
              "pause automatically expires at its selected deadline");
    }
    check(SwitcherStateAt(kSwitcherDisabled, pauseStart) == SwitcherState::Disabled &&
              SwitcherStateAt(0, pauseStart) == SwitcherState::Enabled,
          "disable persists until explicitly enabled");
    word.typed = L"ghbdtn";
    correctOnCapsRelease = true;
    SetSwitcherDeadline(kSwitcherDisabled);
    KBDLLHOOKSTRUCT key{};
    key.vkCode = VK_CAPITAL;
    check(!ProcessKey(key, false) && word.typed.empty() && !correctOnCapsRelease,
          "disabled switcher passes Caps Lock through and drops pending corrections");
    SetSwitcherDeadline(SystemTimeTicks() + kTicksPerMinute);
    key.vkCode = VK_SPACE;
    check(!ProcessKey(key, true), "paused switcher passes Space through");
    SetSwitcherDeadline(0);
    key.vkCode = VK_TAB;
    check(!ProcessKey(key, true) && !ProcessKey(key, false), "Tab passes through without a gesture timer");
    capsDown = firstCapsPress = correctOnCapsRelease = false;
    const bool initialCaps = capsOn;
    key.vkCode = VK_CAPITAL;
    check(!ProcessKey(key, true) && capsDown && capsOn != initialCaps &&
              ProcessKey(key, true) && !ProcessKey(key, false) && !capsDown && capsOn != initialCaps,
          "a single Caps Lock press toggles once when held");
    for (const int size : {16, 32}) {
        HICON icon = CreateSwitcherIcon(size);
        check(icon != nullptr, "embedded tray icon loads through Windows");
        if (icon) {
            DestroyIcon(icon);
        }
    }
    const auto enabledIcon = TrayPixels(32, SwitcherState::Enabled);
    const auto disabledIcon = TrayPixels(32, SwitcherState::Disabled);
    const size_t background = 5 * 32 + 16;
    check(enabledIcon.size() == 32 * 32 && disabledIcon.size() == 32 * 32 &&
              (enabledIcon[background] & 0xff) > ((enabledIcon[background] >> 16) & 0xff) &&
              ((disabledIcon[background] >> 16) & 0xff) > (disabledIcon[background] & 0xff) &&
              (disabledIcon.front() & 0xff000000) == (enabledIcon.front() & 0xff000000),
          "disabled icon is red and retains its transparent corners");
    for (const int size : {16, 32, 128}) {
        const auto baseIcon = TrayPixels(size, SwitcherState::Enabled);
        const auto pausedIcon = TrayPixels(size, SwitcherState::Paused);
        const auto azertyIcon = TrayPixels(size, SwitcherState::Enabled, Layout::Azerty);
        const auto russianIcon = TrayPixels(size, SwitcherState::Enabled, Layout::Russian);
        const auto pausedAzerty = TrayPixels(size, SwitcherState::Paused, Layout::Azerty);
        const auto pausedRussian = TrayPixels(size, SwitcherState::Paused, Layout::Russian);
        const auto checkPausedColors = [&](const std::vector<DWORD>& paused, const std::vector<DWORD>& active) {
            const bool sameOutline = paused.size() == size * size && paused.size() == active.size() &&
                std::equal(paused.begin(), paused.end(), active.begin(), [](DWORD pausedPixel, DWORD activePixel) {
                    return (pausedPixel >> 24) == (activePixel >> 24);
                });
            const DWORD pauseBackground = sameOutline ? paused[(size / 6) * size + size / 2] : 0;
            const bool darkLetters = std::any_of(paused.begin(), paused.end(), [](DWORD pixel) {
                return (pixel >> 24) >= 230 && ((pixel >> 16) & 0xff) < 60 && ((pixel >> 8) & 0xff) < 80;
            });
            check(sameOutline && ((pauseBackground >> 16) & 0xff) > 225 &&
                      ((pauseBackground >> 8) & 0xff) > 170 && (pauseBackground & 0xff) < 65 && darkLetters,
                  "paused icon is yellow with dark lettering and retains its silhouette");
        };
        checkPausedColors(pausedIcon, baseIcon);
        checkPausedColors(pausedAzerty, azertyIcon);
        checkPausedColors(pausedRussian, russianIcon);
        check(pausedAzerty != pausedRussian && pausedAzerty != pausedIcon && pausedRussian != pausedIcon,
              "paused icons distinguish AZERTY, Russian and other layouts");
        check(azertyIcon != russianIcon, "layout icons have distinct letterforms");
        for (const auto* icon : {&azertyIcon, &russianIcon}) {
            const bool dimensions = icon->size() == size * size && baseIcon.size() == icon->size();
            int silhouetteDifferences = 0;
            bool whiteInk = false;
            bool smoothEdges = false;
            bool inkCentered = true;
            for (int y = 0; dimensions && y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    const DWORD pixel = (*icon)[y * size + x];
                    const DWORD alpha = pixel >> 24;
                    const DWORD baseAlpha = baseIcon[y * size + x] >> 24;
                    silhouetteDifferences += (alpha >= 128) != (baseAlpha >= 128);
                    if (alpha >= 230) {
                        const DWORD red = (pixel >> 16) & 0xff;
                        whiteInk |= red * 100 >= 85 * alpha;
                        smoothEdges |= red * 100 > 15 * alpha && red * 100 < 80 * alpha;
                        if (red * 100 > 15 * alpha) {
                            inkCentered &= y >= size / 4 && y < size * 3 / 4;
                        }
                    }
                }
            }
            check(dimensions && (icon->front() >> 24) == 0 && silhouetteDifferences < size * size / 8 &&
                      whiteInk && smoothEdges && inkCentered,
                  "rounded layout letters are antialiased inside a matching silhouette");
        }
        const auto disabledAzerty = TrayPixels(size, SwitcherState::Disabled, Layout::Azerty);
        const auto disabledRussian = TrayPixels(size, SwitcherState::Disabled, Layout::Russian);
        const auto disabledOther = TrayPixels(size, SwitcherState::Disabled);
        check(disabledAzerty != disabledRussian && disabledAzerty != disabledOther && disabledRussian != disabledOther,
              "disabled icons distinguish AZERTY, Russian and other layouts");
        for (const auto* icon : {&disabledAzerty, &disabledRussian}) {
            const bool dimensions = icon->size() == size * size;
            const DWORD redBackground = dimensions ? (*icon)[(size / 6) * size + size / 2] : 0;
            const bool whiteLetters = std::any_of(icon->begin(), icon->end(), [](DWORD pixel) {
                return (pixel >> 24) >= 230 && ((pixel >> 8) & 0xff) > 220 && (pixel & 0xff) > 220;
            });
            check(dimensions && (icon->front() >> 24) == 0 && ((redBackground >> 16) & 0xff) > 225 &&
                      ((redBackground >> 8) & 0xff) < 70 && (redBackground & 0xff) < 100 && whiteLetters,
                  "disabled layout icon is red with white letters and transparent corners");
        }
    }

    if (failures == 0) {
        std::cout << "PASS: Windhawk core, Windows HKLs, case, dictionaries, exclusions\n";
    }
    return failures == 0 ? 0 : 1;
}
