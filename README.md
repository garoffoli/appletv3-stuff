# appletv3-stuff

Apps, packages and notes that make a jailbroken Apple TV 3 (AppleTV3,2 / A1469, software 7.9) useful again. Everything runs
from the original home screen and is used with the original remote.

Built and tested on one Apple TV. What works, and what does not, is in [COMPATIBILITY.md](documentation/COMPATIBILITY.md).

## What is here

| Folder | Content |
|---|---|
| `apt-repository/` | Installable packages, with the index files `apt-get` needs |
| `source/apps/` | Internet TV, Video, Cast, File and Nightwave Plaza, plus the packaging of Browser and Torrent |
| `source/smb/` | The helper that lets Video open SMB 2/3 shares |
| `source/files/` | The helper that does the work of the File app |
| `source/emoji/` | Add-on that uses a newer emoji font (font not included) |
| `source/youtube-addon/`, `source/artwork/` | YouTube name, icon, banner and Italian texts for FrontTube; order of the tiles |
| `source/cacerts/`, `source/apt-https/` | Current root certificates, and HTTPS for apt |
| `source/jellyfin-icon/` | Home screen icon in the right size for JellyfinTV |
| `source/accountlog/` | Small tool to read sign-in errors from the system log, with addresses and tokens masked |
| `tools/`, `ssh/` | Package and repository builders, package checker, SSH setup for Windows |
| `audit/` | State of the device before the changes |
| `documentation/` | [Installation](documentation/INSTALLATION.md), [changes made](documentation/RESTORATION.md), [rollback](documentation/ROLLBACK.md), [troubleshooting](documentation/TROUBLESHOOTING.md) |

Start with [INSTALLATION.md](documentation/INSTALLATION.md). Never run `apt-get upgrade` on this device.

## Building

The apps are compiled on the Apple TV itself with gcc 4.2, without Apple's SDK headers. `source/smb/build.sh` also needs the
libsmb2 6.0.0 sources. `source/apps/pack.ps1` then builds the packages and the repository; it needs the compiled files, a
Transmission build and the ATVBrowser release, which are not included as sources here.

## Other people's work

| Package | Origin | Licence |
|---|---|---|
| atv-fronttube | [FrontTube](https://github.com/icedcherrybrownielatte/FrontTube) | GPL-3.0 |
| com.jellyfintv | [JellyfinTV](https://github.com/mcMineyC/JellyfinTV) | not confirmed, see the project |
| com.rasdras.atvbrowser | [ATVBrowser](https://github.com/RASDRAS/ATVBrowser) | MIT |
| com.legacyappletv.torrent | [Transmission](https://github.com/transmission/transmission) | GPL |
| com.legacyappletv.video | contains [libsmb2](https://github.com/sahlberg/libsmb2) 6.0.0 | LGPL-2.1 |
| com.legacyappletv.plaza | icon and addresses from [Nightwave Plaza](https://github.com/nightwaveplaza/app-ios) | MIT |
| com.legacyappletv.cacerts | installer from [Blackb0x--](https://github.com/regulad/Blackb0x--), certificates from Mozilla | AGPL-3.0 |
| com.legacyappletv.apt-https | downloader from apt7-lib (Telesphoreo) | GPL |
| com.ps.emojiattributes | [EmojiAttributes](https://github.com/PoomSmart/EmojiAttributes) 1.10.4 by PoomSmart, only packed again so that the old dpkg here can unpack it | GPL-3.0 |
| com.legacyappletv.emoji | after [EmojiFontManager](https://github.com/PoomSmart/EmojiFontManager) by PoomSmart | GPL-3.0 |

Not affiliated with Apple, Google, Jellyfin, Nightwave Plaza or any broadcaster. Names and logos belong to their owners.
