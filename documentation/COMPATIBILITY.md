# Compatibility, AppleTV3,2 on 7.9 (12H1006)

"Tested" means seen working on this Apple TV on 2026-12-30.

| Item | Result |
|---|---|
| Home screen icons for YouTube and Jellyfin | Tested, by screenshot |
| FrontTube: start, live YouTube lists | Tested |
| FrontTube: playback | Works (owner, with the remote; also 1080p in a test) |
| FrontTube: search | Used by the owner, results in the log |
| FrontTube: sign-in, quality choice | Not tested |
| YouTube name, icon, banner; removal of the add-on | Tested, by screenshot |
| Italian: menu, home, settings, player buttons | Tested, by screenshot. Sign-in, error and statistics texts are translated but not seen on screen |
| JellyfinTV: start, back to home | Tested |
| JellyfinTV: server, playback | Not tested, needs a Jellyfin server |
| Prime Video (Apple's own tile) | Opens, first screen shown. Sign-in and playback not tested |
| iTunes film store lists | Load. Purchase, rental and playback not tested |
| Netflix | Not possible: Netflix ended support for this model on 2024-07-31 |
| Spotify | No native client found. Candidate: SendspinTV 1.0.0 with a Music Assistant 2.10.7+ server, not installed |
| Internet TV | Tested: Rai 1/2/3, Rai Premium, La7, TV8, Cielo, Rete 4, Canale 5, Italia 1; anime: MAN-GA, Cartoonito, Super!, RetroCrush. TV2000, Nove and Pluto TV refuse this device's encryption |
| Internet TV: rewind, audio track, the channel's own subtitles | Tested on Rai 1: rewind works, tracks can be chosen. Whether the subtitle text appears was not seen (screenshots do not show it) |
| Video: files on the Apple TV, resume, skip | Tested |
| Video: SMB share with password, folders, playback, .srt subtitles, adding and removing a server | Tested against a test server (impacket) on the PC. Not tested against Windows, a NAS, or without a password |
| Cast from Windows 10's own menu | Tested: film (more than 2 minutes, no stalls), photo, music |
| Cast: pause, seek, volume, wrong files, junk requests, while another app is open | Tested with a test sender on the PC |
| Cast from Android, iPhone or other programs; while the Apple TV sleeps or shows the screen saver | Not tested |
| Google Cast (Chromecast button) | Not possible: senders only accept devices with a certificate from Google |
| Miracast (project the PC's screen) | Not possible: needs a Wi-Fi Direct link this system does not offer |
| File: browse, text, information, copy, cancel, move, rename, new folder, delete | Tested, by screenshot, with test files |
| File: refusal to touch base folders | Tested with a build that changes nothing |
| Newer emoji, also joined ones and flags | Tested in Cast's title, by screenshot; other apps not checked one by one |
| Torrent: download from the web page, then watch in Video | Tested with the free film Sintel |
| Nightwave Plaza | Tested: sound, song names, pause |
| Browser | Opens; ansa.it loads with a broken layout, it.wikipedia.org stays blank |
| WebKit6 | Not possible: made for iPhone 4S and 5 on iOS 6 |
| Apple ID: iTunes Store | Signed in by the owner with a six-digit code; the tiles then follow the country of the account. Purchases not tested |
| Apple ID: iCloud | Does not work: the sign-in is refused without a reason in the log, and no code is asked for |
| RaiPlay on demand | Not built: Rai's site rules forbid automated reading of its catalogue without written permission |
| Mediaset Infinity on demand | Not built, not tested. An older report says content behind the login uses Widevine, for which this device has no support |
| AirPlay, Home Sharing | Not tested |
| apt-get update, install, remove; HTTPS repositories | Tested |
| After a reboot: SSH, apt, certificates, home screen, YouTube, Jellyfin | Tested; SSH back after about 1 minute, slow for about 2 more |
