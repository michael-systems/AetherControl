# Aether Control 0.9.2

[Michael Systems](https://mickpro.net/en/) · [Download 0.9.2](https://github.com/michael-systems/AetherControl/releases/tag/v0.9.2)

**A lightweight, native alternative to Logitech G HUB, styled as a Victorian instrument panel.**

English · [Русский](README.ru.md) (full Russian manual)

![Aether Control dashboard](screenshots/English.png)

Aether Control combines a brass analog battery gauge, amber accents and a mechanical lighting switch with direct device control. It is built in C++20 using Win32 and GDI+, without Electron, background services, an account, telemetry or an Internet connection. The source code is open under the [MIT License](LICENSE).

**0.9.2 pre-release** · Windows 11 x64 · Logitech G502 X PLUS (tested over LIGHTSPEED).

## Michael Systems

The brass **Michael Systems** inscription appears at the top of every screen. Hover to see the address. A left click opens the default browser at [mickpro.net/en/](https://mickpro.net/en/) in English or [mickpro.net/ru/](https://mickpro.net/ru/) in Russian. Changing **Settings → Language** takes effect immediately. Aether makes no background requests, adds no tracking parameters and works offline. If Windows cannot open the link, the status line shows an error.

![Author mark on hover](screenshots/EnglishHover.png)

## Install or update

1. Download the unsigned EXE or extract the portable ZIP to a writable folder. Verify the download with `SHA256SUMS.txt`. To update, choose **Exit Aether** from the tray, back up the old EXE and CFG, then replace only the EXE. Keep `AetherControl.cfg` in the same folder.
2. Exit G HUB and other RGB controllers before launching Aether. Leave HID drivers installed. If Aether reports a conflict, close the competing controller and press F5.
3. Run `AetherControl.exe`. Move the mouse or press F5 if it is asleep. Click the LIGHTSYNC switch to turn its illumination off or restore the previous scene.
4. The tray icon displays battery percentage. Left-click to open the dashboard. Right-click for quick actions or Exit. Enable start with Windows in Settings if desired (launches with `--tray`).

No installer or separate runtime is required. Configuration is stored beside the executable as `AetherControl.cfg`. On normal exit, the mouse's own lighting profile may resume until Aether starts again.

**Switch to Russian.** A fresh installation starts in English, including the tray menu. Open **Control panel › → Settings**. In the **Language** row, click **English** once. To switch back, click **Русский** under **Управление › → Настройки → Язык интерфейса**. The selected language is saved immediately in a writable folder.

A valid CFG from an earlier release takes priority over the default. If the CFG is invalid or unreadable, Aether uses English and leaves the original in place. To save new settings, exit Aether, preserve the file under another name or restore a readable backup, then reopen the app.

## Troubleshooting

### LIGHTSYNC is greyed out or shows External control

Battery and DPI can still update while the actual light differs from the saved setting. Close competing RGB tools, turn the mouse off and on, then check the switch. If the problem recurs, look for **Logitech LampArray Service** (`logi_lamparray_service`) in `services.msc`.

**Optional test.** Changing this service can affect other devices and Windows Dynamic Lighting. Record its startup type and whether it is running. In Properties, stop only this service if running, set **Startup type → Disabled** temporarily and apply. Power-cycle the mouse and check LIGHTSYNC. To undo, restore the exact startup type, apply, and start the service only if it was running before. Leave it stopped if it was stopped. Do not uninstall drivers.

On one Windows 11 system with a G502 X PLUS over LIGHTSPEED and **0.9.1**, starting the service twice changed RGB from `1/5` to `1/7` within about two seconds each time. The light stayed off. Stopping the service or restarting Aether alone did not unlock the switch. Power-cycling the mouse did. With service startup disabled, checks after sleep and a full shutdown passed. We could not reproduce `2/6` or establish its cause. These codes alone cannot identify a controller. This workaround applies to the tested setup. Version 0.9.2 makes no device-side changes. [LampArray investigation](https://mickpro.net/en/lab/lamparray/)

## Features

Hardware checks were performed with 0.9.1. The 0.9.2 pre-release was tested offline.

| Feature | Status in 0.9.2 |
| --- | --- |
| Battery percentage, charging state and low-battery warning | Implemented; battery reading verified |
| One-click LIGHTSYNC on/off, static color, breathing, color cycle and brightness | Physically verified on G502 X PLUS; one LED group |
| Restore lighting at application restart | Physically verified; resume/reconnect recovery implemented but not fully tested |
| DPI | Readout, temporary changes and existing hardware stages; tested |
| Polling rate | 125 / 250 / 500 / 1000 Hz tested using HID++ readback and Windows Raw Input |
| Onboard profiles | View and switch existing enabled profiles; button assignments and G-Shift readout |
| Backup | Read and validate the 4,080-byte user-memory image; no full flash restore |
| Side buttons | Optional local Windows X1/X2 remapping, disabled by default |
| Tray and settings | Battery icon, optional Ctrl+Alt+L, startup, language, animation and local diagnostics |

![Lighting controls](screenshots/Lighting.png)

![Sensor controls](screenshots/Sensor.png)

## Small by design

| Metric | Measured on the development system |
| --- | ---: |
| Portable executable | 650,240 bytes (635 KiB) |
| Offline checks | 490 |
| Interface checks | 48 layouts, including both languages |

Hardware results refer to version 0.9.1. See the [test report](TEST_REPORT.md) for methods and limitations.

## Important: polling rate and onboard memory

The tested mouse rejects direct polling-rate changes while using onboard profiles. Aether therefore switches to an enabled profile with the requested rate when possible. This can change button assignments and the default DPI. Review the confirmation dialog before switching.

If no existing profile has the selected rate, the program may offer to write the rate into an inactive profile. This is a persistent flash operation, requires explicit confirmation, a verified backup and at least 30% battery. Avoid unnecessary writes. **Never disconnect the receiver or turn off the mouse during a write.** If the operation fails, do not repeat it blindly. Keep the backup and diagnostics. Complete flash restoration is not implemented, and reverting the EXE does not restore mouse memory.

Lighting effects use temporary controller memory, not flash. Aether does not install a driver, update firmware, modify pairing or automatically terminate other programs.

## Compatibility and limitations

- Tested on one Logitech G502 X PLUS using its LIGHTSPEED receiver on Windows 11 x64. Direct USB support is implemented but has not been physically tested. Other devices are not claimed to be supported.
- Full remapping of hardware buttons, macro recording/writing, individual LED control, and full flash restoration are not implemented. Local X1/X2 remapping applies to Windows mouse events while Aether is running. It is not per-device hardware remapping.
- The current physical RGB color cannot be read back; the interface shows the known requested scene or profile/ownership status. Charging/low-battery scenarios, real Windows sleep and reboot, physical receiver reconnect and long-term battery consumption still need broader validation.
- Four polling rates were tested with a diagnostic tool using the same backend. Both 500 and 1000 Hz were additionally confirmed in the finished GUI. Raw Input measures event delivery to the application, not USB bus traffic.
- This release covers a subset of G HUB features.

See the [capability matrix](DEVICE_CAPABILITIES.md) and [full Russian manual](README.ru.md) for detailed operating instructions.

## Build from source

Requirements: Windows 11 x64, PowerShell, Visual Studio 2022 or Build Tools with MSVC v143 x64 and a Windows SDK. Run from the repository root:

```powershell
.\build.ps1 -Tests
.\build.ps1
.\build\AetherControl.exe
```

The build script locates the installed compiler and SDK. It requires no network downloads. The original build used MSVC 14.44.35207 and Windows SDK 10.0.26100.0. `-Tests` runs offline checks. Run `.\build.ps1 -Signature` to render the UI in `build\preview` and verify link handling with a simulated browser and mouse. Other build switches compile separate diagnostic tools. **Do not run hardware-writing diagnostic scenarios as ordinary tests**. Some require private baseline files from the original test device, intentionally not distributed. See the Russian manual and test report.

## Architecture and contributions

The initial scope is Logitech mice, starting with G502 X PLUS. The UI, device model, transport and hardware module are separated so that additional devices can be supported at source level. No proprietary plugin system or attempt to implement every brand is required. Contributions are welcome, especially verified hardware compatibility, regression tests and documentation. Please do not include personal memory dumps, configuration files, device identifiers, private paths or raw diagnostic logs in issues or pull requests.

- [Architecture](ARCHITECTURE.md)
- [Device module guide](DEVICE_MODULE_GUIDE.md)
- [Visual design](DESIGN.md)
- [Device capabilities](DEVICE_CAPABILITIES.md)
- [Test report](TEST_REPORT.md)
- [Release notes](RELEASE_NOTES.md)
- [Third-party references and notices](THIRD_PARTY_NOTICES.md)

## License and affiliation

[MIT](LICENSE). Aether Control is an independent project, not affiliated with or endorsed by Logitech. Logitech, G HUB, LIGHTSYNC and LIGHTSPEED are used solely to describe compatibility. The software is provided as is, without warranty.
