# Rollback

Backup: `/var/root/restoration/backup-20261230` on the Apple TV, copy in `backups/original-config` here
(except `apt7-old.tar.gz`, which is only on the Apple TV). Steps marked * have not been tried.

- YouTube name, banner and Italian: `apt-get remove com.legacyappletv.youtube` brings back FrontTube's own look
- Apps*: `apt-get remove atv-fronttube com.jellyfintv` (home screen restarts)
- New apps*: `apt-get remove com.legacyappletv.iptv com.legacyappletv.video com.legacyappletv.plaza com.legacyappletv.torrent com.rasdras.atvbrowser`.
  Films, playlists and the list of servers stay; delete `/var/mobile/Library/LegacyVideo.shares` to remove saved passwords.
- Cast, File, emoji: `apt-get remove com.legacyappletv.cast com.legacyappletv.files com.legacyappletv.emoji com.ps.emojiattributes`.
  Tried with dpkg; nothing stays except the font, `/Library/Application Support/LegacyATV/AppleColorEmoji.ttf`.
- Automatic tile order again, after moving a tile by hand*: delete `/var/mobile/Library/FrontTube/tiles-moved-by-hand`
- HTTPS for apt*: `apt-get remove com.legacyappletv.apt-https`
- Certificates*: `apt-get remove com.legacyappletv.cacerts` puts the original trust store back
- Repository*: delete `/etc/apt/sources.list.d/legacyappletv.list`
- Boot script*: `mv /var/root/restoration/disabled/com.blackb0x.postinstall.plist /Library/LaunchDaemons/`
  (this also brings back the upgrade at every boot)
- One original file*: `tar -xzf original-config.tar.gz -C / <path as listed by tar -tzf>`. Restore single files, not the whole
  archive: it contains the dpkg database, which must match what is installed.
