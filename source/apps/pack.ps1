param([Parameter(Mandatory)]$Dylibs,[Parameter(Mandatory)]$Transmission,[Parameter(Mandatory)]$Browser,[Parameter(Mandatory)]$EmojiAttributes)
# Builds the packages of the home screen apps and the repository. Dylibs: folder with the modules built on the Apple TV
# (youtube-addon/build.sh). Transmission: the unpacked BigBoss package 2.77. Browser: the unpacked ATVBrowser release.
# EmojiAttributes: the unpacked data of PoomSmart's package 1.10.4, whose own .deb the dpkg of the Apple TV cannot unpack.
$p=Split-Path (Split-Path $PSScriptRoot); $A='Applications/AppleTV.app'
function Pack($dir,$files) {
  $t=Get-Content "$dir\control"; $id=($t -match '^Package: ')[0].Substring(9).Trim(); $v=($t -match '^Version: ')[0].Substring(9).Trim()
  Get-ChildItem "$p\deb","$p\apt-repository" -Filter "${id}_*" | Remove-Item
  py -I "$p\tools\mkdeb.py" $dir "$p\deb\${id}_${v}_iphoneos-arm.deb" @files }
function Icons($file,$key) { "$A/${key}@720p.png=$PSScriptRoot\icons\${file}@720p.png"; "$A/${key}@1080p.png=$PSScriptRoot\icons\${file}@1080p.png" }
foreach ($x in 'LegacyIPTV','LegacyVideo','LegacyCast','LegacyFiles','LegacyPlaza') {
  $f=@("$A/Appliances/$x.frappliance/$x=$Dylibs\$x.dylib:755","$A/Appliances/$x.frappliance/Info.plist=$PSScriptRoot\$x\Info.plist","$A/Appliances/$x.frappliance/English.lproj/InfoPlist.strings=$PSScriptRoot\$x\InfoPlist.strings")+(Icons $x "com.apple.frontrow.appliance.$($x.ToLower())")
  if ($x -eq 'LegacyIPTV') { $f+="Library/Application Support/LegacyATV/anime.m3u=$PSScriptRoot\anime.m3u" }
  if ($x -eq 'LegacyPlaza') { $f+="$A/Appliances/$x.frappliance/LICENSE.txt=$PSScriptRoot\Plaza-LICENSE.txt","$A/Appliances/$x.frappliance/logo.png=$PSScriptRoot\icons\plaza-logo.png" }
  if ($x -eq 'LegacyCast') { $f+="$A/Appliances/$x.frappliance/icon.png=$PSScriptRoot\icons\cast-icon.png" }
  if ($x -eq 'LegacyVideo') { $f+="usr/libexec/latvshare=$Dylibs\latvshare:755","Library/LaunchDaemons/com.legacyappletv.share.plist=$PSScriptRoot\LegacyVideo\com.legacyappletv.share.plist","Library/Application Support/LegacyATV/libsmb2-LICENCE.txt=$p\source\smb\LICENCE-LGPL-2.1.txt" }
  if ($x -eq 'LegacyFiles') { $f+="usr/libexec/latvfiles=$Dylibs\latvfiles:755","Library/LaunchDaemons/com.legacyappletv.files.plist=$PSScriptRoot\LegacyFiles\com.legacyappletv.files.plist" }
  Pack "$PSScriptRoot\$x\DEBIAN" $f }
# its strings file lacks the name under the tile
$f=Get-ChildItem $Browser -Recurse -File | Where-Object Name -ne 'InfoPlist.strings' | ForEach-Object { $r=$_.FullName.Substring($Browser.Length+1).Replace('\','/'); "$A/Appliances/ATVBrowser.frappliance/$r=$($_.FullName)" + $(if ($_.Name -eq 'ATVBrowser') { ':755' }) }
foreach ($l in 'English','en','it','de','fr','es') { $f+="$A/Appliances/ATVBrowser.frappliance/$l.lproj/InfoPlist.strings=$PSScriptRoot\ATVBrowser\InfoPlist.strings" }
Pack "$PSScriptRoot\ATVBrowser\DEBIAN" ($f+(Icons 'ATVBrowser' 'com.atvbrowser.appliance'))
$f=Get-ChildItem $Transmission -Recurse -File | ForEach-Object { $r=$_.FullName.Substring($Transmission.Length+1).Replace('\','/'); "$r=$($_.FullName)" + $(if ($r -like 'usr/bin/*') { ':755' }) }
Pack "$PSScriptRoot\Torrent\DEBIAN" ($f+"Library/LaunchDaemons/com.legacyappletv.torrent.plist=$PSScriptRoot\Torrent\com.legacyappletv.torrent.plist")
$y="$p\source\youtube-addon"; $f=foreach ($i in 'icon.png','logo.png','splash.png','tile@1080.png','tile@720.png') { "Library/Application Support/FrontTube/Assets/$i=$p\source\artwork\out\$i" }
foreach ($m in 'YouTubeHome','YouTubeItalian') { $f+="Library/MobileSubstrate/DynamicLibraries/$m.dylib=$Dylibs\$m.dylib:755"; $f+="Library/MobileSubstrate/DynamicLibraries/$m.plist=$y\$m.plist" }
Pack "$y\DEBIAN" $f
$e="$p\source\emoji"; $M='Library/MobileSubstrate/DynamicLibraries'
Pack "$e\DEBIAN" @("$M/LegacyEmoji.dylib=$Dylibs\LegacyEmoji.dylib:755","$M/LegacyEmoji.plist=$e\LegacyEmoji.plist")
Pack "$e\EmojiAttributes" @(Get-ChildItem $EmojiAttributes -Recurse -File | ForEach-Object { $r=$_.FullName.Substring($EmojiAttributes.Length+1).Replace('\','/'); "$r=$($_.FullName)" + $(if ($_.Extension -eq '.dylib') { ':755' }) })
Get-ChildItem "$p\deb" -Filter *.deb | ForEach-Object { py -I "$p\tools\debcheck.py" $_.FullName } | Select-String 'prefix-field' | ForEach-Object { if ($_ -notmatch 'prefix-field 0 ') { "BAD: $_" } }
py -I "$p\tools\mkrepo.py" "$p\deb" "$p\apt-repository"
