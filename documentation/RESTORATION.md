# What was changed on 2026-12-30

1. An SSH key was added and the root and mobile passwords were changed (by the owner).
2. Jailbreak boot script disabled. `/etc/setup.sh` ran as root at every boot, including `apt-get upgrade -y`. Its launch
   file moved to `/var/root/restoration/disabled/`. The script itself is untouched.
3. Certificates. 113 roots added to the system's additional trust store. The upstream package has 121; the 8 that are
   not in Mozilla's current list were left out. No Apple file was changed.
4. HTTPS for apt. The old downloader only managed old TLS versions (error -9836).
5. FrontTube and JellyfinTV installed.
6. YouTube add-on. FrontTube's tile is based on Apple's Computers tile and showed its "In casa" banner. The add-on gives it
   a YouTube banner, name and icon, translates the app to Italian when the Apple TV is in Italian, and asks YouTube for
   Italian lists. No file of FrontTube is changed; its identifiers (atv-fronttube, com.atv.fronttube) stay, because its start
   and updates use them. The add-on's code is built on the Apple TV with the compiler unpacked in
   `/var/root/restoration/work/toolchain` (101 MB, not installed; the folder can be deleted).
7. Jellyfin icon. The original was 640x360 and was cropped; the stock size is 284x161.
8. New home screen apps: Internet TV, Video, Cast, File, Nightwave Plaza (written for this device) and Browser. Each is a folder in
   `/Applications/AppleTV.app/Appliances` plus icons; no Apple file is changed.
9. Three background services. Two run as the user mobile: Transmission, and `latvshare`, which reads SMB shares for the Video
   app and answers only on the Apple TV itself (127.0.0.1:9092). The third, `latvfiles`,
   does the work of the File app as root, and listens on a socket file that only mobile and root can open.
10. Cast waits for senders on the home network (UDP 1900, TCP 49494) while the home screen runs.
11. Newer emoji font, used by the home screen process only. The system's font file is unchanged.
12. Tile order, set by the YouTube add-on: Internet TV, Video, Cast, Jellyfin, YouTube, Prime Video, Kodi, Nightwave Plaza, Browser,
   File, then Apple's. Moving a tile with the remote switches this off for good.

The upstream EmojiAttributes package had the flaw described in INSTALLATION: it put 9 entries in `/`. They were removed, and it
was packed again.

Also changed by testing: the package nano was installed and removed again; apt installed nothing else. The first try with the
upstream certificate package put 136 entries in `/`; all were removed and `/` was checked afterwards.

Never run `apt-get upgrade` or `dist-upgrade` here: apt offers to replace dpkg, tar and Cydia.

## Known weak points, not changed
- `/Library/LaunchDaemons`, `/etc/apt`, `/etc/ssh` and `/var/lib/dpkg` belong to the user mobile, so any app running as
  mobile could gain root.
- sshd allows empty passwords and root password login.
- curl and wget on the device still use OpenSSL 0.9.8 and cannot open most modern HTTPS sites.
