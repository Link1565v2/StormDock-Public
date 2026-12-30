# StormDock

A light dock for Windows 10 and 11: icons on any screen edge, one dock or several, zoom on hover, Windows 7 style glass, a Recycle Bin that shows full or empty, optional fences to tidy the desktop, optional skins for other programs' windows, a Start menu in the style of older Windows, and icon packs for Windows itself. Install it, or run it as a single file.

- **[Download The Installer](https://github.com/Link1565v2/StormDock-Public/releases/latest/download/StormDockSetup.exe)** (StormDockSetup.exe): you choose the folder, where backups go, the shortcuts and whether it starts with Windows.
- **[Download StormDock.exe](https://github.com/Link1565v2/StormDock-Public/releases/latest/download/StormDock.exe)** alone: put it in a folder of its own and run it. Nothing is installed.

Neither has a Windows code-signing certificate, so Windows may warn that it doesn't know the app. If you downloaded it from here and want to go ahead, choose More Info, then Run Anyway. Each release has a `.sha256` file beside each of them to check a download against.

## Installing and uninstalling

- **It installs for your Windows account only** and needs no administrator in the usual folder, `%LOCALAPPDATA%\Programs\StormDock`. StormDock updates itself, so your account must be able to change its folder. If you choose one that needs an administrator, such as Program Files, Windows asks once and Setup lets your account change that one folder. Updates then work as usual.
- **Installing over a copy you have** closes StormDock, replaces it and opens it again. Your icons and settings are kept, also when you were using StormDock.exe on its own.
- **Uninstall** from Windows' Settings › Apps. It closes StormDock, puts the normal desktop back if fences are on and Windows' icons, sounds and cursors back if you changed them, and removes the program, its shortcuts and its startup entry. Settings, saved setups, imported icons and backups stay unless you tick them.
- **Without questions:** `StormDockSetup.exe /VERYSILENT /DIR="C:\Some\Folder"`. Add `/BACKUPS="D:\Some\Folder"` to choose where backups go; ones you already have move there unless you add `/MOVEBACKUPS=no`. The uninstaller, `unins000.exe`, takes `/VERYSILENT`, `/REMOVESETTINGS` and `/REMOVEBACKUPS`.

## Using it

- **Add:** drag files, folders, apps or web links onto the dock, or right-click it. **Move:** drag along the dock. **Remove:** drag away from it, and it goes in a puff of smoke (Settings › Docks can turn that off). Or right-click it and choose Remove This Shortcut. Lock The Dock stops adding and dragging; Undo Last Change brings a removed icon back.
- **Settings:** right-click the dock or the tray icon. Ctrl+Shift+click an icon runs it as administrator.
- **Network locations:** nothing on another PC is touched until that PC has answered a quick check, so an offline one never holds up the dock. Its icon fades and says (Offline); clicking it offers Try Again or Open Anyway.
- **Appearance:** an accent colour for the windows, running indicators and drop marker. Icons bounce when clicked; Settings › Docks turns that off. The names above icons can be any size, font and colour, with or without a background.
- **Dock Icons:** Settings › Icons › Dock Icons › Import Icons takes .ico files, pictures, .dll files and whole folders, and keeps its own copies; your files are only read. From .dll and .exe files it keeps only the icons, each as an .ico file, never the program. A folder with folders inside becomes one set for each, listed together under the folder's name, with the icons that weren't in a subfolder under **Main Folder** at the top. Or put everything in one big set. Large folders show progress and can be stopped part-way.
- **Doubles:** Skip Doubles, on unless you turn it off, leaves out any file that is exactly the same as one you already have, whatever it's called, and lists what it skipped. Different pictures with the same name are all kept. Settings › Icons › Dock Icons › Your Icon Sets › Find Doubles clears ones already there: dock icons and saved setups that use one move to the copy that stays, and the rest go to the Recycle Bin.
- **Windows items on the dock:** a set holding `imageres` or `shell32` icons can stand in for Windows' folder, drive and bin icons on your docks and fences. It can be the .dll from any Windows from 95 to 11 (also renamed, or the `.dll.mun` file newer versions keep the icons in), or files named like `imageres_3.ico`. Icons in 16-bit files such as Windows 95's `moricons.dll` can be read too.
- **Moving from ObjectDock:** Import From ObjectDock finds its setup by itself. Each of its docks becomes a dock here. ObjectDock's files are only read.

## More than one dock, or none

- **Add one:** right-click a dock or the tray icon and choose Add A Dock, or use Settings › Docks. It takes a free screen edge and the look of the dock you had, with no icons yet. There can be up to 20.
- **Each dock has its own** icons, edge, screen, size, zoom, glass, icon text, hiding, lock and switches. In Settings, the drop-down at the top says which dock you're changing. Accent colour, icon sets, Hardware Acceleration and Start With Windows are for all of them.
- **Rename, Duplicate, Hide and Remove** are under More… in Settings, and under Docks in the right-click menu. Removing a dock that has icons asks first and makes a backup; Undo Last Change or Restore A Backup brings it back.
- **Move icons between docks** by dragging, or right-click one and choose Move To. A locked dock doesn't take them.
- **Two on one edge** sit in rows. Always Visible docks are nearest the edge, then ones that always show, then ones that hide, which slide out together. Nearer To The Edge and Further From The Edge change the order of docks of the same kind.
- **No docks:** hide or remove them all and StormDock keeps running by the clock, with fences, window skins and updates working. Right-click its icon there to add or show a dock.
- **Going back to an older StormDock** shows your first dock only. The others are in your backups, and StormDock tells you so when you return to this version.

## Desktop fences

Fences are titled glass areas on the desktop that hold your icons. They are off until you turn them on in Settings › Fences, where you choose how to begin: icons sorted by type, one fence for everything, or an empty one.

- **Make one:** right-click the dock or tray icon, then Fences › New Fence. Drag icons in, out and between them. Drag the title to move a fence (it lines up with the others; hold Shift to stop that) and the edges to resize it.
- **Roll up:** double-click the title or use its arrow. A rolled-up fence can open while you point at it. Double-click the bare desktop to hide or show every fence and icon.
- **Looks:** Settings › Fences › Text And Headings has the fonts, sizes, colours and the heading row: a separate bar, a thin line, or blended into the glass. Fences share the dock's glass unless you give them their own in Settings › Glass. Their blur is a still picture of the wallpaper, so a moving wallpaper stands still behind them.
- **Right-click a fence** for its own theme, colour, transparency, sort order, and which new icons go there by type or name. Lock Fences holds them all in place. **Right-click an icon** for Windows' own menu.
- **Folder fences** show what is in a folder, on this PC or another. The network rule above applies to them too.
- **Moving from Stardock Fences:** Settings › Fences › Import Stardock Fences reads its settings or one of its backups, and changes neither. Names, places, sizes, colours and icons come across; rules, tabs and pages don't. Its format isn't published, so this is built from users' descriptions of it and has only been tried on made-up examples.
- **Layouts:** save an arrangement of fences and go back to it later. Undo Last Change covers fences as well.

**Your files stay where they are.** Sorting desktop icons into fences only changes StormDock's settings, and removing a fence leaves its icons on the desktop. Files move only when you do it: dragging to or from a folder fence or another folder (StormDock asks Move, Copy or Shortcut unless you change that), or renaming or deleting an icon.

**Windows' own icons are hidden, not moved,** while fences are on, and come back when fences are turned off or StormDock closes or crashes. A small second StormDock process sees to that. If both are ended at the same moment, the icons stay hidden until StormDock next starts or you restart Explorer. Their positions are saved in `Documents\StormDock Backups\Desktop Icons` when fences are first turned on; Settings › Fences › Put Icons Back restores them.

## Themes

Settings › Themes has 14 looks for the dock, the fences or both: Windows 7 glass, and others in the style of ObjectDock, RocketDock and RK Launcher (slanted trays, metal, carbon, wood, gloss and crystal). They are drawn by StormDock and use none of those programs' pictures. Settings › Glass changes any part of one.

**Your own themes:** when you like what you've made, choose Save As A Theme in Settings › Glass. It appears first in Settings › Themes, under Your Own, and works for the dock, the fences and single fences. Its ⋯ button renames or deletes it; saving again under the same name replaces it.

## Window skins

Window skins put a different frame on other programs' windows: title bar, borders and buttons, and a matching taskbar. They are off until you turn them on in Settings › Window Skins. Sixteen come with StormDock, in the style of Windows XP (three colours, and in black, in red and gold, and in purple with yellow highlights), Zune, Media Center (light, dark, and in purple with yellow highlights), Windows 7, Windows Vista (in its own blue and in black), Windows Classic, Windows 98 and Windows 95. StormDock draws them all itself and uses none of Microsoft's pictures.

- **Every window gets a frame.** A program that uses Windows' own title bar gets the skin's whole title bar. One that draws its own, such as a browser, Notepad, Terminal or File Explorer, keeps its tabs where they are, with the skin's edge around the window and the skin's buttons in the corner. Its tabs and toolbar take the skin's colour, and File Explorer gets round Back and Forward arrows; Colour Their Toolbars Too in Settings › Window Skins › Programs turns that off. Inside File Explorer the scroll bars, column headings and status bar match the skin too, which Skin Inside File Explorer on the same page turns off; in dark mode they stay as they are. If File Explorer ever crashes twice that way, StormDock stops doing it by itself. Those programs can be set to Colours Only or Leave Alone instead. What's inside other programs stays as it is unless you turn on Skin Inside Ordinary Programs there: buttons, tabs, lists, scroll bars and boxes to tick then match the skin wherever a program uses Windows' own, and stay as they are where it draws its own or uses dark mode. A program that crashes twice that way keeps its frame and goes back to plain insides.
- **Light and dark, and a skin for each program:** One For Light, One For Dark changes the skin with Windows' own light and dark setting. On the Programs page, the button beside an open program gives it a skin of its own; the rest keep the one you chose.
- **The taskbar** gets a bar in the skin's look, with a Start button and a named button for each window. It is as tall as the taskbar was in that Windows, so your windows get a little more room; As Tall As Windows' Own keeps today's height. Windows' own taskbar is hidden while it shows, and comes back when you turn the bar off in Settings › Window Skins › Taskbar or StormDock closes or crashes. Right-click the bar to see Windows' one for a moment. Programs pinned to Windows' taskbar show as small icons beside Start; Show Pinned Programs turns them off. Pin and unpin them on Windows' own.
- **Icons by the clock:** on Windows 11, icons you've set to always show in Windows' Settings (Taskbar › Other System Tray Icons) stay in view on StormDock's bar too, and work as usual. To choose them from the bar, right-click its arrow, or right-click an empty part and use Always Show By The Clock. It's the same setting either way. The arrow opens the rest.
- **The Start button** can be the skin's own, one of StormDock's round orbs, or yours, with any skin: Settings › Window Skins › Start Button. Import takes .png, .bmp, .ico and other pictures, holding one look or three, one below another: usual, pointed at and pressed, as buttons made for other Start menus do. See-through edges are kept. Each is copied into StormDock's folder and can be any height; one taller than the bar stands over its edge, as Vista's did. It shows on StormDock's bar, not on Windows' own.
- **Which programs:** the Programs list has Every Program It Suits, or Only The Ones I Choose. Many games, launchers, security programs and password managers are known to StormDock and never loaded into, and neither is anything run as administrator. If you have a game with anti-cheat that isn't left out, turn it off in the list first.
- **Your own:** Make Your Own starts from the chosen skin and shows each change as you make it. Pick a look (Original XP, Glossy, Zune, Windows 7 or Windows Vista) and a main colour, and StormDock works out the matching shades. The buttons can have colours of their own. The ⋯ button changes, exports or deletes one, and Import adds one somebody sent you. A `.stormskin` file is plain text with colours, sizes and, if its maker added them, pictures for the title bar, edges and buttons. Nothing in it can run. Export one to see how it's written.
- **Glass skins** show a blurred still of the wallpaper, not the windows behind.

**How it works, and the risk:** nothing is loaded into programs that draw their own title bar, except File Explorer: their frame is a separate window that follows them. To draw the frame or the inside of a program with an ordinary title bar, or what's inside File Explorer, StormDock loads a small file into that program while it runs. No program or Windows file is changed, and every window gets its usual frame back when you turn skins off or StormDock closes or crashes. The small file stays loaded, doing nothing, until that program closes. A fault in it could crash the program, and with File Explorer that means the taskbar and desktop restart too. Some security programs may object to it. StormDock leaves a program out after it crashes twice while wearing a skin, turns skins off if several crash within an hour, and pauses them after three starts that end early.

## Start menu

A Start menu laid out as in Windows 7, Windows Vista, Windows XP or Windows 98. It is off until you turn it on in Settings › Start Menu. StormDock draws it itself.

- **Opens with** the Windows key, the Start button, or both; each has a switch. Shortcuts such as Windows and E carry on as they are. Hold Shift while clicking Start, or press Ctrl+Esc, for Windows' own Start, which also opens whenever StormDock isn't running.
- **On the left** are the programs you pin, then the ones you use most, by Windows' own count. Right-click one to pin it, take it off the list, run it as administrator or add it to a dock. Drag pinned ones to change their order. All Programs lists the rest in their folders.
- **Type to search** programs, settings and your files.
- **On the right** are your folders, Settings, Control Panel and Run, and at the bottom the ways to finish: shut down, restart, sleep, lock, log off or switch user.
- **The look** goes with the window skin you use, or stays as Windows 7, XP, Vista or 98. The 98 one is a single list with a stripe down its side: pinned programs, then Programs, Documents and Settings, which open beside it, then Find, Help, Run, Log Off and Shut Down. Typing searches there too. Vista's is on dark glass, with buttons to shut down and to lock beside the search box. The XP one takes the skin's colours, including ones you pick in Make Your Own.
- While a program that runs as administrator is in front, Windows doesn't tell StormDock about keys, so the Windows key opens Windows' own Start.

## System Icons

System Icons change the icons in Windows itself, such as This PC, the Recycle Bin, drives and folders. They are kept apart from Dock Icons, and nothing in Windows changes until you choose Apply. Your docks can use them too: they're listed under System Icons when you pick a dock icon.

- **Add a pack:** Settings › Icons › System Icons › Add A Pack takes a folder of .ico files or pictures, or the icon files from an older Windows (`shell32.dll` from 95 to XP, and `imageres.dll` as well from Vista on). It also takes an icon pack in one file (.zip, and .7z or .rar where Windows can open them). StormDock keeps its own copies. From .dll and .exe files it takes only the icons, each saved as an .ico file; the program itself is never run or kept. No icons come with StormDock.
- **See what goes where:** the page shows every Windows icon with the picture it would get, worked out from the icon's number or the file's name (`Recycle Bin Full.ico`, `imageres_109.ico`). Anything the pack doesn't have stays as Windows has it.
- **One at a time:** click an icon to choose another picture for it, leave it alone, use just that one in Windows straight away, or put just that one back. The rest stay as they are. **Apply To Windows** does everything on the page at once.
- **Make your own pack:** Make A Pack creates a template: a folder for each group and a Read Me with the name each picture needs. It can start blank or filled with the icons you have now to draw over. It can also save the icons chosen on the page as a .zip. Icons taken from Windows belong to Microsoft, so only share ones you made or may pass on.
- **Beside the clock:** packs can also have the network, Wi-Fi, volume and battery icons. The page finds them in the files older versions of Windows kept them in: `pnidui.dll`, `SndVolSSO.dll`, `netshell.dll`, `stobject.dll`, `sndvol32.exe` and `systray.exe`, and cuts the battery pictures out of `batmeter.dll`. Windows 11 draws its own from a font, so icons saved from that are found by their code (`Ethernet (E839).ico`). They show on StormDock's skinned taskbar (Settings › Window Skins). Windows' own taskbar has no setting for them, so it keeps its own.
- **Put Back** brings back the icons from just before StormDock's, the very first ones it found, or Windows' own. The first record is made before anything changes and is never replaced; a copy goes in the backup folder, under `Windows Icons`.
- **If something goes wrong:** a change that is cut short, by a power cut for example, is put right when StormDock next starts. If StormDock won't start, `StormDock.exe --windows-icons before` (or `windows`, for Windows' own) puts the icons back without opening anything else. Failing that, `%LOCALAPPDATA%\StormDock Windows Icons` has two .reg files that do it without StormDock, and a Read Me. Uninstalling puts the icons back first.

**How it's done:** with settings Windows has for this, for your account only. No Windows file is replaced or changed. **Ordinary folders** are the exception: Windows has one setting for them for the whole PC, so they are a separate switch, off to begin with, that needs an administrator and changes them for everyone who uses the PC.

**What Windows doesn't let it change:** file types that belong to an app (on Windows 11 that includes .txt, .jpg, .png, .mp3 and .mp4), programs' own icons, the Start button, File Explorer's buttons, and on Windows 11 the small pictures beside the pinned Downloads, Documents, Pictures, Music and Videos in the sidebar, though the folders themselves change. A drive is set by its letter, so one you plug in later needs Apply again. Choosing another Windows theme can put back This PC, Network, your user folder and the Recycle Bin; Apply again to have yours.

System Icons belong to this PC, so saved setups and Undo Last Change leave them alone.

## Sounds and cursors

Settings › Sounds & Cursors changes the sounds and mouse pointers in Windows itself, the same way System Icons changes its icons. Nothing changes until you choose Apply, and it's for your account only.

- **Add a pack:** Add A Pack takes a folder, single files, or a pack in one file (.zip or .themepack, and .7z or .rar where Windows can open them). Sounds can be .wav, .mp3, .m4a, .wma or .flac; cursors .cur or .ani. StormDock keeps its own copies. No sounds or cursors come with StormDock.
- **Older Windows:** give it the sounds or cursors folder of an older Windows, or of a Plus! pack, and it works out which file is for what. A folder with several sets in it, such as Jungle, Musica and Utopia, gives you a list to choose from. Theme files and the `install.inf` of cursor packs are read as well.
- **Try them first:** ▶ plays a sound, and pointing at a cursor shows it on your mouse. Nothing in Windows changes.
- **One at a time:** click a sound or cursor to choose another file for it, turn it off, leave it alone, use just that one in Windows straight away, or put just that one back.
- **What a set doesn't have** stays as it is in Windows. A switch silences the rest instead, or uses Windows' plain cursors for them.
- **Signing in:** Windows no longer plays a sound for this, so StormDock does when it starts, once each time you sign in. It needs Start With Windows. Windows no longer plays the ones for shutting down and logging off either, and StormDock can't, so they aren't listed.
- **Make your own pack:** Make A Pack creates a template with a Read Me that has the name each file needs, blank or filled with the ones you have now. It can also save what's on the page as a .zip. Sounds and cursors taken from Windows belong to Microsoft, so only share ones you made or may pass on.
- **Put Back** brings back what you had just before StormDock's, the very first ones it found, or Windows' own. The record is made before anything changes, with a copy in the backup folder under `Windows Sounds` or `Windows Cursors`. A change that is cut short is put right when StormDock next starts. If StormDock won't start, `StormDock.exe --windows-sounds before` or `--windows-cursors before` puts them back (or `windows`, for Windows' own), and `%LOCALAPPDATA%\StormDock Windows Sounds` and `StormDock Windows Cursors` have .reg files that do it without StormDock. Uninstalling puts them back first.

Choosing another Windows theme, or a pointer style or size in Windows' settings, can put others on. Apply again to have yours back. Saved setups and Undo Last Change leave these alone, as they do System Icons.

## Saved setups

Settings › Saved Setups keeps how StormDock is set up under a name, so you can go back to it or move it to another PC. Saved setups are also in the menu you get by right-clicking the dock.

- **Save Settings As:** pick a name and what to keep: icons and their order, the look, position and behaviour, and fences.
- **Use one:** you see what's in it and choose which parts to use. Your settings are backed up first, and Undo Last Change goes back in one step.
- **Save Over, Rename and Delete** are beside each one. Saving over and deleting ask first, and can be undone until StormDock closes. Each version is also kept in the backup folder, in `Saved Setups`.
- **Export** puts one or more setups, your own themes or what you're using now in one `.stormdock` file. The pictures your icons use can go with them. **The file includes the names and locations of your shortcuts, folders and fences**, so share it only with people who may see those.
- **Import** shows what's in the file before anything changes, including what isn't on this PC. Those icons are kept, so they work once the program or file is there. Your own folders, such as Desktop and Documents, are matched to the other PC's.

Exports don't include the files and programs themselves, the backup folders, the update choice, Start With Windows, Hardware Acceleration or saved fence layouts. A setups file can't run anything, and a damaged one, or one from a newer StormDock, is refused. Shortcuts in it can point to anything, though, so look through the list if it came from someone else.

## Settings and backups

Settings are in `%APPDATA%\StormDock\settings.ini`, as plain text. Every change is written safely and also saved as a dated copy in `Documents\StormDock Backups`, or another folder you choose: the newest 300, then the last from each day. If the settings are missing or damaged at start, the newest good backup is put back.

**Where backups go is up to you.** Choose the folder in Setup, or in Settings › Backups with Change…, and StormDock offers to move the ones you have. Each is copied and checked before the old one is removed. The folder has to be on this PC; one on the network can hold the second copy instead. If the folder can't be used, such as on an unplugged drive, StormDock tells you and backups go to `Documents\StormDock Backups` until it's back. The choice is kept in the registry, under `HKEY_CURRENT_USER\Software\StormDock`, so it's still known if the settings are lost.

## Updates

Settings › Updates looks at this repository's releases: Install Automatically, Tell Me First (the default) or Off, and Check Now. Automatic updates wait until nobody has used the PC for 5 minutes and nothing is on the full screen. Updating works with window skins on, and nothing has to be closed or restarted: the new version's skin parts go beside the old ones, which are taken away once no program is using them.

A download must come from this repository over HTTPS and match the size and SHA-256 GitHub gives for it, its release's version and, once a signing key is set, StormDock's signature. The old exe is kept beside the new one as `StormDock.old.exe`; if the new one doesn't start within 30 seconds, the old one is put back. Settings aren't touched, and the last result is in `update.ini` beside them. If StormDock can't write to its own folder it says so and changes nothing.

**Making a release:** the version is in `src\version.h`. `tools\release.ps1 -NewKey` makes the signing key, once. `tools\release.ps1 -Version 1.1.0 -Notes "- What's new"` builds and prepares `release\1.1.0`, with the installer and a checksum for each; `-Publish` puts it on GitHub after asking. To test the updater without GitHub: `StormDock.exe --test --data <folder> --update-feed http://127.0.0.1:<port>/latest`.

## Building

`.\build.ps1` (Visual Studio C++ tools). `.\build.ps1 -Setup` also builds the installer from `installer\setup.iss`, with [Inno Setup 6](https://jrsoftware.org/isinfo.php); `tools\make_setup_art.ps1` redraws its pictures. `tools\make_icon.ps1` redraws the icon from `branding\stormdock.svg`. For testing, `StormDock.exe --data <folder>` uses separate settings and backups.

## No warranty

StormDock is provided **as is, with no warranty of any kind**, and you use it **at your own risk**. The StormDock authors aren't liable for any loss or damage from using it. The full terms are sections 15 and 16 of the [AGPL-3.0](LICENSE).

On your PC it writes its settings, saved setups, imported icons and backups to the folders above, plus a second backup folder if you choose one. A backup folder of your own choice is noted in the registry. Start With Windows adds one startup entry for your account, and Always Visible keeps a strip of the screen free while it runs. Window skins, if you turn them on, load a small file from StormDock's settings folder into other running programs. System Icons, once you apply them, change icon settings in your account's registry and in the `desktop.ini` of folders such as Documents, plus one setting for the whole PC if you turn on ordinary folders. Sounds and cursors, once you apply them, change the sound and pointer settings in your account's registry. Fences, if you turn them on, hide Windows' own desktop icons while StormDock runs. Moving, copying, renaming or deleting a file in a fence does the same to the real file. Files dropped on its Recycle Bin go to Windows' Recycle Bin, and Empty Recycle Bin deletes what's in there for good. Unless Updates is Off, it contacts GitHub about once a day to look for a new version. Installing one, which only happens when you press Update or have chosen Install Automatically, replaces StormDock.exe and keeps the previous one beside it.

## Licence

[AGPL-3.0](LICENSE). StormDock uses only what comes with Windows and Visual Studio's C++ tools; no other libraries, fonts or icon sets are included. The installer is made with Inno Setup, under [its own licence](https://jrsoftware.org/files/is/license.txt).
