# Troubleshooting

- **Slow or no SSH for a few minutes after an install or a reboot:** normal, the home screen restart takes the whole processor.
- **FrontTube does not play:** in the app, Settings > Export logs. Full log: `/var/mobile/Library/FrontTube/log.txt`.
- **YouTube shows the wrong banner, or is in English:** see `addon-home.txt` and `addon-app.txt` in `/var/mobile/Library/FrontTube`. A new
  FrontTube version may have new texts; those stay in English until added to `source/youtube-addon/italian.h`.
- **Jellyfin icon does nothing:** after 3 failed starts it disables itself; delete `/var/mobile/Library/Caches/JellyfinTV.boot`.
- **apt: SSL -9836:** the server refused the TLS version. `apt-config dump | grep methods` should name legacyappletv.
- **apt: SSL -9807:** the site's certificate is not trusted. Do not work around it.
- **apt: NO_PUBKEY:** that repository's signing key is not installed.
- **Internet TV or Video:** logs in `/var/mobile/Library/Logs/LegacyIPTV.log` and `LegacyVideo.log`. After failed starts an app
  disables itself; delete `/var/mobile/Library/Caches/LegacyIPTV.boot` or `LegacyVideo.boot`.
- **SMB "Il server non risponde":** wrong address, server off, or a server that only offers SMB 1. Some servers never answer a wrong
  password; that also ends here, after 15 to 30 seconds.
- **Cast: the PC does not list Apple TV:** both must be on the same network and the Apple TV awake; after a restart wait a minute.
  Log: `/var/mobile/Library/Logs/LegacyCast.log`.
- **File "Il servizio dei file non risponde":** `launchctl load /Library/LaunchDaemons/com.legacyappletv.files.plist`. Log:
  `LegacyFiles.log` in the same folder.
- **Emoji shown as a question mark:** the font is missing, or the add-on disabled itself after 3 failed starts; see
  `LegacyEmoji.log`, delete `/var/mobile/Library/Caches/LegacyEmoji.boot`.
- **A channel does not open:** many broadcasters require newer encryption than this device has.
- **High load average in `uptime`:** normal here, sleeping system services are counted.
