# StormDock

A light dock for Windows 10 and 11: icons on any screen edge, zoom on hover, Windows 7 style glass, a Recycle Bin that shows full or empty. One file, nothing to install.

**[Download StormDock.exe](https://github.com/Link1565v2/StormDock-Public/releases/latest/download/StormDock.exe)**, put it in a folder of its own and run it. Windows may warn that it doesn't know the app: choose More Info, then Run Anyway.

- **Add:** drag files, folders, apps or web links onto the dock, or right-click it. **Move:** drag along the dock. **Remove:** drag away from it, and it goes in a puff of smoke (Settings › Dock can turn that off). Or right-click it and choose Remove This Shortcut. Lock The Dock stops adding and dragging; Undo Last Change brings a removed icon back.
- **Settings:** right-click the dock or the tray icon. Ctrl+Shift+click an icon runs it as administrator.
- **Network locations:** nothing on another PC is touched until that PC has answered a quick check, so an offline one never holds up the dock. Its icon fades and says (Offline); clicking it offers Try Again or Open Anyway.
- **Appearance:** an accent colour for the windows, running indicators and drop marker. Icons bounce when clicked; Settings › Dock turns that off. The names above icons can be any size, font and colour, with or without a background.
- **Icons:** Settings › Icons › Import Icons takes .ico files, pictures, .dll files and whole folders, and keeps its own copies. A set holding `imageres` or `shell32` icons (as a .dll, or files named like `imageres_3.ico`) can also stand in for Windows' own folder, drive and bin icons.
- **Moving from ObjectDock:** Import From ObjectDock finds its setup by itself. ObjectDock's files are only read.

## Settings and backups

Settings are in `%APPDATA%\StormDock\settings.ini`, as plain text. Every change is written safely and also saved as a dated copy in `Documents\StormDock Backups`: the newest 300, then the last from each day. If the settings are missing or damaged at start, the newest good backup is put back.

## Updates

Settings › Updates looks at this repository's releases: Install Automatically, Tell Me First (the default) or Off, and Check Now. Automatic updates wait until nobody has used the PC for 5 minutes and nothing is on the full screen.

A download must come from this repository over HTTPS and match the size and SHA-256 GitHub gives for it, its release's version and, once a signing key is set, StormDock's signature. The old exe is kept beside the new one as `StormDock.old.exe`; if the new one doesn't start within 30 seconds, the old one is put back. Settings aren't touched, and the last result is in `update.ini` beside them. If StormDock can't write to its own folder it says so and changes nothing.

**Making a release:** the version is in `src\version.h`. `tools\release.ps1 -NewKey` makes the signing key, once. `tools\release.ps1 -Version 1.1.0 -Notes "- What's new"` builds and prepares `release\1.1.0`; `-Publish` puts it on GitHub after asking. To test the updater without GitHub: `StormDock.exe --test --data <folder> --update-feed http://127.0.0.1:<port>/latest`.

## Building

`.\build.ps1` (Visual Studio C++ tools). `tools\make_icon.ps1` redraws the icon from `branding\stormdock.svg`. For testing, `StormDock.exe --data <folder>` uses separate settings and backups.

## No warranty

StormDock is provided **as is, with no warranty of any kind**, and you use it **at your own risk**. The StormDock authors aren't liable for any loss or damage from using it. The full terms are sections 15 and 16 of the [AGPL-3.0](LICENSE).

On your PC it writes its settings, imported icons and backups to the folders above, plus a second backup folder if you choose one. Start With Windows adds one startup entry for your account, and Always Visible keeps a strip of the screen free while it runs. Files dropped on its Recycle Bin go to Windows' Recycle Bin, and Empty Recycle Bin deletes what's in there for good. Unless Updates is Off, it contacts GitHub about once a day to look for a new version. Installing one, which only happens when you press Update or have chosen Install Automatically, replaces StormDock.exe and keeps the previous one beside it.

## Licence

[AGPL-3.0](LICENSE). StormDock uses only what comes with Windows and Visual Studio's C++ tools; no other libraries, fonts or icon sets are included.
