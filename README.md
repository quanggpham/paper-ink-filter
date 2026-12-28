# Paper Ink Filter

A small Windows tray app that makes an ordinary monitor look closer to an e-reader page. It is meant for long reading and writing sessions.

- Turns the whole screen grayscale, with dark gray ink on a paper-colored background instead of black on bright white.
- Adds a fine, static paper grain on every monitor. Mouse clicks pass through it.
- Has two sliders: **Warmth** (neutral to warm paper) and **Grain** (none to strong).
- Uses little memory and almost no CPU when idle: 1.7 MB private working set and 0 ms of CPU time over 65 seconds on the development PC.

It changes how the screen looks, not how it works: the monitor still emits light and refreshes as usual. No health benefit is claimed.

## Use

1. Download `eink.exe` from the [latest release](https://github.com/quanggpham/paper-ink-filter/releases/latest) and run it. It starts turned off, with an icon in the notification area. The file is not code-signed, so Windows may show a warning; choose **More info > Run anyway** if you trust it.
2. Click the icon or press `Win+Alt+E` to turn the filter on or off.
3. Right-click the icon for **Settings** and **Exit**.

For the closest match to paper, hold an e-reader or a sheet of white paper next to the monitor, then lower the monitor's brightness with its own buttons until both look equally bright.

There is no installer. Settings are stored in `%APPDATA%\EInkFilter`. To uninstall, exit the app, then delete that folder and `eink.exe`.

## Requirements

64-bit Windows. Tested on Windows 11 only.

## Known limits

- Screenshots and screen recordings may carry the paper color. Turn the filter off first if you need true colors.
- Only one program at a time can change the full-screen color. If another one is active, the app says so and stays off.
- Use alongside Magnifier, Windows color filters and Night Light has not been fully tested.
- The Settings window does not rescale if you drag it to a monitor with a different display scale.

## Build

You need Visual Studio 2022 or its Build Tools, with the C++ workload and a Windows SDK.

```powershell
./build.ps1                # builds build/eink.exe
./build.ps1 -Target test   # builds build/tests.exe
./build/tests.exe          # add --screen to also test the real screen; colors change for a few seconds
```

## How it works

The color comes from a single 5×5 matrix set with `MagSetFullscreenColorEffect` from the Windows Magnification API. The grain is one transparent, click-through window per monitor, drawn once and left alone, so nothing runs per frame. If the app is killed, Windows removes both.

## License

[MIT](LICENSE)

This project is not affiliated with E Ink Corporation.
