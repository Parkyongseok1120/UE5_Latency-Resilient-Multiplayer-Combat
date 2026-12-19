<#
Demo recording: open a listen-server host and one client straight into the deathmatch map (no menus),
then pin both as borderless 16:9 windows to the left and right halves of the primary monitor.
On a 32:9 5120x1440 monitor that is two 2560x1440 windows. Close both windows to finish.
#>
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$Map = '/ShooterMaps/Maps/L_Expanse',
    [ValidateRange(1024, 65535)][int]$Port = 7777,
    [ValidateRange(0, 240)][int]$MaxFps = 60,
    # By default both windows stay on top so a display capture does not show the taskbar over them.
    [switch]$NoTopmost
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$projectFile = Join-Path $projectRoot 'Latency_MultiCombat.uproject'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path -LiteralPath $editor)) { throw "UE executable missing: $editor" }

Add-Type -AssemblyName System.Windows.Forms
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class DemoWindow {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll")] static extern IntPtr SetWindowLongPtr(IntPtr h, int i, IntPtr v);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    const int GWL_STYLE = -16, GWL_EXSTYLE = -20;
    const long WS_POPUP = 0x80000000L, FRAME = 0x00C00000L | 0x00040000L | 0x00080000L | 0x00020000L | 0x00010000L;
    const long EX_FRAME = 0x00000001L | 0x00000100L | 0x00000200L | 0x00020000L;
    // Strip the frame so the client area is exactly (x, y, w, h). No-op when already placed.
    public static bool Place(IntPtr h, int x, int y, int w, int hgt, bool topmost) {
        long style = GetWindowLongPtr(h, GWL_STYLE).ToInt64();
        long ex = GetWindowLongPtr(h, GWL_EXSTYLE).ToInt64();
        RECT r; GetWindowRect(h, out r);
        RECT c; GetClientRect(h, out c);
        bool framed = (style & FRAME) != 0 || (ex & EX_FRAME) != 0;
        bool placed = r.Left == x && r.Top == y && r.Right - r.Left == w && r.Bottom - r.Top == hgt && c.Right == w && c.Bottom == hgt;
        if (!framed && placed) return false;
        SetWindowLongPtr(h, GWL_STYLE, new IntPtr((style & ~FRAME) | WS_POPUP));
        SetWindowLongPtr(h, GWL_EXSTYLE, new IntPtr(ex & ~EX_FRAME));
        // SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE
        SetWindowPos(h, new IntPtr(topmost ? -1 : 0), x, y, w, hgt, 0x0020 | 0x0040 | 0x0010);
        return true;
    }
}
'@

$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$width = [int]($screen.Width / 2)
$height = [int][Math]::Round($width * 9 / 16)
if ($height -gt $screen.Height) { $height = $screen.Height; $width = [int][Math]::Round($height * 16 / 9) }
$top = $screen.Y + [int](($screen.Height - $height) / 2)
$slots = @(
    @{ Name = 'Host'; X = $screen.X + [int]($screen.Width / 2) - $width; Y = $top },
    @{ Name = 'Client'; X = $screen.X + [int]($screen.Width / 2); Y = $top }
)

$logDirectory = Join-Path $projectRoot ('Saved\Demo\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $logDirectory -Force | Out-Null
$hostLog = Join-Path $logDirectory 'Host.log'
$clientLog = Join-Path $logDirectory 'Client.log'
$baseArgs = @(('"' + $projectFile + '"'), '-game', '-windowed', '-nosplash', "-ResX=$width", "-ResY=$height")
if ($MaxFps -gt 0) { $baseArgs += ('-ExecCmds="t.MaxFPS ' + $MaxFps + '"') }

function Wait-LogLine([string]$Log, [string]$Pattern, [Diagnostics.Process]$Process, [int]$Seconds, [string]$What) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while (!(Test-Path -LiteralPath $Log) -or !(Select-String -LiteralPath $Log -Pattern $Pattern -Quiet)) {
        if ($Process.HasExited) { throw "$What failed: process exited. Inspect $Log" }
        if ((Get-Date) -gt $deadline) { throw "$What timed out after $Seconds s. Inspect $Log" }
        Start-Sleep -Milliseconds 250
    }
}

function Set-DemoLayout([Diagnostics.Process[]]$Processes) {
    $ready = 0
    for ($i = 0; $i -lt $Processes.Count; $i++) {
        $p = $Processes[$i]
        $p.Refresh()
        if ($p.HasExited -or $p.MainWindowHandle -eq [IntPtr]::Zero) { continue }
        [void][DemoWindow]::Place($p.MainWindowHandle, $slots[$i].X, $slots[$i].Y, $width, $height, !$NoTopmost)
        $ready++
    }
    return $ready
}

$hostArgs = $baseArgs + @(($Map + '?listen'), "-port=$Port", "-WinX=$($slots[0].X)", "-WinY=$($slots[0].Y)", ('-abslog="' + $hostLog + '"'))
$hostProcess = Start-Process -FilePath $editor -ArgumentList $hostArgs -PassThru
Write-Host "Host started (PID $($hostProcess.Id)); waiting for the map to load..."
Wait-LogLine $hostLog 'IpNetDriver listening on port' $hostProcess 300 'Host listen server'

$clientArgs = $baseArgs + @("127.0.0.1:$Port", "-WinX=$($slots[1].X)", "-WinY=$($slots[1].Y)", ('-abslog="' + $clientLog + '"'))
$clientProcess = Start-Process -FilePath $editor -ArgumentList $clientArgs -PassThru
Write-Host "Client started (PID $($clientProcess.Id)); waiting for it to join..."
$processes = @($hostProcess, $clientProcess)

# The engine may resize its window while connecting and loading, so keep re-placing for a few seconds after the join.
$deadline = (Get-Date).AddSeconds(300)
$settleUntil = $null
while ($true) {
    if ($hostProcess.HasExited -or $clientProcess.HasExited) { throw "A game window closed. Logs: $logDirectory" }
    $ready = Set-DemoLayout $processes
    if (!$settleUntil -and $ready -eq 2 -and (Select-String -LiteralPath $hostLog -Pattern 'Join succeeded' -Quiet)) {
        $settleUntil = (Get-Date).AddSeconds(8)
    }
    if ($settleUntil -and (Get-Date) -gt $settleUntil) { break }
    if ((Get-Date) -gt $deadline) { throw "Client did not join within 300 s. Logs: $logDirectory" }
    Start-Sleep -Milliseconds 500
}

[pscustomobject]@{
    Layout = "two {0}x{1} windows: host left at ({2},{4}), client right at ({3},{4})" -f $width, $height, $slots[0].X, $slots[1].X, $top
    HostPid = $hostProcess.Id
    ClientPid = $clientProcess.Id
    Logs = $logDirectory
}
