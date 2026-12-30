# Installation

All commands run on the Apple TV as root. From this PC: `ssh -F "$env:USERPROFILE\.ssh\appletv3\config" appletv`

The repository is a folder on the Apple TV itself, `/var/lib/legacyappletv/repo`, listed in
`/etc/apt/sources.list.d/legacyappletv.list`. It is not signed, so installs from it need `--allow-unauthenticated`.

    apt-get update
    apt-get --allow-unauthenticated install atv-fronttube com.legacyappletv.youtube com.jellyfintv
    apt-get remove com.jellyfintv

| Package | What it is | Origin |
|---|---|---|
| atv-fronttube 1.0 | YouTube app | unmodified upstream release |
| com.legacyappletv.youtube 1.0-9 | shows FrontTube as YouTube: name, icon, banner, Italian texts; sets the order of the tiles and keeps Computers in the first row | built here, `source/youtube-addon` and `source/artwork` |
| com.jellyfintv 1.0.0-1 | Jellyfin app | upstream release with home screen icons in the right size, `source/jellyfin-icon` (1.0.0 is the original) |
| com.legacyappletv.iptv 1.2-4 | Internet TV: M3U playlists | built here, `source/apps` |
| com.legacyappletv.video 1.1-5 | Video: files on the Apple TV and on SMB 2/3 shares | built here, `source/apps` and `source/smb`; contains libsmb2 6.0.0 (LGPL 2.1) |
| com.legacyappletv.plaza 1.0-4 | Nightwave Plaza radio | built here, `source/apps` |
| com.legacyappletv.torrent 2.77-1 | Transmission as a background service, with a web page | upstream program, launch files from here |
| com.rasdras.atvbrowser 0.3.5-3 | web browser | upstream app, packaged here with its Italian name |
| com.legacyappletv.cacerts 1.0-1 | 113 current Mozilla root certificates | built here, binary from Blackb0x-- |
| com.legacyappletv.apt-https 1.0-1 | modern HTTPS for apt-get | built here, binary from apt7-lib 0.7.25.3-16 |

To add a package: put the .deb in `deb/`, run `py -I tools/mkrepo.py deb apt-repository`, copy the contents of
`apt-repository` to the folder on the Apple TV, then `apt-get update`.

**Check every package first** with `py -I tools/debcheck.py file.deb`. "prefix-field" must be 0: the dpkg 1.14 on this
device ignores that tar field and would scatter the files in `/`. The upstream cainjector package has this flaw.

## Using the players (Internet TV and Video)

| Key | While something plays |
|---|---|
| Play/Pause | pause |
| Left, Right | 10 seconds back or on; hold for bigger steps |
| Select | options: subtitles, audio track, subtitle delay and size |
| Up, Down | Internet TV: change channel. Video: Down opens the options |
| Menu | close the options, then stop |

- Live channels can only be rewound as far as the broadcaster allows (Rai 1: 3 hours).
- Subtitle files: `.srt` or `.vtt` next to the film with the same name, for example `Film.mp4` and `Film.it.srt`.
  Subtitles and audio tracks inside the stream or the film are listed too. The last language chosen is used again.
- Playlists: `/var/mobile/Library/IPTV/playlists.txt`, one `Name|address` per line. A channel can have a subtitle file with
  `#EXTVLCOPT:sub-file=address` above its address.
- Files: mp4, m4v, mov, mp3, m4a in `/var/mobile/Media/Film`. For mkv and avi use Kodi.
- SMB: Video > Aggiungi un server SMB. Address like `192.168.1.10`, or `192.168.1.10/Film` for one share. SMB 2 or 3 only.
  Servers and passwords are kept, readable, in `/var/mobile/Library/LegacyVideo.shares`; only the user mobile and root can open it.
- Torrents: `http://192.168.1.16:9091/transmission/web/` from a computer. A finished mp4 appears in Video; it cannot be
  watched while it downloads.
