# Punto-Switcher-FR-EN-RU-for-Windhawk

**[Download the Windhawk mod (.wh.cpp)](https://github.com/poneylabs/Punto-Switcher-FR-EN-RU-for-Windhawk/releases/latest/download/fr-ru-switcher.wh.cpp)**

**FR-RU Switcher** is a local Windhawk mod for French and English on classic AZERTY and Russian on ЙЦУКЕН. When you press Space after a recognized word typed in the wrong layout, the mod corrects the word and switches the input layout. French and English share one dictionary, so typing in either language on AZERTY leaves recognized words alone.

Common short words are included. For example, `yf ` becomes `на ` and switches to Russian, while `йт ` becomes `an ` and switches back to AZERTY.

A single **Caps Lock** press toggles capitalization. Press it twice within 300 ms to restore the previous Caps Lock state and correct the selected text or the last word typed in the current field. Corrections work offline. The mod does not use the clipboard or log typing.

Starting with **0.1.13**, double **Caps Lock** corrects selections of up to 512 characters in editable fields that expose the selection through Windows UI Automation. In Windows 11 Notepad and other Rich Edit controls, you can select several lines. If the selection contains both Cyrillic and Latin words, the mod corrects recognized layout mistakes. It switches layouts when the corrected text uses a single alphabet. Tab works as usual.

## Install

Use Windhawk 2.0 beta 1 or later and enable the Windows layouts **French (classic AZERTY)** and **Russian**. The mod also recognizes the ENG profile with a physical AZERTY layout. If the legacy AutoHotkey switcher is running, close it before enabling this mod.

Already installed? See [Update an installed mod](#update-an-installed-mod).

1. Download `fr-ru-switcher.wh.cpp` using the link at the top. Open it in Notepad and copy the entire file.
2. In Windhawk, click **Create a new mod**. If prompted, install the development tools first.
3. Replace all the code in the Windhawk editor with the contents of the downloaded file.
4. Click **Compile mod**. After compilation succeeds, select **Exit editing mode** and make sure **FR-RU Switcher** is enabled.

<details>
<summary>Optional PowerShell installation</summary>

Open an administrator PowerShell in the folder containing the downloaded file and run:

```powershell
& 'C:\Program Files\Windhawk\windhawk-cli.exe' mod install --file (Resolve-Path '.\fr-ru-switcher.wh.cpp').Path
```

</details>

Open **FR-RU Switcher** settings in Windhawk to add your own French, English or Russian words, disable automatic correction, or exclude another application.

## Update an installed mod

Starting with **0.1.6**, the mod checks this repository's GitHub releases in the background about once a day. If a newer version is available, it asks before downloading the file. After you confirm, Windhawk CLI compiles and installs the update in place. Windows may show an administrator prompt. Your custom dictionaries stay in **Settings**. Use **Проверять обновления автоматически** in the mod settings to turn the daily check off.

Starting with **0.1.8**, open **FR-RU Switcher → Settings** in the Windhawk 2.0 interface and click **Check for updates** beside **Save settings**. The check starts immediately, even when the daily check is off.

In **0.1.7** and later, you can also right-click **FR-RU Switcher** in the Windows notification area next to the clock and choose **Check for updates**. Look under the hidden-icons arrow **˄** if the icon is missing from the taskbar.

Starting with **0.1.9**, right-click the blue **AЯ** icon and choose **Pause → 5 min, 10 min, or 15 min** for a temporary pause. Choose **Disable** to stop corrections until you select **Enable**. While correction is off, Caps Lock and typing behave normally. Update checks remain available. The [Windows icon file](assets/fr-ru-switcher.ico) uses the same artwork as the icon built into the mod.

The blue tray icon shows **AZ** or **РУ** for the active window's layout. Starting with **0.1.12**, the rounded letters match the style of the original **АЯ** artwork. During a pause the icon shows a pause symbol and the minutes remaining. Hover over it for the countdown in minutes and seconds. The icon turns red when correction is disabled.

Use the steps below for the first update from 0.1.5 or earlier, or whenever you want to update manually.

Edit the existing **FR-RU Switcher** entry in place. Windhawk stores your dictionary lists in the mod's **Settings** tab, separately from the source code. Keeping the same mod ID, `fr-ru-switcher`, keeps the existing settings. Leave the installed entry in place throughout the update.

1. Download the latest `fr-ru-switcher.wh.cpp` using the link above. Open it in Notepad and copy the entire file.
2. In Windhawk, find the installed **FR-RU Switcher** and click **Edit**.
3. Replace the code in the editor with the downloaded source. Keep its `@id` line as `fr-ru-switcher`.
4. Click **Compile mod**. After compilation succeeds, select **Exit editing mode**.
5. In **FR-RU Switcher → Settings**, confirm that your custom French and English words and your custom Russian words are still there.

Try `ghbdtn` → `привет`, `cgfcb;j` → `спасибо`, `ищтощгк` → `bonjour`, and `руддщ` → `hello` with a space after each word. [Windows test results and dictionary regeneration notes](CHECKS.md).

The bundled frequency lists are derived from [wordfreq 3.1.1](https://pypi.org/project/wordfreq/3.1.1/) by Robyn Speer (Copyright 2022). These lists are available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). [Upstream attributions](https://github.com/rspeer/wordfreq/blob/master/NOTICE.md).
