
#Requires AutoHotkey v2.0
#SingleInstance Force
SendMode "Input"

doublePressTime := 300
SetStoreCapsLockMode false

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
}

FixLayout() {
    oldClip := ClipboardAll()

    ; Always select the previous word first
    Send "^+{Left}"
    Sleep 120

    ; Copy selected word
    A_Clipboard := ""
    Send "^c"

    if !ClipWait(0.7, 1) {
        Send "{Right}"
        A_Clipboard := oldClip
        return
    }

    text := A_Clipboard

    if (Trim(text) = "") {
        Send "{Right}"
        A_Clipboard := oldClip
        return
    }

    frHKL := DllCall("LoadKeyboardLayoutW",
        "Str", "0000040C", "UInt", 0, "Ptr")

    ruHKL := DllCall("LoadKeyboardLayoutW",
        "Str", "00000419", "UInt", 0, "Ptr")

    sourceHKL := RegExMatch(text, "[А-Яа-яЁё]") ? ruHKL : frHKL
    targetHKL := (sourceHKL = ruHKL) ? frHKL : ruHKL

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
            "UInt", 0,
            "Ptr", targetHKL,
            "Int")

        if (count > 0)
            result .= StrGet(output, count, "UTF-16")
        else
            result .= char
    }

    if (result != text) {
        ; Replace the selected original word
        A_Clipboard := result
        Sleep 120
        Send "^v"
        Sleep 250

        ; Ask the active application to switch to the corrected language.
        ; WM_INPUTLANGCHANGEREQUEST = 0x0050
        try {
            activeWindow := WinGetID("A")
            PostMessage(0x0050, 0, targetHKL, , "ahk_id " activeWindow)
        }
    } else {
        Send "{Right}"
    }

    A_Clipboard := oldClip
}
