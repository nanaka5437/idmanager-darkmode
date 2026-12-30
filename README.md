# idmanager-darkmode

A drop-in DLL that gives [ID Manager](http://www.woodensoldier.info/) 8.1, the classic Japanese password manager by WoodenSoldier, a dark mode.

Put `version.dll` in the same folder as `IDM.exe` and start the program as usual. The DLL does not modify `IDM.exe`, its settings or your data files. Delete it to get the original look back.

> [!NOTE]
> This is an unofficial project and is not affiliated with the author of ID Manager. ID Manager itself is not included in this repository.

## Supported versions

- ID Manager 8.1 (32-bit)
  SHA-256 of `IDM.exe`: `197C8DF90208414EF1CC4376374302CF7DA194AE41461BBA55923459BCB2EDA6`
- Windows 10 version 1903 or later (tested on 64-bit Windows 11 only)

## What turns dark

- Window backgrounds, text, input fields, lists and title bars
- Buttons, check boxes, radio buttons, combo boxes and scroll bars
- The menu bar, menus and the tray menu
- Message boxes
- The Open and Save dialogs (Windows shows its current dialog instead of the old-style one, which has no dark mode)
- The Print and Font dialogs
- The lettering on icons that would be unreadable on a dark background (ACC, PASS, ITEM1, ITEM2, A/Z and FTP)

The Properties window of the printer stays light. Printed text keeps its original colors.

## Building

You need Visual Studio with the "Desktop development with C++" workload.

```bat
build.cmd
```

This creates `build\version.dll` and `build\darkmode.ini`. To run the tests as well:

```bat
build.cmd test
```

## Installation

1. Download the ZIP file from the [Releases](https://github.com/nanaka5437/idmanager-darkmode/releases) page and extract it, or build the DLL yourself.
2. Exit ID Manager.
3. Copy `version.dll` and `darkmode.ini` to the folder that contains `IDM.exe`.
4. Start `IDM.exe`.

To uninstall, exit ID Manager and delete the two files.

Consider trying it on a copy of your ID Manager folder first.

## Settings

Choose the display mode in `darkmode.ini`, next to `version.dll`:

```ini
[DarkMode]
Mode=system
```

| `Mode` | Appearance |
|---|---|
| `system` | Follows the Windows app mode (Settings > Personalization > Colors). Also used when the file is missing or the value is not recognized. |
| `dark` | Always dark. |
| `light` | Always light. The DLL changes nothing, so you see the original look. |

The setting is read once at startup. Restart ID Manager after you edit the file or, with `system`, after you change the Windows app mode.

## How it works

`IDM.exe` loads `VERSION.DLL` at startup, and Windows picks the copy in the program's own folder first. This DLL forwards every call to the real system `version.dll` and, in dark mode, replaces a few drawing functions. It does so only in memory, in the import tables of `IDM.exe`, `comctl32.dll` and `comdlg32.dll`.

| File | Purpose |
|---|---|
| `src/version.cpp` | Color table, function replacement, forwarding to the real `version.dll` |
| `src/version.def` | The 17 forwarded exports |
| `src/settings.cpp` | Reads `darkmode.ini` and the Windows app mode |
| `src/controls.cpp` | Drawing of buttons, menus, borders and other parts that Windows normally draws, the switch to the current file dialog, and the Print and Font dialogs |
| `src/icons.cpp` | Recoloring of the icon lettering |
| `tests/dll_test.c` | Tests for forwarding, colors, dialogs and settings (ID Manager is not required) |

To change the colors, edit `kColors` in `src/version.cpp` and the constants at the top of `src/controls.cpp`.

## Releasing

Push a tag that starts with `v`:

```bat
git tag v1.0.0
git push origin v1.0.0
```

GitHub Actions builds the DLL, runs the tests and publishes a ZIP file on the Releases page. Running the workflow manually only builds the ZIP file, without publishing it.

## Notes

- The DLL is not signed, so antivirus software may warn about it.
- It relies on some undocumented Windows features. A future Windows update may break parts of the appearance.
- Printing on paper and FTP transfers with an external server have not been tested. Printing to PDF and FTP transfers with a local server have.
- The ID Manager license forbids distributing or posting modified versions. Do not redistribute ID Manager bundled with this DLL.

## License

[MIT License](LICENSE). It covers only the source code in this repository, not ID Manager.
