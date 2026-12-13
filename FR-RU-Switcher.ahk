
#Requires AutoHotkey v2.0
#SingleInstance Force
KeyHistory 0
SendMode "Input"

doublePressTime := 300
SetStoreCapsLockMode false


; Дополняй списки через пробел и перезапускай скрипт.
FrenchWords := "bonjour bonsoir salut merci beaucoup cordialement bien très tres bonne journée journee soirée soiree demain souvent hier matin après apres midi semaine mois année annee avec sans pour dans vous nous votre vos notre nos leurs mon mes son ses elle ils elles tout tous toute toutes qui que quoi quand comment pourquoi parce alors donc mais aussi encore déjà deja maintenant peux peut pouvez pourrais pourriez serait sera suis avez avons êtes etes sont faire fait aller vais viens venir voir envoyer envoyé joindre joint pièce piece pièces pieces document documents facture factures paiement règlement reglement virement reçu recu loyer bail bureau travaux maison location locataire rendez message réponse reponse retour confirmer confirmation possible disponible téléphone telephone mail adresse demande information informations suite avance plaisir bientôt bientot amicalement désolé desole accord parfait super bienvenu bienvenue madame monsieur chers chère cher petit poney groupe immobilier banque date heure besoin temps prendre avoir être etre faut souhaite vacances weekend famille enfants école ecole concernant reste disposition remercie rapidement ensemble toujours vraiment uniquement rien depuis chacun chaque autre autres cette cela voici voilà voila pensez sauf jamais problème probleme question photo photos dossier contrat assurance montant euros charges taxe foncière oui non pas plus moins quelques jours fin début debut prochain prochaine lundi mardi mercredi jeudi vendredi samedi dimanche"
RussianWords := "привет здравствуй здравствуйте добрый доброе утро день вечер ночи спасибо большое пожалуйста давай давайте хорошо отлично супер понятно ладно конечно пока как дела что почему когда где кто это этот здесь меня мне тебе тебя вас вам нас мой моя твой наш все ещё уже сейчас сегодня завтра вчера потом скоро можно нужно надо есть будет буду было был если или для чтобы так вот только тоже очень просто может можешь сделать делать найти посмотреть проверить скажи подскажи помоги напиши написать отправить пришли пришлите сообщение письмо ответ вопрос время неделя месяц год деньги счёт счет оплата дом квартира работа работает работаете нет приветствую правильно неплохо всегда иногда ничего раз хочу хотел думаю знаю понимаю понял посмотри проверь файл программа приложение язык русский французский раскладка клавиатура переключение переключить слово слова текст автоматически автоматическое замена вариант другой такая такой вообще слушай всем друзья доброго утра вечера дня вечером утром сколько стоит договор аренда аренды банк документы адрес телефон фото дальше тогда действительно через сразу после перед потому значит лучше классно прекрасно здорово встреча понедельник вторник среда четверг пятница суббота воскресенье"

AutoEnabled := true
AutoLabel := "Автозамена по пробелу"
A_TrayMenu.Insert("1&", AutoLabel, ToggleAuto)
A_TrayMenu.Check(AutoLabel)
A_TrayMenu.Insert("2&", "Открыть словарь в Блокноте", (*) => Run('notepad.exe "' A_ScriptFullPath '"'))
Hotstring("EndChars", " ")
HotIf(AllowCorrection)
RegisterWords(FrenchWords, RussianWords, "0000040C")
RegisterWords(RussianWords, FrenchWords, "00000419")
HotIf()

ToggleAuto(*) {
    global AutoEnabled, AutoLabel
    AutoEnabled := !AutoEnabled
    A_TrayMenu.ToggleCheck(AutoLabel)
    Hotstring("Reset")
}

AllowCorrection(*) {
    global AutoEnabled
    return AutoEnabled && CanCorrectActiveWindow()
}

IsExcludedProcess(app) {
    return RegExMatch(app, "i)^(enpass.*|credentialuibroker|keepass.*|bitwarden|1password|protonpass|logonui)\.exe$") != 0
}

CanCorrectActiveWindow() {
    try {
        app := WinGetProcessName("A")
        if IsExcludedProcess(app)
            return false
        ctrl := ControlGetFocus("A")
        if ctrl && RegExMatch(ctrl, "i)^Edit[0-9]+$") && (ControlGetStyle(ctrl, "A") & 0x20)
            return false
        return true
    } catch {
        return false
    }
}

RegisterWords(words, opposite, layout) {
    ; Совпадающие физические клавиши классической AZERTY и ЙЦУКЕН.
    french := "azertyuiopqsdfghjklmùwxcvbn,;:!éèçà"
    russian := "йцукенгшщзфывапролджэячсмитьбю.2790"
    toFrench := layout = "0000040C"
    source := toFrench ? french : russian
    target := toFrench ? russian : french
    hkl := DllCall("LoadKeyboardLayoutW", "Str", layout, "UInt", 0, "Ptr")
    if !hkl
        return
    for word in StrSplit(words, " ") {
        if StrLen(word) < 3
            continue
        trigger := ""
        for letter in StrSplit(word) {
            pos := InStr(source, letter)
            if !pos {
                trigger := ""
                break
            }
            trigger .= SubStr(target, pos, 1)
        }
        if trigger = "" || InStr(" " opposite " ", " " trigger " ")
            continue
        AddPair(trigger, word, hkl)
        if RegExMatch(trigger, "^[a-zа-я]+$") && RegExMatch(word, "^[a-zа-я]+$") {
            AddPair(StrTitle(trigger), StrTitle(word), hkl)
            AddPair(StrUpper(trigger), StrUpper(word), hkl)
        }
    }
}

AddPair(trigger, word, hkl) {
    ; Переданный callback сам задаёт действие; X нужен только статическим hotstring.
    Hotstring(":CO:" trigger, ReplaceWord.Bind(word, hkl))
}

ReplaceWord(word, hkl, *) {
    hwnd := WinExist("A")
    SendText(word " ")
    if hwnd && WinActive("ahk_id " hwnd)
        try PostMessage(0x0050, 0, hkl, , "ahk_id " hwnd)
}

$CapsLock::{
    static lastPress := 0
    static originalState := false
    global doublePressTime

    now := A_TickCount

    if (lastPress && now - lastPress <= doublePressTime) {
        lastPress := 0
        SetCapsLockState originalState ? "On" : "Off"
        FixLayout()
    } else {
        lastPress := now
        originalState := GetKeyState("CapsLock", "T")
        SetCapsLockState originalState ? "Off" : "On"
    }
    ; Удержание клавиши не должно считаться двойным нажатием.
    KeyWait "CapsLock"
}

FixLayout() {
    if !CanCorrectActiveWindow()
        return
    hwnd := WinExist("A")
    oldClip := ClipboardAll()
    try {
        Send "^+{Left}"
        Sleep 120
        if !WinActive("ahk_id " hwnd)
            return
        A_Clipboard := ""
        Send "^c"
        if !ClipWait(0.7) {
            if WinActive("ahk_id " hwnd)
                Send "{Right}"
            return
        }
        text := A_Clipboard
        if !WinActive("ahk_id " hwnd)
            return
        if Trim(text) = "" {
            Send "{Right}"
            return
        }
        frHKL := DllCall("LoadKeyboardLayoutW", "Str", "0000040C", "UInt", 0, "Ptr")
        ruHKL := DllCall("LoadKeyboardLayoutW", "Str", "00000419", "UInt", 0, "Ptr")
        if !frHKL || !ruHKL {
            Send "{Right}"
            return
        }
        sourceHKL := RegExMatch(text, "[А-Яа-яЁё]") ? ruHKL : frHKL
        targetHKL := sourceHKL = ruHKL ? frHKL : ruHKL
        result := ConvertText(text, sourceHKL, targetHKL)
        if !WinActive("ahk_id " hwnd) || !CanCorrectActiveWindow()
            return
        if result != text {
            ; SendText не требует временно заменять буфер текстом результата.
            SendText result
            if WinActive("ahk_id " hwnd)
                try PostMessage(0x0050, 0, targetHKL, , "ahk_id " hwnd)
        } else {
            Send "{Right}"
        }
    } finally {
        A_Clipboard := oldClip
    }
}

ConvertText(text, sourceHKL, targetHKL) {
    result := ""

    for char in StrSplit(text) {
        vk := DllCall("VkKeyScanExW",
            "UShort", Ord(char),
            "Ptr", sourceHKL, "Short")

        if (vk = -1) {
            result .= char
            continue
        }

        virtualKey := vk & 0xFF
        modifiers := (vk >> 8) & 0xFF

        scanCode := DllCall("MapVirtualKeyExW",
            "UInt", virtualKey,
            "UInt", 0,
            "Ptr", sourceHKL,
            "UInt")

        targetVK := DllCall("MapVirtualKeyExW",
            "UInt", scanCode,
            "UInt", 3,
            "Ptr", targetHKL,
            "UInt")

        state := Buffer(256, 0)

        if (modifiers & 1) {
            NumPut("UChar", 0x80, state, 0x10)
            NumPut("UChar", 0x80, state, 0xA0)
        }

        if (modifiers & 2)
            NumPut("UChar", 0x80, state, 0x11)

        if (modifiers & 4)
            NumPut("UChar", 0x80, state, 0x12)

        output := Buffer(16, 0)

        count := DllCall("ToUnicodeEx",
            "UInt", targetVK,
            "UInt", scanCode,
            "Ptr", state,
            "Ptr", output,
            "Int", 8,
            "UInt", 4, ; Не менять состояние dead keys при преобразовании.
            "Ptr", targetHKL,
            "Int")

        if (count > 0)
            result .= StrGet(output, count, "UTF-16")
        else
            result .= char
    }

    return result
}
