<#
Fleet Board: the haul line strip in a small always-on-top window over the top of the Dirt Town window.

  strip-overlay.bat                       (double-click) or
  powershell -ExecutionPolicy Bypass -File tools\strip-overlay.ps1 [options]

Options
  -Width 1080 -Height 70     size of the strip in page pixels (scaled for the game's screen DPI)
  -Top 0                     pixels down from the top of the game's picture
  -Opacity 0.85              0.2 .. 1
  -ClickThrough              start click-through (mouse clicks go to the game)
  -Browser <path>            chrome.exe or msedge.exe (default: Chrome, else Edge)
  -Url <url>                 default http://127.0.0.1:8787/?strip=1

While it runs (keys work anywhere):
  Ctrl+Alt+T   click-through on/off      Ctrl+Alt+H   hide/show
  Ctrl+Alt+Q   close the strip

It follows the game window once a second, hides while the game is minimized, and closes when the game
or the strip window closes. The game must be windowed or borderless: nothing shows over exclusive full screen.
It only moves its own window: it never sends keys or clicks to the game.
#>
param(
    [int]$Width = 1080,
    [int]$Height = 70,
    [int]$Top = 0,
    [double]$Opacity = 0.85,
    [switch]$ClickThrough,
    [string]$Browser = "",
    [string]$Url = "http://127.0.0.1:8787/?strip=1",
    [string]$GameTitle = "Dirt Town",
    [string]$GameProcess = "dirttown"
)
$ErrorActionPreference = "Stop"

Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class FbOverlay {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam; public IntPtr lParam; public uint time; public POINT pt; }
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, System.Text.StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] public static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll", EntryPoint = "SetWindowLongPtrW")] public static extern IntPtr SetWindowLongPtr(IntPtr h, int i, IntPtr v);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool SetLayeredWindowAttributes(IntPtr h, uint key, byte alpha, uint flags);
    [DllImport("user32.dll")] public static extern bool RegisterHotKey(IntPtr h, int id, uint mods, uint vk);
    [DllImport("user32.dll")] public static extern bool UnregisterHotKey(IntPtr h, int id);
    [DllImport("user32.dll")] public static extern bool PeekMessage(out MSG m, IntPtr h, uint min, uint max, uint remove);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern int SetWindowRgn(IntPtr h, IntPtr rgn, bool redraw);
    [DllImport("gdi32.dll")] public static extern IntPtr CreateRectRgn(int l, int t, int r, int b);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc f, IntPtr l);

    // where the page is drawn inside the browser window: Chrome draws its own title bar in the window,
    // so the window is made that much taller and clipped (a window region) to the page alone
    public static bool PageInsets(IntPtr top, out RECT ins) {
        ins = new RECT(); RECT w; if (!GetWindowRect(top, out w)) return false;
        IntPtr page = IntPtr.Zero;
        EnumChildWindows(top, (h, l) => {
            var sb = new System.Text.StringBuilder(64); GetClassName(h, sb, 64);
            if (sb.ToString() == "Chrome_RenderWidgetHostHWND" && IsWindowVisible(h)) { page = h; return false; }
            return true;
        }, IntPtr.Zero);
        RECT c; if (page == IntPtr.Zero || !GetWindowRect(page, out c)) return false;
        ins.Left = c.Left - w.Left; ins.Top = c.Top - w.Top; ins.Right = w.Right - c.Right; ins.Bottom = w.Bottom - c.Bottom;
        return ins.Left >= 0 && ins.Top >= 0 && ins.Right >= 0 && ins.Bottom >= 0;
    }

    // visible top-level browser windows (Chrome_WidgetWin_1) of these processes
    public static List<IntPtr> BrowserWindows(uint[] pids) {
        var found = new List<IntPtr>();
        var set = new HashSet<uint>(pids);
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (set.Contains(pid) && IsWindowVisible(h)) {
                var sb = new System.Text.StringBuilder(64); GetClassName(h, sb, 64);
                if (sb.ToString() == "Chrome_WidgetWin_1") found.Add(h);
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
"@

$GWL_STYLE = -16; $GWL_EXSTYLE = -20
$WS_CAPTION = 0x00C00000; $WS_THICKFRAME = 0x00040000; $WS_SYSMENU = 0x00080000
$WS_MINIMIZEBOX = 0x00020000; $WS_MAXIMIZEBOX = 0x00010000; $WS_POPUP = 0x80000000
$WS_EX_LAYERED = 0x00080000; $WS_EX_TRANSPARENT = 0x00000020; $WS_EX_TOOLWINDOW = 0x00000080; $WS_EX_APPWINDOW = 0x00040000
$HWND_TOPMOST = [IntPtr](-1)
$SWP_NOACTIVATE = 0x0010; $SWP_FRAMECHANGED = 0x0020; $SWP_SHOWWINDOW = 0x0040
$MOD_ALT = 0x1; $MOD_CONTROL = 0x2; $MOD_NOREPEAT = 0x4000; $WM_HOTKEY = 0x0312; $WM_CLOSE = 0x0010

# physical pixels everywhere (Per Monitor v2)
[void][FbOverlay]::SetProcessDpiAwarenessContext([IntPtr](-4))

function Find-Browser {
    if ($Browser) { if (Test-Path $Browser) { return $Browser } else { throw "No browser at $Browser" } }
    $tries = @(
        "$env:ProgramFiles\Google\Chrome\Application\chrome.exe",
        "${env:ProgramFiles(x86)}\Google\Chrome\Application\chrome.exe",
        "$env:LOCALAPPDATA\Google\Chrome\Application\chrome.exe",
        "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
        "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe")
    foreach ($p in $tries) { if ($p -and (Test-Path $p)) { return $p } }
    throw "Neither Chrome nor Edge found. Pass -Browser <path to chrome.exe or msedge.exe>."
}

function Find-Game {
    foreach ($p in @(Get-Process -Name $GameProcess -ErrorAction SilentlyContinue)) {
        if ($p.MainWindowHandle -ne [IntPtr]::Zero) { return $p.MainWindowHandle }
    }
    foreach ($p in @(Get-Process | Where-Object { $_.MainWindowTitle -eq $GameTitle })) { return $p.MainWindowHandle }
    return [IntPtr]::Zero
}

# the strip's browser runs with a profile of its own, so it is a process of its own: the board tab
# in your everyday browser is not touched, and this script finds its window by that profile folder
$profileDir = Join-Path $env:LOCALAPPDATA "FleetBoard\strip-overlay"
New-Item -ItemType Directory -Force -Path $profileDir | Out-Null
function Profile-Pids {
    $needle = $profileDir.ToLowerInvariant()
    @(Get-CimInstance Win32_Process -Filter "Name='chrome.exe' OR Name='msedge.exe'" |
        Where-Object { $_.CommandLine -and $_.CommandLine.ToLowerInvariant().Contains($needle) } |
        ForEach-Object { [uint32]$_.ProcessId })
}

$game = Find-Game
if ($game -eq [IntPtr]::Zero) { Write-Host "Waiting for the Dirt Town window..." }
while ($game -eq [IntPtr]::Zero) { Start-Sleep -Seconds 2; $game = Find-Game }

$exe = Find-Browser
$scale = [FbOverlay]::GetDpiForWindow($game) / 96.0
if ($scale -le 0) { $scale = 1.0 }
$browserArgs = @("--app=$Url", "--user-data-dir=`"$profileDir`"", "--window-size=$Width,$Height",
          "--no-first-run", "--no-default-browser-check", "--disable-features=Translate")
Write-Host "Opening the strip in $([IO.Path]::GetFileName($exe)): $Url"
Start-Process -FilePath $exe -ArgumentList $browserArgs | Out-Null

$strip = [IntPtr]::Zero
$deadline = (Get-Date).AddSeconds(20)
while ($strip -eq [IntPtr]::Zero -and (Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 300
    $pids = Profile-Pids
    if ($pids.Count) { $w = [FbOverlay]::BrowserWindows([uint32[]]$pids); if ($w.Count) { $strip = $w[0] } }
}
if ($strip -eq [IntPtr]::Zero) { throw "The strip window did not open within 20 s." }

# borderless, not in the taskbar or Alt+Tab, layered for the opacity
$style = [Int64][FbOverlay]::GetWindowLongPtr($strip, $GWL_STYLE)
$style = ($style -band (-bnot ($WS_CAPTION -bor $WS_THICKFRAME -bor $WS_SYSMENU -bor $WS_MINIMIZEBOX -bor $WS_MAXIMIZEBOX))) -bor $WS_POPUP
[void][FbOverlay]::SetWindowLongPtr($strip, $GWL_STYLE, [IntPtr]$style)
$exBase = [Int64][FbOverlay]::GetWindowLongPtr($strip, $GWL_EXSTYLE)
$exBase = ($exBase -band (-bnot $WS_EX_APPWINDOW)) -bor $WS_EX_TOOLWINDOW -bor $WS_EX_LAYERED
$clickThrough = [bool]$ClickThrough
$Opacity = [Math]::Min(1.0, [Math]::Max(0.2, $Opacity))
function Apply-Ex {
    $ex = $exBase; if ($clickThrough) { $ex = $ex -bor $WS_EX_TRANSPARENT }
    [void][FbOverlay]::SetWindowLongPtr($strip, $GWL_EXSTYLE, [IntPtr]$ex)
    [void][FbOverlay]::SetLayeredWindowAttributes($strip, 0, [byte][Math]::Round(255 * $Opacity), 2)
}
Apply-Ex

$last = $null
$ins = New-Object FbOverlay+RECT   # the browser's own frame round the page (title bar on top)
function Place([bool]$force) {
    $r = New-Object FbOverlay+RECT; [void][FbOverlay]::GetClientRect($game, [ref]$r)
    $p = New-Object FbOverlay+POINT; [void][FbOverlay]::ClientToScreen($game, [ref]$p)
    $s = [FbOverlay]::GetDpiForWindow($game) / 96.0; if ($s -le 0) { $s = 1.0 }
    $cw = $r.Right - $r.Left
    $w = [int][Math]::Min($cw, [Math]::Round($Width * $s)); if ($w -lt 200) { $w = [int][Math]::Round($Width * $s) }
    $h = [int][Math]::Round($Height * $s)
    $x = $p.X + [int](($cw - $w) / 2); $y = $p.Y + [int][Math]::Round($Top * $s)
    $flags = $SWP_NOACTIVATE -bor $SWP_SHOWWINDOW; if ($force) { $flags = $flags -bor $SWP_FRAMECHANGED }
    for ($pass = 0; $pass -lt 3; $pass++) {
        $wx = $x - $ins.Left; $wy = $y - $ins.Top; $ww = $w + $ins.Left + $ins.Right; $wh = $h + $ins.Top + $ins.Bottom
        # topmost again every time: a game taking the focus can push it down
        [void][FbOverlay]::SetWindowPos($strip, $HWND_TOPMOST, $wx, $wy, $ww, $wh, $flags)
        $now = New-Object FbOverlay+RECT
        if (-not [FbOverlay]::PageInsets($strip, [ref]$now)) { break }
        if ($now.Left -eq $ins.Left -and $now.Top -eq $ins.Top -and $now.Right -eq $ins.Right -and $now.Bottom -eq $ins.Bottom) { break }
        $script:ins = $now; $force = $true; Start-Sleep -Milliseconds 150
    }
    $key = "$wx,$wy,$ww,$wh"
    if ($key -ne $script:last) {
        # show only the page: the window region (screen-independent, so nothing shows on a screen above either)
        [void][FbOverlay]::SetWindowRgn($strip, [FbOverlay]::CreateRectRgn($ins.Left, $ins.Top, $ins.Left + $w, $ins.Top + $h), $true)
        Write-Host "Strip at $x,$y size ${w}x$h (game picture at $($p.X),$($p.Y), $cw wide, scale $s; browser frame $($ins.Left),$($ins.Top),$($ins.Right),$($ins.Bottom))"
        $script:last = $key
    }
}
Start-Sleep -Milliseconds 500   # let the page lay itself out once before measuring the frame
Place $true

$hk = @{ 1 = 0x54; 2 = 0x48; 3 = 0x51 }   # T, H, Q
foreach ($id in $hk.Keys) {
    if (-not [FbOverlay]::RegisterHotKey([IntPtr]::Zero, $id, $MOD_CONTROL -bor $MOD_ALT -bor $MOD_NOREPEAT, $hk[$id])) {
        Write-Host "Ctrl+Alt+$([char]$hk[$id]) is taken by another program: that key won't work."
    }
}
Write-Host "Ctrl+Alt+T click-through ($(if ($clickThrough) {'on'} else {'off'})), Ctrl+Alt+H hide/show, Ctrl+Alt+Q close. Closing this window also closes the strip."

$hidden = $false; $userHidden = $false; $tick = 0
try {
    while ($true) {
        $msg = New-Object FbOverlay+MSG
        while ([FbOverlay]::PeekMessage([ref]$msg, [IntPtr]::Zero, $WM_HOTKEY, $WM_HOTKEY, 1)) {
            switch ([int]$msg.wParam) {
                1 { $clickThrough = -not $clickThrough; Apply-Ex; Write-Host "Click-through $(if ($clickThrough) {'on'} else {'off'})" }
                2 { $userHidden = -not $userHidden; $hidden = $userHidden
                    if ($userHidden) { [void][FbOverlay]::ShowWindow($strip, 0) } else { Place $false } }
                3 { throw "quit" }
            }
        }
        if (($tick++ % 10) -eq 0) {   # once a second
            if (-not [FbOverlay]::IsWindow($strip)) { Write-Host "The strip window was closed."; break }
            if (-not [FbOverlay]::IsWindow($game)) {
                $game = Find-Game
                if ($game -eq [IntPtr]::Zero) { Write-Host "The game has closed."; break }
            }
            if ([FbOverlay]::IsIconic($game)) {
                if (-not $hidden) { [void][FbOverlay]::ShowWindow($strip, 0); $hidden = $true }
            } elseif (-not $userHidden) { $hidden = $false; Place $false }
        }
        Start-Sleep -Milliseconds 100
    }
} catch {
    if ("$_" -ne "quit") { throw }
} finally {
    foreach ($id in $hk.Keys) { [void][FbOverlay]::UnregisterHotKey([IntPtr]::Zero, $id) }
    if ([FbOverlay]::IsWindow($strip)) { [void][FbOverlay]::PostMessage($strip, $WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero) }
}
