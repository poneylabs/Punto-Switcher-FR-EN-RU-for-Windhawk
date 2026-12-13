# Punto-Switcher-FR-EN-RU-for-Windhawk

**[Download the Windhawk mod (.wh.cpp)](https://github.com/poneylabs/Punto-Switcher-FR-EN-RU-for-Windhawk/releases/latest/download/fr-ru-switcher.wh.cpp)**

**FR-RU Switcher** is a local Windhawk mod for French and English on classic AZERTY and Russian on ЙЦУКЕН. When you press Space after a recognized word typed in the wrong layout, the mod corrects the word and switches the input layout. French and English share one dictionary, so typing in either language on AZERTY leaves recognized words alone.

Common short words are included. For example, `yf ` becomes `на ` and switches to Russian, while `йт ` becomes `an ` and switches back to AZERTY.

A single Caps Lock press toggles capitalization. Press it twice within 300 ms to restore the previous Caps Lock state and correct the last word typed in the current field. The mod works offline and does not use the clipboard or log typing.

## Install

Use Windhawk 2.0 beta 1 or later and enable the Windows layouts **French (classic AZERTY)** and **Russian**. The mod also recognizes the ENG profile with a physical AZERTY layout. Download the mod file above, open an administrator PowerShell in the folder containing it, and run:

```powershell
& 'C:\Program Files\Windhawk\windhawk-cli.exe' mod install --file (Resolve-Path '.\fr-ru-switcher.wh.cpp').Path
```

If the legacy AutoHotkey switcher is running, close it before enabling the Windhawk mod. Open **FR-RU Switcher** settings in Windhawk to add your own French, English or Russian words, disable automatic correction, or exclude another application.

Try `ghbdtn` → `привет`, `cgfcb;j` → `спасибо`, `ищтощгк` → `bonjour`, and `руддщ` → `hello` with a space after each word. [Windows test results and dictionary regeneration notes](CHECKS.md).

The bundled frequency lists are derived from [wordfreq 3.1.1](https://pypi.org/project/wordfreq/3.1.1/) by Robyn Speer (Copyright 2022). These lists are available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). [Upstream attributions](https://github.com/rspeer/wordfreq/blob/master/NOTICE.md).
