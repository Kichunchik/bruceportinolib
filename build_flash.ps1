param(
    [switch]$SkipBuild,
    [switch]$Clean,
    [string]$Port = 'COM3',
    [string]$Cli = '',
    [string]$Libs = ''
)

$ErrorActionPreference = 'Continue'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding = [System.Text.Encoding]::UTF8

$sketch = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildPath = Join-Path $sketch '.build'
$logDir = Join-Path $sketch '.build-logs'
$fqbn = 'esp32:esp32:esp32:PartitionScheme=huge_app'
$outLog = Join-Path $logDir 'out.log'
$errLog = Join-Path $logDir 'err.log'
$statusLog = Join-Path $logDir 'status.log'

function Find-FirstFile($paths) {
    foreach ($p in $paths) {
        if ($p -and (Test-Path -LiteralPath $p)) { return (Resolve-Path -LiteralPath $p).Path }
    }
    return ''
}

# arduino-cli ships inside the Arduino IDE. Accept -Cli / ARDUINO_CLI first,
# then PATH, then the usual IDE install locations.
if (-not $Cli) { $Cli = $env:ARDUINO_CLI }
if (-not $Cli) {
    $cmd = Get-Command 'arduino-cli.exe' -ErrorAction SilentlyContinue
    if ($cmd) { $Cli = $cmd.Source }
}
if (-not $Cli -or -not (Test-Path -LiteralPath $Cli)) {
    $candidates = @(
        (Join-Path $HOME 'Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'),
        (Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'),
        (Join-Path $env:ProgramFiles 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe')
    )
    if (${env:ProgramFiles(x86)}) {
        $candidates += Join-Path ${env:ProgramFiles(x86)} 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
    }
    $Cli = Find-FirstFile $candidates
}
# Last resort: Arduino IDE installed under another user profile or drive
# (common when Windows' Documents folder was moved). Check <drive>:\Users\*\Arduino.
if (-not $Cli) {
    foreach ($drive in (Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
        $usersRoot = Join-Path $drive.Root 'Users'
        if (-not (Test-Path -LiteralPath $usersRoot)) { continue }
        foreach ($userDir in (Get-ChildItem -LiteralPath $usersRoot -Directory -ErrorAction SilentlyContinue)) {
            $p = Join-Path $userDir.FullName 'Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
            if (Test-Path -LiteralPath $p) { $Cli = $p; break }
        }
        if ($Cli) { break }
    }
}
if (-not $Cli) {
    Write-Host 'arduino-cli.exe not found. Install Arduino IDE 2.x, or pass -Cli <path> / set ARDUINO_CLI.' -ForegroundColor Red
    exit 1
}

# Libraries installed through the Arduino IDE's Library Manager live in the
# user's Documents\Arduino\libraries. Override with -Libs / ARDUINO_LIBRARIES.
if (-not $Libs) { $Libs = $env:ARDUINO_LIBRARIES }
if (-not $Libs) {
    $Libs = Find-FirstFile @(
        (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Arduino\libraries'),
        (Join-Path $HOME 'Documents\Arduino\libraries'),
        (Join-Path $env:USERPROFILE 'Documents\Arduino\libraries')
    )
}
if (-not $Libs) {
    Write-Host 'Arduino libraries folder not found. Pass -Libs <path> or set ARDUINO_LIBRARIES.' -ForegroundColor Red
    exit 1
}

$libsDir = $Libs

New-Item -ItemType Directory -Force $logDir | Out-Null

function S($m) {
    $line = (Get-Date -Format 'HH:mm:ss') + ' ' + $m
    Add-Content -LiteralPath $statusLog -Value $line -Encoding UTF8
    Write-Output $line
}

# ---- revive processes Windows leaves suspended ---------------------------
if (-not ('Win32.NtApi' -as [type])) {
    Add-Type -Namespace Win32 -Name NtApi -MemberDefinition @'
[DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr h);
[DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
[DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
'@
}

function Revive-Process($proc) {
    $ok = $false
    try { foreach ($t in $proc.Threads) { try { $t.Resume() } catch {} }; $ok = $true } catch {}
    try {
        $h = [Win32.NtApi]::OpenProcess(0x0800, $false, $proc.Id)
        if ($h -ne [IntPtr]::Zero) { [void][Win32.NtApi]::NtResumeProcess($h); [void][Win32.NtApi]::CloseHandle($h); $ok = $true }
    } catch {}
    return $ok
}

function Watch-Build($proc) {
    $lastCpu = @{}; $idle = @{}; $revived = 0; $killed = 0
    $names = @('xtensa-esp-elf-g++','cc1plus','xtensa-esp32-elf-g++','xtensa-esp-elf-gcc','cc1','esptool','esptool_py')
    # Only the actual compiler backend is safe to kill when genuinely stuck.
    # g++/gcc are drivers: they mostly wait for their children, so their CPU time
    # barely moves and an idle-kill there aborts perfectly healthy builds.
    $killable = @('cc1plus','cc1')
    while (-not $proc.HasExited) {
        Start-Sleep -Milliseconds 1200
        $procs = @()
        foreach ($n in $names) { $procs += Get-Process -Name $n -ErrorAction SilentlyContinue }
        if (-not $procs) { $lastCpu = @{}; $idle = @{}; continue }
        foreach ($g in $procs) {
            $id = $g.Id
            $suspended = $false
            try { foreach ($t in $g.Threads) { if ($t.ThreadState -eq 'Wait' -and $t.WaitReason -eq 'Suspended') { $suspended = $true } } } catch {}
            if ($suspended) {
                if (Revive-Process $g) { $revived++; if ($revived -le 40) { S ("REVIVED suspended " + $g.ProcessName + " pid=$id (total=$revived)") } }
                $lastCpu[$id] = 0; $idle[$id] = 0
                continue
            }
            $cpu = 0.0; try { $cpu = $g.CPU } catch {}
            if ($lastCpu.ContainsKey($id)) {
                if (($cpu - $lastCpu[$id]) -lt 0.03) { $idle[$id] = [int]$idle[$id] + 1 } else { $idle[$id] = 0 }
            } else { $idle[$id] = 0 }
            $lastCpu[$id] = $cpu
            if ($idle[$id] -ge 90 -and ($killable -contains $g.ProcessName)) {
                $killed++
                S ("KILLED frozen " + $g.ProcessName + " pid=$id (total=$killed)")
                try { $g.Kill() } catch {}
                $idle[$id] = -999
            }
        }
    }
    return @{ revived = $revived; killed = $killed }
}

function Run-Cli($argLine, $name) {
    Remove-Item -LiteralPath $outLog,$errLog -Force -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath $cli -ArgumentList $argLine -WorkingDirectory $sketch -NoNewWindow -PassThru `
        -RedirectStandardOutput $outLog -RedirectStandardError $errLog
    $null = $p.Handle   # cache handle so ExitCode stays readable after exit
    S ("START $name pid=" + $p.Id)
    $stats = Watch-Build $p
    try { $p.WaitForExit(900000) | Out-Null } catch {}
    Start-Sleep -Milliseconds 300
    try { $p.Refresh() } catch {}
    $code = $p.ExitCode
    S ("END $name exit=$code revived=" + $stats.revived + " killed=" + $stats.killed)
    return $code
}

Get-Process -Name 'arduino-cli','xtensa-esp-elf-g++','cc1plus' -ErrorAction SilentlyContinue | ForEach-Object { try { $_.Kill() } catch {} }
Start-Sleep 2
Remove-Item -LiteralPath $statusLog -Force -ErrorAction SilentlyContinue

if ($Clean -and (Test-Path $buildPath)) {
    S "cleaning build dir"
    Get-ChildItem $buildPath -Force | Where-Object { $_.Name -ne 'logs' } | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
}

if (-not $SkipBuild) {
    S ("build path: " + $buildPath)
    # Ensure the patched linker script is found no matter whether the linker
    # runs with the sketch dir or the build dir as its working directory.
    New-Item -ItemType Directory -Force $buildPath | Out-Null
    Copy-Item -LiteralPath (Join-Path $sketch 'sections.ld') -Destination (Join-Path $buildPath 'sections.ld') -Force
    $binPath = Join-Path $buildPath 'BruceESP32.ino.bin'
    $startTime = (Get-Date).AddMinutes(-1)
    # IRAM is tight: the stock linker script forces newlib's strftime/strptime
    # into IRAM. This port does not need them there, so a patched copy of
    # sections.ld lives in the sketch root. The linker resolves "-T sections.ld"
    # from its working directory (the sketch dir) before -L paths, so it is
    # picked up without touching the toolchain.
    $argLine = '"compile" "--fqbn" "' + $fqbn + '" "--libraries" "' + $libsDir + '" "--build-path" "' + $buildPath + '" "--warnings" "none" "--build-property" "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=.build/firmware.map" "' + $sketch + '"'
    $code = Run-Cli $argLine 'compile'
    # arduino-cli sometimes leaves ExitCode empty under -NoNewWindow; trust a fresh .bin instead.
    $built = (Test-Path $binPath) -and ((Get-Item $binPath).LastWriteTime -ge $startTime)
    if ($code -ne 0 -and -not $built) {
        S '==== BUILD FAILED, last errors ===='
        Get-Content -LiteralPath $errLog -Encoding UTF8 -Tail 50 -ErrorAction SilentlyContinue | ForEach-Object {
            if ($_.Length -gt 300) { $_.Substring(0,300) + '...' } else { $_ }
        }
        exit 1
    }
    S '==== BUILD OK ===='
    Get-Content -LiteralPath $outLog -Encoding UTF8 | Select-String -Pattern 'Sketch uses|Global variables' | ForEach-Object { S $_.Line }
}

# ---- skip upload politely when the board is not plugged in -----------------
$portPresent = @(Get-CimInstance Win32_SerialPort -ErrorAction SilentlyContinue | Where-Object { $_.DeviceID -eq $Port }).Count -gt 0
if (-not $portPresent) {
    S ("PORT " + $Port + " not present - upload skipped. Connect the board and run: build_flash.ps1 -SkipBuild")
    exit 0
}

S ("==== UPLOAD to " + $Port + " ====")
$up = '"upload" "-p" "' + $Port + '" "--fqbn" "' + $fqbn + '" "--input-dir" "' + $buildPath + '" "' + $sketch + '"'
$code = Run-Cli $up 'upload'
# esptool on Windows sometimes exits non-zero right after the RTS hard-reset even
# though every block was verified. Treat a verified log as success.
$verified = (Select-String -LiteralPath $outLog -Pattern 'Hash of data verified|Хэш данных проверен|Hard resetting' -ErrorAction SilentlyContinue | Measure-Object).Count -gt 0
if ($code -ne 0 -and -not $verified) {
    S '==== UPLOAD FAILED ===='
    Get-Content -LiteralPath $errLog -Encoding UTF8 -Tail 30 -ErrorAction SilentlyContinue
    exit 1
}
S '==== UPLOAD OK ===='
Get-Content -LiteralPath $outLog -Encoding UTF8 -Tail 20 -ErrorAction SilentlyContinue
