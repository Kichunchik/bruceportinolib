<#
.SYNOPSIS
    Interactive build and flash helper for the BruceESP32 sketch.

.DESCRIPTION
    Asks for the project folder, the arduino-cli path, the Arduino libraries
    folder, the serial port and the upload speed, shows a summary, and only then
    builds and flashes. Nothing is hard-coded and nothing is chosen behind your
    back: you confirm every path and the exact port.

    Every question can be answered by a command line switch instead, which is
    handy for scripts and CI (-NoPrompt). Personal defaults (port, paths) can
    live in build_flash.local.ps1 next to this file; that file is git-ignored,
    so your machine details never reach the repository.

.EXAMPLES
    .\build_flash.ps1
        Full dialog: project folder, toolchain, libraries, port, speed, confirm.

    .\build_flash.ps1 -ListPorts
        Only print the serial ports with their driver names.

    .\build_flash.ps1 -Port COM5 -UploadSpeed 115200
        Dialog for the rest, but use this port and a slow, reliable upload.

    .\build_flash.ps1 -NoPrompt
        No questions; detect what is needed and build + flash.

    .\build_flash.ps1 -SkipBuild -Port COM5
        Flash the binary that is already in .build again.

    .\build_flash.ps1 -NoUpload
        Compile only; no board needed.

    .\build_flash.ps1 -Monitor
        Flash, then open a serial monitor.

    .\build_flash.ps1 -FlashBin .\firmware.bin -Port COM5
        Flash a prebuilt .bin with esptool, no toolchain needed.

    .\build_flash.ps1 -Erase
        Erase the whole flash before building and uploading.

    .\build_flash.ps1 -Clean
        Wipe the build folder first (required after editing build_opt.h).

.PARAMETER Sketch
    Project folder that contains the .ino file.

.PARAMETER Cli
    Path to arduino-cli.exe.

.PARAMETER Libs
    Arduino libraries folder. Empty means "bundled libraries only".

.PARAMETER Port
    Serial port, for example COM5. The dialog shows a numbered list.

.PARAMETER UploadSpeed
    Upload baud rate. The dialog suggests 921600.

.PARAMETER Fqbn
    Fully qualified board name. Default: ESP32 Dev Module + Huge APP table.

.PARAMETER BuildPath
    Build folder. Default: <project>\.build.

.PARAMETER SkipBuild
    Do not compile; upload the existing binary.

.PARAMETER Clean
    Delete the build folder contents before compiling.

.PARAMETER NoUpload
    Stop after a successful build.

.PARAMETER NoPrompt
    Never ask; use switches and detection. For automation.

.PARAMETER Erase
    Erase the whole flash with esptool before uploading.

.PARAMETER Monitor
    Open a serial monitor after a successful upload.

.PARAMETER MonitorBaud
    Serial monitor baud rate, 115200 by default.

.PARAMETER ListPorts
    Print the serial ports and exit.

.PARAMETER FlashBin
    Path to a prebuilt .bin. Flash it at -Offset with esptool.

.PARAMETER Offset
    Flash offset for -FlashBin, 0x0 by default.

.PARAMETER Verify
    Let esptool verify the written data.

.PARAMETER KillStale
    Kill leftover arduino-cli / compiler processes first. Only when no other
    build (for example in the Arduino IDE) is running.
#>
param(
    [string]$Sketch = '',
    [string]$Cli = '',
    [string]$Libs = '',
    [string]$Port = '',
    [string]$UploadSpeed = '',
    [string]$Fqbn = 'esp32:esp32:esp32:PartitionScheme=huge_app',
    [string]$BuildPath = '',
    [switch]$SkipBuild,
    [switch]$Clean,
    [switch]$NoUpload,
    [switch]$NoPrompt,
    [switch]$Erase,
    [switch]$Monitor,
    [int]$MonitorBaud = 115200,
    [switch]$ListPorts,
    [string]$FlashBin = '',
    [string]$Offset = '0x0',
    [switch]$Verify,
    [switch]$KillStale
)

$ErrorActionPreference = 'Continue'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding = [System.Text.Encoding]::UTF8

$scriptDir = $PSScriptRoot
if (-not $scriptDir) { $scriptDir = (Get-Location).Path }

# Which values came from the command line? Those are trusted as-is; values from
# build_flash.local.ps1 are only suggestions shown in the dialog.
$sketchFromArgs = [bool]$Sketch
$cliFromArgs = [bool]$Cli
$libsFromArgs = [bool]$Libs
$portFromArgs = [bool]$Port
$speedFromArgs = [bool]$UploadSpeed

# ---------------------------------------------------------------------------
# Machine-local defaults, never committed. See build_flash.local.ps1.example.
# The dialog still asks and shows these values as the suggested answer.
# ---------------------------------------------------------------------------
$localCfg = Join-Path $scriptDir 'build_flash.local.ps1'
if (Test-Path -LiteralPath $localCfg) {
    . $localCfg
    if (-not $Sketch -and $LocalSketch) { $Sketch = $LocalSketch }
    if (-not $Cli -and $LocalCli) { $Cli = $LocalCli }
    if (-not $Libs -and $LocalLibs) { $Libs = $LocalLibs }
    if (-not $Port -and $LocalPort) { $Port = $LocalPort }
    if (-not $UploadSpeed -and $LocalUploadSpeed) { $UploadSpeed = $LocalUploadSpeed }
}

# ---------------------------------------------------------------------------
# Small console helpers
# ---------------------------------------------------------------------------
function Info($m) { Write-Host $m -ForegroundColor Cyan }
function Warn($m) { Write-Host $m -ForegroundColor Yellow }
function Fail($m) { Write-Host $m -ForegroundColor Red }

function S($m) {
    $line = (Get-Date -Format 'HH:mm:ss') + ' ' + $m
    Add-Content -LiteralPath $statusLog -Value $line -Encoding UTF8
    Write-Output $line
}

function Read-Text($question, $defaultValue) {
    if ($defaultValue) {
        $answer = Read-Host ($question + ' [' + $defaultValue + ']')
    } else {
        $answer = Read-Host $question
    }
    if ([string]::IsNullOrWhiteSpace($answer)) { return $defaultValue }
    return $answer.Trim().Trim('"').Trim("'")
}

function Read-YesNo($question, $defaultYes) {
    if ($defaultYes) { $suffix = ' [Y/n]' } else { $suffix = ' [y/N]' }
    $answer = Read-Host ($question + $suffix)
    if ([string]::IsNullOrWhiteSpace($answer)) { return $defaultYes }
    return ($answer.Trim().ToLower().StartsWith('y'))
}

# ---------------------------------------------------------------------------
# Discovery helpers (suggestions for the dialog, not silent decisions)
# ---------------------------------------------------------------------------
function Test-WindowsHost {
    $v = Get-Variable -Name IsWindows -ErrorAction SilentlyContinue
    if ($v) { return [bool]$v.Value }
    return ($env:OS -eq 'Windows_NT')
}

function Find-FirstFile($paths) {
    foreach ($p in $paths) {
        if ($p -and (Test-Path -LiteralPath $p)) { return (Resolve-Path -LiteralPath $p).Path }
    }
    return ''
}

function Find-ArduinoCli {
    if ($Cli) { return $Cli }
    if ($env:ARDUINO_CLI) { return $env:ARDUINO_CLI }
    $cmd = Get-Command 'arduino-cli.exe' -ErrorAction SilentlyContinue
    if (-not $cmd) { $cmd = Get-Command 'arduino-cli' -ErrorAction SilentlyContinue }
    if ($cmd) { return $cmd.Source }

    $candidates = @(
        (Join-Path $HOME 'Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'),
        (Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'),
        (Join-Path $env:ProgramFiles 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe')
    )
    if (${env:ProgramFiles(x86)}) {
        $candidates += Join-Path ${env:ProgramFiles(x86)} 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
    }
    $found = Find-FirstFile $candidates
    if ($found) { return $found }

    # Arduino IDE installed under another profile or on another drive.
    foreach ($drive in (Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
        $usersRoot = Join-Path $drive.Root 'Users'
        if (-not (Test-Path -LiteralPath $usersRoot)) { continue }
        foreach ($userDir in (Get-ChildItem -LiteralPath $usersRoot -Directory -ErrorAction SilentlyContinue)) {
            $p = Join-Path $userDir.FullName 'Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
            if (Test-Path -LiteralPath $p) { return $p }
        }
    }
    return ''
}

function Find-ArduinoLibs {
    if ($Libs) { return $Libs }
    if ($env:ARDUINO_LIBRARIES) { return $env:ARDUINO_LIBRARIES }
    return Find-FirstFile @(
        (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Arduino\libraries'),
        (Join-Path $HOME 'Documents\Arduino\libraries'),
        (Join-Path $env:USERPROFILE 'Documents\Arduino\libraries')
    )
}

function Get-SerialPorts {
    $list = @()
    if (Test-WindowsHost) {
        try {
            $devs = Get-CimInstance Win32_PnPEntity -ErrorAction Stop |
                Where-Object { $_.Name -match '\((COM\d+)\)' }
            foreach ($d in $devs) {
                if ($d.Name -match '\((COM\d+)\)') {
                    $list += [pscustomobject]@{
                        Port        = $Matches[1]
                        Name        = $d.Name
                        Description = $d.Description
                    }
                }
            }
        } catch {}
        if (-not $list) {
            foreach ($n in [System.IO.Ports.SerialPort]::GetPortNames()) {
                $list += [pscustomobject]@{ Port = $n; Name = ''; Description = '' }
            }
        }
    } else {
        foreach ($pattern in @('/dev/ttyUSB*', '/dev/ttyACM*', '/dev/cu.usbserial*', '/dev/cu.usbmodem*')) {
            Get-ChildItem -Path $pattern -ErrorAction SilentlyContinue | ForEach-Object {
                $list += [pscustomobject]@{ Port = $_.FullName; Name = ''; Description = '' }
            }
        }
    }
    return @($list | Sort-Object Port)
}

function Show-PortTable($ports) {
    $ports = @($ports)
    if ($ports.Count -eq 0) {
        Warn '  No serial ports detected.'
        return
    }
    for ($i = 0; $i -lt $ports.Count; $i++) {
        $p = $ports[$i]
        $label = ('  [{0}] {1}' -f ($i + 1), $p.Port)
        if ($p.Name) { $label += '  ' + $p.Name }
        Write-Host $label
    }
}

function Read-Port($ports, $suggested) {
    $ports = @($ports)
    Show-PortTable $ports
    Write-Host '  [0] no upload (build only)'
    while ($true) {
        $answer = Read-Text 'Port number or name' $suggested
        if ([string]::IsNullOrWhiteSpace($answer)) {
            Fail 'Enter a port number, a COM name, or 0 for build only.'
            continue
        }
        if ($answer -eq '0') { return '' }
        $num = 0
        if ([int]::TryParse($answer, [ref]$num)) {
            if ($num -ge 1 -and $num -le $ports.Count) { return $ports[$num - 1].Port }
            Fail 'No such entry. Pick one of the numbers above.'
            continue
        }
        return $answer
    }
}

function Find-Esptool {
    $dataDirs = @(
        (Join-Path $env:LOCALAPPDATA 'Arduino15'),
        (Join-Path $HOME '.arduino15'),
        (Join-Path $HOME 'AppData\Local\Arduino15')
    )
    foreach ($d in $dataDirs) {
        if (-not $d -or -not (Test-Path -LiteralPath $d)) { continue }
        $root = Join-Path $d 'packages\esp32\tools'
        if (-not (Test-Path -LiteralPath $root)) { continue }
        $exe = Get-ChildItem -LiteralPath $root -Recurse -Filter 'esptool.exe' -File -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($exe) { return $exe.FullName }
    }
    $cmd = Get-Command 'esptool.exe' -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return ''
}

function Show-Monitor($portName, $baud) {
    if (-not $portName) { return }
    try {
        $sp = New-Object System.IO.Ports.SerialPort $portName, $baud, 'None', 8, 'One'
        $sp.DtrEnable = $false
        $sp.ReadTimeout = 500
        $sp.Open()
    } catch {
        Fail ('Cannot open ' + $portName + ' for monitor: ' + $_.Exception.Message)
        return
    }
    Info ('Serial monitor on ' + $portName + ' at ' + $baud + ' baud, Ctrl+C to exit')
    try {
        while ($true) {
            try {
                $line = $sp.ReadLine()
                Write-Host $line
            } catch [System.TimeoutException] {}
        }
    } finally {
        if ($sp.IsOpen) { $sp.Close() }
        $sp.Dispose()
    }
}

# ---------------------------------------------------------------------------
# Build runner: revives compiler children Windows leaves suspended, and kills
# a compiler backend that truly froze (~2 minutes without progress).
# ---------------------------------------------------------------------------
if (-not ('Win32.NtApi' -as [type])) {
    Add-Type -Namespace Win32 -Name NtApi -MemberDefinition @'
[DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr h);
[DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
[DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
'@ -ErrorAction SilentlyContinue
}

function Revive-Process($proc) {
    $ok = $false
    try { foreach ($t in $proc.Threads) { try { $t.Resume() } catch {} }; $ok = $true } catch {}
    try {
        $h = [Win32.NtApi]::OpenProcess(0x0800, $false, $proc.Id)
        if ($h -ne [IntPtr]::Zero) {
            [void][Win32.NtApi]::NtResumeProcess($h)
            [void][Win32.NtApi]::CloseHandle($h)
            $ok = $true
        }
    } catch {}
    return $ok
}

function Watch-Build($proc) {
    $lastCpu = @{}; $idle = @{}; $revived = 0; $killed = 0
    $names = @('xtensa-esp-elf-g++', 'cc1plus', 'xtensa-esp32-elf-g++', 'xtensa-esp-elf-gcc', 'cc1', 'esptool', 'esptool_py')
    $killable = @('cc1plus', 'cc1')
    while (-not $proc.HasExited) {
        Start-Sleep -Milliseconds 1200
        $procs = @()
        foreach ($n in $names) { $procs += Get-Process -Name $n -ErrorAction SilentlyContinue }
        if (-not $procs) { $lastCpu = @{}; $idle = @{}; continue }
        foreach ($g in $procs) {
            $id = $g.Id
            $suspended = $false
            try {
                foreach ($t in $g.Threads) {
                    if ($t.ThreadState -eq 'Wait' -and $t.WaitReason -eq 'Suspended') { $suspended = $true }
                }
            } catch {}
            if ($suspended) {
                if (Revive-Process $g) {
                    $revived++
                    if ($revived -le 40) { S ('REVIVED suspended ' + $g.ProcessName + ' pid=' + $id + ' (total=' + $revived + ')') }
                }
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
                S ('KILLED frozen ' + $g.ProcessName + ' pid=' + $id + ' (total=' + $killed + ')')
                try { $g.Kill() } catch {}
                $idle[$id] = -999
            }
        }
    }
    return @{ revived = $revived; killed = $killed }
}

function Run-Cli($argLine, $name, $workingDir) {
    Remove-Item -LiteralPath $outLog, $errLog -Force -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath $Cli -ArgumentList $argLine -WorkingDirectory $workingDir -NoNewWindow -PassThru `
        -RedirectStandardOutput $outLog -RedirectStandardError $errLog
    $null = $p.Handle
    S ('START ' + $name + ' pid=' + $p.Id)
    $stats = Watch-Build $p
    try { $p.WaitForExit(900000) | Out-Null } catch {}
    Start-Sleep -Milliseconds 300
    try { $p.Refresh() } catch {}
    $code = $p.ExitCode
    S ('END ' + $name + ' exit=' + $code + ' revived=' + $stats.revived + ' killed=' + $stats.killed)
    return $code
}

# ---------------------------------------------------------------------------
# Port list mode
# ---------------------------------------------------------------------------
if ($ListPorts) {
    $ports = @(Get-SerialPorts)
    Info 'Serial ports:'
    Show-PortTable $ports
    exit 0
}

# ---------------------------------------------------------------------------
# 1. Project folder
# ---------------------------------------------------------------------------
$ask = -not $NoPrompt
if ($ask -and -not $sketchFromArgs) {
    Info 'BruceESP32 build and flash'
    Info '--------------------------'
    if (-not $Sketch) { $Sketch = $scriptDir }
    while ($true) {
        $Sketch = Read-Text 'Project folder (contains the .ino)' $Sketch
        if ($Sketch -and (Test-Path -LiteralPath $Sketch)) { break }
        Fail ('Folder not found: ' + $Sketch)
    }
} elseif (-not $Sketch) {
    $Sketch = $scriptDir
}
if (-not (Test-Path -LiteralPath $Sketch)) {
    Fail ('Project folder not found: ' + $Sketch)
    exit 1
}
$sketch = (Resolve-Path -LiteralPath $Sketch).Path

$ino = Get-ChildItem -LiteralPath $sketch -Filter '*.ino' -File -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $ino) {
    Fail ('No .ino sketch in ' + $sketch + '. Pick the folder that contains BruceESP32.ino.')
    exit 1
}
$sketchName = $ino.BaseName

if (-not $BuildPath) { $BuildPath = Join-Path $sketch '.build' }
$buildPath = $BuildPath
$logDir = Join-Path $sketch '.build-logs'
$outLog = Join-Path $logDir 'out.log'
$errLog = Join-Path $logDir 'err.log'
$statusLog = Join-Path $logDir 'status.log'
$binPath = Join-Path $buildPath ($sketchName + '.ino.bin')

New-Item -ItemType Directory -Force $logDir | Out-Null
New-Item -ItemType Directory -Force $buildPath | Out-Null
Remove-Item -LiteralPath $statusLog -Force -ErrorAction SilentlyContinue

# ---------------------------------------------------------------------------
# 2. Toolchain path
# ---------------------------------------------------------------------------
$detectedCli = Find-ArduinoCli
if ($ask -and -not $cliFromArgs) {
    if (-not $Cli) { $Cli = $detectedCli }
    $Cli = Read-Text 'arduino-cli.exe path' $Cli
} elseif (-not $Cli) {
    $Cli = $detectedCli
}
if (-not $Cli -or -not (Test-Path -LiteralPath $Cli)) {
    Fail 'arduino-cli.exe not found. Install Arduino IDE 2.x, or pass -Cli <path> / set ARDUINO_CLI.'
    exit 1
}
$Cli = (Resolve-Path -LiteralPath $Cli).Path

# ---------------------------------------------------------------------------
# 3. Libraries (not needed when we only upload)
# ---------------------------------------------------------------------------
$detectedLibs = Find-ArduinoLibs
if (-not $SkipBuild -and -not $FlashBin) {
    if ($ask -and -not $libsFromArgs) {
        if (-not $Libs) { $Libs = $detectedLibs }
        Info 'Enter - for bundled libraries only, or a folder with the Arduino libraries.'
        $answerLibs = Read-Text 'Arduino libraries folder' $Libs
        if ($answerLibs -eq '-') { $answerLibs = '' }
        $Libs = $answerLibs
    } elseif (-not $Libs) {
        $Libs = $detectedLibs
    }
    if ($Libs -and -not (Test-Path -LiteralPath $Libs)) {
        Fail ('Libraries folder not found: ' + $Libs)
        exit 1
    }
    if ($Libs) { $Libs = (Resolve-Path -LiteralPath $Libs).Path }
}

# ---------------------------------------------------------------------------
# 4. Prebuilt binary mode
# ---------------------------------------------------------------------------
if ($FlashBin) {
    if (-not (Test-Path -LiteralPath $FlashBin)) {
        Fail ('Binary not found: ' + $FlashBin)
        exit 1
    }
    $esptool = Find-Esptool
    if (-not $esptool) {
        Fail 'esptool.exe not found. Install the ESP32 board package in the Arduino IDE.'
        exit 1
    }
    $ports = @(Get-SerialPorts)
    if (-not $Port) {
        if ($ask) {
            $suggested = ''
            if ($ports.Count -gt 0) { $suggested = $ports[0].Port }
            $Port = Read-Port $ports $suggested
        } else {
            Fail 'Pass -Port COMx with -FlashBin.'
            exit 1
        }
        if (-not $Port) { exit 1 }
    }
    $bin = (Resolve-Path -LiteralPath $FlashBin).Path
    $speed = $UploadSpeed
    if (-not $speed) { $speed = '921600' }
    Info ('Flashing ' + $bin + ' at ' + $Offset + ' on ' + $Port + ' at ' + $speed + ' baud')
    $etArgs = @('--chip', 'esp32', '--port', $Port, '--baud', $speed, 'write_flash', '-z')
    if ($Verify) { $etArgs += '--verify' }
    $etArgs += @($Offset, $bin)
    & $esptool @etArgs
    if ($LASTEXITCODE -ne 0) { Fail 'esptool failed.'; exit 1 }
    S '==== FLASH-BIN OK ===='
    if ($Monitor) { Show-Monitor $Port $MonitorBaud }
    exit 0
}

# ---------------------------------------------------------------------------
# 5. Port and upload speed (unless the run is build-only)
# ---------------------------------------------------------------------------
if (-not $NoUpload) {
    $ports = @(Get-SerialPorts)
    if ($ask -and -not $portFromArgs) {
        Info 'Pick the serial port of the board.'
        $suggested = $Port
        if ($suggested) {
            $present = @($ports | Where-Object { $_.Port -eq $suggested })
            if ($present.Count -eq 0) { $suggested = '' }
        }
        if (-not $suggested -and $ports.Count -eq 1) { $suggested = $ports[0].Port }
        $Port = Read-Port $ports $suggested
    } elseif (-not $Port) {
        if ($ports.Count -eq 1) { $Port = $ports[0].Port }
        if (-not $Port) {
            Fail 'No serial port selected. Pass -Port COMx or run the dialog.'
            exit 1
        }
    }
    if (-not $Port) { $NoUpload = $true }
}

if (-not $NoUpload) {
    while ($true) {
        if ($ask -and -not $speedFromArgs) {
            if (-not $UploadSpeed) { $UploadSpeed = '921600' }
            $UploadSpeed = Read-Text 'Upload speed' $UploadSpeed
        } elseif (-not $UploadSpeed) {
            $UploadSpeed = '921600'
        }
        if ($UploadSpeed -match '^\d+$' -and [int]$UploadSpeed -gt 0) { break }
        Fail 'Baud rate must be a number, for example 921600 or 115200.'
        if (-not $ask) { exit 1 }
        $speedFromArgs = $false
    }
}

if ($UploadSpeed -and $Fqbn -match ':') {
    if ($Fqbn -notmatch 'UploadSpeed=') { $Fqbn = $Fqbn + ',UploadSpeed=' + $UploadSpeed }
}

# ---------------------------------------------------------------------------
# 6. Confirmation
# ---------------------------------------------------------------------------
if ($ask) {
    Info ''
    Info 'Ready to start:'
    Info ('  project    : ' + $sketch)
    Info ('  arduino-cli: ' + $Cli)
    if (-not $SkipBuild) {
        if ($Libs) { Info ('  libraries  : ' + $Libs) } else { Info '  libraries  : bundled only' }
    }
    if ($SkipBuild) { Info '  build      : skipped' } elseif ($Clean) { Info '  build      : clean + compile' } else { Info '  build      : compile' }
    if ($NoUpload) {
        Info '  upload     : no'
    } else {
        Info ('  port       : ' + $Port)
        Info ('  speed      : ' + $UploadSpeed)
    }
    if ($Erase) { Info '  erase      : yes, full chip erase' }
    if ($Monitor) { Info ('  monitor    : yes, ' + $MonitorBaud + ' baud') }
    Info ''
    if (-not (Read-YesNo 'Start?' $true)) {
        Info 'Cancelled.'
        exit 0
    }
}

if ($KillStale) {
    Get-Process -Name 'arduino-cli', 'xtensa-esp32-elf-g++', 'xtensa-esp-elf-g++', 'cc1plus' -ErrorAction SilentlyContinue |
        ForEach-Object { try { $_.Kill() } catch {} }
    Start-Sleep 2
}

S ('sketch: ' + $sketch)
S ('arduino-cli: ' + $Cli)
if ($Libs) { S ('libraries: ' + $Libs) }
if ($Port) { S ('port: ' + $Port) }

# ---------------------------------------------------------------------------
# 7. Erase
# ---------------------------------------------------------------------------
if ($Erase) {
    $esptool = Find-Esptool
    if (-not $esptool) {
        Fail 'esptool.exe not found, cannot erase flash.'
        exit 1
    }
    if (-not $Port) {
        Fail 'Erase needs a serial port. Run again and pick one.'
        exit 1
    }
    Info ('Erasing flash on ' + $Port)
    & $esptool --chip esp32 --port $Port erase_flash
    if ($LASTEXITCODE -ne 0) { Fail 'erase_flash failed.'; exit 1 }
    S '==== ERASE OK ===='
}

# ---------------------------------------------------------------------------
# 8. Build
# ---------------------------------------------------------------------------
if ($Clean -and (Test-Path -LiteralPath $buildPath)) {
    S 'cleaning build dir'
    Get-ChildItem -LiteralPath $buildPath -Force |
        Where-Object { $_.Name -ne 'logs' } |
        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
}

if (-not $SkipBuild) {
    S ('build path: ' + $buildPath)
    Copy-Item -LiteralPath (Join-Path $sketch 'sections.ld') -Destination (Join-Path $buildPath 'sections.ld') -Force
    $startTime = (Get-Date).AddMinutes(-1)
    $libArg = ''
    if ($Libs) { $libArg = ' --libraries "' + $Libs + '"' }
    $mapFile = (Join-Path $buildPath 'firmware.map').Replace('\', '/')
    $argLine = '"compile" "--fqbn" "' + $Fqbn + '"' + $libArg + ' "--build-path" "' + $buildPath + '" "--warnings" "none" --build-property "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition -Wl,--gc-sections -Wl,-Map=' + $mapFile + '" "' + $sketch + '"'
    $code = Run-Cli $argLine 'compile' $sketch
    $built = (Test-Path -LiteralPath $binPath) -and ((Get-Item -LiteralPath $binPath).LastWriteTime -ge $startTime)
    if ($code -ne 0 -and -not $built) {
        S '==== BUILD FAILED, last errors ===='
        Get-Content -LiteralPath $errLog -Encoding UTF8 -Tail 50 -ErrorAction SilentlyContinue | ForEach-Object {
            if ($_.Length -gt 300) { $_.Substring(0, 300) + '...' } else { $_ }
        }
        exit 1
    }
    S '==== BUILD OK ===='
    Get-Content -LiteralPath $outLog -Encoding UTF8 |
        Select-String -Pattern 'Sketch uses|Global variables|Used library' |
        ForEach-Object { S $_.Line }
    if (Test-Path -LiteralPath $binPath) {
        $size = (Get-Item -LiteralPath $binPath).Length
        $free = (3 * 1024 * 1024) - $size
        S ('firmware: ' + ('{0:N0}' -f $size) + ' bytes (' + ('{0:N2}' -f ($size / 1MB)) + ' MB), free in APP partition: ' + ('{0:N0}' -f $free) + ' bytes')
    }
}

if ($NoUpload) {
    S '==== DONE (build only) ===='
    exit 0
}

# ---------------------------------------------------------------------------
# 9. Upload
# ---------------------------------------------------------------------------
if (-not (Test-Path -LiteralPath $binPath)) {
    Fail ('No binary at ' + $binPath + '. Build first (drop -SkipBuild) or pass -FlashBin.')
    exit 1
}

S ('==== UPLOAD to ' + $Port + ' ====')
$up = '"upload" "-p" "' + $Port + '" "--fqbn" "' + $Fqbn + '" "--input-dir" "' + $buildPath + '" "' + $sketch + '"'
$code = Run-Cli $up 'upload' $sketch
$verified = (Select-String -LiteralPath $outLog -Pattern 'Hash of data verified|Хэш данных проверен|Hard resetting' -ErrorAction SilentlyContinue | Measure-Object).Count -gt 0
if ($code -ne 0 -and -not $verified) {
    S '==== UPLOAD FAILED ===='
    Get-Content -LiteralPath $errLog -Encoding UTF8 -Tail 30 -ErrorAction SilentlyContinue
    exit 1
}
S '==== UPLOAD OK ===='
Get-Content -LiteralPath $outLog -Encoding UTF8 -Tail 20 -ErrorAction SilentlyContinue

if ($Monitor) { Show-Monitor $Port $MonitorBaud }
