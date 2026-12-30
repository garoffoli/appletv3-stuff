#!/bin/bash
# Read-only audit of the Apple TV. Usage: bash -s <section> < audit.sh
# Prints to stdout only: writes nothing, installs nothing, restarts nothing.
# Serial number, UDID, Wi-Fi keys and password hashes are deliberately not read.
PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
h() { echo; echo "===== $*"; }
LT=/Applications/AppleTV.app

system() {
  h "Identity"; date; sw_vers; uname -a
  for k in hw.machine hw.model hw.ncpu hw.activecpu hw.memsize hw.physmem hw.usermem hw.cputype hw.cpusubtype hw.cpufrequency kern.osversion kern.boottime kern.securelevel security.mac.proc_enforce security.mac.vnode_enforce vm.swapusage; do sysctl $k 2>/dev/null; done
  h "Memory"; vm_stat
  h "Timezone"; ls -l /etc/localtime /var/db/timezone/localtime 2>/dev/null
  h "Network interfaces"; ifconfig | sed -r 's/(ether|lladdr) .*/\1 (hidden)/'
  h "Routes"; netstat -rn -f inet
  h "DNS and gateway"; cat /etc/resolv.conf 2>/dev/null; scutil --dns 2>/dev/null | head -30; echo 'show State:/Network/Global/IPv4' | scutil
  h "hosts file"; cat /etc/hosts
  h "Listening ports"; netstat -an -f inet | grep LISTEN
  h "Certificates"; ls -la /usr/lib/ssl /etc/ssl /System/Library/Keychains /private/var/Keychains 2>&1
  ls -la /System/Library/Frameworks/Security.framework 2>&1
  h "OpenSSL and curl"; openssl version -a; curl --version; wget --version | head -1
  h "Processes"; ps aux
  h "Command-line tools"; ls /usr/bin /bin /usr/sbin /sbin /usr/local/bin 2>/dev/null
  h "Libraries in /usr/lib (on disk; Apple's are in the dyld cache)"; ls -la /usr/lib
  h "dyld cache"; ls -la /System/Library/Caches/com.apple.dyld
  h "Frameworks"; ls /System/Library/Frameworks
  h "Private frameworks"; ls /System/Library/PrivateFrameworks
}

packages() {
  h "dpkg architecture"; dpkg --print-architecture; dpkg --version | head -1; apt-get --version | head -1
  h "Installed packages"; dpkg-query -W -f='${Package}\t${Version}\t${Architecture}\t${Status}\n'
  h "Held or broken"; dpkg --audit && echo "(dpkg --audit finished)"; dpkg --get-selections | grep -v 'install$'
}

apt() {
  h "Source files"; for f in /etc/apt/sources.list /etc/apt/sources.list.d/*; do [ -f "$f" ] && { echo "--- $f"; cat "$f"; echo; }; done
  h "Other list files left by the jailbreak"; echo "--- /joshtv.list"; cat /joshtv.list; echo
  h "Configuration"; ls -la /etc/apt/apt.conf.d /etc/apt/preferences.d /etc/apt/trusted.gpg.d; apt-config dump
  h "Methods"; ls -la /usr/lib/apt/methods; for m in http https; do echo "--- $m"; otool -L /usr/lib/apt/methods/$m 2>&1; done
  h "Index URLs that would be fetched (nothing fetched)"; apt-get --print-uris update 2>&1
  h "Cached lists"; ls -la /var/lib/apt/lists
  h "Consistency (simulation)"; apt-get -s -f install 2>&1 | tail -20
  h "Keys"; apt-key list 2>&1 | grep -E '^(pub|uid)'
}

storage() {
  h "Filesystems"; df -h; df -i; mount; h "fstab"; cat /etc/fstab
  h "Usage"; du -sh /var/stash /var/mobile/Library /var/mobile/Media /var/lib /var/cache /var/log /Library /usr 2>/dev/null
  h "Applications"; du -sh /Applications/* 2>/dev/null
  h "Stash"; ls -la /var/stash
}

jailbreak() {
  h "Untether"; ls -la /untether; ls -la /--early-boot
  h "Boot arguments"; sysctl kern.bootargs 2>/dev/null; nvram boot-args 2>/dev/null
  h "Launch daemons"; ls -la /System/Library/LaunchDaemons /Library/LaunchDaemons
  h "Jailbreak launch items"; for f in /Library/LaunchDaemons/*; do echo "--- $f"; cat "$f"; echo; done
  h "rc.d"; ls -la /etc/rc.d 2>&1
  h "Loaded non-Apple jobs"; launchctl list | grep -v 'com\.apple\.'
  h "Substrate filters"; for f in /Library/MobileSubstrate/DynamicLibraries/*.plist; do echo "--- $f"; plutil "$f" 2>/dev/null || cat "$f"; echo; done
  h "Substrate loaded in AppleTV process"; P=$(ps ax | grep 'AppleTV.app/AppleTV' | grep -v grep | awk '{print $1}'); echo "pid: $P"
  h "SSH server settings"; grep -vE '^\s*(#|$)' /etc/ssh/sshd_config; ls -la /etc/ssh
  h "Writable by others, in root-run locations"; find /Library/LaunchDaemons /etc/apt /etc/ssh /etc/rc.d /untether /usr/libexec -perm -0002 ! -type l 2>/dev/null; find /Library/LaunchDaemons /etc/apt /untether -user mobile 2>/dev/null
  h "Setup scripts"; for f in /etc/setup.sh /etc/rc.d/daemonload /mktar.sh /var/root/.profile; do echo "--- $f"; cat "$f"; echo; done
  h "Files changed in the UI app since firmware"; find $LT/ -newer /System/Library/CoreServices/SystemVersion.plist ! -type d 2>/dev/null | head -60
}

native() {
  h "UI app"; ls -la $LT | grep -viE '\.(png|jpg|lproj)$' | head -150
  h "UI app Info.plist"; plutil $LT/Info.plist | head -80
  h "Appliances"; ls -la $LT/Appliances $LT/*.appliance 2>&1 | head -80; ls -d $LT/*.frappliance 2>/dev/null
  h "Sample appliance definitions"; n=0; for f in $LT/*.appliance; do [ -f "$f" ] && { echo "--- $f"; plutil "$f"; n=$((n+1)); [ $n -ge 3 ] && break; }; done
  h "Kodi appliance"; ls -la /Applications/Kodi.frappliance; plutil /Applications/Kodi.frappliance/Info.plist
  h "Icon cache"; ls -la /var/mobile/Library/Caches/AppleTV /var/mobile/Library/Caches/AppleTV/MainMenu 2>&1 | head -80
  h "NewUI"; ls $LT/NewUI 2>/dev/null | head -80
  h "Linked libraries"; otool -L $LT/AppleTV | head -70
  h "Installed apps"; ls -la /Applications/
  h "Crash logs"; ls -lat /var/mobile/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>&1 | head -40
}

tls() {
  h "curl with system defaults, certificate checks on"
  for u in https://www.google.com/ https://www.youtube.com/ https://apt.awkwardtv.org/ https://gsa.apple.com/ https://setup.icloud.com/ https://play.itunes.apple.com/ http://apt.saurik.com/dists/ios/1141.14/Release http://mirrors.kodi.tv/apt/atv2/Packages.gz http://cydia.aestvus.xyz/Packages http://ios.regulad.xyz/dists/stable/Release; do
    printf '%s -> ' "$u"; curl -s -S -m 12 -o /dev/null -w '%{http_code}\n' "$u" 2>&1 | tr '\n' ' '; echo; done
}

case "$1" in system|packages|apt|storage|jailbreak|native|tls) "$1" 2>&1 ;; *) echo "unknown section"; exit 1 ;; esac
exit 0
