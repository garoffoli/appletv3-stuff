# Sets up key-based SSH access to the Apple TV, then changes its default passwords.
# You type every password yourself, straight into ssh/passwd. Nothing is stored or logged.
#
# On this PC it only creates %USERPROFILE%\.ssh\appletv3\ (key, config, known_hosts).
# Your normal SSH configuration is not touched: legacy algorithms apply only to
# connections made with "ssh -F <that config> appletv".
# On the Apple TV it adds one line to /var/root/.ssh/authorized_keys, then runs passwd.
#
# To undo the key: delete the line ending in "appletv3-restoration" from that file.

$ip  = '192.168.1.16'
$dir = Join-Path $env:USERPROFILE '.ssh\appletv3'
$key = Join-Path $dir 'id_rsa'
$cfg = Join-Path $dir 'config'
$kh  = Join-Path $dir 'known_hosts'
# Host key fingerprint seen when this device identified itself as AppleTV3,2 / 12H1006.
$expected = 'SHA256:B5srDjwyszKZBeCctNmOqGEQOCXkSTdOCvKumgL5F+c'

function Stop-Setup($message) { Write-Host "`nSTOPPED: $message" -ForegroundColor Red; exit 1 }

New-Item -ItemType Directory -Force $dir | Out-Null

if (-not (Test-Path $key)) {
    # RSA because the Apple TV's OpenSSH 5.2 does not support newer key types.
    # Started through cmd so that the empty passphrase survives PowerShell 5.1 quoting.
    cmd /c "ssh-keygen -q -t rsa -b 3072 -N """" -C appletv3-restoration -f ""$key"""
    if (-not (Test-Path "$key.pub")) { Stop-Setup 'the key could not be created.' }
}

$k = $key -replace '\\', '/'
$h = $kh  -replace '\\', '/'
$lines = @(
    'Host appletv'
    "    HostName $ip"
    '    User root'
    "    IdentityFile ""$k"""
    '    IdentitiesOnly yes'
    "    UserKnownHostsFile ""$h"""
    '    StrictHostKeyChecking yes'
    '    HostKeyAlgorithms ssh-rsa'
    '    PubkeyAcceptedAlgorithms +ssh-rsa'
    '    ConnectTimeout 10'
    '    ServerAliveInterval 15'
)
[IO.File]::WriteAllLines($cfg, $lines)

# Pin the host key, and only if it is the one already seen.
$scan = cmd /c "ssh-keyscan -T 10 -t rsa $ip 2>nul" | Where-Object { $_ -match ' ssh-rsa ' } | Select-Object -First 1
if (-not $scan) { Stop-Setup "no SSH host key received from $ip. Is the Apple TV on?" }
$parts = $scan.Trim() -split '\s+'
$sha = [Security.Cryptography.SHA256]::Create().ComputeHash([Convert]::FromBase64String($parts[2]))
$seen = 'SHA256:' + [Convert]::ToBase64String($sha).TrimEnd('=')
if ($seen -cne $expected) { Stop-Setup "the host key is $seen, expected $expected. Do not type a password." }
[IO.File]::WriteAllText($kh, "$ip ssh-rsa $($parts[2])`n")

Write-Host "`n1/3  Adding the key. Type the Apple TV's CURRENT root password when asked." -ForegroundColor Cyan
$pub = (Get-Content "$key.pub" -Raw).Trim()
$remote = "umask 077; mkdir -p /var/root/.ssh; F=/var/root/.ssh/authorized_keys; touch `$F; grep -qF '$pub' `$F || echo '$pub' >> `$F; chmod 700 /var/root/.ssh; chmod 600 `$F"
ssh -F $cfg -o PreferredAuthentications=password,keyboard-interactive appletv $remote
if ($LASTEXITCODE -ne 0) { Stop-Setup 'the key was not added (wrong password, or the connection failed).' }

Write-Host "`n2/3  Testing the key (no password should be asked)." -ForegroundColor Cyan
ssh -F $cfg -o BatchMode=yes appletv 'echo key login works; uname -m'
if ($LASTEXITCODE -ne 0) { Stop-Setup 'the key was added but login with it failed. The password was not changed.' }

Write-Host "`n3/3  Choose new passwords: first for root, then for the user mobile." -ForegroundColor Cyan
Write-Host '     Nothing shows while you type. Keep them in your password manager.'
foreach ($user in 'root', 'mobile') {
    Write-Host "`n--- $user"
    ssh -t -F $cfg appletv "passwd $user"
    if ($LASTEXITCODE -ne 0) { Write-Host "The password of $user was NOT changed." -ForegroundColor Yellow }
}
Write-Host "`nDone. Go back to the chat and say so." -ForegroundColor Green
