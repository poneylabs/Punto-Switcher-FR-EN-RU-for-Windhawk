#Requires AutoHotkey v2.0
; Запускать вместо основной версии: тест подключает её и регистрирует hotstring.
; Только синтетические строки; клавиатуру и буфер обмена тест не трогает.
SetTimer RunTests, -1
#Include ../FR-RU-Switcher.ahk

RunTests() {
    try {
        fr := DllCall("LoadKeyboardLayoutW", "Str", "0000040C", "UInt", 0, "Ptr")
        ru := DllCall("LoadKeyboardLayoutW", "Str", "00000419", "UInt", 0, "Ptr")
        Assert(fr != 0 && ru != 0, "Загрузка HKL")
        for pair in [["ghbdtn", "привет"], ["cgfcb;j", "спасибо"],
            ["Ghbdtn", "Привет"], ["GHBDTN", "ПРИВЕТ"]] {
            Assert(ConvertText(pair[1], fr, ru) == pair[2], "FR->RU " pair[1] " => " ConvertText(pair[1], fr, ru))
            Assert(ConvertText(pair[2], ru, fr) == pair[1], "RU->FR " pair[2])
        }
        for pair in [["ищтощгк", "bonjour"], ["жуксш", "merci"],
            ["Ищтощгк", "Bonjour"], ["ЖУКСШ", "MERCI"]] {
            Assert(ConvertText(pair[1], ru, fr) == pair[2], "RU->FR " pair[1])
            Assert(ConvertText(pair[2], fr, ru) == pair[1], "FR->RU " pair[2])
        }
        Assert(ConvertText("cgfcb,j", fr, ru) == "спасиьо", "Запятая AZERTY соответствует ь")
        Assert(ConvertText("ghbdtn ", fr, ru) == "привет ", "Один пробел")
        Assert(ConvertText("🙂", fr, ru) == "🙂", "Неизвестный символ")
        for app in ["Enpass.exe", "EnpassHelper.exe", "KeePassXC.exe", "Bitwarden.exe",
            "1Password.exe", "ProtonPass.exe", "CredentialUIBroker.exe", "LogonUI.exe"]
            Assert(IsExcludedProcess(app), "Исключение " app)
        Assert(!IsExcludedProcess("notepad.exe"), "Блокнот разрешён")
        Assert(!IsExcludedProcess("my-enpass-notes.exe"), "Исключения привязаны к имени")
        ; Проверка каждой зарегистрируемой строчной пары через реальные Windows HKL.
        CheckDictionary(FrenchWords, fr, ru)
        CheckDictionary(RussianWords, ru, fr)
        FileAppend "PASS: core, exclusions, dictionary mapping; AHK " A_AhkVersion "`n", "*", "UTF-8"
        ExitApp 0
    } catch as err {
        FileAppend "FAIL: " err.Message "`n", "*", "UTF-8"
        ExitApp 1
    }
}

Assert(condition, label) {
    if !condition
        throw Error(label)
}

CheckDictionary(words, sourceHKL, targetHKL) {
    french := "azertyuiopqsdfghjklmùwxcvbn,;:!éèçà"
    russian := "йцукенгшщзфывапролджэячсмитьбю.2790"
    source := (sourceHKL & 0xFFFF) = 0x040C ? french : russian
    target := source = french ? russian : french
    for word in StrSplit(words, " ") {
        trigger := ""
        for letter in StrSplit(word) {
            pos := InStr(source, letter)
            if !pos {
                trigger := ""
                break
            }
            trigger .= SubStr(target, pos, 1)
        }
        if trigger != ""
            Assert(ConvertText(word, sourceHKL, targetHKL) == trigger, "Карта Windows: " word)
    }
}
