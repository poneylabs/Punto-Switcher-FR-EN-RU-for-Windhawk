// ==WindhawkMod==
// @id              fr-ru-switcher
// @name            FR-RU Switcher
// @description     Исправляет ввод между AZERTY (французский и английский) и ЙЦУКЕН
// @version         0.1.13
// @include         windhawk-mod.exe
// @include         windhawk-ui.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lwinhttp -lshell32 -lole32 -loleaut32 -lgdi32 -lgdiplus
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
После пробела известное слово в неверной раскладке исправляется, а язык ввода
переключается. Французские и английские слова вместе распознаются на AZERTY,
а русские — на ЙЦУКЕН. При возврате на AZERTY мод выбирает последний её профиль
Windows (FR или ENG), если он уже использовался. Одно нажатие Caps Lock меняет
регистр. Два нажатия за 300 мс возвращают регистр и исправляют выделенный текст
или последнее набранное слово. После движения курсора или смены поля начните
набирать слово заново для исправления без выделения.

Мод работает с выделением до 512 символов в редактируемых полях с поддержкой
Windows UI Automation. В Блокноте Windows 11 можно выделить несколько строк.
В смешанном тексте мод исправляет известные слова, набранные в неверной раскладке.

Чтобы добавить свои слова, откройте настройки мода, укажите слова в правильной
раскладке в поле нужного языка и сохраните настройки. Слова можно разделять
пробелами, запятыми и точками с запятой. Мод также исправляет короткие слова
вроде «у», «на», «за», «a» и «an», если набранная комбинация не известна
в текущей раскладке. Для слов из одной или двух букв цифры и знаки не заменяются.
В русской раскладке отдельные «Ь» и «ь» перед пробелом исправляются на «?»
и «,» соответственно с переключением на AZERTY.

Исправление обрабатывается локально. Мод не пишет историю ввода и не использует
буфер обмена. Закройте версию AutoHotkey перед включением мода.

Автоматическую проверку релизов на GitHub можно отключить в настройках.
Для ручной проверки нажмите **Check for updates** во вкладке **Settings** мода.
Та же команда есть в меню значка FR-RU Switcher в области уведомлений Windows.
В меню значка **Pause** приостанавливает исправление на 5, 10 или 15 минут.
**Disable** выключает исправление до нажатия **Enable**. Во время паузы и
отключения клавиши работают как обычно, а проверка обновлений доступна.
У активного окна с поддерживаемой раскладкой надпись AЯ на значке сменяется
крупными буквами AZ или РУ.
На паузе значок показывает символ паузы, а если хватает места — оставшиеся
минуты. При наведении виден обратный отсчёт. При отключении значок красный.
При выходе новой версии мод предложит обновиться. После подтверждения Windhawk
соберёт новую версию с прежним идентификатором и сохранит пользовательские словари.

Частотные списки основаны на [wordfreq 3.1.1](https://pypi.org/project/wordfreq/3.1.1/)
от Robyn Speer (Copyright 2022). Данные отфильтрованы и объединены для мода
под лицензией [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
[Исходные атрибуции](https://github.com/rspeer/wordfreq/blob/master/NOTICE.md).
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- autoCorrect: true
  $name: Автозамена по пробелу
- capsLockSelection: true
  $name: Исправлять выделенный текст двойным Caps Lock
  $description: Два нажатия Caps Lock за 300 мс. Без выделения исправляется последнее слово.
- checkUpdates: true
  $name: Проверять обновления автоматически
  $description: Проверять релизы на GitHub раз в день. Кнопка Check for updates на этой вкладке сразу запрашивает проверку.
- customFrenchWords: ""
  $name: Свои французские и английские слова
  $description: Введите слова через пробел или запятую (например, résidence workflow).
- customRussianWords: ""
  $name: Свои русские слова
  $description: Введите правильные слова через пробел или запятую (например, проект расписание).
- excludedApps: ""
  $name: Дополнительные исключения
  $description: Имена процессов с .exe через пробел (например, notepad.exe).
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <gdiplus.h>
#include <objbase.h>
#include <shellapi.h>
#include <uiautomationclient.h>
#include <winhttp.h>
#include <wrl/client.h>
#define WH_TOOL_MOD_HYBRID
#include <windhawk_tool_mod.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cwchar>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

constexpr std::wstring_view kFrenchWords =
    L"a à i y ah am an as at be by do go he hi if in is it me my no of oh on or so the to up us we "
    L"au ça ce ci de du en es et eu il je la le lu ma ne ni nu on ou où sa se si ta te tu un va vu "
    L"bonjour bonsoir salut merci beaucoup cordialement bien très tres bonne journée journee "
    L"soirée soiree demain souvent hier matin après apres midi semaine mois année annee avec "
    L"sans pour dans vous nous votre vos notre nos leurs mon mes son ses elle ils elles tout "
    L"tous toute toutes qui que quoi quand comment pourquoi parce alors donc mais aussi encore "
    L"déjà deja maintenant peux peut pouvez pourrais pourriez serait sera suis avez avons êtes "
    L"etes sont faire fait aller vais viens venir voir envoyer envoyé joindre joint pièce piece "
    L"pièces pieces document documents facture factures paiement règlement reglement virement "
    L"reçu recu loyer bail bureau travaux maison location locataire rendez message réponse "
    L"reponse retour confirmer confirmation possible disponible téléphone telephone mail adresse "
    L"demande information informations suite avance plaisir bientôt bientot amicalement désolé "
    L"desole accord parfait super bienvenu bienvenue madame monsieur chers chère cher petit "
    L"poney groupe immobilier banque date heure besoin temps prendre avoir être etre faut "
    L"souhaite vacances weekend famille enfants école ecole concernant reste disposition "
    L"remercie rapidement ensemble toujours vraiment uniquement rien depuis chacun chaque autre "
    L"autres cette cela voici voilà voila pensez sauf jamais problème probleme question photo "
    L"photos dossier contrat assurance montant euros charges taxe foncière oui non pas plus "
    L"moins quelques jours fin début debut prochain prochaine lundi mardi mercredi jeudi "
    L"vendredi samedi dimanche";
constexpr std::wstring_view kRussianWords =
    L"а в и к о с у я ах бы во вы да до её ее ей ем ж за же из им их ко ли ль мы на не ни но ну об он от ох по со то ты уж ух "
    L"привет здравствуй здравствуйте добрый доброе утро день вечер ночи спасибо большое "
    L"пожалуйста давай давайте хорошо отлично супер понятно ладно конечно пока как дела что "
    L"почему когда где кто это этот здесь меня мне тебе тебя вас вам нас мой моя твой наш все "
    L"ещё уже сейчас сегодня завтра вчера потом скоро можно нужно надо есть будет буду было был "
    L"если или для чтобы так вот только тоже очень просто может можешь сделать делать найти "
    L"посмотреть проверить скажи подскажи помоги напиши написать отправить пришли пришлите "
    L"сообщение письмо ответ вопрос время неделя месяц год деньги счёт счет оплата дом квартира "
    L"работа работает работаете нет приветствую правильно неплохо всегда иногда ничего раз хочу "
    L"хотел думаю знаю понимаю понял посмотри проверь файл программа приложение язык русский "
    L"французский раскладка клавиатура переключение переключить слово слова текст автоматически "
    L"автоматическое замена вариант другой такая такой вообще слушай всем друзья доброго утра "
    L"вечера дня вечером утром сколько стоит договор аренда аренды банк документы адрес телефон "
    L"фото дальше тогда действительно через сразу после перед потому значит лучше классно "
    L"прекрасно здорово встреча понедельник вторник среда четверг пятница суббота воскресенье";

constexpr size_t kMaxWord = 64;
constexpr size_t kMaxSpaces = 16;
constexpr ULONG_PTR kOwnInput = 0x46525553;
constexpr DWORD kDoublePressMs = 300;
constexpr ULONGLONG kTicksPerMinute = 60ULL * 10000000;
constexpr ULONGLONG kSwitcherDisabled = ~ULONGLONG{0};
constexpr wchar_t kSwitcherDeadlineKey[] = L"switcherSuspendedUntil";

enum class Layout { Other, Azerty, Russian };

struct Target {
    HWND foreground = nullptr;
    HWND focus = nullptr;
    DWORD thread = 0;
    HKL hkl = nullptr;
    bool operator==(const Target&) const = default;
};

struct Word {
    std::wstring typed;
    std::wstring converted;
    size_t spaces = 0;
    bool incomplete = false;

    void Clear() {
        typed.clear();
        converted.clear();
        spaces = 0;
        incomplete = false;
    }
};

using Dictionary = std::unordered_set<std::wstring>;
constexpr std::wstring_view kWhitespace = L" \t\r\n\v\f";
constexpr std::wstring_view kCustomWordSeparators = L" \t\r\n\v\f,;";
Dictionary latinWords, russianWords, excludedApps;
HKL frenchHkl, russianHkl, lastAzertyHkl;
bool autoCorrect, capsLockSelection;
Target target;
Word word;
bool excluded;
bool capsDown, capsOn, firstCapsPress, correctOnCapsRelease;
DWORD firstCapsTime;
HHOOK keyboardHook, mouseHook;
HANDLE worker, ready, stop;
HANDLE updateWorker;
DWORD updateThreadId;
std::atomic<ULONGLONG> switcherDeadline;
std::atomic<unsigned> switcherRevision;

DWORD WINAPI RunUpdateChecker(void*);

enum class SwitcherState { Enabled, Paused, Disabled };

ULONGLONG SystemTimeTicks() {
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    return (static_cast<ULONGLONG>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
}

SwitcherState SwitcherStateAt(ULONGLONG deadline, ULONGLONG now) {
    if (deadline == kSwitcherDisabled) {
        return SwitcherState::Disabled;
    }
    return deadline > now ? SwitcherState::Paused : SwitcherState::Enabled;
}

bool SwitcherEnabled() {
    const auto deadline = switcherDeadline.load(std::memory_order_relaxed);
    return !deadline || (deadline != kSwitcherDisabled && deadline <= SystemTimeTicks());
}

void SetSwitcherDeadline(ULONGLONG deadline) {
    switcherDeadline.store(deadline, std::memory_order_relaxed);
    switcherRevision.fetch_add(1, std::memory_order_release);
    Wh_SetStringValue(kSwitcherDeadlineKey, std::to_wstring(deadline).c_str());
}

void RestoreSwitcherDeadline() {
    wchar_t saved[32]{};
    Wh_GetStringValue(kSwitcherDeadlineKey, saved, std::size(saved));
    wchar_t* end = nullptr;
    const auto deadline = std::wcstoull(saved, &end, 10);
    if (end != saved && !*end) {
        switcherDeadline.store(deadline, std::memory_order_relaxed);
    }
}

std::wstring Lower(std::wstring text) {
    if (!text.empty()) {
        CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
    }
    return text;
}

void AddWords(Dictionary& words, std::wstring_view list,
              std::wstring_view separators = kWhitespace) {
    size_t start = list.find_first_not_of(separators);
    while (start != std::wstring_view::npos) {
        const size_t end = list.find_first_of(separators, start);
        words.insert(Lower(std::wstring(list.substr(start, end - start))));
        start = list.find_first_not_of(separators, end);
    }
}

Dictionary ReadWords(std::wstring_view list) {
    Dictionary words;
    AddWords(words, list);
    return words;
}

void AddFrequencyWords(Dictionary& latin, Dictionary& russian);

std::wstring ReadTextSetting(const wchar_t* name) {
    const wchar_t* setting = Wh_GetStringSetting(name);
    if (!setting) {
        return {};
    }
    std::wstring text(setting);
    Wh_FreeStringSetting(setting);
    return text;
}

Layout IdentifyLayout(HKL hkl) {
    if (!hkl) {
        return Layout::Other;
    }
    const auto id = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(hkl));
    if (hkl == frenchHkl || id == 0x040C0409) {
        return Layout::Azerty;
    }
    if (hkl == russianHkl) {
        return Layout::Russian;
    }
    return Layout::Other;
}

Target CurrentTarget() {
    Target result;
    result.foreground = GetForegroundWindow();
    if (!result.foreground) {
        return {};
    }
    DWORD thread = GetWindowThreadProcessId(result.foreground, nullptr);
    GUITHREADINFO info{sizeof(info)};
    if (!thread || !GetGUIThreadInfo(thread, &info) || !info.hwndFocus ||
        (info.flags & (GUI_INMENUMODE | GUI_SYSTEMMENUMODE | GUI_POPUPMENUMODE))) {
        return {};
    }
    result.focus = info.hwndFocus;
    result.thread = GetWindowThreadProcessId(result.focus, nullptr);
    if (!result.thread) {
        return {};
    }
    result.hkl = GetKeyboardLayout(result.thread);
    return result;
}

bool ExcludedName(std::wstring_view name) {
    return name.starts_with(L"enpass") || name.starts_with(L"keepass") ||
           name == L"credentialuibroker.exe" || name == L"logonui.exe" ||
           name == L"bitwarden.exe" || name == L"1password.exe" ||
           name == L"protonpass.exe" || excludedApps.contains(std::wstring(name));
}

bool ExcludedWindow(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return true;
    }
    wchar_t path[32768];
    DWORD size = static_cast<DWORD>(std::size(path));
    BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    if (!ok) {
        return true;
    }
    const wchar_t* name = wcsrchr(path, L'\\');
    return ExcludedName(Lower(name ? name + 1 : path));
}

std::wstring WindowClass(HWND window) {
    wchar_t cls[64]{};
    GetClassNameW(window, cls, static_cast<int>(std::size(cls)));
    return Lower(cls);
}

bool IsEditClass(std::wstring_view name) {
    return name == L"edit" || name.starts_with(L"richedit");
}

bool PasswordEdit(HWND focus) {
    return IsEditClass(WindowClass(focus)) &&
           (GetWindowLongPtrW(focus, GWL_STYLE) & ES_PASSWORD);
}

bool UpdateTarget(bool forSelection = false) {
    const Target current = CurrentTarget();
    if (!(current == target)) {
        word.Clear();
        if (current.foreground != target.foreground || current.focus != target.focus) {
            firstCapsPress = false;
            excluded = !current.focus || ExcludedWindow(current.foreground) ||
                       (current.focus != current.foreground && ExcludedWindow(current.focus));
        }
        target = current;
    }
    if (!target.focus || excluded || PasswordEdit(target.focus) ||
        (!forSelection && IdentifyLayout(target.hkl) == Layout::Other)) {
        word.Clear();
        return false;
    }
    if (IdentifyLayout(target.hkl) == Layout::Azerty) {
        lastAzertyHkl = target.hkl;
    }
    return true;
}

wchar_t KeyChar(UINT scan, UINT vk, HKL hkl, bool shifted, bool caps) {
    BYTE state[256]{};
    if (shifted) {
        state[VK_SHIFT] = state[VK_LSHIFT] = 0x80;
    }
    state[VK_CAPITAL] = caps ? 1 : 0;
    wchar_t output[8]{};
    int count = ToUnicodeEx(vk, scan, state, output, static_cast<int>(std::size(output)), 4, hkl);
    return count == 1 && output[0] >= L' ' ? output[0] : 0;
}

HKL OtherLayout(Layout layout) {
    if (layout == Layout::Azerty) {
        return russianHkl;
    }
    return lastAzertyHkl ? lastAzertyHkl : frenchHkl;
}

std::wstring_view StandalonePunctuation(std::wstring_view typed, Layout source) {
    if (source == Layout::Russian) {
        if (typed == L"Ь") {
            return L"?";
        }
        if (typed == L"ь") {
            return L",";
        }
    }
    return {};
}

bool IsKnownCorrection(const Word& candidate, Layout source) {
    if (candidate.incomplete || candidate.typed.empty()) {
        return false;
    }
    if (candidate.typed.size() < 3 &&
        !std::all_of(candidate.typed.begin(), candidate.typed.end(),
                     [](wchar_t ch) { return IsCharAlphaW(ch) != FALSE; })) {
        return false;
    }
    const auto& from = source == Layout::Azerty ? latinWords : russianWords;
    const auto& to = source == Layout::Azerty ? russianWords : latinWords;
    return !from.contains(Lower(candidate.typed)) &&
           (!StandalonePunctuation(candidate.typed, source).empty() ||
            to.contains(Lower(candidate.converted)));
}

void AppendKey(Word& candidate, UINT scan, wchar_t typed, HKL other, bool shifted, bool caps) {
    const UINT otherVk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, other);
    const wchar_t converted = KeyChar(scan, otherVk, other, shifted, caps);
    candidate.typed.push_back(typed);
    candidate.converted.push_back(converted ? converted : typed);
}

bool RequestLayout(const Target& original, HKL desired) {
    // Дождаться обработки запроса перед отправкой замены, пока следующая
    // физическая клавиша ещё не прошла через тот же hook.
    DWORD_PTR ignored = 0;
    SendMessageTimeoutW(original.focus, WM_INPUTLANGCHANGEREQUEST, 0,
                        reinterpret_cast<LPARAM>(desired), SMTO_ABORTIFHUNG | SMTO_BLOCK,
                        25, &ignored);
    Target current = CurrentTarget();
    if (current.focus == original.focus && current.hkl != desired &&
        original.foreground != original.focus) {
        SendMessageTimeoutW(original.foreground, WM_INPUTLANGCHANGEREQUEST, 0,
                            reinterpret_cast<LPARAM>(desired), SMTO_ABORTIFHUNG | SMTO_BLOCK,
                            25, &ignored);
        current = CurrentTarget();
    }
    return current.focus == original.focus && current.foreground == original.foreground &&
           current.hkl == desired;
}

std::vector<INPUT> ReplacementKeys(const Word& candidate, HKL layout, bool caps, bool afterSpace,
                                   std::wstring_view replacement = {}) {
    if (replacement.empty()) {
        replacement = candidate.converted;
    }
    const size_t spaces = candidate.spaces + (afterSpace ? 1 : 0);
    std::vector<INPUT> input;
    input.reserve(2 * (candidate.typed.size() + candidate.spaces +
                       2 * replacement.size() + spaces));
    auto addEvent = [&](WORD vk, WORD scan, DWORD flags) {
        INPUT event{};
        event.type = INPUT_KEYBOARD;
        event.ki = {vk, scan, flags, 0, kOwnInput};
        input.push_back(event);
    };
    for (size_t i = 0; i < candidate.typed.size() + candidate.spaces; ++i) {
        addEvent(VK_BACK, 0, 0);
        addEvent(VK_BACK, 0, KEYEVENTF_KEYUP);
    }
    // Notepad может исказить серию VK_PACKET. В новой раскладке
    // отправляем физические клавиши и даём Windows получить символы.
    bool shiftDown = false;
    for (wchar_t ch : replacement) {
        const SHORT key = VkKeyScanExW(ch, layout);
        if (key == -1) {
            return {};
        }
        const UINT vk = LOBYTE(key);
        const UINT scan = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC_EX, layout);
        if (!scan || (HIBYTE(scan) != 0 && HIBYTE(scan) != 0xE0)) {
            return {};
        }
        bool shifted = shiftDown;
        if (KeyChar(LOBYTE(scan), vk, layout, shifted, caps) != ch) {
            shifted = !shifted;
            if (KeyChar(LOBYTE(scan), vk, layout, shifted, caps) != ch) {
                return {};
            }
        }
        if (shifted != shiftDown) {
            addEvent(VK_LSHIFT, 0, shifted ? 0 : KEYEVENTF_KEYUP);
            shiftDown = shifted;
        }
        const DWORD flags = KEYEVENTF_SCANCODE | (HIBYTE(scan) == 0xE0 ? KEYEVENTF_EXTENDEDKEY : 0);
        addEvent(0, LOBYTE(scan), flags);
        addEvent(0, LOBYTE(scan), flags | KEYEVENTF_KEYUP);
    }
    if (shiftDown) {
        addEvent(VK_LSHIFT, 0, KEYEVENTF_KEYUP);
    }
    for (size_t i = 0; i < spaces; ++i) {
        addEvent(VK_SPACE, 0, 0);
        addEvent(VK_SPACE, 0, KEYEVENTF_KEYUP);
    }
    return input;
}

bool Replace(bool afterSpace) {
    const Layout source = IdentifyLayout(target.hkl);
    const auto punctuation = afterSpace ? StandalonePunctuation(word.typed, source) : std::wstring_view{};
    if (!SwitcherEnabled() || word.incomplete || word.typed.empty() ||
        (punctuation.empty() && word.typed == word.converted) ||
        !(CurrentTarget() == target) || PasswordEdit(target.focus)) {
        return false;
    }
    const Target original = target;
    const HKL layout = OtherLayout(source);
    auto input = ReplacementKeys(word, layout, capsOn, afterSpace, punctuation);
    if (input.empty() || !RequestLayout(original, layout)) {
        return false;
    }
    Target changed = original;
    changed.hkl = layout;
    if (!(CurrentTarget() == changed) || PasswordEdit(changed.focus)) {
        return false;
    }
    if (!SwitcherEnabled()) {
        RequestLayout(changed, original.hkl);
        return false;
    }

    const UINT count = static_cast<UINT>(input.size());
    const UINT sent = SendInput(count, input.data(), sizeof(INPUT));
    if (sent != count) {
        word.Clear();
        if (sent == 0 && CurrentTarget().focus == original.focus) {
            RequestLayout(original, original.hkl);
        }
        return sent != 0;
    }
    target.hkl = layout;
    if (!punctuation.empty()) {
        word.converted.assign(punctuation);
    }
    word.typed.swap(word.converted);
    word.spaces += afterSpace ? 1 : 0;
    return true;
}

bool IsDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool CorrectionModifiersDown() {
    return IsDown(VK_SHIFT) || IsDown(VK_CONTROL) || IsDown(VK_MENU) ||
           IsDown(VK_LWIN) || IsDown(VK_RWIN);
}

constexpr int kMaxSelection = 512;

struct SelectionReplacement {
    HKL layout;
    std::wstring text;
};

enum class SelectionScript { Other, Latin, Russian, Mixed };

SelectionScript ScriptOf(std::wstring_view text) {
    bool hasLatin = false;
    bool hasRussian = false;
    for (wchar_t ch : text) {
        if ((ch >= L'А' && ch <= L'я') || ch == L'Ё' || ch == L'ё') {
            hasRussian = true;
        } else if (IsCharAlphaW(ch)) {
            if (ch > 0x024f) {
                return SelectionScript::Other;
            }
            hasLatin = true;
        }
    }
    if (hasLatin && hasRussian) {
        return SelectionScript::Mixed;
    }
    return hasLatin ? SelectionScript::Latin : hasRussian ? SelectionScript::Russian : SelectionScript::Other;
}

std::wstring ConvertSelectionKeys(std::wstring_view selected, HKL source, HKL destination) {
    std::wstring result;
    result.reserve(selected.size());
    for (wchar_t ch : selected) {
        if (kWhitespace.find(ch) != std::wstring_view::npos || (ch >= L'0' && ch <= L'9')) {
            result.push_back(ch);
            continue;
        }
        const SHORT key = VkKeyScanExW(ch, source);
        const UINT vk = LOBYTE(key);
        const UINT scan = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC_EX, source);
        const bool shifted = HIBYTE(key) != 0;
        if (key == -1 || HIBYTE(key) > 1 || !scan ||
            KeyChar(scan, vk, source, shifted, false) != ch) {
            if (IsCharAlphaW(ch)) {
                return {};
            }
            result.push_back(ch);
            continue;
        }
        const UINT otherVk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, destination);
        const wchar_t converted = KeyChar(scan, otherVk, destination, shifted, false);
        if (!converted) {
            return {};
        }
        result.push_back(converted);
    }
    return result;
}

std::optional<SelectionReplacement> ConvertSelection(std::wstring_view selected, HKL azerty, HKL russian) {
    if (selected.empty() || selected.size() > kMaxSelection ||
        std::any_of(selected.begin(), selected.end(), [](wchar_t ch) {
            return ch < L' ' && ch != L'\r' && ch != L'\n' && ch != L'\t';
        })) {
        return std::nullopt;
    }
    const auto script = ScriptOf(selected);
    if (script == SelectionScript::Other) {
        return std::nullopt;
    }
    if (script != SelectionScript::Mixed) {
        const bool latin = script == SelectionScript::Latin;
        const HKL destination = latin ? russian : azerty;
        auto text = ConvertSelectionKeys(selected, latin ? azerty : russian, destination);
        if (text.empty() || text == selected) {
            return std::nullopt;
        }
        return SelectionReplacement{destination, std::move(text)};
    }

    // In mixed text, keep words that are already valid and correct only known mistakes.
    std::wstring text(selected);
    for (size_t start = selected.find_first_not_of(kWhitespace); start != std::wstring_view::npos;) {
        const size_t end = selected.find_first_of(kWhitespace, start);
        const auto token = selected.substr(start, end - start);
        const auto tokenScript = ScriptOf(token);
        if (tokenScript == SelectionScript::Latin || tokenScript == SelectionScript::Russian) {
            const bool latin = tokenScript == SelectionScript::Latin;
            Word candidate{std::wstring(token), ConvertSelectionKeys(token, latin ? azerty : russian,
                                                                      latin ? russian : azerty)};
            if (!candidate.converted.empty() && IsKnownCorrection(candidate, latin ? Layout::Azerty : Layout::Russian)) {
                text.replace(start, token.size(), candidate.converted);
            }
        }
        start = selected.find_first_not_of(kWhitespace, end);
    }
    if (text == selected) {
        return std::nullopt;
    }
    const auto correctedScript = ScriptOf(text);
    const HKL layout = correctedScript == SelectionScript::Latin ? azerty :
                       correctedScript == SelectionScript::Russian ? russian : nullptr;
    return SelectionReplacement{layout, std::move(text)};
}

using Microsoft::WRL::ComPtr;

struct SelectedText {
    bool canCorrectWord = true;
    std::wstring text;
};

SelectedText ReadSelectedText(IUIAutomation& automation, const Target& original) {
    if (!(CurrentTarget() == original)) {
        return {};
    }
    ComPtr<IUIAutomationElement> element;
    DWORD process = 0;
    GetWindowThreadProcessId(original.focus, &process);
    int elementProcess = 0;
    if (FAILED(automation.GetFocusedElement(element.GetAddressOf())) || !element ||
        FAILED(element->get_CurrentProcessId(&elementProcess)) || static_cast<DWORD>(elementProcess) != process) {
        return {};
    }
    const SelectedText blocked{false, {}};
    BOOL password = TRUE;
    if (FAILED(element->get_CurrentIsPassword(&password)) || password) {
        return blocked;
    }
    ComPtr<IUIAutomationTextPattern> pattern;
    ComPtr<IUIAutomationTextRangeArray> ranges;
    int count = 0;
    if (FAILED(element->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(pattern.GetAddressOf()))) ||
        !pattern || FAILED(pattern->GetSelection(ranges.GetAddressOf()))) {
        return {};
    }
    if (!ranges) {
        return {};
    }
    if (FAILED(ranges->get_Length(&count)) || count > 1) {
        return blocked;
    }
    if (!count) {
        return {};
    }
    ComPtr<IUIAutomationTextRange> range;
    int span = 0;
    if (FAILED(ranges->GetElement(0, range.GetAddressOf())) || !range ||
        FAILED(range->CompareEndpoints(TextPatternRangeEndpoint_Start, range.Get(),
                                       TextPatternRangeEndpoint_End, &span))) {
        return blocked;
    }
    if (!span) {
        return {};
    }
    // Refuse read-only selections before reading their text or sending keys.
    VARIANT readOnly{};
    const HRESULT attribute = range->GetAttributeValue(UIA_IsReadOnlyAttributeId, &readOnly);
    const bool editable = SUCCEEDED(attribute) && readOnly.vt == VT_BOOL && readOnly.boolVal == VARIANT_FALSE;
    VariantClear(&readOnly);
    if (!editable) {
        return blocked;
    }
    BSTR text = nullptr;
    const HRESULT read = range->GetText(kMaxSelection + 1, &text);
    SelectedText result{false, {}};
    BOOL focused = FALSE;
    if (SUCCEEDED(read) && text && SysStringLen(text) <= kMaxSelection &&
        SUCCEEDED(element->get_CurrentHasKeyboardFocus(&focused)) && focused) {
        result.text.assign(text, SysStringLen(text));
    }
    SysFreeString(text);
    return result;
}

constexpr UINT kSelectionReady = WM_APP + 2;

struct SelectionCheck {
    HANDLE event = nullptr;
    HANDLE worker = nullptr;
    DWORD owner = 0;
    std::mutex mutex;
    Target original;
    SelectedText selection;
    bool busy = false;
    bool cancelled = false;
    unsigned revision = 0;
    ULONGLONG started = 0;

    static DWORD WINAPI Run(void* context) {
        auto& self = *static_cast<SelectionCheck*>(context);
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            ComPtr<IUIAutomation2> automation;
            if (SUCCEEDED(initialized)) {
                CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(automation.GetAddressOf()));
            }
            if (automation) {
                automation->put_AutoSetFocus(FALSE);
                automation->put_ConnectionTimeout(200);
                automation->put_TransactionTimeout(200);
            }
            const HANDLE events[] = {stop, self.event};
            while (WaitForMultipleObjects(std::size(events), events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) {
                Target original;
                {
                    std::lock_guard lock(self.mutex);
                    original = self.original;
                }
                auto selection = automation ? ReadSelectedText(*automation.Get(), original) : SelectedText{};
                {
                    std::lock_guard lock(self.mutex);
                    self.selection = std::move(selection);
                }
                PostThreadMessageW(self.owner, kSelectionReady, 0, 0);
            }
        }
        if (SUCCEEDED(initialized)) {
            CoUninitialize();
        }
        return 0;
    }

    void Start() {
        owner = GetCurrentThreadId();
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (event) {
            worker = CreateThread(nullptr, 0, Run, this, 0, nullptr);
        }
    }

    void Stop() {
        if (worker) {
            WaitForSingleObject(worker, INFINITE);
            CloseHandle(worker);
            worker = nullptr;
        }
        if (event) {
            CloseHandle(event);
            event = nullptr;
        }
        busy = false;
        selection = {};
    }

    void Request(const Target& current) {
        std::lock_guard lock(mutex);
        original = current;
        busy = true;
        cancelled = false;
        started = GetTickCount64();
        revision = switcherRevision.load(std::memory_order_acquire);
        SetEvent(event);
    }
};

SelectionCheck selectionCheck;

bool NativeEditHasEmptySelection(HWND editor) {
    if (!IsEditClass(WindowClass(editor))) {
        return false;
    }
    DWORD_PTR range = 0;
    return SendMessageTimeoutW(editor, EM_GETSEL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 20, &range) &&
           static_cast<DWORD>(range) != MAXDWORD && LOWORD(range) == HIWORD(range);
}

bool ReplaceRichEditSelection(HWND editor, const std::wstring& text) {
    if (!IsWindowUnicode(editor) || !WindowClass(editor).starts_with(L"richedit") ||
        (GetWindowLongPtrW(editor, GWL_STYLE) & (ES_READONLY | ES_PASSWORD))) {
        return false;
    }
    DWORD_PTR ignored = 0;
    return SendMessageTimeoutW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(text.c_str()),
                               SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &ignored) != 0;
}

void FinishSelection() {
    SelectedText selection;
    {
        std::lock_guard lock(selectionCheck.mutex);
        std::swap(selection, selectionCheck.selection);
    }
    selectionCheck.busy = false;
    const auto original = selectionCheck.original;
    if (selectionCheck.cancelled || !SwitcherEnabled() || CorrectionModifiersDown() ||
        selectionCheck.revision != switcherRevision.load(std::memory_order_acquire) ||
        GetTickCount64() - selectionCheck.started > 1000 || !(CurrentTarget() == original)) {
        return;
    }
    if (selection.canCorrectWord) {
        if (IdentifyLayout(original.hkl) != Layout::Other) {
            Replace(false);
        }
        return;
    }
    word.Clear();
    const auto replacement = ConvertSelection(selection.text, OtherLayout(Layout::Russian), russianHkl);
    if (!replacement || PasswordEdit(original.focus)) {
        return;
    }
    auto input = replacement->layout ? ReplacementKeys({}, replacement->layout, capsOn, false, replacement->text)
                                     : std::vector<INPUT>{};
    // Rich Edit can replace a multiline selection in one undoable operation.
    const bool richEdit = input.empty() && WindowClass(original.focus).starts_with(L"richedit");
    const bool changeLayout = replacement->layout && original.hkl != replacement->layout;
    if ((!richEdit && input.empty()) || (changeLayout && !RequestLayout(original, replacement->layout))) {
        return;
    }
    Target changed = original;
    if (changeLayout) {
        changed.hkl = replacement->layout;
    }
    if (!(CurrentTarget() == changed) || PasswordEdit(changed.focus)) {
        return;
    }
    bool replaced = false;
    if (SwitcherEnabled() && selectionCheck.revision == switcherRevision.load(std::memory_order_acquire)) {
        replaced = richEdit ? ReplaceRichEditSelection(changed.focus, replacement->text)
                            : SendInput(static_cast<UINT>(input.size()), input.data(), sizeof(INPUT)) != 0;
    }
    if (replaced) {
        target = changed;
    } else if (changeLayout) {
        RequestLayout(changed, original.hkl);
    }
}

bool ProcessKey(const KBDLLHOOKSTRUCT& key, bool down) {
    if (key.dwExtraInfo == kOwnInput) {
        return false;
    }
    // Буфер и состояние клавиш принадлежат потоку перехватчика. Трей
    // меняет только срок паузы и номер состояния.
    const auto revision = switcherRevision.load(std::memory_order_acquire);
    const bool active = SwitcherEnabled();
    static unsigned seenRevision = 0;
    static bool wasActive = true;
    static bool untrackedWord = false;
    const UINT vk = key.vkCode;
    if (revision != seenRevision || active != wasActive) {
        if (wasActive && !active) {
            untrackedWord = word.incomplete || (!word.typed.empty() && !word.spaces);
        }
        seenRevision = revision;
        wasActive = active;
        word.Clear();
        firstCapsPress = false;
        correctOnCapsRelease = false;
        if (active) {
            word.incomplete = untrackedWord;
            untrackedWord = false;
            capsDown = IsDown(VK_CAPITAL);
            capsOn = (GetKeyState(VK_CAPITAL) & 1) != 0;
        }
    }
    if (down) {
        selectionCheck.cancelled = true;
    }
    if (!active) {
        // Запоминаем только границу слова, без символов, набранных на паузе.
        if (down && (vk == VK_SPACE || vk == VK_RETURN || vk == VK_TAB)) {
            untrackedWord = false;
        } else if (down && (vk == VK_BACK || (vk >= '0' && vk <= '9') ||
                            (vk >= 'A' && vk <= 'Z') || (vk >= VK_OEM_1 && vk <= VK_OEM_8))) {
            untrackedWord = true;
        }
        return false;
    }
    if (vk == VK_CAPITAL) {
        if (!down) {
            capsDown = false;
            if (correctOnCapsRelease) {
                correctOnCapsRelease = false;
                // Второй Caps Lock уже восстановил состояние до отправки букв.
                if (CurrentTarget() == target && !CorrectionModifiersDown()) {
                    if (capsLockSelection && selectionCheck.worker && !NativeEditHasEmptySelection(target.focus)) {
                        if (!selectionCheck.busy) {
                            selectionCheck.Request(target);
                        }
                    } else if (IdentifyLayout(target.hkl) != Layout::Other) {
                        Replace(false);
                    }
                }
            }
            return false;
        }
        if (capsDown) {
            return true;
        }
        capsDown = true;
        capsOn = !capsOn;
        if (UpdateTarget(capsLockSelection)) {
            if (firstCapsPress && key.time - firstCapsTime <= kDoublePressMs) {
                firstCapsPress = false;
                correctOnCapsRelease = true;
            } else {
                firstCapsPress = true;
                firstCapsTime = key.time;
            }
        }
        return false;
    }
    if (down) {
        correctOnCapsRelease = false;
    }
    if (!down || vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) {
        return false;
    }
    if (!UpdateTarget()) {
        return false;
    }
    if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL ||
        vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU ||
        vk == VK_LWIN || vk == VK_RWIN || IsDown(VK_CONTROL) ||
        IsDown(VK_MENU) || IsDown(VK_LWIN) || IsDown(VK_RWIN)) {
        word.Clear();
        return false;
    }
    const bool shifted = IsDown(VK_SHIFT);
    const Layout source = IdentifyLayout(target.hkl);
    if (vk == VK_SPACE) {
        if (word.spaces == 0 && !shifted && autoCorrect && IsKnownCorrection(word, source) &&
            Replace(true)) {
            return true;
        }
        if (word.incomplete || word.spaces >= kMaxSpaces) {
            word.Clear();
        } else if (!word.typed.empty()) {
            ++word.spaces;
        }
        return false;
    }
    if (vk == VK_BACK) {
        if (word.spaces) {
            --word.spaces;
        } else if (!word.typed.empty()) {
            word.typed.pop_back();
            word.converted.pop_back();
        } else {
            word.incomplete = true;
        }
        return false;
    }

    const wchar_t typed = KeyChar(key.scanCode, vk, target.hkl, shifted, capsOn);
    if (!typed) {
        word.Clear();
        if (vk != VK_RETURN && vk != VK_TAB && vk != VK_ESCAPE) {
            word.incomplete = true;
        }
        return false;
    }
    if (word.spaces) {
        word.Clear();
    }
    if (word.typed.size() == kMaxWord) {
        word.incomplete = true;
    }
    if (!word.incomplete) {
        AppendKey(word, key.scanCode, typed, OtherLayout(source), shifted, capsOn);
    }
    return false;
}

LRESULT CALLBACK KeyboardProc(int code, WPARAM message, LPARAM data) {
    if (code == HC_ACTION && ProcessKey(*reinterpret_cast<KBDLLHOOKSTRUCT*>(data),
                                      message == WM_KEYDOWN || message == WM_SYSKEYDOWN)) {
        return 1;
    }
    return CallNextHookEx(nullptr, code, message, data);
}

LRESULT CALLBACK MouseProc(int code, WPARAM message, LPARAM data) {
    if (code == HC_ACTION && (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN ||
                              message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN)) {
        selectionCheck.cancelled = true;
        word.Clear();
        firstCapsPress = false;
        correctOnCapsRelease = false;
    }
    return CallNextHookEx(nullptr, code, message, data);
}

DWORD WINAPI RunSwitcher(void*) {
    frenchHkl = LoadKeyboardLayoutW(L"0000040C", 0);
    russianHkl = LoadKeyboardLayoutW(L"00000419", 0);
    if (frenchHkl && russianHkl) {
        capsOn = (GetKeyState(VK_CAPITAL) & 1) != 0;
        HMODULE module = windhawk_tool_mod::GetCurrentModuleHandle();
        keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardProc, module, 0);
        mouseHook = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, module, 0);
    }
    SetEvent(ready);
    if (keyboardHook && mouseHook) {
        MSG msg;
        PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
        if (capsLockSelection) {
            selectionCheck.Start();
        }
        while (MsgWaitForMultipleObjects(1, &stop, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == kSelectionReady && !msg.hwnd) {
                    FinishSelection();
                    continue;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    if (selectionCheck.worker) {
        SetEvent(stop);
    }
    if (mouseHook) {
        UnhookWindowsHookEx(mouseHook);
    }
    if (keyboardHook) {
        UnhookWindowsHookEx(keyboardHook);
    }
    selectionCheck.Stop();
    return 0;
}

}  // namespace

void WhTool_ModUninit() {
    if (stop) {
        SetEvent(stop);
    }
    if (worker) {
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
        worker = nullptr;
    }
    if (updateWorker) {
        // Закрыть диалог обновления, если мод выключен или настройки сохранены.
        while (WaitForSingleObject(updateWorker, 100) == WAIT_TIMEOUT) {
            EnumThreadWindows(updateThreadId, [](HWND window, LPARAM) -> BOOL {
                wchar_t name[16]{};
                GetClassNameW(window, name, std::size(name));
                PostMessageW(window, wcscmp(name, L"#32770") == 0 ? WM_CLOSE : WM_CANCELMODE, 0, 0);
                return TRUE;
            }, 0);
        }
        CloseHandle(updateWorker);
        updateWorker = nullptr;
    }
    if (ready) {
        CloseHandle(ready);
        ready = nullptr;
    }
    if (stop) {
        CloseHandle(stop);
        stop = nullptr;
    }
}

BOOL WhTool_ModInit() {
    latinWords = ReadWords(kFrenchWords);
    russianWords = ReadWords(kRussianWords);
    AddFrequencyWords(latinWords, russianWords);
    // Сохраняем ключ настройки, чтобы не потерять уже добавленные слова.
    AddWords(latinWords, ReadTextSetting(L"customFrenchWords"), kCustomWordSeparators);
    AddWords(russianWords, ReadTextSetting(L"customRussianWords"), kCustomWordSeparators);
    autoCorrect = Wh_GetIntSetting(L"autoCorrect") != 0;
    capsLockSelection = Wh_GetIntSetting(L"capsLockSelection") != 0;
    excludedApps = ReadWords(ReadTextSetting(L"excludedApps"));
    RestoreSwitcherDeadline();
    ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (ready && stop) {
        worker = CreateThread(nullptr, 0, RunSwitcher, nullptr, 0, nullptr);
    }
    if (!worker || WaitForSingleObject(ready, 5000) != WAIT_OBJECT_0 ||
        !keyboardHook || !mouseHook) {
        WhTool_ModUninit();
        Wh_Log(L"Could not initialize FR-RU Switcher layouts or input hooks");
        return FALSE;
    }
    updateWorker = CreateThread(nullptr, 0, RunUpdateChecker, nullptr, 0, &updateThreadId);
    return TRUE;
}

void WhTool_ModSettingsChanged(BOOL* reload) {
    *reload = TRUE;
}

namespace {

constexpr std::wstring_view kUpdateRepo = L"/poneylabs/Punto-Switcher-FR-EN-RU-for-Windhawk/releases/";
constexpr std::wstring_view kUpdateAsset = L"/fr-ru-switcher.wh.cpp";
constexpr DWORD kCheckInterval = 24 * 60 * 60 * 1000;
constexpr size_t kMaxUpdateBytes = 2 * 1024 * 1024;

struct CloseInternetHandle {
    void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
};
using InternetHandle = std::unique_ptr<void, CloseInternetHandle>;

struct CloseKernelHandle {
    void operator()(HANDLE handle) const { CloseHandle(handle); }
};
using KernelHandle = std::unique_ptr<void, CloseKernelHandle>;

bool StoppingUpdateChecker() {
    return WaitForSingleObject(stop, 0) == WAIT_OBJECT_0;
}

std::optional<std::array<unsigned, 3>> ParseUpdateVersion(std::wstring_view version) {
    std::array<unsigned, 3> parts{};
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto dot = version.find(L'.');
        const auto part = version.substr(0, dot);
        const bool last = i + 1 == parts.size();
        if (part.empty() || part.size() > 5 || (dot == version.npos) != last ||
            (part.size() > 1 && part.front() == L'0')) {
            return std::nullopt;
        }
        for (wchar_t ch : part) {
            if (ch < L'0' || ch > L'9') {
                return std::nullopt;
            }
            parts[i] = 10 * parts[i] + (ch - L'0');
        }
        if (!last) {
            version.remove_prefix(dot + 1);
        }
    }
    return parts;
}

std::optional<std::wstring> NewerRelease(std::wstring_view location, std::wstring_view current) {
    const auto prefix = std::wstring(L"https://github.com") + std::wstring(kUpdateRepo) + L"download/v";
    if (!location.starts_with(prefix) || !location.ends_with(kUpdateAsset) ||
        location.size() <= prefix.size() + kUpdateAsset.size()) {
        return std::nullopt;
    }
    const auto version = location.substr(prefix.size(), location.size() - prefix.size() - kUpdateAsset.size());
    const auto latest = ParseUpdateVersion(version);
    const auto installed = ParseUpdateVersion(current);
    if (!latest || !installed) {
        return std::nullopt;
    }
    return *latest > *installed ? std::wstring(version) : std::wstring{};
}

InternetHandle OpenUpdateSession() {
    InternetHandle session(WinHttpOpen(L"FR-RU Switcher/" WH_MOD_VERSION,
                                       WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (session) {
        WinHttpSetTimeouts(session.get(), 4000, 4000, 4000, 4000);
    }
    return session;
}

InternetHandle RequestUpdateFile(HINTERNET connection, const wchar_t* verb, const std::wstring& path) {
    InternetHandle request(WinHttpOpenRequest(connection, verb, path.c_str(), nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_SECURE));
    DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if (request && WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) &&
        WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request.get(), nullptr)) {
        return request;
    }
    return {};
}

DWORD UpdateResponseStatus(HINTERNET request) {
    DWORD status = 0;
    DWORD size = sizeof(status);
    if (request) {
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    }
    return status;
}

std::wstring UpdateRedirect(HINTERNET request) {
    const DWORD status = UpdateResponseStatus(request);
    if (status != 301 && status != 302 && status != 307 && status != 308) {
        return {};
    }
    wchar_t location[4096]{};
    DWORD size = sizeof(location);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                             location, &size, WINHTTP_NO_HEADER_INDEX)) {
        return {};
    }
    return std::wstring(location, size / sizeof(wchar_t));
}

std::optional<std::wstring> CheckLatestRelease(std::wstring_view installed = WH_MOD_VERSION) {
    auto session = OpenUpdateSession();
    if (!session) {
        return std::nullopt;
    }
    InternetHandle connection(WinHttpConnect(session.get(), L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) {
        return std::nullopt;
    }
    const auto path = std::wstring(kUpdateRepo) + L"latest/download" + std::wstring(kUpdateAsset);
    auto request = RequestUpdateFile(connection.get(), L"HEAD", path);
    return NewerRelease(UpdateRedirect(request.get()), installed);
}

std::string ReadUpdateBody(HINTERNET request) {
    if (UpdateResponseStatus(request) != 200) {
        return {};
    }
    std::string source;
    const ULONGLONG deadline = GetTickCount64() + 20000;
    char buffer[8192];
    while (!StoppingUpdateChecker() && GetTickCount64() < deadline) {
        DWORD received = 0;
        if (!WinHttpReadData(request, buffer, sizeof(buffer), &received) ||
            received > kMaxUpdateBytes - source.size()) {
            return {};
        }
        if (!received) {
            return source;
        }
        source.append(buffer, received);
    }
    return {};
}

bool MatchesUpdateSource(std::string_view source, std::wstring_view version) {
    if (source.starts_with("\xef\xbb\xbf")) {
        source.remove_prefix(3);
    }
    const auto end = source.find("// ==/WindhawkMod==");
    if (!source.starts_with("// ==WindhawkMod==") || end == source.npos || end > 4096 ||
        source.find('\0') != source.npos) {
        return false;
    }
    source = source.substr(0, end);
    std::string_view id, foundVersion;
    while (!source.empty()) {
        const auto newline = source.find('\n');
        auto line = source.substr(0, newline);
        const auto last = line.find_last_not_of(" \t\r");
        line = last == line.npos ? std::string_view{} : line.substr(0, last + 1);
        for (const auto& [key, value] : {std::pair{"// @id", &id}, std::pair{"// @version", &foundVersion}}) {
            if (!line.starts_with(key)) {
                continue;
            }
            const auto payload = line.substr(std::char_traits<char>::length(key));
            const auto first = payload.find_first_not_of(" \t");
            if (first == 0 || first == payload.npos || !value->empty()) {
                return false;
            }
            *value = payload.substr(first);
        }
        if (newline == source.npos) {
            break;
        }
        source.remove_prefix(newline + 1);
    }
    return id == "fr-ru-switcher" && foundVersion == std::string(version.begin(), version.end());
}

std::string DownloadUpdate(const std::wstring& version) {
    auto session = OpenUpdateSession();
    if (!session) {
        return {};
    }
    InternetHandle github(WinHttpConnect(session.get(), L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!github) {
        return {};
    }
    const auto path = std::wstring(kUpdateRepo) + L"download/v" + version + std::wstring(kUpdateAsset);
    auto request = RequestUpdateFile(github.get(), L"GET", path);
    if (UpdateResponseStatus(request.get()) == 200) {
        return ReadUpdateBody(request.get());
    }
    const auto redirect = UpdateRedirect(request.get());
    constexpr std::wstring_view assetOrigin = L"https://release-assets.githubusercontent.com/";
    if (!redirect.starts_with(assetOrigin) || StoppingUpdateChecker()) {
        return {};
    }
    InternetHandle cdn(WinHttpConnect(session.get(), L"release-assets.githubusercontent.com",
                                     INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!cdn) {
        return {};
    }
    auto asset = RequestUpdateFile(cdn.get(), L"GET", redirect.substr(assetOrigin.size() - 1));
    return ReadUpdateBody(asset.get());
}

void ShowUpdateError(const wchar_t* message) {
    if (!StoppingUpdateChecker()) {
        MessageBoxW(nullptr, message, L"FR-RU Switcher", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
    }
}

void InstallUpdate(const std::wstring& version) {
    const std::string source = DownloadUpdate(version);
    if (!MatchesUpdateSource(source, version)) {
        ShowUpdateError(L"Не удалось скачать или проверить файл обновления на GitHub.");
        return;
    }
    wchar_t hostPath[MAX_PATH]{};
    const DWORD hostLength = GetModuleFileNameW(nullptr, hostPath, std::size(hostPath));
    std::wstring cli(hostPath, hostLength < std::size(hostPath) ? hostLength : 0);
    const auto part = cli.find_last_of(L"\\/");
    if (part == cli.npos) {
        ShowUpdateError(L"Не удалось найти папку Windhawk.");
        return;
    }
    cli.replace(part + 1, cli.npos, L"windhawk-cli.exe");
    const auto cliAttributes = GetFileAttributesW(cli.c_str());
    if (cliAttributes == INVALID_FILE_ATTRIBUTES || (cliAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        ShowUpdateError(L"Для обновления нужен windhawk-cli.exe из установленного Windhawk.");
        return;
    }
    wchar_t temp[MAX_PATH]{};
    wchar_t uniqueName[40]{};
    GUID guid{};
    const DWORD tempLength = GetTempPathW(std::size(temp), temp);
    if (!tempLength || tempLength >= std::size(temp) || FAILED(CoCreateGuid(&guid)) ||
        !StringFromGUID2(guid, uniqueName, std::size(uniqueName))) {
        ShowUpdateError(L"Не удалось подготовить временный файл обновления.");
        return;
    }
    const auto path = std::wstring(temp) + L"fr-ru-switcher-" + uniqueName + L".wh.cpp";
    // Удерживаем файл открытым и закрываем запись/переименование до конца сборки.
    HANDLE rawFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                                 FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    KernelHandle file(rawFile == INVALID_HANDLE_VALUE ? nullptr : rawFile);
    DWORD written = 0;
    if (!file || !WriteFile(file.get(), source.data(), static_cast<DWORD>(source.size()), &written, nullptr) ||
        written != source.size() || !FlushFileBuffers(file.get())) {
        ShowUpdateError(L"Не удалось сохранить файл обновления для Windhawk.");
        return;
    }
    if (StoppingUpdateChecker()) {
        return;
    }
    const auto parameters = L"mod install local@fr-ru-switcher --file \"" + path + L"\"";
    SHELLEXECUTEINFOW launch{sizeof(launch)};
    launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    launch.lpVerb = L"runas";
    launch.lpFile = cli.c_str();
    launch.lpParameters = parameters.c_str();
    launch.nShow = SW_HIDE;
    if (!ShellExecuteExW(&launch) || !launch.hProcess) {
        if (GetLastError() != ERROR_CANCELLED) {
            ShowUpdateError(L"Не удалось запустить обновление через Windhawk CLI.");
        }
        return;
    }
    KernelHandle installer(launch.hProcess);
    const HANDLE handles[] = {stop, installer.get()};
    if (WaitForMultipleObjects(std::size(handles), handles, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) {
        DWORD exitCode = 0;
        if (!GetExitCodeProcess(installer.get(), &exitCode) || exitCode != 0) {
            ShowUpdateError(L"Windhawk не смог собрать обновление. Можно установить файл вручную через редактор мода.");
        }
    }
}

constexpr UINT kUpdateTrayMessage = WM_APP + 1;
constexpr wchar_t kManualUpdateMessageName[] = L"poneylabs.FR-RU-Switcher.CheckForUpdates";

HICON CreateSwitcherIcon(int size, SwitcherState state = SwitcherState::Enabled,
                         unsigned pauseMinutes = 0, Layout layout = Layout::Other);

struct UpdateTray {
    static constexpr wchar_t kWindowClass[] = L"FR-RU Switcher Update Tray";
    static constexpr UINT kCheckCommand = 1;
    static constexpr UINT kToggleCommand = 2;
    static constexpr UINT kPauseCommand = 3;
    static constexpr UINT_PTR kAppearanceTimer = 1;
    static constexpr std::array<unsigned, 3> kPauseMinutes = {5, 10, 15};

    HINSTANCE module = nullptr;
    HWND window = nullptr;
    HICON customIcon = nullptr;
    SwitcherState iconState = SwitcherState::Enabled;
    Layout iconLayout = Layout::Other;
    int iconSize = 0;
    unsigned iconMinutes = 0;
    std::wstring iconTooltip;
    UINT taskbarCreated = 0;
    UINT manualUpdateMessage = 0;
    bool requested = false;
    bool checking = false;

    void RefreshAppearance(NOTIFYICONDATAW& icon) {
        const auto deadline = switcherDeadline.load(std::memory_order_relaxed);
        const auto now = SystemTimeTicks();
        const auto state = SwitcherStateAt(deadline, now);
        const int size = GetSystemMetrics(SM_CXSMICON);
        unsigned minutes = 0;
        Layout layout = Layout::Other;
        std::wstring tip = L"FR-RU Switcher";
        if (state == SwitcherState::Paused) {
            const auto seconds = (deadline - now + 9999999) / 10000000;
            minutes = static_cast<unsigned>(std::min<ULONGLONG>((seconds + 59) / 60, 99));
            tip += L" — paused (" + std::to_wstring(seconds / 60) +
                (seconds % 60 < 10 ? L":0" : L":") + std::to_wstring(seconds % 60) + L" left)";
        } else if (state == SwitcherState::Disabled) {
            tip += L" — disabled";
        } else {
            const Target current = CurrentTarget();
            HKL hkl = current.hkl;
            if (!hkl) {
                if (const DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr)) {
                    hkl = GetKeyboardLayout(thread);
                }
            }
            layout = IdentifyLayout(hkl);
            if (layout == Layout::Azerty) {
                tip += L" — AZ (AZERTY)";
            } else if (layout == Layout::Russian) {
                tip += L" — РУ (ЙЦУКЕН)";
            }
        }
        if (!customIcon || state != iconState || size != iconSize ||
            minutes != iconMinutes || layout != iconLayout) {
            if (const HICON replacement = CreateSwitcherIcon(size, state, minutes, layout)) {
                if (customIcon) {
                    DestroyIcon(customIcon);
                }
                customIcon = replacement;
                iconState = state;
                iconSize = size;
                iconMinutes = minutes;
                iconLayout = layout;
                icon.uFlags |= NIF_ICON;
            }
        }
        icon.hIcon = customIcon ? customIcon : LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
        if (tip != iconTooltip || (icon.uFlags & NIF_TIP)) {
            iconTooltip = std::move(tip);
            wcscpy_s(icon.szTip, std::size(icon.szTip), iconTooltip.c_str());
            icon.uFlags |= NIF_TIP | NIF_SHOWTIP;
        }
    }

    void RefreshIcon() {
        NOTIFYICONDATAW icon{sizeof(icon)};
        icon.hWnd = window;
        icon.uID = 1;
        RefreshAppearance(icon);
        if (icon.uFlags) {
            Shell_NotifyIconW(NIM_MODIFY, &icon);
        }
    }

    void AddIcon() {
        NOTIFYICONDATAW icon{sizeof(icon)};
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        icon.uCallbackMessage = kUpdateTrayMessage;
        RefreshAppearance(icon);
        if (Shell_NotifyIconW(NIM_ADD, &icon)) {
            icon.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &icon);
        }
    }

    void ShowMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) {
            return;
        }
        const auto state = SwitcherStateAt(switcherDeadline.load(std::memory_order_relaxed), SystemTimeTicks());
        AppendMenuW(menu, MF_STRING, kToggleCommand,
                    state == SwitcherState::Enabled ? L"Disable" : L"Enable");
        if (HMENU pauseMenu = CreatePopupMenu()) {
            for (size_t i = 0; i < kPauseMinutes.size(); ++i) {
                const auto label = std::to_wstring(kPauseMinutes[i]) + L" min";
                AppendMenuW(pauseMenu, MF_STRING, kPauseCommand + i, label.c_str());
            }
            const UINT flags = MF_POPUP | (state == SwitcherState::Disabled ? MF_GRAYED : 0);
            if (!AppendMenuW(menu, flags, reinterpret_cast<UINT_PTR>(pauseMenu), L"Pause")) {
                DestroyMenu(pauseMenu);
            }
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (checking ? MF_GRAYED : 0), kCheckCommand, L"Check for updates");
        NOTIFYICONIDENTIFIER icon{sizeof(icon)};
        icon.hWnd = window;
        icon.uID = 1;
        RECT rect{};
        POINT anchor{};
        if (SUCCEEDED(Shell_NotifyIconGetRect(&icon, &rect))) {
            anchor = {rect.left, rect.top};
        } else {
            GetCursorPos(&anchor);
        }
        SetForegroundWindow(window);
        const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                            anchor.x, anchor.y, 0, window, nullptr);
        PostMessageW(window, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (command == kCheckCommand && !checking) {
            requested = true;
        } else if (command == kToggleCommand) {
            SetSwitcherDeadline(state == SwitcherState::Enabled ? kSwitcherDisabled : 0);
            RefreshIcon();
        } else if (command >= kPauseCommand && command - kPauseCommand < kPauseMinutes.size() &&
                   state != SwitcherState::Disabled) {
            SetSwitcherDeadline(SystemTimeTicks() + kTicksPerMinute * kPauseMinutes[command - kPauseCommand]);
            RefreshIcon();
        }
    }

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* tray = reinterpret_cast<UpdateTray*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            tray = static_cast<UpdateTray*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(tray));
        }
        if (tray && message == kUpdateTrayMessage) {
            switch (LOWORD(lParam)) {
            case WM_LBUTTONUP:
            case NIN_SELECT:
            case NIN_KEYSELECT:
                if (!tray->checking) {
                    tray->requested = true;
                }
                break;
            case WM_CONTEXTMENU:
                tray->ShowMenu();
                break;
            }
            return 0;
        }
        if (tray && tray->taskbarCreated && message == tray->taskbarCreated) {
            tray->AddIcon();
            return 0;
        }
        if (tray && message == WM_TIMER && wParam == kAppearanceTimer) {
            tray->RefreshIcon();
            return 0;
        }
        if (tray && tray->manualUpdateMessage && message == tray->manualUpdateMessage) {
            if (!tray->checking) {
                tray->requested = true;
            }
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    explicit UpdateTray(HINSTANCE instance) : module(instance) {
        taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        manualUpdateMessage = RegisterWindowMessageW(kManualUpdateMessageName);
        WNDCLASSW cls{};
        cls.lpfnWndProc = WindowProc;
        cls.hInstance = module;
        cls.lpszClassName = kWindowClass;
        if (RegisterClassW(&cls)) {
            window = CreateWindowExW(WS_EX_TOOLWINDOW, kWindowClass, L"FR-RU Switcher", WS_POPUP,
                                     0, 0, 0, 0, nullptr, nullptr, module, this);
            if (window) {
                AddIcon();
                SetTimer(window, kAppearanceTimer, 500, nullptr);
            }
        }
    }

    ~UpdateTray() {
        if (window) {
            KillTimer(window, kAppearanceTimer);
            NOTIFYICONDATAW icon{sizeof(icon)};
            icon.hWnd = window;
            icon.uID = 1;
            Shell_NotifyIconW(NIM_DELETE, &icon);
            DestroyWindow(window);
        }
        if (customIcon) {
            DestroyIcon(customIcon);
        }
        UnregisterClassW(kWindowClass, module);
    }
};

void CheckAndOfferUpdate(bool manual) {
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const auto ticks = (static_cast<ULONGLONG>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
    const int today = static_cast<int>(ticks / (24ULL * 60 * 60 * 10000000));
    if (!manual && Wh_GetIntValue(L"lastUpdateCheckDay", -1) == today) {
        return;
    }
    const auto version = CheckLatestRelease();
    if (StoppingUpdateChecker()) {
        return;
    }
    if (version || !manual) {
        Wh_SetIntValue(L"lastUpdateCheckDay", today);
    }
    if (!version) {
        if (manual) {
            ShowUpdateError(L"Не удалось проверить обновления на GitHub. Попробуйте позже.");
        }
        return;
    }
    if (version->empty()) {
        if (manual) {
            MessageBoxW(nullptr, L"Новой версии нет. Установлена версия " WH_MOD_VERSION L".",
                        L"FR-RU Switcher", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
        }
        return;
    }
    const auto message = L"На GitHub доступна версия " + *version +
        L". Windhawk соберёт её и сохранит пользовательские словари. Обновить сейчас?";
    if (MessageBoxW(nullptr, message.c_str(), L"FR-RU Switcher",
                    MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND) == IDOK &&
        !StoppingUpdateChecker()) {
        InstallUpdate(*version);
    }
}

DWORD WINAPI RunUpdateChecker(void*) {
    UpdateTray tray(windhawk_tool_mod::GetCurrentModuleHandle());
    const bool automatic = Wh_GetIntSetting(L"checkUpdates") != 0;
    ULONGLONG nextCheck = GetTickCount64() + 10000;
    while (!StoppingUpdateChecker()) {
        const auto now = GetTickCount64();
        if (tray.requested || (automatic && now >= nextCheck)) {
            const bool manual = tray.requested;
            tray.requested = false;
            tray.checking = true;
            CheckAndOfferUpdate(manual);
            tray.checking = false;
            if (automatic && now >= nextCheck) {
                nextCheck = GetTickCount64() + kCheckInterval;
            }
            continue;
        }
        const DWORD timeout = automatic ? static_cast<DWORD>(nextCheck - now) : INFINITE;
        const DWORD result = MsgWaitForMultipleObjects(1, &stop, FALSE, timeout, QS_ALLINPUT);
        if (result == WAIT_OBJECT_0 + 1) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } else if (result != WAIT_TIMEOUT) {
            break;
        }
    }
    return 0;
}

// Этот скрипт запускается только штатным API расширений windhawk-ui.exe.
constexpr wchar_t kUpdateSettingsScript[] = LR"js(
    const port = windhawkExtension;
    const modSelector = '[data-testid="mod-details"]:is([data-mod-id="local@fr-ru-switcher"], [data-mod-id="fr-ru-switcher"])';
    const control = document.createElement('span');
    control.style.cssText = 'display:inline-flex;align-items:center;gap:8px;flex-wrap:wrap';
    const button = document.createElement('button');
    button.type = 'button';
    button.textContent = 'Check for updates';
    button.style.cssText = 'font:inherit;color:inherit;background:transparent;border:1px solid var(--whui-border, #777);border-radius:6px;min-height:32px;padding:0 12px;cursor:pointer';
    const status = document.createElement('span');
    status.setAttribute('role', 'status');
    control.append(button, status);

    let resetTimer;
    button.addEventListener('click', () => {
        button.disabled = true;
        status.textContent = 'Checking…';
        port.postMessage('check-updates');
        clearTimeout(resetTimer);
        resetTimer = setTimeout(() => {
            button.disabled = false;
            status.textContent = '';
        }, 4000);
    });
    port.addEventListener('message', ({data}) => {
        status.textContent = data === 'queued' ? 'Check requested.' : 'Enable FR-RU Switcher to check.';
    });

    function syncButton() {
        const toolbar = document.querySelector(modSelector + ' [data-testid="mod-settings-toolbar"]');
        const save = toolbar?.querySelector('[data-testid="mod-settings-save"]');
        if (!save?.parentElement) {
            control.remove();
        } else if (control.parentElement !== save.parentElement) {
            save.parentElement.append(control);
        }
    }
    const observer = new MutationObserver(syncButton);
    observer.observe(document.body, {childList:true, subtree:true, attributes:true, attributeFilter:['data-mod-id']});
    port.addEventListener('close', () => {
        observer.disconnect();
        clearTimeout(resetTimer);
        control.remove();
    });
    syncButton();
)js";

using UiMessageHandler = void (*)(void*, UINT64, PCWSTR, size_t);
using UiRegister = UINT64 (*)(PCWSTR, UiMessageHandler, void*);
using UiPostMessage = BOOL (*)(UINT64, PCWSTR, size_t);
using UiUnregister = void (*)(UINT64);
UiPostMessage uiPostMessage;
UiUnregister uiUnregister;
UINT64 uiExtension;

void OnUpdateSettingsMessage(void*, UINT64 extension, PCWSTR message, size_t size) {
    if (std::wstring_view(message, size) != L"check-updates") {
        return;
    }
    const HWND window = FindWindowW(UpdateTray::kWindowClass, nullptr);
    const UINT command = RegisterWindowMessageW(kManualUpdateMessageName);
    if (window) {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process) {
            AllowSetForegroundWindow(process);
        }
    }
    const std::wstring_view answer = window && command && PostMessageW(window, command, 0, 0)
        ? L"queued" : L"unavailable";
    uiPostMessage(extension, answer.data(), answer.size());
}

}  // namespace

BOOL Wh_ModInit() {
    const HMODULE host = GetModuleHandleW(nullptr);
    const auto registerExtension = reinterpret_cast<UiRegister>(GetProcAddress(host, "WhUiExtensionRegister"));
    uiPostMessage = reinterpret_cast<UiPostMessage>(GetProcAddress(host, "WhUiExtensionPostMessage"));
    uiUnregister = reinterpret_cast<UiUnregister>(GetProcAddress(host, "WhUiExtensionUnregister"));
    if (!registerExtension || !uiPostMessage || !uiUnregister) {
        return FALSE;
    }
    uiExtension = registerExtension(kUpdateSettingsScript, OnUpdateSettingsMessage, nullptr);
    return uiExtension != 0;
}

void Wh_ModUninit() {
    if (uiExtension) {
        uiUnregister(uiExtension);
        uiExtension = 0;
    }
}

namespace {
// Embedded 32 px PNG frame from assets/fr-ru-switcher.ico.
HICON LoadBaseSwitcherIcon(int size) {
    alignas(DWORD) static BYTE iconPng[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
        0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x20,
        0x08, 0x06, 0x00, 0x00, 0x00, 0x73, 0x7a, 0x7a, 0xf4, 0x00, 0x00, 0x00,
        0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xae, 0xce, 0x1c, 0xe9, 0x00, 0x00,
        0x00, 0x04, 0x67, 0x41, 0x4d, 0x41, 0x00, 0x00, 0xb1, 0x8f, 0x0b, 0xfc,
        0x61, 0x05, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00,
        0x0e, 0xc3, 0x00, 0x00, 0x0e, 0xc3, 0x01, 0xc7, 0x6f, 0xa8, 0x64, 0x00,
        0x00, 0x06, 0x13, 0x49, 0x44, 0x41, 0x54, 0x58, 0x47, 0x85, 0x57, 0x7b,
        0x88, 0x16, 0x55, 0x14, 0x3f, 0xe3, 0xa3, 0xa4, 0x22, 0xfa, 0x23, 0x24,
        0xb2, 0x12, 0x83, 0xc2, 0xca, 0x22, 0xad, 0xbf, 0xa2, 0x84, 0x44, 0x24,
        0x22, 0x08, 0x8a, 0x88, 0x25, 0xb2, 0xac, 0xd4, 0xdc, 0x5d, 0x5d, 0x77,
        0xbf, 0x99, 0x6f, 0xbe, 0xdd, 0x56, 0xdd, 0xd4, 0xf2, 0x95, 0xab, 0xf6,
        0x58, 0x65, 0xed, 0x41, 0xa5, 0xa5, 0x46, 0xae, 0xf9, 0x47, 0xb9, 0xa5,
        0x16, 0xab, 0x96, 0xa4, 0x6d, 0x0f, 0x0d, 0x32, 0x05, 0x4d, 0x7a, 0x68,
        0xf4, 0x50, 0xcb, 0xd5, 0x3d, 0xe7, 0xce, 0x99, 0x38, 0xf7, 0xce, 0xfd,
        0xe6, 0xce, 0x7c, 0x9f, 0x79, 0xe1, 0x30, 0x77, 0xee, 0xe3, 0xfc, 0x7e,
        0xe7, 0x75, 0xe7, 0x0e, 0xc0, 0xff, 0xb5, 0x30, 0xbe, 0x06, 0x5a, 0xf8,
        0x41, 0x08, 0xa3, 0x36, 0x08, 0xe8, 0x55, 0x28, 0xaa, 0x0d, 0x50, 0x54,
        0x1b, 0xb5, 0x04, 0xf2, 0xc4, 0x2e, 0x2d, 0xd2, 0x37, 0xf2, 0x3e, 0x14,
        0x69, 0x1d, 0x84, 0xd1, 0x2a, 0x28, 0xa9, 0x59, 0xd0, 0xcc, 0x0f, 0x40,
        0x53, 0xdf, 0xd5, 0x79, 0xb5, 0xe7, 0x6f, 0x01, 0xdd, 0x0d, 0x25, 0xb5,
        0x19, 0x42, 0xd5, 0x07, 0xb3, 0xe3, 0x18, 0xe6, 0xc4, 0xb1, 0x7e, 0xce,
        0x8e, 0x63, 0xef, 0x1c, 0xcf, 0xcc, 0xbc, 0xac, 0x4f, 0xf6, 0x78, 0x25,
        0xf5, 0x2f, 0xb4, 0x44, 0x5d, 0x10, 0xf2, 0xd8, 0x3c, 0x4c, 0x65, 0x9b,
        0x12, 0x0f, 0xd6, 0xec, 0x5b, 0x13, 0x85, 0x61, 0x1c, 0x43, 0x40, 0x31,
        0x04, 0xc8, 0x50, 0xa4, 0x0a, 0xf1, 0x8a, 0xc9, 0xb8, 0xcc, 0xe7, 0xd7,
        0xe8, 0x31, 0x8a, 0xa1, 0x14, 0xc7, 0x5e, 0x5b, 0x42, 0xac, 0x44, 0x2f,
        0xc3, 0x43, 0xf1, 0xc0, 0x3c, 0xac, 0x69, 0x8f, 0x1d, 0x1e, 0x02, 0xa1,
        0xda, 0xea, 0xcd, 0x15, 0xe0, 0x48, 0x83, 0x7a, 0xae, 0x72, 0x17, 0x40,
        0xf7, 0x65, 0xde, 0x25, 0xe0, 0xcc, 0xf9, 0x76, 0x8f, 0x43, 0x28, 0xe4,
        0x18, 0xe6, 0x89, 0x6e, 0xf5, 0xa1, 0x36, 0xb4, 0xa2, 0xf9, 0xb8, 0x06,
        0x04, 0x5c, 0x36, 0x25, 0x80, 0x1a, 0xa0, 0x0c, 0x9e, 0x25, 0x22, 0x73,
        0x59, 0x82, 0xd2, 0x97, 0xf1, 0x1c, 0x69, 0x97, 0xb8, 0xec, 0x13, 0x12,
        0x3e, 0xad, 0xce, 0x82, 0x07, 0x74, 0x9f, 0x8e, 0x59, 0x51, 0x19, 0x77,
        0xe7, 0xc4, 0xcb, 0x93, 0xb1, 0x84, 0x12, 0x2f, 0x08, 0xa8, 0x11, 0xeb,
        0x95, 0xfc, 0xda, 0xd4, 0x3b, 0x5e, 0x18, 0x99, 0x70, 0xf8, 0x34, 0x3e,
        0x25, 0xe0, 0xd3, 0x1e, 0x3d, 0x68, 0x5d, 0xea, 0x58, 0x61, 0x95, 0x6a,
        0xa9, 0x36, 0x16, 0x56, 0x9f, 0xcf, 0x13, 0xb0, 0x24, 0xf5, 0xbc, 0x36,
        0x96, 0x7a, 0x12, 0xf0, 0xf8, 0x56, 0x68, 0x4e, 0xe3, 0x6e, 0x2d, 0xcb,
        0x5b, 0x6b, 0xbd, 0xa0, 0x9f, 0xb6, 0x2f, 0xe0, 0x55, 0x08, 0x54, 0x88,
        0x75, 0xbf, 0x35, 0xb0, 0x14, 0xc5, 0x5e, 0x29, 0x8a, 0xa1, 0x70, 0xf6,
        0x46, 0x89, 0xbd, 0x0f, 0x6d, 0x12, 0xfb, 0x73, 0x80, 0x4b, 0x42, 0x35,
        0x20, 0xc3, 0x0c, 0x64, 0x28, 0x54, 0x21, 0x91, 0x07, 0x2f, 0x38, 0xeb,
        0x45, 0x6c, 0xbf, 0xd1, 0x4d, 0x60, 0x62, 0xa9, 0x0c, 0x08, 0xb0, 0x01,
        0xa0, 0x48, 0x6b, 0x8c, 0x4b, 0xd2, 0x98, 0x6a, 0x37, 0x59, 0xf0, 0x26,
        0xe4, 0x91, 0x8b, 0x91, 0x6f, 0x69, 0x47, 0xbe, 0xb0, 0xd9, 0x21, 0x91,
        0x13, 0xbd, 0xb6, 0x0e, 0x79, 0x70, 0x88, 0x7c, 0xfd, 0x42, 0xe4, 0x31,
        0xed, 0xc8, 0xa3, 0x97, 0x21, 0x8f, 0x6e, 0x47, 0x1e, 0xb3, 0x0c, 0x79,
        0xf8, 0x73, 0x46, 0x57, 0x39, 0xc9, 0x25, 0xe4, 0x01, 0xbe, 0x09, 0x50,
        0x54, 0x9f, 0x79, 0xb3, 0x52, 0x0f, 0x94, 0x2d, 0x14, 0xa5, 0xb5, 0xc8,
        0x93, 0x37, 0x20, 0x33, 0x13, 0x33, 0x2b, 0xde, 0xf8, 0x1d, 0x19, 0x6b,
        0xaa, 0x81, 0xcf, 0x44, 0x6e, 0xfa, 0x80, 0xf8, 0xc7, 0xdf, 0x89, 0x95,
        0x92, 0xf5, 0x59, 0x39, 0x75, 0x46, 0xf1, 0x88, 0xf9, 0x66, 0x9d, 0x36,
        0x56, 0xce, 0x9a, 0x40, 0x7d, 0x2a, 0x15, 0xd0, 0x6b, 0x5e, 0x2a, 0x95,
        0x0e, 0xf2, 0x51, 0x2b, 0x4c, 0x15, 0x29, 0x1e, 0xb5, 0x94, 0xb4, 0x5b,
        0xcb, 0xf1, 0x0f, 0x91, 0xa1, 0x1e, 0x79, 0xf1, 0xf6, 0xec, 0xba, 0x6c,
        0xdf, 0xc8, 0xed, 0xcb, 0x8d, 0x01, 0x1a, 0xe3, 0x19, 0x5d, 0xf2, 0x5f,
        0x4b, 0x05, 0x7c, 0xe3, 0xb5, 0xc6, 0x71, 0x06, 0x5c, 0xa4, 0x0e, 0xf9,
        0xde, 0xd7, 0xf2, 0x96, 0x28, 0x5e, 0xd1, 0x43, 0x0c, 0xd3, 0x92, 0xb5,
        0x02, 0xde, 0x88, 0x7c, 0xed, 0xf3, 0xc8, 0x1c, 0x99, 0x35, 0xbf, 0x9e,
        0x50, 0x3c, 0x79, 0x3d, 0xf1, 0x9d, 0x2f, 0x22, 0xdf, 0xb1, 0x14, 0x79,
        0xd3, 0xbe, 0x74, 0xef, 0xe8, 0x65, 0x42, 0x9e, 0x4c, 0x78, 0x0d, 0x81,
        0x7d, 0x9a, 0x80, 0xbc, 0x54, 0x10, 0xa8, 0x47, 0xde, 0xbc, 0xdf, 0x6c,
        0x3e, 0xfa, 0x97, 0xe2, 0x3d, 0x47, 0x4d, 0xff, 0xf8, 0x29, 0xc5, 0x97,
        0xb4, 0x24, 0xb9, 0x10, 0x12, 0xc3, 0x74, 0xe4, 0xfb, 0xdf, 0x48, 0xc3,
        0x34, 0xf5, 0x3d, 0x62, 0x78, 0x14, 0x19, 0xa6, 0x13, 0xc3, 0x93, 0xc4,
        0x2b, 0x76, 0xa4, 0x06, 0x94, 0x09, 0x48, 0x32, 0x96, 0x09, 0x88, 0x1b,
        0xf2, 0x1e, 0x98, 0x89, 0x3c, 0x62, 0x01, 0x71, 0x3f, 0x1a, 0xa5, 0x0b,
        0xb6, 0x11, 0xdf, 0xd5, 0x91, 0x5a, 0x32, 0xf1, 0x5d, 0xd2, 0xf9, 0xa1,
        0x09, 0xcc, 0x40, 0x1e, 0xbb, 0x32, 0x9d, 0xeb, 0xd8, 0x65, 0xe6, 0xc4,
        0x83, 0x30, 0x09, 0x79, 0x79, 0x8f, 0x43, 0xa0, 0x3d, 0x09, 0x81, 0xf5,
        0x80, 0x5f, 0x85, 0x80, 0x2e, 0x95, 0x5a, 0xe4, 0x39, 0xdd, 0xc9, 0xc6,
        0x88, 0x74, 0x05, 0xc0, 0x0c, 0xe2, 0x23, 0x7f, 0x9a, 0xb1, 0x9e, 0x43,
        0xc6, 0x72, 0x5b, 0x76, 0x43, 0x02, 0xe2, 0xfd, 0xbf, 0xa5, 0x24, 0x76,
        0x1f, 0x21, 0xde, 0xd0, 0x4b, 0xbc, 0x6e, 0xaf, 0x49, 0x4a, 0x1b, 0x1e,
        0xe3, 0x01, 0xc1, 0xc9, 0x7b, 0x40, 0x42, 0xa0, 0x3f, 0x1c, 0xa2, 0x90,
        0x78, 0x50, 0x80, 0x7c, 0x50, 0x27, 0x9f, 0xe2, 0x6d, 0x07, 0x12, 0x8b,
        0x9e, 0x42, 0x6e, 0xfd, 0xc8, 0x28, 0x8a, 0x22, 0xc5, 0xa3, 0x5e, 0x48,
        0xea, 0x5b, 0xf6, 0x34, 0x20, 0x8f, 0x5c, 0x88, 0xfc, 0xc5, 0x61, 0x62,
        0x22, 0xb3, 0x2f, 0x15, 0x4b, 0x40, 0xa5, 0x1e, 0x90, 0x73, 0xa0, 0x82,
        0x80, 0x3d, 0x2a, 0xeb, 0x90, 0x27, 0x74, 0x9a, 0x98, 0x46, 0x8a, 0xf8,
        0xc8, 0x1f, 0xc4, 0x3b, 0x0f, 0x12, 0xef, 0x3a, 0x44, 0xfc, 0xed, 0xcf,
        0xb6, 0xc4, 0x14, 0x2f, 0xd9, 0x6e, 0x92, 0xd1, 0x7c, 0xe9, 0x4c, 0xff,
        0xaa, 0x79, 0xc8, 0x27, 0xfb, 0x0c, 0xc9, 0x13, 0xa7, 0x15, 0x7f, 0xbc,
        0x9f, 0xf8, 0x27, 0xf1, 0x9a, 0xf5, 0x40, 0x42, 0x40, 0x57, 0x5c, 0x86,
        0x40, 0x8b, 0xc4, 0x23, 0x71, 0x69, 0x1d, 0xf2, 0xda, 0xde, 0x34, 0x6e,
        0xe7, 0x12, 0x09, 0xc7, 0x05, 0xda, 0x63, 0xe9, 0x21, 0xb4, 0xf6, 0x2b,
        0x3b, 0xaf, 0xb8, 0x66, 0x0d, 0x31, 0xd4, 0xe4, 0x73, 0xc0, 0x78, 0x2d,
        0x2d, 0x43, 0x4c, 0xab, 0x40, 0x83, 0x37, 0x12, 0x5f, 0x3e, 0x07, 0xf9,
        0x44, 0x62, 0xc5, 0xbe, 0x5f, 0x88, 0x3b, 0x77, 0x10, 0xaf, 0xde, 0x6d,
        0xa4, 0x73, 0x27, 0xf1, 0xd6, 0x03, 0x29, 0xc8, 0x3d, 0xab, 0x49, 0x57,
        0x8b, 0x80, 0x8f, 0xef, 0x4c, 0xc7, 0x3f, 0x91, 0xb0, 0x49, 0x12, 0x3e,
        0x8d, 0xfc, 0xca, 0x2e, 0x97, 0x40, 0xea, 0x01, 0x63, 0xb4, 0xf1, 0xc0,
        0x97, 0x65, 0x02, 0x75, 0xc8, 0xb5, 0x1b, 0x53, 0x45, 0x63, 0x3b, 0x90,
        0xe1, 0x89, 0x24, 0xa3, 0x45, 0xa6, 0x20, 0x5f, 0xda, 0x8a, 0xfc, 0xcf,
        0x19, 0x33, 0xbf, 0xae, 0xd7, 0xb8, 0xfe, 0xa2, 0x22, 0xf2, 0xf7, 0x3a,
        0x09, 0x15, 0xf7, 0x93, 0xe2, 0x91, 0x8b, 0x4c, 0x19, 0x4b, 0xee, 0xac,
        0xfa, 0x3c, 0xd5, 0x77, 0x9b, 0x24, 0xa1, 0x25, 0x60, 0xaa, 0xa0, 0x17,
        0x20, 0xc0, 0x2d, 0xfa, 0x24, 0x4c, 0xdc, 0xd8, 0xa5, 0x0f, 0x0e, 0xc5,
        0x3f, 0x1c, 0x23, 0x1e, 0x20, 0x67, 0xb7, 0xb8, 0xd8, 0x7e, 0x68, 0x44,
        0x6a, 0x91, 0xdf, 0xda, 0x6b, 0xd6, 0x1c, 0x3b, 0x69, 0x2c, 0xad, 0x59,
        0x2b, 0x39, 0x63, 0x92, 0x6e, 0x6e, 0x37, 0x69, 0xcb, 0xf5, 0x99, 0x3f,
        0xcd, 0x86, 0xc0, 0xcc, 0xdd, 0xb4, 0xc4, 0x21, 0x60, 0x30, 0xb7, 0x02,
        0x04, 0xfd, 0x1d, 0xfa, 0x32, 0x92, 0x84, 0xe0, 0x86, 0x25, 0xc4, 0xd3,
        0x37, 0x11, 0xdf, 0x2c, 0x47, 0xee, 0x4c, 0xe7, 0x5e, 0x60, 0x09, 0x34,
        0x22, 0x0f, 0x6d, 0x43, 0xae, 0xef, 0x42, 0x1e, 0xb7, 0x52, 0x2a, 0x80,
        0x78, 0xd8, 0x3c, 0xb3, 0xe7, 0xf1, 0xf5, 0xc4, 0x03, 0x04, 0xd8, 0x92,
        0x6e, 0x22, 0x1e, 0x36, 0x9f, 0xb8, 0xbe, 0x8b, 0xf8, 0xe1, 0xb7, 0x89,
        0x07, 0xca, 0x98, 0xcd, 0x35, 0xfd, 0x31, 0xa2, 0x0e, 0x00, 0x5f, 0x4d,
        0xd4, 0x5f, 0x43, 0x5b, 0x86, 0x02, 0x2a, 0x65, 0xa7, 0xcf, 0xfb, 0xfc,
        0x9d, 0x30, 0x11, 0xf1, 0x8c, 0xac, 0xb1, 0x65, 0xd8, 0x98, 0xbc, 0xd7,
        0x59, 0x70, 0x73, 0x3d, 0xd3, 0x15, 0xd2, 0x94, 0xe8, 0x93, 0x90, 0x94,
        0x75, 0x11, 0xeb, 0x0b, 0x50, 0xa0, 0x1e, 0x01, 0x08, 0xf8, 0x4a, 0x28,
        0xd2, 0x59, 0x7d, 0x69, 0x74, 0xc1, 0x34, 0xa0, 0x43, 0xc0, 0x3d, 0xa6,
        0x93, 0xb1, 0xaa, 0xf7, 0x3f, 0x0b, 0xee, 0x5e, 0x48, 0xdd, 0x71, 0x79,
        0x6f, 0x66, 0x39, 0x77, 0x4e, 0x43, 0x81, 0x87, 0x26, 0xb7, 0x22, 0x7c,
        0xa7, 0x1c, 0x06, 0xf7, 0x52, 0x9a, 0x21, 0x93, 0x27, 0xe6, 0x5e, 0x40,
        0xb3, 0x20, 0xfa, 0x50, 0xab, 0x20, 0x96, 0xcc, 0x4b, 0x08, 0xe4, 0x32,
        0xe2, 0xe3, 0xeb, 0xe9, 0x9d, 0x30, 0x38, 0x7b, 0x9d, 0x57, 0x52, 0xfd,
        0xfa, 0x6a, 0xe6, 0x2a, 0xb4, 0x16, 0x3b, 0x96, 0x6a, 0x50, 0x57, 0x1c,
        0x42, 0xe5, 0x67, 0x8e, 0x68, 0x46, 0xa7, 0xbe, 0xfe, 0xa9, 0x3e, 0x28,
        0xf0, 0xf0, 0x94, 0x80, 0xb4, 0x46, 0x9c, 0xaa, 0x99, 0x65, 0x42, 0x91,
        0x77, 0xa3, 0x51, 0x5a, 0x26, 0x51, 0x56, 0xec, 0x48, 0x32, 0x97, 0xae,
        0x71, 0x48, 0x94, 0x38, 0xd6, 0x18, 0x85, 0xfe, 0x49, 0x59, 0x70, 0xdb,
        0x7c, 0x9c, 0xa5, 0x13, 0x52, 0x0e, 0x89, 0xbc, 0x62, 0x87, 0x90, 0x7b,
        0xc3, 0xcd, 0x82, 0xe4, 0x09, 0x3b, 0x7b, 0x5b, 0x92, 0xbf, 0xa3, 0x02,
        0x36, 0xe7, 0x61, 0xb3, 0xad, 0xd0, 0x3f, 0xc9, 0x6b, 0x8e, 0xfe, 0x86,
        0x67, 0xe3, 0xd8, 0x84, 0x24, 0xf9, 0x35, 0xb3, 0xca, 0xf3, 0x40, 0x76,
        0xac, 0xc2, 0x62, 0x11, 0xa5, 0x8d, 0xf1, 0xb4, 0xae, 0xe8, 0x38, 0x34,
        0xa9, 0x9a, 0x3c, 0x5c, 0xf5, 0x26, 0xf1, 0x09, 0xa3, 0x97, 0x20, 0x54,
        0xc7, 0xca, 0xff, 0x89, 0xf6, 0xc7, 0x53, 0xee, 0x8f, 0x32, 0x26, 0x4f,
        0x57, 0x64, 0xcc, 0x8e, 0xdb, 0x1f, 0x54, 0x39, 0xed, 0x42, 0x75, 0x14,
        0x4a, 0xd1, 0x22, 0xf0, 0xe3, 0x2b, 0xf2, 0x30, 0xe7, 0x6f, 0x0d, 0xf1,
        0x65, 0xe0, 0xd3, 0x04, 0xf0, 0xb1, 0x04, 0x41, 0xd4, 0xa9, 0x7f, 0xc1,
        0x7d, 0xdc, 0x02, 0x81, 0xea, 0x36, 0x82, 0xa9, 0x14, 0xb0, 0x1b, 0x7c,
        0xb5, 0x05, 0x8a, 0xaa, 0x0b, 0x8a, 0xb4, 0x1a, 0x8a, 0xaa, 0x08, 0x21,
        0x8f, 0x83, 0x02, 0x5f, 0x9c, 0x57, 0xeb, 0xb6, 0xff, 0x00, 0x14, 0xb5,
        0xa0, 0x6c, 0xcc, 0x96, 0x06, 0xb7, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45,
        0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
    };
    return CreateIconFromResourceEx(iconPng, sizeof(iconPng), TRUE, 0x00030000, size, size, LR_DEFAULTCOLOR);
}

using BadgeGlyph = std::array<unsigned, 5>;

bool PaintLayoutIcon(DWORD* pixels, int size, Layout layout) {
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput config;
    if (Gdiplus::GdiplusStartup(&token, &config, nullptr) != Gdiplus::Ok) {
        return false;
    }
    Gdiplus::Status drawn;
    {
        Gdiplus::Bitmap bitmap(size, size, size * sizeof(DWORD), PixelFormat32bppPARGB,
                               reinterpret_cast<BYTE*>(pixels));
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color::Transparent);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.ScaleTransform(size / 128.0f, size / 128.0f);

        Gdiplus::GraphicsPath silhouette;
        silhouette.AddBezier(64.0f, 1.15f, 87.0f, 1.15f, 103.0f, 1.8f, 115.0f, 13.8f);
        silhouette.AddBezier(115.0f, 13.8f, 126.0f, 24.8f, 127.35f, 41.0f, 127.35f, 64.0f);
        silhouette.AddBezier(127.35f, 64.0f, 127.35f, 87.0f, 126.0f, 103.2f, 115.0f, 114.2f);
        silhouette.AddBezier(115.0f, 114.2f, 103.0f, 126.2f, 87.0f, 126.85f, 64.0f, 126.85f);
        silhouette.AddBezier(64.0f, 126.85f, 41.0f, 126.85f, 25.0f, 126.2f, 13.0f, 114.2f);
        silhouette.AddBezier(13.0f, 114.2f, 2.0f, 103.2f, 0.65f, 87.0f, 0.65f, 64.0f);
        silhouette.AddBezier(0.65f, 64.0f, 0.65f, 41.0f, 2.0f, 24.8f, 13.0f, 13.8f);
        silhouette.AddBezier(13.0f, 13.8f, 25.0f, 1.8f, 41.0f, 1.15f, 64.0f, 1.15f);
        silhouette.CloseFigure();
        const Gdiplus::SolidBrush blue(Gdiplus::Color(255, 1, 118, 250));
        drawn = graphics.FillPath(&blue, &silhouette);

        // A slightly heavier stroke keeps the letters distinct at 16 px.
        Gdiplus::Pen stroke(Gdiplus::Color(255, 252, 251, 252), size <= 20 ? 12.5f : 10.5f);
        stroke.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        stroke.SetLineJoin(Gdiplus::LineJoinRound);
        Gdiplus::GraphicsPath letters;

        // Draw the rounded letterforms on a 128-unit canvas with the cap height of АЯ.
        if (layout == Layout::Azerty) {
            const Gdiplus::PointF a[] = {{22.5f, 84.5f}, {40.5f, 44.0f}, {58.5f, 84.5f}};
            letters.AddLines(a, std::size(a));
            letters.StartFigure();
            letters.AddLine(29.5f, 74.0f, 51.5f, 74.0f);
            letters.StartFigure();
            const Gdiplus::PointF z[] = {{74.0f, 44.0f}, {104.0f, 44.0f}, {74.0f, 84.5f}, {104.0f, 84.5f}};
            letters.AddLines(z, std::size(z));
        } else {
            letters.AddLine(24.0f, 84.5f, 24.0f, 44.0f);
            letters.AddLine(24.0f, 44.0f, 43.0f, 44.0f);
            letters.AddBezier(43.0f, 44.0f, 62.0f, 44.0f, 62.0f, 68.5f, 43.0f, 68.5f);
            letters.AddLine(43.0f, 68.5f, 24.0f, 68.5f);
            letters.StartFigure();
            letters.AddBezier(104.0f, 44.0f, 99.0f, 56.0f, 95.0f, 70.0f, 87.0f, 79.5f);
            letters.AddBezier(87.0f, 79.5f, 84.0f, 83.5f, 81.0f, 84.5f, 76.0f, 84.5f);
            letters.StartFigure();
            letters.AddLine(73.5f, 44.0f, 91.0f, 71.5f);
        }
        if (drawn == Gdiplus::Ok) {
            drawn = graphics.DrawPath(&stroke, &letters);
        }
        graphics.Flush(Gdiplus::FlushIntentionSync);
    }
    Gdiplus::GdiplusShutdown(token);
    return drawn == Gdiplus::Ok;
}

void PaintPauseBadge(DWORD* pixels, int size, unsigned minutes) {
    constexpr BadgeGlyph digits[] = {
        {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7},
        {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2},
        {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
    };
    constexpr BadgeGlyph pause{5, 5, 5, 5, 5};
    std::array<BadgeGlyph, 3> glyphs{};
    size_t count = 0;
    glyphs[count++] = pause;
    minutes = std::min(minutes, 99U);
    if (minutes >= 10) {
        glyphs[count++] = digits[minutes / 10];
    }
    if (minutes > 0) {
        glyphs[count++] = digits[minutes % 10];
    }
    const int scale = std::max(1, size / 24);
    const int columns = 1 + 4 * static_cast<int>(count);
    const int left = size - columns * scale - 1;
    const int top = size - 7 * scale - 1;
    if (left < 0 || top < 0) {
        return;
    }
    const auto block = [&](int x, int y, DWORD color) {
        for (int dy = 0; dy < scale; ++dy) {
            for (int dx = 0; dx < scale; ++dx) {
                pixels[(top + y * scale + dy) * size + left + x * scale + dx] = color;
            }
        }
    };
    for (int y = 0; y < 7; ++y) {
        for (int x = 0; x < columns; ++x) {
            if ((y != 0 && y != 6) || (x != 0 && x != columns - 1)) {
                block(x, y, 0xff172c46);
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        for (int y = 0; y < 5; ++y) {
            for (int x = 0; x < 3; ++x) {
                if (glyphs[i][y] & (4 >> x)) {
                    block(1 + static_cast<int>(i) * 4 + x, y + 1, 0xffffffff);
                }
            }
        }
    }
}

HICON CreateSwitcherIcon(int size, SwitcherState state, unsigned pauseMinutes, Layout layout) {
    HICON base = LoadBaseSwitcherIcon(size);
    if (!base || (state == SwitcherState::Enabled && layout == Layout::Other) || size <= 0) {
        return base;
    }
    ICONINFO original{};
    if (!GetIconInfo(base, &original)) {
        return base;
    }
    HICON modified = nullptr;
    if (HDC dc = GetDC(nullptr)) {
        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(bitmap.bmiHeader);
        bitmap.bmiHeader.biWidth = size;
        bitmap.bmiHeader.biHeight = -size;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        bitmap.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP color = CreateDIBSection(dc, &bitmap, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (color && (state == SwitcherState::Enabled ||
                      (original.hbmColor &&
                       GetDIBits(dc, original.hbmColor, 0, size, bits, &bitmap, DIB_RGB_COLORS) == size))) {
            auto* pixels = static_cast<DWORD*>(bits);
            bool painted = true;
            if (state == SwitcherState::Enabled) {
                painted = PaintLayoutIcon(pixels, size, layout);
            } else if (state == SwitcherState::Paused) {
                PaintPauseBadge(pixels, size, pauseMinutes);
            } else {
                for (int i = 0; i < size * size; ++i) {
                    const DWORD pixel = pixels[i];
                    const int blue = pixel & 0xff;
                    const int green = (pixel >> 8) & 0xff;
                    const int red = (pixel >> 16) & 0xff;
                    if (blue > red) {
                        const int delta = blue - red;
                        pixels[i] = (pixel & 0xff000000) | (blue << 16) |
                                    (std::max(red, green - delta / 3) << 8) | (red + delta / 4);
                    }
                }
            }
            if (painted) {
                ICONINFO styled = original;
                styled.hbmColor = color;
                modified = CreateIconIndirect(&styled);
            }
        }
        if (color) {
            DeleteObject(color);
        }
        ReleaseDC(nullptr, dc);
    }
    if (original.hbmColor) {
        DeleteObject(original.hbmColor);
    }
    if (original.hbmMask) {
        DeleteObject(original.hbmMask);
    }
    if (modified) {
        DestroyIcon(base);
        return modified;
    }
    return base;
}
}  // namespace

// BEGIN GENERATED FREQUENCY WORDS
namespace {
// Derived data from wordfreq 3.1.1, Copyright 2022 Robyn Speer.
// CC BY-SA 4.0: https://creativecommons.org/licenses/by-sa/4.0/
// Attribution: https://github.com/rspeer/wordfreq/blob/master/NOTICE.md
void AddFrequencyWords(Dictionary& latin, Dictionary& russian) {
    latin.reserve(latin.size() + 9297);
    russian.reserve(russian.size() + 5000);
    AddWords(latin, LR"(
les est des que pas une pour dans qui sur par plus
avec mais vous elle son sont tout fait nous comme être bien
ils cette faire aux même ont était été mon ses lui aussi
peut deux leur moi ces quand après suis très tous sans avoir
non encore alors avait entre temps ans autres dit peu autre france
rien dire monde fois faut toujours voir bon contre votre avant depuis
donc notre sous jamais vie moins dont toi déjà quoi soit trop
leurs ton toute chez gens juste oui vraiment ainsi grand pays français
mes beaucoup jour quelques comment premier sera nos parce personne cela trois
homme ici paris toutes cas chose doit partie car mal première bonne
fin mieux pendant petit puis année cet ceux elles moment place plusieurs
pourquoi ville jours mois vers histoire mort sais années fais nouveau nouvelle
part travail aujourd'hui compte merci prendre veut état aller cours peux politique
reste veux vos celui chaque grande personnes femme nom prix également point
seul vais eux lieu lors vrai droit selon coup mettre serait pense
quelque tant avais groupe maintenant maison saint tête étaient aime aurait avons
enfants famille parler suite assez besoin demande genre savoir société trouve celle
côté passe pouvoir question raison sens ailleurs avez certains devant dis jeu
soir souvent effet général jean jusqu'à partir surtout équipe choses dernier enfin
font nombre parle porte seulement site eau ensemble hommes petite femmes mère
passer près quel quelqu'un tes vois aucun loi parti pris père rapport
dès peuvent trouver autant face fille fut gouvernement gros guerre niveau passé
pourrait quatre semaine service seule accord article donne donner ligne problème président
vient cause crois dieu début exemple fils jeune mis système air aucune
bas centre façon heure heures loin possible projet conseil dernière idée notamment
nuit vont étais argent tour vue êtes aura dessus film meilleur corps
ensuite forme haut plutôt the arrive avaient chef europe fort public tard
ayant main terre titre matin mise plan saison sait type afin aide
belle choix française long minutes retour situation sommes vite yeux amour base
journée nord devrait donné etc grâce moyen ordre prend école étant but
cinq manière mars pierre québec semble sujet truc agit enfant ministre nouvelles
parfois quelle rue sud super sûr unis vidéo amis art beau compris
gauche livre musique région entreprise jeunes longtemps match permet simple voilà voit
chambre deuxième importe juin lorsque mai peur plein police septembre sécurité série
ancien anglais certaines grands important jouer membres merde parmi peine presque services
tellement époque allez doute force lire marché mot points recherche santé seront
train voix écrit affaires autour avis cependant développement faites hier juillet millions
nationale nombreux parents propre rendre vivre droite environ fond mec mesure ouais
pourtant trouvé abord affaire envie gars laquelle nouveaux octobre pouvez siècle sortir
terme viens voiture ait avril droits françois frère janvier jeux population questions
roi venir action club culture cœur difficile existe laisse malgré milieu produit
programme propos route états derrière direction doivent emploi feu marche mots mêmes
période tel âge armée bois chance confiance croire date dix décembre laisser
manque mode novembre petits plaisir produits rencontre résultats six vas août aurais
blanc canada classe commence comprendre demain demander formation liste photo rôle attention
bout conditions esprit espère garde internet intérieur intérêt mouvement noir origine présente
regarde rouge sortie auteur bonjour février justice langue meilleure met occasion offre
perdu politiques qualité risque scène sinon travaux voici appelle cadre changer entreprises
grandes libre premiers production semaines vieux connais facile image lien mer photos
pire rester sauf source troisième aider ami campagne coupe cour durant faisait
objet partout plupart problèmes seconde valeur étude études chacun cher devient données
etat hein hors joue lequel montre national particulier penser poste présent publique
réponse réseau salle texte veulent appel celles certain contrôle dois message position
république succès économique activité américain association carte chercher connu création devenir euros
expérience filles fonction impression louis nature putain simplement travers allemagne annonce arrêter
bientôt chemin demi différents directeur espace liberté mariage new organisation passage présence
sein sort zone économie bureau compagnie entrée mains moyenne pied presse prise
réalité social sorte université utiliser œuvre accès commission différentes dimanche départ générale
lit marie mauvais numéro puisque regarder soient soleil taux travailler voie acheter
afrique attendre bras charge finalement fini haute manger marque moyens perdre pièces
pratique sociale victoire vérité ben cherche communauté domaine idées monsieur nombreuses payer
peuple proche publié quant reçu répondre suivre administration auprès code demandé entendu
faisant gagner honneur journal matière ouest permis rapidement retrouver résultat sept soirée
sol sport téléphone version and armes arriver arrivée coeur construction devoir double
information jusqu'au midi mission moitié page particulièrement pièce pourra prochaine prêt rend
technique union voyage énergie éviter arrête articles bord combien continue contraire courant
derniers devait entendre faits faute fera finale heureux impossible joueur longue nécessaire
paul porter pouvait samedi sang second style sérieux terrain villes église comprends
créer décision défense désormais frais hôtel instant livres majorité modèle obtenir outre
paix puisse rappelle solution tandis actuellement assemblée bande commencé commune comprend contrat
faux forces groupes international morts note suffit total tôt vol voulu éléments
avenir bons critique dehors dernières devenu directement discours dur explique forte fête
informations joueurs maître personnel petites premières preuve prison propose vendredi éducation adresse
apprendre attaque avance ceci court dos endroit essayer exactement grave huit lumière
meilleurs médias retrouve régime toutefois activités arrière bonnes commencer commerce complètement faite
films grosse habitants michel montrer physique quartier rendez telle territoire unique vente
via vis appelé arrivé changement concernant connaître cul européenne lettre lieux lyon
parole pieds principe prochain projets radio relations règles table vaut édition élections
analyse arrêté assurer carrière chine commun couleur disent durée erreur espèce faible
importante large lundi mauvaise membre ministère montréal neuf objectif pro probablement relation
rendu respect responsable secteur soutien tomber utilisé vacances actions allait américaine change
con concours couple course différence décidé fonds fou gestion juge mesures mme
mètres normal ouverture poids réussi sert sociaux suivant suivi taille viennent village
visite voulait voulez absolument
)");
    AddWords(latin, LR"(
bref ciel clair combat comité continuer dirait fallait mémoire ouvert protection revenir
signe suisse tenir tient trucs york album ancienne anti attend bah cinéma
crise david espagne expliquer garder généralement historique industrie maladie militaire mondiale médecin
permettre philippe prends russie soi tiens valeurs vote vouloir écoute île animaux
application banque chanson département environnement ferme final internationale macron maire opération parc
parties pleine pose raisons seigneur sorti traitement visage véritable écrire anciens avion
calme chien cool enquête envoyer facebook images italie ligue limite parfait port
professeur seuls transport vitesse étranger américains charles cheveux dollars dossier hiver hôpital
importance joué lutte marine ouvrir pression puissance religion stade théâtre volonté vraie
élèves évolution adore belgique camp drôle débat etats john oublier pauvre propres
regard représente revient rêve science souhaite touche travaille utilisation voulais étudiants absence
amérique angleterre blanche capable changé cité clients connaissance coups delà end habitude
jacques poser principal publics royaume russe référence sciences secret tombe top totalement
usage week émission auraient beaux chaîne chinois classique comptes concerne contact créé
dame direct divers effets envers expression facilement fer fil froid frères futur
gaz lignes malade nouvel pareil parlé privé procès rapide réseaux réunion révolution
tableau tendance vingt vit atteint boulot bébé choisi communication côte familles fasse
finir gagné goût humain lettres lois londres madame oublié parlement peau surface
tels uniquement vendre venu victime écoles élection épisode équipes évidemment aimerais allemand
appris arrêt avocat bonheur budget caractère certaine choisir compter connaît consommation cru
dedans découvrir enseignement hollande laissé lendemain magnifique mari musée populaire prince province
rentrer ressources retraite revenu sac secrétaire siège sources supérieur surprise vent acte
bouche capacité centrale chaud contexte dessous disait extérieur faudra gueule hauteur naissance
nicolas opposition ouvre pages processus recevoir recherches rencontrer rire réalisé salut secondes
servir sœur utilise victimes vin actuel approche candidat capitaine capitale croit désolé
européen faveur front marseille mérite noms noël papier portes présenter prévu regardez
sites sociétés tribunal télé accident courage dites entrer envoyé etre festival jeudi
journaliste meme nul perte possibilité riche régions sainte seraient serais termes tuer
unité établissement anniversaire belles bruxelles café chat chiffres coin couleurs faudrait identité
intéressant lance largement martin mets moindre parcours parfaitement partage partis pont protéger
préfère remettre responsabilité scientifique somme sujets tirer titres vidéos violence voire élevé
aimé appeler attends beauté bleu buts champ conférence cuisine côtés danger député
foi football google intérêts lycée maisons mercredi milliards mourir objets opinion participer
personnage places planète québécois retard savent sexe situé tenu théorie verre actuelle
agence artiste artistes assurance autorité avions bus certainement citoyens clairement collection conscience
content croissance célèbre davantage distance détails entier exposition extrême figure imagine influence
lecture maman masse matchs moderne mur noire néanmoins pensée privée propriétaire propriété
quitter quotidien risques soldats triste tué twitter vert vide âme échange élu
énorme événements actes atteindre bizarre catégorie communes conseils contenu dommage découverte empire
entièrement espoir existence exploitation fonctions malheureusement mardi offrir prennent religieux rome réserve
section sent signifie sociales spectacle techniques algérie allons appareil auront britannique chargé
château crédit disant don découvert empêcher entretien furent gagne immédiatement incroyable jeunesse
liens machine militaires méthode naturel opérations revue rose règle salon silence sympa
traité univers venez vice vision écran acteurs augmentation auteurs bretagne bruit classement
conseiller docteur entend formes franchement génération héros mecs personnages pourraient raconte rappeler
reine rejoindre ressemble roman régulièrement star structure textes tiers voitures économiques écouter
étape ajouter avantage bataille boîte capital certes cheval client conséquences dangereux danse
documents défendre exercice françaises institut intervention locaux logique milliers monter ouverte palais
passant principalement proches reprendre revoir robert réaliser récemment savez sentiment soin statistiques
statut sélection sûrement tente types vivant web zones étrangers arts baisse besoins
candidats claude collège construire domicile efforts employés examen humaine max moteur officiel
ouvrage partager participation patron permettant possède pourrais principaux préparer rentre revenus réduction
réel réforme souvenir suit tenter test transports utile achat bordeaux bâtiment cerveau
civile commentaires concept disposition députés envoie fortement humains indépendance japon justement lancer
matériel montant nations nommé notes oublie paraît parles quatrième quitte réaction réduire
répond sentir sourire tourner van agir alcool amie arme autrement battre cartes
coût différent disponible fleurs iii indique intention jardin lac lorsqu'il marc minute
mondial obligé patrimoine pensez phase publiques rare soins sois supérieure séance séries
thomas urgence vécu you élève accepter agent agriculture allé améliorer attendant auto
cancer championnat chasse complet complexe concert constitution déclaration développer essaie forcément gérer
heureusement impact inscrit joie kilomètres laurent lesquels local michael métier nez obtenu
occupe pensé prises profiter présenté revanche sauver savais scolaire spécial totale troupes
trouvent télévision vieille événement accueil agents aimer aurai autorités bernard biens bordel
cadeau cent chefs colère condition conduit diverses dormir dépend eaux espèces excellent
ferait foutre hasard http importants jaune jolie jésus longueur minimum moments morte
musulmans numérique nécessaires permettent phrase pointe porté principale professionnel proposition publication secours
sommet systèmes électrique œil acheté acteur ajoute arabe assure augmenter bar blague
champion chute complète compétition crime croix description devraient difficultés dure dépenses efficace
essayé européens fiche garçon histoires interdit issue journalistes juifs mille pain paroles
pensais perd plans pouvons pratiques quelles quels repas résistance soutenir suivante terminé
vêtements échelle aimes appartient aéroport canal chier chiffre comte constitue contrairement défaut
enfance estime gare glace hommage humanité info intéresse logement maximum meilleures nice
piste plage policiers post pouvoirs procédure produire proximité précise prêts restent signé
station stratégie telles terres tourne volume voyez égalité élus boire chômage claire
clé comportement congrès critiques demeure discussion distribution division définition effort importantes langues
mandat montagne médecine net noirs nourriture pape parlent phénomène portant portée précédent
prête refuse rencontres reprise représentant répondu sale tenue toulouse œuvres amoureux animal
appartement bateau bilan blancs cabinet cap classes considéré demandes devenue disparu donnent
douleur décès démocratie emplois espagnol faim formule lait lancé lune marqué office
ordres peinture printemps profit programmes rencontré restaurant retourner rues scientifiques seine température
véhicule alain allemands andré apporter arrivent balle barre bibliothèque climat conflit difficulté
essentiel euro exception extrêmement for forêt frontière gratuit génie henri honte invité
islam locale menace mettent mobile mouvements occuper orange pauvres payé présentation présidentielle
quantité race rares reconnu
)");
    AddWords(latin, LR"(
réellement sarkozy solutions thème tours usine vincent aient ambiance anne annoncé aventure
blessé central contient daniel dessin duc décide déclaré défaite empêche erreurs finances
finit fous fédération huile inquiète israël james littérature messages min médecins métro
nation oeuvre penses placé proposé rapports relativement rivière robe réalisation réponses salaire
soeur toucher traduction tranquille trente vérifier écriture épreuve étoiles académie auparavant basse
black brésil chaleur commande commentaire concurrence conduite denis discuter doigts détail essaye
fit fruits haine heureuse humour informatique interne lesquelles légende magasin monte montré
organisé parfaite pensent plaît postes préféré rang recours reprises retrouvé réflexion sentiments
souvenirs tradition travailleurs veille verra vienne vive élément épouse établissements aiment alliance
apparemment arbre aspect attendu auquel bac bel composé conception décisions engagement ennemi
euh fonctionne fonctionnement impôt individus initiative inutile investissement maintenir maroc modèles naturelle
objectifs papa passion pourront professionnels profil proposer préparation record remplacer respecter richard
royal savait serai souviens sérieusement travaillé unités uns électricité apparaît avoue belge
blog canadien centaines champs changements chapitre circulation conduire considère conversation correspond coucher
crée devrais entends entraîneur essai financement gentil infos institutions japonais jugement limites
marcher monnaie murs nantes neige nucléaire peter pluie pote primaire promis reconnaissance
riches rythme syrie tue uni vélo échec amitié associations bain chances construit
conséquence dents devons dirais doux enceinte fans laissez langage lille légèrement mange
original pen perso philosophie plateau pouvant principales professionnelle quasi remise russes récupérer
réduit résidence salariés semblent située talent tombé tourisme traiter venait vendu venus
vrais étrangères apprend archives arrêtez bravo chansons commandant commercial convention couche couverture
dispose document domaines déteste empereur fier george grosses impôts italien lever mini
méthodes option orient patrick plantes policier promotion précis présents quitté remarque règlement
sacré scénario signes socialiste soyez spéciale surveillance tas technologie tort tournée trou
venue voies voisins voter véhicules étudiant affiche ajouté allemande apporte arabes arbres
cache caisse casse centres collectif compliqué condamné consiste couper effectivement essentiellement eut
excuse exprimer fermer hausse joli journaux judiciaire libération mairie manuel million ministres
officielle one organisme passent passée personnalité princesse progrès prouver puissant quartiers représentants
responsables retirer retourne reçoit réfléchir résumé suffisamment tire vaste voudrais youtube équilibre
accepte alexandre attente cercle cesse charges chiens connue courte dette doigt douce
douze démocratique exemples fenêtre former fournir frappe grève imaginer inde jusque meurtre
mises mélange normalement ombre personnelle pilote plat repris san servi surpris terrible
tres établir étage actualité agréable asie avancer avantages bienvenue bête catholique champions
chaussures chrétiens cible city devra donnée décider décrit endroits format génial installer
jambes lieutenant live lié locales magazine marchés nulle oeil olivier partenaire particuliers
patients performance plainte portable portrait prenez preuves rouges routes réussir rêves score
sors superbe tiré tournoi ventes viande vierge washington étrange antoine attitude balles
batterie chacune christ collaboration colonel commis composition contente convaincre copine courses devez
diffusion différente dirigeants emmanuel entière essence fondation guide immobilier impose imposer invite
jeter joseph liés normale nécessité officiellement ouvrages poisson populations posé propriétaires reconnaître
représentation régler simples spécialiste stage suppose tom touché usa vivent évident acquis
actif allais automne bloc chocolat collègues confirme extrait financière fixe foule fédéral
gay grèce guillaume hauts immense immeuble interview inverse lol longues léger machines
maladies ordinateur outils pouvais principes précisément prépare pub pêche rarement recettes rentrée
souci soumis sports séjour taxe transfert turquie vigueur voient voile zéro allant
apple aurez banques billets calcul caractéristiques chevaux choc civil clés connaissent disque
décret désir déterminer enlever entraînement expériences fabrication fermé garçons georges harry lourd
mener micro mont morale niveaux obligation officier poche prenant prénom regardé rock
réelle solide tentative vallée égard émissions accepté agricole appliquer attaquer autorisation bases
circuit courir débats déclare déjeuner délai efficacité employé ennemis experts fan feuilles
idéal individu intelligence loire luc mention mettant née offert organiser partenaires pause
portent propositions quart remis resté ridicule réputation secondaire seules soucis studio sucre
sénat tenté trafic utilisateurs venant violences voisin échanges électeurs étudier affirme angle
appui attaques auras berlin big billet bière bâtiments cacher chère clubs compétences
coupable culturel cérémonie debout disais drogue découvre détruire enfer européennes frontières gardien
genève geste jack juger jusqu'en majeur meurt mène notion pardon participé possibles
poursuivre pousse raconter relève règne récit salles sommeil suicide tome traces tâche
ultra établi accueillir alpes associé atelier automobile charte christian cinquième circonstances communautés
connaissances conserver deviennent donnant définitivement démarche foot gouverneur gratuitement incendie interprétation journées
juges julien juridique leader love luxe man manifestation manifestations marques moral multiples
municipal noter parlant particulière plait positif procureur prof pré pétrole repose show
simon siècles strasbourg suivantes traite utilisés vague abus active aise anciennes appareils
bat citoyen commissaire compagnies convient coopération degré disponibles dite drapeau détruit eric
essais franc fuite gamme institution invités lunettes messieurs mine moscou news obligatoire
paradis potentiel pousser remarqué repos reprend royale sec semblait sondage standard trouvait
trésor électronique évidence alerte architecture baiser bourse chambres comparaison conneries connus coûte
crimes cycle destination dossiers douche explication exécution falloir fausse fonctionnaires formé fortes
franco fêtes henry inscription ira libres lèvres madrid mail montrent offres oiseaux
oreilles organisations outil paiement parisien parlait poissons profite profondeur précédente publicité publiée
puisqu'il queue quinze refusé rejoint religieuse représentent régional résoudre réussite sexy situations
souris sûre termine tests tir tonnes traduit témoin témoins utilisée échapper achète
adultes alimentation apparition armées arrondissement artistique ballon bio branche caméra chercheurs combats
conclusion contrats contrôler corse couronne curieux dialogue dispositif découvrez engagé etait excellente
facteurs fameux feront fillon financier grec habite historiques humaines ingénieur laboratoire laissant
lancement larmes libéral liquide lot lutter légère manqué matières mauvaises montpellier médicaments
occupé olympique patient paye pensées positions prime prévenir puissent pur remplir rupture
secrets ski solidarité sombre suivants suivent supporter supprimer temple territoires transition têtes
vies voyons îles amélioration ange augmente australie bleus bouger bouteille catherine catégories
considérer corée cou critères croyez destiné directe disons dizaines développé engager favorable
feuille folle forts fortune horreur indiqué installé introduction jure liées logements magasins
manche miss montage montagnes montée morceau morceaux navire océan perspective piscine poursuit
pouvaient présidence rappel rapporte restera reviens résolution saisons signature street symbole tension
thèse troubles trouvez utilisant ventre virus voler écrivain équivalent abri accompagné accusé
adopté appels bureaux business
)");
    AddWords(latin, LR"(
cellules christophe combattre commencent coté couvert culte culturelle difficiles digne disparition dépôt
faisaient fidèle graves hâte industriel installation internationales intégration job jury lis los
lâche lève missions médaille ménage odeur participe peuples pitié plante portugal poésie
priorité probable ramener refus rendent richesse révèle sachant sensible souffle soutient totalité
trump vise with éditions actrice aides aimez arc assuré attendent balance blessés
causes charlie classiques comédie corruption croient crème degrés demandent dispositions extension fins
folie forum féminin garantie honnête hypothèse industrielle indépendant licence manquer mexique naturellement
normes oreille parallèle profondément provinces précision prêtre pure raté regrette rennes roy
réalisée salaires sexuelle sportif spécialement spécifique structures technologies toit voté yves écart
actifs adulte anglaise applique assis battu chemins chronique connait cons contribution copie
cultures dessins destruction devaient diplôme enregistrement envoi espaces espérer existent extraordinaire faibles
financiers fondé foyer frappé fruit guy horrible humeur immigration inconnu innovation jouent
littéraire longs magique maintien malades marrant maîtrise mécanique pars participants paru permettra
populaires publier pute remarquer remonter renseignements restauration romain réalise sable sarah sel
supplémentaires suprême syndicat sérieuse terminer toile tourné transformation témoignage vainqueur vues énormément
étoile évaluation évêque abandonné adaptation adjoint agissait alex appelée avenue axe boite
calendrier canadienne champagne consacré convaincu conçu cousin différences drame durable dynamique déplacement
expert fallu fermeture fondateur frank future galerie indice interdiction iran major mines
nécessairement organismes organisée paie papiers pascal physiques pierres pis placer plaque pop
privés profond qualités refaire réactions réalisateur rédaction sauvage scènes secteurs seuil signer
solo supplémentaire team trace vins visible visiter voyages voyant épisodes abandonner accent
animation annoncer aspects attirer bassin basé boutique canon carré carrément casser chapeau
chris col courrier créée côtes destin discussions diversité dizaine déchets dépasse engage
fout frédéric hyper intermédiaire intéressé logiciel loup marge maurice monaco médical métiers
oncle parlementaire personnellement poète préciser rends réfugiés stop stress travaillent utilisent villages
visant voulons élevée équipement accéder aille alliés amoureuse apprentissage assistance atmosphère attentat
barcelone bombe cadeaux cadres capables charme cite com commerciale comporte copain coûts
dimension dingue discipline défi effectuer expliqué facteur gagnant gouvernements hautes hey identifier
intelligent italienne justifier kim leçon limiter liée mac majeure maria marre mit
mystère méchant nationales opposé orientation originale origines paquet passes paysage pertes pistes
pleurer potes prisonniers prouve provence présidente pôle quasiment recette reconnaît red remonte
représenter retrait roger réception soldat victor visiteurs étions amende amener aménagement américaines
applications atlantique atteinte autonomie autoroute campagnes capacités chanter chanteur chers chevalier commandes
communiqué constater continent destinée diable dirige dise disparaître départements faisons ferais fleur
francs free fusion gris juif lecteur luxembourg marins matériaux milieux militants modernes
motif métal météo naturelles obligations obtient oubliez ouvriers passés pauvreté possession pratiquement
provenant prévue refuser remplacement remporté retenir répartition sache scandale sncf suède taper
terrains terrorisme terroristes thé titulaire tunisie verts video vivement équipage étrangère êtres
absolue adam adversaire aidé albert all apres associés audience autriche canadiens censé
citer composée comprennent conflits conséquent contenant correspondant dates design documentaire enregistré explosion
fac faculté faisais fiscale fondée formations gorge guerres généraux ignore indispensable intéressante
investir joyeux magie modifier médicale nationaux nettement nuits open ordinaire paire personnels
pleins pologne poursuite prit promesse registre relative rempli serez servent sortant souffrir
soutenu suivez suppression tournage transformer trompe val voila voyageurs écrits émotions étapes
accords alimentaire annuel apparence autrefois bill bob bruno bénéfice chaînes cherché clinique
communiste concentration connaissez couteau dieux doucement dérange ferai file fleuve gras générations
gérard hockey inscrire instruments internationaux intervenir intégrer intérieure lecteurs liaison limité mangé
marketing migrants miroir officiers organise paraître partenariat performances plateforme procédé propriétés préfecture
préfet présentent renforcer rené respecte rhône référendum régionale réservé sensation support syndicats
séparation vend verte victoires voudrait écrite électriques élevés émotion étonnant acquisition africains
agricoles amateurs apprécier arrivés attendais avocats bouge chargée cherchent choisis collective collègue
constate couples couvre croyais dominique dommages défend désert déçu enjeux enseigne esprits
feux frapper gardes gilles gloire héritage implique industriels inférieur instruction jugé julie
jus kevin latin limitée livraison lorsqu'on maillot mario mark marquer mettez moto
oiseau olympiques onze parisienne parlez plastique plate privées prière producteurs profession profonde
pseudo recrutement religieuses remplacé réponds réunis salope sauter signal sièges sortent souffre
tableaux thierry toilettes tony tués unies universités villa volant ère éditeur accessible
age ali ambassadeur autorisé caché carbone cellule chantier chapelle chinoise civils communications
comparer connard conseillers conservateur constituent descendre devoirs dira due duo effectué entraîne
estimé exclusivement familiale fixé flics forcé fédérale gamin global générales hop horizon
hésite inspiré intitulé iphone joe maritime mignon nan normandie négociations parisiens passait
pensait prochaines précieux quelconque rayon saisir scolaires semblant similaire stars steve subir
terroriste tester transmission témoignages universitaire vertu wow écris équipements évoque accompagne accompagner
adopter adoption apprécie assister aveugle baisser best beurre biais blessure boucle bulletin
candidature catalogue chant coach consommateurs del der devais diriger dîner essayez excuses
favoriser fiction finance financer fine flotte forcer froide fromage guère ile incapable
installations inter investissements issus jette jusqu'ici laissent lion marin marié masque massif
mentionné milan monté moteurs musulman navires nomination observer occupation opéra ose partisans
peintre personnelles pot présentée racisme remercie récente répète sage savons session sophie
sortes souffrance supporters tarifs tempête tennis violent voulaient épreuves abbé acier adapté
allée amateur amené angeles appartenant appellent apporté argument automatique cardinal chante chaude
communiquer consulter coupé définir enseignants entré exemplaires fantastique fenêtres game géant indépendante
islamique libertés légitime mensonge mike ontario orléans out partagé perdue personnalités positive
producteur précédemment prévention périodes real rentré reportage restes rio seras solaire sorties
subi sénateur tapis taxes traités trouves viol accueille adapter affronter africain africaine
ailes alsace arbitre arguments arthur attendait bandes banlieue blessures bleue bonus bouffe
bénéfices camion camps ceinture cents charbon chats chrétien compétence confirmé conférences conseille
considérée constitué couvrir dan donnez dons décédé déplacer déposer développe entraîner environs
express exprime flux fréquence instrument ivoire lumières législatives légumes maîtres mineurs minuit
motifs nationalité nourrir poussé prendra progressivement préparé prévoit relais relever rond ronde
références seins situe stations succession thèmes tiennent trains ump vaisseau valls visiblement
volontaire voyager william économies églises étudié accidents administratif administrative admis analyses argentine
ateliers augmenté avouer basée bateaux bijoux boulevard britanniques bénéficier casque chaise commandement
concerts conducteur confirmer conservation
)");
    AddWords(latin, LR"(
couilles dames devenus dimensions douceur débuts décennies emplacement exact exécutif forment four
fourni foutu francophone haha https ingénieurs inscrits inspiration king libéraux livrer mariée
menaces mené métropole napoléon noires observation ondes opinions pacifique parent park patience
piano possibilités publiés quarante quête restant riz récompense réformes réserves sauce scrutin
spécialistes stable suivie tabac tendances terminée time tissu trône uniforme variété windows
world énergétique éthique alternative amène android annuelle attendez attentats baie bains basket
benoît bible californie carton catholiques chauffeur chimie cinquante comté congo continuent correctement
crédits diminuer dirigé distinction dégâts dépasser excellence exceptionnel exercer fautes fidèles financières
forêts golf grenoble gère habitudes habituellement hugo incident irak jules justin lentement
littéralement légale marcel mary municipalité mères navigation norme oblige observe occident onu
opportunité parait partant parvenir passagers passera photographe plaindre poitrine poudre professeurs prétexte
qualifié raisonnable rassemblement recueil remarquable remercier respectivement ressort retrouvent retrouvez rive rois
réagir sam smith sons stupide symptômes tape tenant tombée touristes traverser tromper
urbain utilisateur utilisées volumes âgé électorale acide adversaires agression allaient appelait appelés
attaché aussitôt auxquels belges bite bonsoir box caractères chrétienne cités conformément cote
créateur diffusé donnera dose débit défenseur effectif entourage explications expédition faciliter fatigue
forfait formidable fraude fumer gratuite inférieure inspecteur intentions irlande italiens jardins joint
laval leçons listes marier master mentir menée merveilleux mince misère nancy naturels
négatif ours ouverts permanente pollution portait poulet programmation promesses provoquer publications recul
regardant remet responsabilités restait réveille sacs satisfait scott secondaires serveur signaler sixième
suffisant survie sœurs taxi traditionnelle trait traverse tribune trouble veuillez vieilles élite
éventuellement abandon abonnés accorde ambition anges appuie attaqué aube aventures blanches bouton
bronze calais cannes catastrophe chair cherchez clan clip collectivités compromis compréhension conclusions
diamètre dénonce exister facture façons félicitations habitant lee maternelle modification numéros néo
offrent parts poil poutine prenne prie précédentes précédents présentes publie québécoise rage
remporter répéter semi serge souveraineté statistique séances tva universel utiles utilité vocation
voisine égal accorder achats actuelles admettre affirmer afp apparaître apprécié assumer bail
banc bosser chanteuse chimiques civilisation colonne commerciaux constamment constante craint crier criminel
césar danser devront domination dvd déclarations dépression existait exposé fesses genres girl
gosse graphique gâteau indépendants infrastructures intellectuelle intense joindre las libérer malheur mali
manifestants marne marquée mathieu mien miracle modifications motivation noble optique ouvertes photographie
plafond pomme porno procéder progression proportion présentant recommande rendus rouen roues rêver
stéphane suspect talents toronto trajet trouvera ultime veste viendra vingtaine vols écologique
éliminer épaule évoluer actuels agriculteurs appuyer armé baby baise bancaire bertrand boss
boy caroline centrales climatique colle commerciales complexes conclure conserve contacts contemporain dictionnaire
disney durer décor dédié délégation démission dénoncer ecole enlève entouré escalier externe
faiblesse fierté fournit gardé globale grace indien informer jeanne management manager modes
musicale méditerranée oppose options ordonnance originaire parking parlais permanence pilotes pommes ponts
portugais poule pourrez promouvoir propagande protège préserver puissante quai quotidienne raciste raymond
retenu retire robot romans roue récent régulière résume réunions rôles socialistes sondages
soudain stratégique tirage tube var versailles visites volé votes voyait xavier épargne
abonnement accusation aile aimait ampleur apparaissent arrivera attire barbe blonde bloqué boule
calmer camarades cassé chicago choisit clientèle conclu conquête consultation costume crâne curiosité
célibataire descente distingue doc duquel dépit employeur excès failli fausses fontaine fuir
fumée féminine genoux guitare habitation hall hôpitaux impressionnant instance interdire internes jones
jérôme livré location logo lâcher manifeste mathématiques menu monuments moyennes mécanisme occidentale
parfum passages phrases pires polémique procédures prévoir pyrénées qualification rendement rivières réduite
républicains révolutionnaire serre sexuel sms soigner soirées spécifiques stabilité statue suggère traitements
usines vapeur vendeur épée abandonne aie anna arabie architecte assurances bol centaine
coalition collections combinaison concentrer connaissais contacter conte couches cris culturelles diagnostic didier
dirai doutes dragon découvertes décrire démontrer esclaves espagnole fabrique familial fatigué fermée
figaro flash futurs gain gestes grandi gêne imagination introduit inventé issu jambe
jeté jusqu'aux jérusalem louise lourde légal législation manquent ment mesurer metz monument
municipale musiciens nés pile placée prenait prestation profs promet prononcé provisoire prévenu
psychologique purement représenté retiré roche réalisés réveiller satisfaction sauvé similaires smartphone souligne
spectacles spéciales surveiller sébastien séparer tarif trous ukraine unes urbaine volontaires vraies
époux évaluer alimentaires altitude amuser animé anonyme arrestation arrêtés assise attentes automatiquement
benjamin bloquer bosse brut caméras cardiaque carrefour cessé citation codes confort congé
connaissait conservé contraintes cuir câble destinés directrice dirigeant donald dépassé dépense déposé
encourager exige exigences fonctionner gosses herbe industries intervient intéresser invitation jazz lancée
lorraine lorsqu'elle malheureux masculin microsoft mobiles modifié monstre netflix obama orchestre pattes
pleinement pompiers productions racines ray remplace romaine romantique rugby senti sexuelles soupe
spécialisé survivre symbolique synthèse tokyo tournant traditionnel vagues versions vivants accordé accuse
acquérir aperçu assistant autonome baron barrage brillant béton camille canard case cathédrale
causé cave changent chérie cirque commander compagnon comportements comprenant confusion contribuer contribué
copains courts dignité diminution délit désigne encontre enquêtes esthétique extraits figures ford
francophones french garantir germain identique indiens individuelle isabelle johnny league levée libéré
lorsqu'ils louer marchand maréchal mentale mentionne meubles mienne montrant médiatique mépris nomme
panne panneaux philosophe play prestations prononcer provoque présentés ramène rapides relatif relatives
religions rendue reproche reproduction rigueur robin roses régionales réparer républicain satisfaire sauvages
sensibles sols sonne spécialisée spéciaux supérieurs suspension sénégal tenait tendre troupe universelle
étend œufs agences alice annonces asile assaut attaquant avancée bourgeois bourgogne canton
chimique colombie communs condamnation connexion connues consacrée courants crainte demandant divorce donna
doublé dramatique déclarer délire démonstration déroule désigné espagnols espoirs espérons expansion extérieure
facilité finis fiscal foie gaulle ignorer imaginaire intensité intégré laver lucas majesté
maritimes musulmane mémoires observations off oscar panique passées perception permanent physiquement pique
placés plats proposent protocole préférence psg raconté rangs renault renseignement restée roule
rouler roux réussit soixante stock susceptibles sévère sûreté tentatives touristique traditions variable
vendus vengeance vif vus your écologie édifice établie établit évite absolu afficher
aimais amazon anglo appart arsenal avancé bouteilles brown bébés cameroun canapé chiant
cimetière comptait connaitre considérés constaté constituer constructeur dangereuse demandez devint district défauts
déficit démocrate désigner entrées etienne exceptionnelle exercices expertise fauteuil fragile from gabriel
garage gravité géographique hamon hitler hélas illustre immeubles inclus interventions junior largeur
latine lord malin miel
)");
    AddWords(latin, LR"(
that this was are have not his they can will just like
about what has when more were who had it's their there her
which get been would she people how don't some also them now
other i'm its our than good only after first him into know
see two make over think any then could back these want because
well said way most much very where even should may here need
really did right work year years being day too going before why
made still take got many never those life say down great through
you're last that's while such home look something use can't same used
both every come state three around between always better find help high
little old since another does own things under during i've thing give
house school again next each without against didn't found must feel sure
ever family keep might please put money someone away left number days
name night until company doing few he's let called different having set
thought done however getting god government group looking women care start system
times already anything nothing person today enough everything full making read there's
told yet bad doesn't hard mean once tell including music power seen
states water based believe call head men small took white came far
side though try went yes actually american later less line order party
run says country season shit thank children everyone general they're trying united
using area following law makes together war whole five kind maybe per
president story working games health hope least means within able book early
friends i'll thanks young ago others talk fact given guys half hand
isn't level mind often single become body coming control death food hours
pay problem south true we're almost fuck history known lost research room
several started taking university win wrong along anyone else matter pretty remember
bit friend hit needs playing probably saying understand yeah class close comes
i'd idea looks past wanted happy human members months move series wait
woman ask community data late leave north saw special watch won't either
fucking light low morning short stay taken buy deal rather reason report
soon third turn whether among check development form further heart myself yourself
act although asked child fire fun living media phone players behind building
easy gonna market near political quite talking west works according available education
kids list ready sometimes wasn't bring college current example experience heard london
meet program father march process she's song study word across clear gave
gets himself month outside self students words board cost cut field held
instead mother road seems thinking town wants department energy fight hear played
price rest results running shows space summer term wife america beautiful goes
killed land project sex shot strong you'll account especially eyes include june
period similar above common died happened knew lead likely military perfect personal
security share what's won april center county dead english happen hold industry
inside issues online player private problems return rights sense view weeks break
british companies event higher hour member middle needed present result sorry takes
training wish wouldn't answer finally girls gold gone guess interest july learn
policy society added alone average bank brought church east hands hot let's
longer medical movie press received role themselves tried worked worth areas became
books director exactly giving ground meeting provide relationship september sound usually value
evidence follow lives official rate reading round save stand stuff tax whatever
amount blue countries drive eat fall fast federal feeling felt green model
picture size step trust you've changes england forward groups key mom paid
range review trade upon various brother cannot character chief cup hate haven't
led looked lower natural october property quality send amazing august blood china
complete dog economic hell involved itself language november oil related serious terms
title add attack born couldn't damn decided decision enjoy entire january kill
perhaps poor release technology turned website written choice considered council cover currently
door election european events financial foreign hair increase legal lose pick seem
seven sign simply staff walk bed began built career changed crazy daily
daughter december die difficult hospital knows loss modern ones paper popular published
safe starting systems voice whose writing army australia earth forget goal huge
listen okay practice rules sea sir success towards waiting ways access aren't
below created deep followed missing offer pass professional released risk schools sleep
ten truth ball build card cases dark india minister percent piece products
recent seeing straight visit wall wanna we've wrote allowed boys february gives
growth included married officer response river shall speak specific tonight write century
cold create effect eight except eye funny limited moving network peace provided
recently required sales spent store student tomorrow track watching weight addition ahead
allow beat chinese committee conference difference expect gas island moved potential pressure
russian text treatment western ass beginning california campaign certainly completely credit cross
described despite female focus husband ice individual interesting join kept leading loved
miles nearly particular previous quickly region reported speed travel consider drop fair
feet jesus kid link throughout welcome absolutely additional beyond earlier extra immediately
jobs leaving numbers quick sell significant studies unless winning agree clean computer
episode favorite income levels movement posted safety scene sold sounds spend statement
sun teams ability announced asking calling continued costs definitely designed expected friday
gun happens heavy includes knowledge particularly search subject wide author claim dad
developed fear generally german goals gotta hotel interested judge lady letter lines
material named nobody opportunity pre product regular secretary sister stories unit workers
annual anymore battle brain contract degree families features finished floor growing hurt
insurance majority meant opening physical reach rule seriously stupid successful approach australian
biggest dance defense independent none reasons russia ship weekend wonder worst africa
awesome band beach cash clearly compared ended fighting lack latest learning multiple
older operation organization passed pictures protect senior spring sunday telling wear activities
address analysis anyway bought calls choose christmas color competition details dream easily
finish here's increased indian
)");
    AddWords(latin, LR"(
literally luck marriage names necessary resources rich skin speaking supposed sweet thus
touch yesterday caught closed congress damage directly disease doctor doubt drink driving
established feels fish germany glad greater grow largest notice overall planning professor
programs records reports shown sit trip associated basic captain carry cars effective
effects explain fully highly holding japan laws male mrs plant reality spot
texas we'll winter worse advice agreement ain't award block broken caused challenge
characters equipment eventually helped holy killing lived lots otherwise prices primary purpose
rates responsible shop showing sick teacher theory uses agency avoid camera catch
cell coast comments drug economy environment executive mass meaning nine officers operations
politics produced ran saturday status therefore trial truly weather activity app claims
coffee complex evening flight freedom heat highest library located murder offered putting
queen seconds showed sitting standing walking accept actual appear attempt broke channel
eating exchange fat fell finding glass learned losing northern opened placed powerful
prior reached receive religious ride screen serve signed slow species speech traffic
tree wearing who's whom wonderful agreed airport animals appears begin benefits bottom
cities demand engine everybody famous ideas investment keeping lie partner plays raised
runs sad songs southern square stopped traditional twice wind worry americans appeared
becomes brand count covered critical digital forced fourth fresh lake mental mentioned
missed mostly mouth owner previously realize remain scale separate smart starts throw
totally views wedding you'd acting african arms benefit click estate failed faith
fashion feature fund generation hearing hill larger metal mid profile pull push
returned seat seemed sexual shouldn't target understanding apply authority basis becoming draw
dude employees enter follows foundation individuals japanese leaders memory projects ring rise
selling served silver soul spread supply waste weird adult apparently artist chairman
edition engineering grade happening healthy institute method monday obviously provides remains senate
smaller somebody stone strength users wild window winner arrived bag bet cast
continues correct dangerous extremely firm greatest handle improve indeed leaves movies negative
prevent removed spirit television till videos advantage apart aware cat customers decide
dinner eastern fifth function gift helping herself items materials nor produce progress
proud require shooting shut standards tells thinks wood background birth bridge carried
completed copy dear dogs drugs garden host housing inc israel labor leadership
length lucky neither onto possibly prove setting skills software thousands tough units
alive birthday bitch cards changing connection dress easier fellow florida horse knowing
liked magic managed map owned request stick they've turns vehicle wake aid
beauty believed billion busy buying cells concerned corner criminal cultural develop driver
ends existing farm fix fly investigation mexico operating paying presented raise responsibility
roll slightly suggest technical thoughts treat variety weapons yours youth appreciate bigger
breaking discovered dry edge evil excited forever funds helps injury iron lovely
mad models offers ordered parliament prepared reference somewhere stated strategy teachers wine
accounts arm bay closer core democratic dropped exist forms guard honest issued
joined lies likes medicine mountain nuclear orders presence reaction reduce shoot sides
solid spanish steps taste tea victory afternoon britain citizens classic clothes decisions
electric emergency entered entirely facts failure flat fuel hello houses ill initial
introduced johnson kick links massive matters pair picked pieces plane plenty proper
providing quarter regional shape sky teaching toward transfer upper useful valley watched
willing advanced anywhere awards bear boat bringing capacity cheap climate communities drinking
duty fantastic feelings flying governor hasn't hundred industrial mix museum path plants
policies promise proposed purchase rain remove signs spending steel supporting they'll tired
treated turning warm afraid beer border canadian command crew crowd dating dick
elements enemy ensure environmental filled fixed forest intended labour limit moon ocean
powers proof republican soldiers wins women's appearance asian attorney banks behavior bodies
brothers buildings creating debt domestic expensive grew historical homes honestly honor jump
launch listed native noted originally planned sets suddenly supreme survey tech trees
update user writer yellow younger ancient attacks combined connected contains download email
ending exercise flow formed girlfriend hero illegal increasing joke loan methods officials
people's performed planet relationships scotland selected shared shopping soft stuck sugar suggested
supported surprised taught weren't accepted adding affairs allows appeal applied appropriate artists
boston confirmed device drama entry era factor feed golden grant grown heads
hoping keeps lawyer legs lying measures mistake muslim organizations platform pool pulled
regarding requires saved schedule scientific shoes smoke squad teach testing values walked
williams abuse angry businesses candidate comfortable concern developing discuss elections emotional everywhere
facilities falling fox guns hole holiday interests internal ireland italian italy jersey
laugh leg letters liberal listening loves lunch milk pack payment perform recorded
relatively sector sharing snow storm streets strike sub weak actor advance apartment
asia chain chapter committed confidence cook cute equal fake focused hits identity
journey kitchen korea leads maintain measure numerous owners posts properties quiet revealed
specifically split task taylor twenty urban acts affected aircraft approved approximately arrested
claimed conflict considering corporate debate determined escape extended factors faster fault fill
flowers friendly ladies lay lights mixed properly reduced requirements residents revenue sat
secure smile strange temperature thousand troops truck authorities basically besides bird blame
bowl chicken collected context coverage determine display dying elected examples experienced falls
false fired forgot funding identified incredible inspired launched meat ministry neck noticed
novel obvious passing remaining scored shirt shots slowly stadium stores surgery trading
tuesday whenever worried zero allowing begins charged cream crisis delivered editor estimated
giant jail jim kingdom literature mayor minor opposite ourselves remained selection serving
stream struggle talked theme thursday tiny typically unfortunately usual vehicles virginia voted
voting walls wave alcohol assembly breakfast bright brings carrying chosen combination conservative
customer cutting desire destroyed draft drunk essential fail familiar finds granted guilty
humans hundreds improved jewish largely laughing markets medium ohio opportunities papers perfectly
recommend referred relevant seek sending spoke stands talks ticket unable upset wing
world's answers birds bomb creative dealing directed educational entertainment extreme facility fields
goods hang holds mainly newspaper offering painting republic reserve returns row salt
scared scottish shares statistics switch territory threat tickets wales adults affect appointed
armed aside bell blow
)");
    AddWords(latin, LR"(
bond boyfriend careful circumstances concerns controlled corporation cry deals delivery deserve devices
dollar dreams empty enjoyed explained faces folks fucked gender kinda matches mile
motion moves nick pacific prize realized reasonable receiving register resolution rural ryan
saving sees singing spain tools typical universe warning wars wednesday admit branch
brazil conducted decades dedicated definition drawing favor flag frame guest heaven independence
it'll jackson kiss load plot possibility random recovery rent replace represent reviews
scenes seeking senator sentence teeth tips trained understood academic academy accurate achieve
afford andrew assume bbc bottle bunch category cheese chemical clinton competitive detail
diet favourite harder he'd index item lane mess navy normally occurred personally
pleasure prefer representative scheme shift stood storage tank tend tight transportation ultimately
unlike weekly yard anybody assets basketball button candidates consumer counter creation crown
crying defined depending depression describe drivers employment exclusive frequently hopefully identify laid
latter manufacturing mining object partners pattern performing pregnant promote revolution rooms severe
sleeping tool tournament turkey victim victims arrest ban brilliant carbon catholic circle
crash declared deliver depth deputy dirty doctors earned electronic error experiences factory
headed interior joy legislation maintenance manner mate matt nearby noise origin pakistan
panel personality practices prepare relief replaced resistance retail rice roads roof shame
ships somewhat staying stronger surely tip updated writers absolute advertising agencies baseball
bathroom cable calm championship checked constant degrees democrats doors driven dumb exciting
he'll heavily hide irish linked manage michigan multi nfl politicians print quit
refused reporting sight significantly sing soviet weapon wet widely worldwide ages anniversary
attractive bike broad burn cake causing closely constantly contest deaths depends drawn
fees francisco hardly hat height hidden hong invited letting loud manchester motor
officially peak portion pounds princess protein puts raw reform regions represented respond
retirement sample seats secondary solar somehow stayed suffering sydney today's tries ultimate
unknown wilson wondering attached attacked automatically balls battery bills blind breath brief
carolina chest conduct debut decade destroy differences edward engaged expressed external fantasy
grab hollywood immediate license paint pilot pink presidential recognize recognized registered regularly
representatives rising seasons shipping singer smoking steam suffered survive tall thats theatre
therapy witness adopted aim campus childhood clinical comedy comparison covers defeat defence
democracy detailed entitled exposed fed fee injured jan jordan kinds lets loans
lock musical nose objects opposed organized plastic protected purposes quote recording statements
swear tie tim trend valuable wealth wise yards aged approval attempts bread
burning contain dancing eggs employee engineer equivalent facing fairly fingers founded functions
gang graduate greek hanging inner islands lift marked memories miller monthly mountains
neighborhood operate outstanding permission porn racing recommended regulations reply republicans rid scientists
shoulder shower stephen tower visited visual wheel zealand achieved admitted appointment authors
barely bush celebrate challenges chocolate coal colour contemporary criticism davis dna effectively
extensive faced filed fought gained gallery highway historic hunt improvement inch initially
kong korean marks monster obtained olympic philosophy pride promised repeat returning riding
rough santa settlement smell sought speaker studied suggests surrounding tone topic universal
vast visitors wanting consistent continuing earn exists finger grey guitar heading howard
involving lewis meal meanwhile meetings naturally necessarily offices pants partnership payments percentage
pocket practical primarily proved rape regardless represents rescue resulting rush sessions sharp
soccer supplies symptoms temporary tested trick attended audio bone brian bullshit chamber
chart children's clothing complicated confused consequences defend divided elizabeth everyday extent fishing
gap gate gotten harm healthcare household impressive jews joining killer lesson limits
loving ltd managers membership miami mirror mount nights occur proposal purchased recognition
reputation rolling shortly strongly tears thin tied accused adventure argue assessment atmosphere
awful bedroom belief bound breaks carefully cats ceo choices closing cloud colorado
colors contrast drew egg element elsewhere establish files founder gear georgia hills
hip hitting increases infrastructure jason locations loose men's offensive package pointed poverty
processes processing qualified railway reaching ridiculous sensitive server shock soldier superior thick
threw tons voters wash acid actress alan alongside angel anxiety babies bars
castle charity compare contained cooking covering curious directors discovery discussed duke egypt
encourage enforcement featuring finals formal formula governments gray gross horses hungry informed
innocent jeff losses luke math minds mistakes mystery networks olympics palace penalty
pet phones photography producing protest rating refer respectively scheduled select silent spoken
successfully suffer tracks trail uncle unusual waters woods arrival asks assault awareness
badly bath captured chase components concrete dave deeply expectations explanation exposure featured
guarantee happiness harris hearts ideal illinois injuries islamic jimmy kelly legend mood
muscle muslims picking pleased procedure producer pushing rank replacement retired roles sand
savings settled shadow singles tag thread victoria visiting wage we'd wings andy
bags beating believes blocks boring checking clock commissioner commitment confident containing copies
custom denied desk drinks ear electricity episodes farmers fbi grounds gym helpful
horror iraq label liverpool locked naked opens output persons pitch pizza plain
pushed raising rear reveal romantic scores sisters speaks stages strategic swimming welfare
winners wire worker afterwards alright anger assist attempted behalf belt capture centers
ceremony comic cops cuts dallas designer diamond disappointed dressed economics efficient electrical
employed enjoying entering essentially establishment expecting explains flower ghost guests handed houston
hunting jane judges kit lab languages maps morgan moscow nervous newly odd
ordinary participate philadelphia prayer principles racist rarely references skill soil solve stomach
struck studying suck supports trash ugly vegas walker whoever amounts anthony banned
boost comfort controls crack deck demands dies dramatic dust dutch engineers evolution
foods hired illness kings knife lately lowest memorial mexican minority mum patterns
presents priority rail readers remote repair root steal stolen telephone tho titles
trans ups whereas abandoned acquired actors alexander annoying bid bro buddy buried
butter cares columbia confirm congratulations contracts convinced crap crystal dean decent decline
delay describes desert downtown elite enemies forgotten forth gods hadn't hire hopes
insane installed israeli landing layer managing marry nah nowhere nurse obtain organic
ownership pennsylvania poetry pray printed recall sake sheet signing smooth spiritual stops
string sudden sweden syria throwing thrown vacation abroad arab assigned associate assumed
atlantic bench bother broadcast bye cambridge citizen cleaning compete consists consumers contributed
cricket critics damaged disaster
)");
    AddWords(latin, LR"(
discover entrance equally fallen figured fitness francis friendship gary handling idiot keys
lawyers lifetime liquid makeup medal mortgage narrative narrow nba observed occasionally one's
pan physics posting potentially reduction reflect researchers resource ross seattle serves shell
silly subsequent they'd towns translation yep adds allen amendment arizona belong bishop
channels clark commonly connect defensive designs efficiency enterprise experiment feb females findings
firms gifts grass hence increasingly incredibly jay journalist kicked lessons lists maintained
mill oxford pace passenger pope races rapid regulation resident rocks shaped sixth
spin styles subjects sucks suitable thirty valid vital whilst year's alleged atlanta
bands christians collect cop creek currency emotions exhibition fraud funeral genuine god's
gordon honey honour hook hunter immigrants improving instructions introduce kansas lands legacy
log matthew merely monitor mother's nov phil prisoners programming publishing ratio regret
rejected remind resort resulted reverse routine scary seed settle sin spell summary
survival sword tongue ward waves wayne achievement anderson argued asleep austin automatic
begun behaviour coat comprehensive consent daddy diego diseases drove ears extraordinary fate
frequency gaming gene glory headquarters heritage interviews juice landscape logic meets melbourne
objective privacy procedures profits reducing representing residence roughly salary scoring script searching
sections strip surrounded threatened transferred universities walter wisconsin would've writes ambassador ann
apps awarded banking breast cant carter chelsea chemistry concluded consumption cotton crossed
detroit discount dozen engines epic exit expand fancy gorgeous grateful heroes holes
inches indicate input josh knock leather lips luxury lyrics manufacturers masters movements
oct operated ought outcome painted poll preferred pulling ranked referring removal rep
reporter risks rob screaming sequence singapore stretch tear terrorist theater ties twelve
virgin voices wishes wolf agricultural asshole ate athletes bears blues boxes bruce
bull cameras commonwealth contribute contributions delicious deny deserves ease extend fame flood
generated genetic glasses impressed indicated investors involves kate kills liberty man's ministers
monitoring occurs passengers photographs principle producers progressive punishment rally rapidly reader representation
restaurants reveals roots samples shops sum swing tail texts twin upcoming veterans
alert arena aug billy boom boots brave claiming column commit compensation computers
constitutional crossing defending density difficulty dropping drops elementary ethnic expenses fleet foster
fuckin fundamental gen genius greatly guidance hospitals infection instagram iowa jokes knee
mechanical nigeria parks periods precious pregnancy premium preparing pretend priest prominent proven
radical remembered requested residential reward rings russell satellite shake shore spots stats
struggling substantial teen temperatures trap uniform wildlife wooden ads aggressive answered apparent
bang blast bones brands centuries communist complaint component connections cure desperate diversity
duties encouraged eve faculty feedback fighter frozen guards hiding humanity ian invest
jacket legislative listing manual mothers murdered nursing occupied ongoing operator painful pound
preparation punch purple railroad registration releases rick romance someone's submitted sufficient survived
suspended tissue trailer trends trials underground versus virtual walks wounded amongst announcement
arranged attending attracted biological blocked boards burned categories checks chip company's concerning
dare database define discrimination disorder distributed districts documentary domain dynamic edited explore
favour fewer footage giants hamilton implementation indiana investigate jon jonathan laboratory lawrence
lincoln literary mask massachusetts midnight minnesota mouse packed praise presentation psychology restrictions
rocket ruin saudi sean slave stability steady stones symbol terminal toilet treaty
triple unlikely updates vietnam viewed affair agenda bow calendar cape conversations cooperation
craft darkness deeper devil edit enable equity estimates failing finishing gates goodbye
graham hardware hillary hurts intellectual involvement kentucky nuts oregon partly petition physically
protecting racial rated regime rivers rounds ruled seal separated shield similarly slide
stem summit talented throat tiger touched toy visits warriors wisdom accounting alien
attacking awkward beast beef candy carrier celebration celebrity certificate cited clay coaching
colleagues constructed dated dec default delhi derived disabled distinct drag educated eligible
estimate execution existed fifty followers fool framework franchise funded furniture generations guaranteed
integrated interaction jet journalists lifestyle lighting lisa loop mall overseas philippines polish
recommendations recover regarded relax reliable rely remarkable responses ruling sacrifice sole stopping
strategies succeed tables tale targets timing volunteers witnesses wore worship worthy acted
alarm bass bloody breathing butt characteristics cnn consideration counts creates crucial daughters
dependent drives dual edinburgh equipped expanded experimental feeding filter galaxy globe grades
greece gulf highlights hoped intent involve judgment kennedy knight larry lmao malaysia
mature moore nazi netherlands odds peaceful philip photographer pin prevention printing promoting
publicly pump repeated replied requests revenge satisfied seeds signals slip spaces spare
specialist stocks stranger submit surprising tap thompson threats tourism turkish volunteer acceptable
allies attempting auction bonds challenging chaos churches cleveland composed copper corp counting
credits dawn dispute earnings editing everyone's executed firing fits frequent gardens gathered
hilarious huh ignored improvements investments isis margin maryland mechanism moderate murray oklahoma
opera overcome parallel pit psychological quest radiation shocked sized stroke stunning tanks
topics traveling treating tune utility vessel weed wherever addressed alabama angels anime
announce autumn backed barry bold borders breathe cameron choosing classical classified coaches
coins concepts conspiracy controversy convince cooper disappeared encounter equality exam examination fails
father's federation guardian homeless jerry lover mainstream missouri mounted mutual nope occasions
offense oral panic peoples pursue realise refugees removing requirement responded rip ruined
scope segment spectrum stays ted terror venture virtually waited warren worn yea
accompanied adams aids aimed alpha approaches arguing arrangement beliefs boats boundaries brick
brooklyn colleges considerable conventional danny designated emperor employers enormous errors focusing forgive
gains gathering guidelines handled hosted indians indonesia inquiry inspector jumped khan loaded
lonely maintaining measured mercy nevertheless newspapers outer oxygen pipe pissed poem powder
powered promises quotes racism ratings reads recovered refers rude screw seventh shelter
sooner spider stewart strikes suggesting suits toys tracking tribute trigger vary wages
wells wheels abc abortion accuracy applying artificial belongs beneath bitcoin bullet burns
carl celebrated consistently conversion copyright counties democrat deposit dirt diverse divine emails
exclusively export fastest formerly functional gather grandfather habit harvard indicates isolated jealous
knocked landed laughed laura lazy mama marshall mitchell modified naval neighbors nelson
neutral oldest pat picks poland popularity professionals pussy reactions relate sacred securities
shoe speakers springs spy steven suggestions supplied susan terrorism terry toxic treasury
tunnel unions upgrade warrant wider wound aaron actively afghanistan applies arrangements asset
assuming backing baker barcelona
)");
    AddWords(latin, LR"(
blessed brazilian brush burden campbell carries casual certified charter city's civilian cock
complain complaints controversial denver describing differently directions discussing disgusting dominant earning emma
essay expense explaining furthermore graphic greg healing hiring hosts implemented instantly invasion
jacob jumping laptop legendary leo maker margaret opponents outdoor palm parker photograph
pole quarters queensland rangers ranks reception recipe regulatory reviewed rolls rubber secured
serial settings shed snake sponsored stealing strict subsequently substance suggestion switzerland syndrome
tasks trips unexpected utah worlds accidentally affordable appeals argentina baltimore batman bearing
beats bin biology bobby briefly cancelled charlotte cheaper christopher climb competing completion
cruise custody delete demonstrated departure developers developments dig eagles employer evans fever
fluid folk generate gop handsome holidays hotels integration integrity interpretation leaf legitimate
lightning loads longest magical mills nasty oliver outfit pension permit perry plates
pleasant productive reminds reserves ron safely shirts shorter slight socialist streaming sue
targeted thailand theories touching transactions twist ugh unemployment unity useless viewers winds
woke wtf abilities advocate aims backup beaten bitter blown branches campaigns chips
cia clever clinic closest continuous converted correctly creator creatures criteria declined detective
difficulties disability dish douglas duck egyptian evaluation excess farming fence fifa fighters
flights forcing forming franklin fred gradually gravity habits hawaii highlight holder hood
hung identical imperial investigations jose ken legally lied listened males manufacturer meters
nail nasa negotiations nonsense operational orleans owns phoenix playoffs poet quoted relating
repeatedly robinson rolled scientist sink skip slavery snap sorts souls stole swedish
swim swiss tennessee transaction veteran vulnerable wealthy additionally amy attract barbara beta
blowing bored bug caring catching cheating chronic cleared communicate convicted dealt delayed
demonstrate departments depend developer diagnosis dismissed distinguished eighth experiments flesh flip forty
generous germans hated implement incorporated influenced jerusalem kidding laser loyal marijuana mentally
opponent paintings patch pic pointing precisely prisoner privilege proposals
)");
    AddWords(russian, LR"(
что как это для его все так только был если когда было
мне меня уже еще или они при будет время кто года чтобы
есть она может после нет очень были была также вот чем быть
где под этом вас россии даже можно того просто этого больше сейчас
том более без году лет нас там человек которые себя этот который
раз всех один тебя теперь всего сегодня надо через ему них сша
тоже области почему день пока тем эти жизни всегда между этой здесь
потому нужно себе такой тебе год два людей него однако люди много
ничего тут свою всё жизнь нам несколько своей сказал тогда хочу вам
мой ещё место потом против хорошо которых является вместе времени лишь свои
человека дело лучше над какой работы тот именно перед поэтому сделать три
всем конечно которая мира стал которой первый такое хотя чего ведь вообще
будут должны дома спасибо эта могут никогда сам своих украины тех вопрос
деньги других новый около почти эту могу своего свой знаю которого часть
двух делать должен кроме связи города каждый нибудь случае среди ссср такие
этих говорит одной россия этим дом другие ней ним детей либо одна
сколько стоит буду дня истории кого никто работу стороны таким части имеет
назад одного российской сказать слова друг москве например затем моя образом оно
про сразу второй другой какие нельзя снова собой совсем правда страны две
значит куда получил войны группы дела игры кажется которое нее стали апреля
большой весь годы думаю новые числе всю начала новости одно такая власти
должна мир найти нашей организации партии слишком таких участие иногда качестве месте
момент москва наши некоторые развития своим сентября системы фильм возможно которую мои
права свое совета такого тому этому город дней конце котором марта менее
результате федерации говорят давно зачем проблемы раньше рублей рядом самое самом стала
территории течение точно часто быстро действительно люблю мая многие период пор работа
александр говорить деле достаточно количество мире мог помощью стало типа хочет впервые
вчера завтра имя какая пусть равно руки управления внимание должно млн мной
населения немного нового ночь смерти согласно стать хоть будем жить компании минут
моей новых одним первой пять тыс февраля возможность глаза места наконец наш
новой роль городе история ноября решение тысяч вопросы идет находится опять работать
работе районе скоро часов чуть января будто данным денег знает обычно первого
помощь поскольку происходит республики августа дальше декабря деятельности кому могли наших нравится
особенно полностью сама сами самый сильно четыре число женщина меньше москвы отношения
последний работает сайт самых сын всей европы книги мало мама начале несмотря
право скорее состав украине долго июня наиболее нем ними октября президент прямо
пути сил виде вся группа данные друга имени последние прежде сборной слово
стран благодаря владимир вместо дети июля конца которым одну отец плохо получить
развитие российский сайте сказала сначала таки вокруг вроде государства движения домой женщины
закон культуры многих настоящее образования первые первых самого силы система удалось уровень
являются вновь германии известно команды мать сделал сердце следует столько центр важно
действия довольно доме кстати лицо любовь наверное ответ понимаю постоянно правильно ранее
ряд своими той частности армии безопасности большое воды главное говорил надеюсь нами
одном помощи результаты самым сергей станет стране хотел какое компания лучший нашего
общества понять сих список счет тобой туда центра час школы автор вид
глава голову земли играть мое начал необходимо привет путь руб своем совершенно
утром долларов наша пожалуйста позже прав правительства проект произошло раза русский самой
составляет средств становится вдруг вечером женщин игра использовать любой нью первая примерно
программы работ решения степени большая возможности жителей имеют кино легко мере очередь
производства сезон семьи сможет выше главный государственной некоторых новая первую победы поле
президента путин разных района ребенка решил суд труда ходе хотят хочешь честь
шоу взять готов девушка другим идти интересно информации машины месяц мужчина никаких
ночи ночью область отношении первое песни правительство различных рождения союза умер франции
часа школе большинство вещи данных дел жена знать иначе интернет кем клуб
команда невозможно новое первом последнее придется пришлось речь серии сторону чемпионата член
чтоб язык века видел далеко дать деятельность дни дочь знаете иметь матче
недели неделю нужен официальный первым практически проблем совет существует трудно целью бизнес
внутри вполне делает каким класса книга людям начало одновременно основе план производство
ради русской санкт сети сми улице уровня центре другими друзья знаешь каждого
мировой наук нескольких пару проблема рамках самые семья силу строительство твой узнать
украина школу голос движение киев линии месяцев могла откуда процесс свет составе
средства сюда хороший целом вышел игр игру комитета летом лица любви матч
месяца михаил народ ниже осталось понял порядке рода андрей вернулся вести власть
другом историю клуба моего нему оба основном отца поводу положение помочь понятно
посмотреть руку точки условиях шесть брат вечер всему главным говоря зрения края
море мужчины мысли национальной начали обязательно площади политики россию следующий службы смотреть
состоянии строительства такую трех чаще языка бог бывает ваш версия видео видеть
вижу доктор знал мнению написал насколько нашли нужны пора второго заявил изменения
исследования конец крым настолько николай ноги нужна операции пишет помню пост принять
программа работал ребята советского состояние суда сына тела утро цель членов ясно
алексей вами вернуться военных война вперед выбор готовы давайте другое значения какую
которому наше недавно никак получили причем русского создание способ александра версии взгляд
гораздо господин дал директор земле игре каких курс млрд мнение можем новую
номер нормально оружие памяти память парень предприятия принял проекта руководство сезона слов
случай смог уровне условия языке видимо виду двумя десять дороги института какого
людьми мужчин название начать общем основные получила представляет проходит разве рост своему
сделали смерть создания соответствии телефон уверен человеком востоке государственного ждать журнал миллионов
однажды песня пол полиции председатель пришел приятно рассказал роли русские самая сложно
события создать тело техники третий фильма чемпионате вероятно весьма включая двое джон
другого имел искусства лиги любит матери министр моих общество отношений позиции пойду
разные результат смысле спустя участники хотелось хуже цены борьбе видов вопросов вскоре
выйти главного давай делу думать здания капитан ладно лиц лучших мест метров
модели можешь мою неё обороны общей опыт организаций остальные правило продукции роста
руках сан связь семь
)");
    AddWords(russian, LR"(
ситуации станции странах управление фото экономики большую всеми говорили годов идея комиссии
крови москву огонь органов относительно письмо предложение серия систему срок считает таком
увидеть факт церкви юго абсолютно большие будешь ваши войск группе далее действий
делают днем друзей думал единственный знают ибо информация итоге киеве можете назвал
народа означает остается петербурге победу позволяет полиция получается помимо правила премьер решили
родители российских сезоне смысл тысячи утра хотите хочется большого будущее видно встречи
говорю здание значение иван интервью книгу кофе московской муж научно никого основной
очевидно пришла пришли провести союз спать спокойно спорта сравнению статьи стороне твои
тренер университета хотела числа великой военной генерал глаз границы дмитрий евро европе
закона искать купить лично мастер московского называется науки начальник новым образование общего
оон официально порядка похоже пройти русских сообщение соответственно состава состоит частью чувство
борьбы бывший выборы вышла дали дверь зависит зато каждой касается момента никому
оказался организация партия политика пошел приходится прошлом рано ребенок российского системе случилось
спорт тип увидел фильмы форме цена боже вернуть взял влияние вовсе выглядит
выход жаль живет заниматься защиты иностранных италии команду контракт кубка машину международного
министерства отлично погиб порядок предприятий своё чему члены экономика будь воду вторая
государство готова группу дает жители значительно крупных модель моря музыка настоящий находятся
нашем попал появился представителей промышленности революции роман серьезно событий хватит виктор внимания
возле газеты девочка землю матча метро моему начинается нашел нашу никакого оказалось
папа появились прошел российская ряда света семье сказали словно характер хозяйства церковь
честно чувства чувствую школа японии академии бога боюсь быстрее вариант вода военные
временем доброе идут институт исследований каком материалы министра молодой начинает политической поняла
порошенко прекрасно программу различные свободы сделала случайно сожалению текст участников ученые фотографии
хватает хотели юрий войну вопросам времена девушки документы думала ждет зависимости играет
информацию использование машина множество обратно объектов одни оказывается оружия остался отдела отличие
планы площадь показать представить приводит причины проведения продуктов протяжении прошло пяти рабочих
родителей словам советской солдат считаю тяжело хорошая хорошие цели целый чемпионат шаг
адрес активно боль большим войска выходит газа голове городов городской депутатов депутаты
дороге другу души желание заместитель заметил использования класс книг контроль конференции король
красной национального нашла отсюда парня писал погибли поздно поможет представители рада режим
русском свете связано стоимость столь страна твоя технологии военного впрочем второе втором
выборах выхода годах комнату необходимости образ одному остров отсутствие пойти пошли принадлежит
решила российские систем содержание такими требует увеличение формы англии бой восемь встреча
выпуск государств данный динамо завод завода звезды здоровья которыми международный минуты многое
могло направлении небольшой перевод петербург пользу последних появилась предложил профессор русская сборная
сердца сеть сильнее сон странно тему ума базе банк видели вице вне
военно возрасте голова животных задача зоне зоны идеи издание комплекс мальчик машин
наоборот народного особо периода подготовки поддержку полный получилось прошу район руками северо
секретарь скорость социальной старый стол театра цвета человеку экономического великобритании главе граждан
групп двери действие домов записи земля игорь известный искусство крыму местах местных
намного неделе никакой обеспечения основных отношение павел пара пройдет размер солнце убийства
удар установить часы явно ближе ваше видела внутренних выборов выиграл дорогу другая
другую испании качества комитет контроля крайней ленина литературы любом международной меры мысль
навсегда называют нечего относится питания получения последнего пошла председателя пытается радио резко
ситуация специально средней статья температура убийство фактически анна больно вида войне востока
восточной вряд главных главы задачи западной имели качество китая команде кпсс лучшие
мария министров нашим обе останется песню подарок показал принято прошла сельского сила
следующие среднем стихи сто страшно считать считают театр турции украину ушел армия
белый брата вечера владимира волосы газета глазах головы господи директора должности должность
другому душу евгений жил законом знаем знали интерес исключительно источник китай крайне
кровь международных мимо минуту мужа началась некоторое новом общественного ответил писать позднее
политических поля попасть постепенно преступления принимать разговор рук руководством сентябре совместно студентов
судьба сутки теории товаров торговли успешно факты цвет экономической великий видит виды
впереди дальнейшем договор документов дорогой замуж знак золото изменить ими кое лучшим
материалов моим молодых общий пожалуй поставить прошли прямой свыше сирии скажу службу
смотрите собирается советский сообщения статье судя тихо турнира украинский участия форму футбол
черт южной администрации альбом весной герой глазами государственных дважды едва занимает казалось
карты квартиру корабль круто матчей мид миру народной обоих оборудования общая оказались
остались отметить предложения прежнему президентом рады реализации смотри социальных улицы этими акции
банка больших будущего вашей ведет вещей возраста входит вышли головой дорога дтп
думы жены живут журнала заявление издания каждом категории комплекса легче летний лучшая
мае местного музыку назвать начальника осенью отделения отечественной отказался парк питер победа
полной праздник приняли продажи работают работников россией самолет случаях смогли страну сфере
считается твоей участок форма функции ходить шанс январе ага ваша верить выйдет
главной девочки депутат дочери еду ехать ждут женщину запись картины книге концу
маленький музыки научных начиная объяснить олег остальных оценки передачи петербурга печати письма
помогает пример причин причина программе произведения пытался рад разумеется ребят рынок сестра
сидеть сити слава статус уйти фонд ход хорошее болезни будущем ван ветер
газ гости давление дают детьми договора доктора дорог здорово источники итак квартиры
красный магазин население неужели обо оказалась окна особенности остаться подряд показали последней
потери пресс прошлого путина руководитель сведения создании старший сторон украинской фонда читать
энергии азии бывшего везде взяли врач высокой гарри двадцать жизнью запад играл
ключ край крупные литература методы мозга нефти ныне нём окончательно октябре олимпийских
описание ответственность ошибки помогите понедельник понимаешь последняя премьера приехал регионе рот села
сможешь смотрел состоится транспорта требования услуги успех хорошего хотим эксплуатации этап авторы
ассоциации белоруссии верховного воздуха воскресенье восток выступает городского государственный дай детям добрый
достижения звезда здоровье знала зовут изд имеется имена количества комнате моё неожиданно
обучения общественной ооо органы открыл очков плюс получает получится попытки привести приходит
продукты ред редко решить сборник следующем снять собрания советов советских современной специалистов
спокойной сср тема темы традиции угодно упал услуг устройство федерального фоне этапе
автомобиль апреле брать вызывает выставка главная городах горы делам делаю зал зимой
изменений интернете каждая километров концов крыма лучшее любишь мвд моем народов немедленно
ненавижу объем окно основании оставить ответить отдельных оценка пить показывает понимать правил
предлагает премии приказ природы
)");
    AddWords(russian, LR"(
процесса путем работали работой развитию районов реки ресурсов решений северной словами собственной
сохранить сочи спб третьего удачи фестиваль анализ английский берегу бороться будете будучи
вашего вверх великого весело вниз воздух героев давать декабре западе золотой канал
китае концерт лицом любого московский музей наличие находился недостаточно округа плане повышение
подписал подумал применение процессе разница региона режима республике рынке самому середине скорости
сообщил стоят увеличить устройства учитывая чемпион американский базы буквально бюро вдоль ворота
выступил героя говорила голоса грузии девять дождь думаете думаешь душе елена иди
исключением итоги каждому каждую конкурс короля машине нато началось непосредственно обязанности онлайн
основным отвечает отдел относятся отношению охраны памятник платить понятия правду прибыли причиной
проводить продолжает процентов проще пунктов рабочий рассказала ремонт речи родился рынка санкции
смешно социально стены схема узнал учетом фильме центральной цска чисто августе борьба
бумаги вес водой возраст гол гражданской девушку долг естественно забыл игрок индии
итогам июне йорке круг любят марте мужик названием направления наука недель нечто
огромное петра плана платье поверхности повышения пойдет поколения положения появится регистрации ситуацию
скажи сказано смогла смысла состоялся сотрудников старые суть счастье теория тонн тур
ужин финал фронта футболу штаб адвокат боевых василий военный встречу делал делом
доступ друзьями душа забыть игроки игроков иду идёт карьеру лечение находились небо
николая обеспечить общественных окончания операция основания оставил очередной парни переговоры посмотрите представитель
прошлой результатов решать само сборную сибири скончался солнца сотни степень топ труд
турнир убить украинских участием цен чемпионов экономических экс автомобилей американского американской америки
аэропорт блин богу больницу борис борьбу бразилии вещь внезапно вопросу воспоминания вошли
впоследствии говорится задач законы играх имела интересы исследование источников июле каждое каждым
камень картина кафе квартире клубе константин купил лежит лейтенант мин минимум наверняка
назначения напротив неоднократно номера ольга открытие победил поддержки политические применения принимает причине
продолжать растений рок свободу связаны следующей случаев слушать соглашение становятся территорию требуется
трое условий феврале храм целях частей частично черный широко школ боли больнице
большей вера верю вечно вторую выступления голосов данной данном департамента женой занимается
запада код команд компаний милый мини музея написано начался никуда объявил открыть
оттуда пары петр подходит полковник попросил порой построить потерял признать простой режиме
сделано силами собрание современных соревнования составил сотрудники спросил средняя стиль стоимости существенно
существуют успеха фильмов шести эффект беларуси беларусь бизнеса близко верно выбрать выиграть
высокий думает компанию лиге лидер марк материал министерство молодец морской написать ничто
оборудование отдыха отношениях полное половины получит пользоваться поражение правления приняла проверить рассказать
расследование романа сильный служба совершил состоялась состояния среднего среды стадии субботу твою
убийстве успел художник автора большинства вина выходные границе даст дата держать детский
добро думают жду звук изначально камеры конкурса культура лес метод михаила начинают
ноябре обучение объекта парке подготовке половина понимает поставил появляется практика представлены преимущественно
придет прием приехали пришло провел провели программ продать пытались разработки реально связанные
секс семью скажем слышал смогут списке стиле теми увеличения украинского учитель учителя
формирования чём ваших вклад вторых высшей германия действовать джеймс доля единственное ежегодно
забил известных канала киева лечения любил любить матчи мероприятий местные народный насчет
неплохо новому обеспечение огня оставаться ответственности отличный ощущение писатель поведение подобные пункт
работала рекорд реформы следующим сообщает социалистического спасти страх уходит флота автомобиля американских
белые братья век водитель впечатление данного действует добиться дэвид единой единственным жили
курсе личности мероприятия молодые надежда надежды народных наряду независимости новость норм общее
объекты огромный опасности операций основная осталась отделение отказаться открытия планеты повезло подумать
польши помните предприятие противника пункта развитии результатам рсфср рубля руководства сделает секунд
службе сможете собрать современного средний структуры схемы сцене твое увидела ужасно чай
читал авторов анатолий блок видишь вовремя высокие годом жертв журналист занимался запах
звучит ким командир компанией курса леса медленно моменты ног объект определить отвечать
отдать отличается отрасли отставку передать подготовка поздравляю половине половину попытка рабочего рабочей
разрешения районах рассказывает ровно сад свобода соответствует срочно столицы стр строительстве судья
сумму суток телефону уверены украинские улицу установки участке учреждения химии четырех члена
автобус антон бабушка брак вашу вспомнить встрече входят гибели главные гражданин двоих
дух зале заранее защиту избавиться именем интересов использованием используется используют карта конституции
красная кризис лесу литературе лос любое маленькая мер миллиона мозг наверно наличии
начались основы остальное отдельные отмечает погибших подобных поезд полном получать понравилось попала
поэт привело прости пространство проходят разу расходы реакция редактор результатом рейтинг россиян
сергея слухи смотрит смотрю собственно собственности согласен сотрудничества суде техника третьей тура
тюрьмы университет участка учиться учреждений финала характеристики цветы целей центрального яйца якобы
армию белого белых билеты большинстве важное взяла газете городу дворе делаешь деревни
десяти доказать дому доход европейской живой заводе здании зданий зря капитала карт
красивая лаборатории лев майкл максим мамы медали молодежи мост напоминает национальный необходимость
обама обмен обществе подруга политике политического полную поняли поражения последним посмотрел постановление
поступил прийти приходилось проекте простите прошлое пятницу растет решением родной самую связанных
сидит слегка смогу снег согласился содержит спартак способен сути творчества тел технических
умерла фирмы штаба эпохи америке болгарии важным введение ввиду видим воде вопроса
вплоть выбора выиграла вынужден вышло гонки границу группой губернатора делали деревне днр
известны израиля использовали исторический йорк кампании классе клиентов князь комиссия корабля лето
мнения многом набор назвали назначен настоящему национальных недалеко обед отчет партий переход
поднять поезда политику появилось пределах представление прекрасный произведений просит рыбы самостоятельно сериал
серию собеседник соглашения создал статей сторона судов сумма технического технологий удовольствием ушла
аль англ бесплатно взрыв включает вкус внутренней встречаются вывод выставки греции девушек
дерево детали европейских единственная задание замок игрока избежать конкурсе конференция латвии мальчика
милая минск московском мяч направление научной нос обвинения обеих обл объединения остановить
острова отметил очки платы победить пожар позицию получение попали практике проблему проведение
продолжение радость ран рукой связан святой секрет семей силой собственных сотрудник строить
существования счастлив считал точку фестиваля философии франция характера ходу художника чел чудо
шла активности андрея болезнь большом версию веществ взрослых внимательно вон вузов вырос
выходить гостей губернатор дала детства заключается законов занятия знаком играют имущества комнаты
крупнейших линия мастера медведев мирового моделей мэр мясо называть накануне настоящая нравятся
обнаружили основу открыто париже подобного подобное подход полная положении помог попробовать путешествие
рабочие разрешение распространение рассказ редакции родину рука свойства сквозь снижение собака собственного
составила составляют сроки старше
)");
    AddWords(russian, LR"(
столице структура существование твоих товары точка усилия установлено хорошей элементы больницы боя
бывают бюджета ведут всякий выполнить генерального груди дайте добавить жену живу живых
забыла заняться защита имею имеются испытания ищет кабинет кандидат командой красного кубок
лучшего любовью майор маленькие минобороны началом нашему нефть носит областного обращение одежду
одежды оказаться операцию оскар ответа отправился офицер офф плей поговорить подробности показатели
показатель помощник последствия поток представляют прекратить прибыл принципе проектов сайта самим сделаю
семи сигнал скажите собственные созданию способности старых сумел сыграл татьяна точнее убит
участки финляндии хлеб хозяин царь цену австралии американские аппарата ближайшие боевой валерий
вернулась верхней вселенной высоких высокого высшего герои глубоко городских господа границ грудь
давления детстве долгое дон желания иванов идею используя комментарии крае леди леонид
ликвидации линию лице менять народу нарушения настроение наталья неизвестно некоторым немецкий ничем
общения опыта отправить отряд ошибка партию писателя поддержке пола получают попробуй потерять
появление примеру причинам провела продолжается проекты пространства пытаются республика сверху своём связана
святого селе случаи создан старой стола судить супер счастья такси твоего удивительно
участвовать фронт хорошим шоссе экономические анализа английского вблизи ввс внешней возможностей вследствие
выпуска государственные дону европа закрыть заметно зная иванович изучения индекс ирина какими
картину классов ком кости красиво лондоне медаль международные мечты миллион миром многочисленные
мужчину наблюдения немало оао обладает оружием остаются отцом очереди ошибок палаты писателей
плохой покинуть посмотрим правительством предметы проводит продукт расстояние растения роберт руси системой
скажет советские состоялось стыдно суммы сценарий театре топлива туристов указ указывает флаг
футболисты членом акций безусловно вариантов вино влияния возвращается возвращение времен вторым генеральный
гран десятки деятельностью долю дополнительные дорогая екатерина задержали занял здравоохранения ивана израиль
илья империи корпуса летнего луи макс масса меняется мило молодого нарушение ногу
обязан округе отказ парламента парней песен показывают понимаете понимают похож принц приходят
проводится проиграл регулярно руководителей ряде секунду сестры сидел сложности советская современные специальные
специальный старая судьбы теме тест улица формулы элементов база вашему видом видят
возникает временно вызов выполнения говорите годам детских джордж душ дядя единая единиц
еды заключение заменить звание золота известного исполнения исторических казахстана карту колонии кольцо
конфликт кредит кризиса личного матчах невероятно осторожно ответы отдал отдельно отмечается перейти
позволит поиск поисках полгода пределами преступление приложение продолжал происхождения разработка разработке сериала
следить содержания состоянию сотрудничество специальных способность старого сцены сыном технические транспорт убил
удовольствие умереть участков учения ученых физики французский футболист хозяйство швеции эксперт аппарат
армении бригады будьте бюджет важный важных варианты взрыва войти волны врагов врачи
вспомнил высоко высоте доказательства журнале заключения закону закончил заставить заставляет защищать идей
изменение имея иной использует ищу капитана карл конструкции конфликта королева культуре курсы
летию личность личный любую любые механизм младший мол мощность написала новыми носить
обзор океана орган особое офис падения парка пишут подразделения познакомиться покупать полицию
помогать понятие предмет принят прогноз птицы размере разобраться рассказали самих сегодняшний следующего
следующее следы сомнения способом спросить станут статью счета счёт творчество тепло тренера
третья труды турнире узнала умеет участии учебных частных четверг чувак штата эфире
юге авиации билет борту бросил вернулись верховной веры властей врача врачей вызвать
выполнение высоты выступать выступление генри горе договорились животные законодательства занять земель зона
используются квалификации квартира клиент коллектив кровати крупный лагерь лекции летняя магазина маме
международная местной мяса народные неправильно обращения обслуживания опасность основного острове осуществляется отель
париж планирует подготовку подумала покинул политическая полтора появления появляются предложить прибыль привели
признание принес принцип принятия расходов реальности решению служить собственный советы солдаты специалист
средство срока старик столе стоял странами странице судьбу телефона тридцать уверена узнали
улицах холодно шли этапа атаки близких братьев ведущих видите возвращения врага встречается
выступал двор делай детские доходов желаю женщиной жила западных защите защитить защитник
звезд зенит знания зрителей зубы известия использовал кожи компьютер лета лучшей марки
массовой месту наблюдать награду называет небольшие немцы нередко нигде нижней обратился общие
окружающей организацию открыли отсутствия погода поиски показала показалось показания поколение полного полу
правом практики природа продолжить публикации радости размера ростов рубль руке русским самолета
сделай слева следствие собрались создали создана сообщили социального социальные спиной телефонный требуют
третье увидели урок утверждает фрг царя центров членами чувствовать швейцарии экономике аварии
администрация арестован безопасность битва бывших веке вернется ветра вещества виноват воздухе выполнять
высокая делаем деньгами джона длина днк добраться достиг единого женщине заседании заявления
знаки золотые играли известные кадров казани клетки конечном короче краю лидеров лондон
магазине максимально марина медицинской минске мисс музее находиться начнется необходимые нормы областной
обстоятельства обязаны оператор освобождения отпуск пассажиров первыми переговоров победитель поддержка подробнее политический
полицейские полка поста предложили предметов представления проверки провинции производству просил ракеты реакции
регионов род рубежом свободного своя создавать сообщества специалисты способны справа ставить ставки
стоило столом структуре счастью съезда убрать украинская университете упала установка установлены ушли
финале фон формирование цене чемпионом численность читателей энергия автором агент акт алексея
английском банки библиотеки боевики встретил встретиться выбирать выяснить говоришь готовить девушкой дед
ждал ждали живёт задачу зло известен извините имеем исполнение ключи князя контролем
критики летия мамой мощности мужской называли начинать новостей областях опубликовал отличная офицеров
оценке оценку перспективы поведения портал пострадали приехала призвал признал пришёл продавать пушкина
пытаясь ресурсы родилась русское след следующих слышу собираются сопротивление способы стене стоять
сыграть требований тремя третьем тюрьме угол уехал финансов фунтов цветов экономический языков
автомобили бросить вашингтон взаимодействия военную вопросом восстановления вход глав голов голосования граждане
детского забыли занимались ирана источника ищут канады лист личные людях максимум мам
мартин масло международном местом миллионы мистер многим моста мужем мэра названия наказание
нашими независимо немецкого обещал отправил падает пиво польше попытался последнюю превышает представлен
принимал продажу произойдет рассказывал расстоянии ребенком россияне руководителя сбор свободной связей секретаря
силах следовало слезы словом смотрели собаки созданы спектакль текста томас тренером улиц
уровнем участник центральный чувств эффективности языком агентство активность белая берег братом важнее
вели виталий вошел враг генерала годами готовится двигатель доклад еда заканчивается закончится
заметила зачастую здравствуйте зла знаний интересные исполнении исследователи казань кнр количестве комната
личной любимый май малого мечта министром молоко муниципальных научного областей обнаружены ограничения
ожидать озера определения организовать осадков особого особый пакет пар передал письме повод
позволило полицейский пользователей последнем посол потребуется пребывания предстоит приз приложения природе продаж
производстве процессов прочих путей пятый разговоры районы рассказывать ребёнка ричард снг собственную
событие соревнований спит студенты
)");
    AddWords(russian, LR"(
студии сцену сюжет увы удастся физической ходит холодной хороших численности шел акция
архив аэропорту баллов бежать берега боится бою ввести вел вероятность властью внутреннего
воспользоваться восстановить восстановление вторник выводу выводы гей громко дальнего делается документ достичь
думали едет ежедневно екатеринбург журналистов заболевания западного идите инициативе исходя кладбище клубы
корпус левой малой март материала меньшей местности милиции миссии морских мчс наблюдается
независимость ногами обнаружил образец олимпиады отдохнуть открытый перехода поехать позволяют полчаса помещения
помогут потеряли проведении произошла пространстве профессора проходил работники регион реконструкции северного сел
сержант сильные ска смертью сне снял собак собираюсь собрал сознания соответствующие среде
средствами станций убивает убили услышать устройств хватило центром цифры школах штат электронной
эпизод япония актриса американская базу блока боевиков боевые бойцов ведущий военное волос
встретить всяких выглядеть высоким границей губы дворец деревьев детской дмитрия дне дольше
дороже достижение евгения железной жене задания заказ зарплаты заседание звонок изображение имущество
институте исторического камеру канале кандидата кандидатов кольца коп кораблей красные кухне любая
менеджер местами настоящего настоящие научные научный начнут небольшая новосибирск обычный органами отзывы
петь поддерживать позволить позиций посмотри пособие потеряла представил приговор причину продаже продолжают
простых размеры реальность решено риск север сибирь сильным сказки слышать снимать собственность
соль соревнованиях среду страха судно сферы такому температуры тени технология трудового трудом
удобно уефа уши фактов фамилия форм хорошую художников целую чувствует эффективность арт
артур белой берет важные вашим ветеранов вину военная воли вооруженных вслед встать
вызвал выиграли выпить городом господь государственная гражданского граф двум девочек действительности джо
добавил доллар дружбы житель заместителя заметили запрет изображения иных казахстан конкретно костюм
кот красивый крепко круга крылья лагеря летней литвы лицу ложь маленьких местный
мешает молодая награды нападение настоящим нижнем нижний норвегии обеспечивает обработки обсудить общаться
общественный общую ого оплаты определение отсутствует охране ошибку пальцы пилот планете поверхность
полк помнить портрет предполагает предполагается председателем привела примеры принимают присутствие просить проходили
птиц пытаюсь разговора реке рио санкций севере сей сервис славы совете сопротивления
составили спину старшего стену трудности тщательно уехать ужас управлении услышал успехи устроить
французской футбола хан ходил четко чехии чикаго чрезвычайно чтения чувствовал школьников эксперты
эксплуатацию эстонии южного южный америка бориса великая верит виктория возможных возьми волна
ворот восточный восьми выставке государством дизайн диск днях доверие донбасса донецке дорого
доходы европейского европу жив завершить завтрак задачей зарубежных звуки изделий искусств использовании
коллекции контролировать кремля крупного лига малых медицинских морского московская набрал надеяться назначение
наказания нападения началу никита огромные одежда основное ответила открыт официальном оценить параллельно
пер питание побед подарки поездки политик посредством поступила поэта праздника предлагаю предлагают
представлена президиума приказал принимали проверка произведение происходило прочие птица пункты расширение ремонта
севера скоростью смотрят соединения специального справиться спросила стратегии строго структур сука территорий
товар тысячу удара уничтожить уроки устал установлен ухода физических французского хватало ходили
церемонии чиновников юлия австрии актер апрель введения влияет внутренний военным возникла вступил
вынуждены говорим дальнейшего данное действиях делала дорогие духе завершения заработать идеально известной
искренне капитал карьеры кирилл китайской количеством красоты кровать культурного мальчики масла матерью
минус мощностью мтс начнет неба небольшое немножко нуждается общим окажется окончании опытом
освобождение отказалась павла падение перечень пива повести поддерживает позиция поиска получив посту
пошло правой правый пределы прекрасная привел приехать признан принцесса принципы промышленность процессы
пыталась разговаривать рассматривать рекламы рекомендации ростом самыми секунды слушаю сможем смотрела советник
сознание сорок сохранения социальная ставит стадион стивен страницы строй судьи сходить терпеть
технической титул товарищ точек тратить убивать учеников учета ушёл ходят христа черного
штатов экипажа эмоции африки блядь богом бои больных большее веб владелец влиянием
восточного выбрали выражение высших георгий главную горького дам денис дерева длинные доброй
доллара дополнительных единственной завершил зала зарплату заявили золотых изменилось иран исторической каждые
корабли космос крест кусок личных любых мгу медицинского методов меч миг молодым
научиться небе недвижимости нижнего ник нхл обсуждать объявила объявили объясняет огромная организацией
организма оставили отдых отличаются памятника пенсии поддержать подмосковье подтвердил поехали полно положить
полученных помогли поставили поставки постели похожа похожи правилам предположительно предыдущих приблизительно принадлежат
прогресс продукция революция ресторан рис рисунок родине родителям русскому саду серебро символ
смотришь снижения способов судна счастлива считали сыну теле тень тони управлением управлять
ура участвовал учителей фамилии ценности январь американцы аренду банке банков беда бен
болит внизу внутренние возвращаться возможным выглядят вып высокую выходят географии гор даты
девочку деревья днём достигает закончилась заплатить заявила знаков зону интересах кадры камера
клубов количеству колледж концепции корреспондент кровью маленькой маму массы надолго находилась национальная
немецких обмена обращаться обсе обсуждение объединение оппозиции остатки открытым отцу папы парламент
перестал планов площадью побольше поверить повысить позволили полицейских помогают правах правды представляю
премию придумал проекту происшествия простые прошлый разведки различными распространения расследования самоуправления саша
сегодняшнего сердцем сзади скучно служил случая создает составляла талант травмы тюрьму уголовное
умный успехов успехом уходить учебного ущерб факторов финансовых фракции хоккею человеке чемпиона
черные чистый шансы шум эпоху этаже языках языку альфа буквы бывшей веков
внутрь возглавил вывести выделить высота главой глядя говори груз грустно губернии дар
двигателя двигаться демократии дивизии доволен доказательств дурак жертвы заняла интернета исторические италия
йорка камни карте китайский классы коллектива лавров листья лондона луис луна мелкие
мировых многочисленных молодежь молока нападающий находит небольших немецкой непонятно несет обожаю обратиться
общественные организм основными отправили отряда плохое подробно позади полным половиной полосы польша
помнишь постоянного постоянной потенциал привлечь произошел пропал просят разным разработку рак ранен
расти растут реальной реже решает руководители ряду сбора семьей сентябрь серьёзно сильная
сложнее служит советское справочник спрашивает средних ста станция тверской твоим телевизор технический
углу угля уголовного украинцев умею урожай учился храма человеческого чьи шутка юнайтед
активных аэропорта бить боятся брака вашем вдвое вконтакте вопреки вред голосование готовит
дадут данная действуют делами демократической департамент деревню директором доступа древних ждала женской
жилых журналисты забрать зайти закончился затраты золотая игроком изделия изучение клеток купила
линий лошадь лучшую мак малыш музыкальный надпись найдены немецкие несомненно нож объяснил
озеро опубликовано особой памятников пациентов певица писали подать попросила порт потребления правительству
предложений представителями проблемой происходят пропустил психологии работаю рассказы расширения рейс решении родителями
ростовской рыба ряды свадьба свободно сдать сессии силе случаю слушай смех сна
согласны специальной спортсменов старт статистика строя таблица торговых угрозы устроили формат фсб
функция харьков художественной центры цикла чей числу чужой август ближайшее бывшая важную
валентина вкусно вошла встал
)");
}
}  // namespace
// END GENERATED FREQUENCY WORDS
