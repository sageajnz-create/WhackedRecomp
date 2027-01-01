param(
    [string]$Exe = "build\WhackedRecomp.exe",
    [string]$Iso = "Whacked! (USA, Europe).xiso.iso",
    [string]$OutRoot = "build_work\perf\baseline",
    [int]$Display = 1,
    [int]$Frames = 5400,
    [int]$Width = 1280,
    [int]$Height = 720,
    [int]$Vsync = 1,
    [int]$FpsCap = 60,
    [string[]]$Renderers = @("d3d11", "opengl", "vulkan"),
    [switch]$WarmOnly,
    [switch]$ColdOnly,
    [switch]$IncludeNative1080,
    [switch]$IncludePrimaryRef
)

$ErrorActionPreference = "Stop"

$ExePath = (Resolve-Path $Exe).Path
$IsoPath = (Resolve-Path $Iso).Path
New-Item -ItemType Directory -Force $OutRoot | Out-Null
$OutRootPath = (Resolve-Path $OutRoot).Path

# Frame-keyed script starting from clean UDATA (new profile) -> Studio B -> Door B -> live arena combat.
# Deliberately excludes START during combat so the match stays unpaused.
$ArenaScript = "200-210:START,500-510:A,750-760:A,950-960:A,1100-1110:A,1350-1360:A,1550-1560:A,1700-1710:A,2100-2260:LS_UP,2320-2335:A,2550-2565:A,2800-2815:A,3050-3065:A,3400-3520:LS_UP,3800-3820:A,4000-4020:A,4300-4550:LS_UP,4580-4650:RT,4680-4900:RS_RIGHT,4920-5150:LS_LEFT,5180-5280:RT"

function Reset-GuestState([string]$DataDir, [bool]$ClearShaderCache) {
    foreach ($sub in @("UDATA", "TDATA", "Z_cache")) {
        $p = Join-Path $DataDir $sub
        if (Test-Path $p) { Remove-Item -Recurse -Force $p }
    }
    if ($ClearShaderCache) {
        $cp = Join-Path $DataDir "cache"
        if (Test-Path $cp) { Remove-Item -Recurse -Force $cp }
    }
}

function Run-BenchCase([string]$Tag, [string]$Renderer, [string]$DataDir, [bool]$ClearCache, [int]$W, [int]$H, [int]$DispIdx, [int]$Vs, [int]$Cap) {
    New-Item -ItemType Directory -Force $DataDir | Out-Null
    Reset-GuestState $DataDir $ClearCache

    $CsvPath = Join-Path $OutRootPath "$Tag.csv"
    $OutLog  = Join-Path $OutRootPath "$Tag.out.txt"
    $ErrLog  = Join-Path $OutRootPath "$Tag.err.txt"

    # Timing runs NEVER pass --shot-frames / --shot-times because PNG save stalls present by >120 ms.
    $ArgStr = "--game `"$IsoPath`" --data `"$DataDir`" --no-launcher --renderer $Renderer --width $W --height $H --display $DispIdx --mute --vsync $Vs --fps-cap $Cap --frames $Frames --auto-input `"$ArenaScript`" --perf-log `"$CsvPath`""
    Write-Host "[BENCH] $Tag ($Renderer ${W}x${H} disp=$DispIdx vsync=$Vs cap=$Cap clearCache=$ClearCache)..."
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $ExePath -ArgumentList $ArgStr -Wait -PassThru -RedirectStandardOutput $OutLog -RedirectStandardError $ErrLog
    $sw.Stop()

    $PerfLine = ""
    $DispLine = ""
    $LogFile = Join-Path $DataDir "logs\whacked.log"
    if (Test-Path $LogFile) {
        $PerfLine = (Select-String -Path $LogFile -Pattern '^\[PERF\]' | Select-Object -Last 1).Line
        $DispLine = (Select-String -Path $LogFile -Pattern '^\[GFX\] Window on display' | Select-Object -Last 1).Line
    }
    $Summary = python -c @"
import csv, math, statistics, sys
rows = list(csv.DictReader(open(r'$CsvPath')))
if not rows:
    print('NO_DATA')
    sys.exit(0)
ms = [float(r['ms']) for r in rows]
gm = [float(r['guest_ms']) for r in rows]
pm = [float(r['present_ms']) for r in rows]
sm = sum(int(r['shader_miss']) for r in rows)
sms = sum(float(r['shader_ms']) for r in rows)
tx = sum(int(r['tex_uploads']) for r in rows)
txms = sum(float(r['tex_ms']) for r in rows)
ms_sorted = sorted(ms)
n = len(ms_sorted)
mean = sum(ms)/n
sd = statistics.pstdev(ms)
p50 = ms_sorted[n//2]
p99 = ms_sorted[min(n-1, int(n*0.99))]
mx = ms_sorted[-1]
slow_n = max(1, n//100)
low1 = 1000.0 / (sum(ms_sorted[-slow_n:])/slow_n)
h50 = sum(1 for x in ms if x > 50.0)
# Steady-state arena slice (after frame 4050)
ar = [float(r['ms']) for r in rows if int(r['frame']) >= 4050]
ar_p99 = sorted(ar)[min(len(ar)-1, int(len(ar)*0.99))] if ar else 0
ar_h50 = sum(1 for x in ar if x > 50.0) if ar else 0
print(f'{n}|{1000.0/mean:.1f}|{low1:.1f}|{p50:.2f}|{p99:.2f}|{mx:.1f}|{sd:.2f}|{h50}|{sm}|{sms:.0f}|{tx}|{txms:.0f}|{sum(gm)/n:.2f}|{sum(pm)/n:.2f}|{ar_p99:.2f}|{ar_h50}')
"@
    $Parts = $Summary -split '\|'
    return [pscustomobject]@{
        Tag        = $Tag
        Renderer   = $Renderer
        Res        = "${W}x${H}"
        Display    = $DispIdx
        ExitCode   = $proc.ExitCode
        WallSec    = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        Frames     = $Parts[0]
        AvgFps     = $Parts[1]
        Low1Fps    = $Parts[2]
        P50Ms      = $Parts[3]
        P99Ms      = $Parts[4]
        MaxMs      = $Parts[5]
        SdMs       = $Parts[6]
        Hitch50    = $Parts[7]
        ShMiss     = $Parts[8]
        ShMs       = $Parts[9]
        TexCnt     = $Parts[10]
        TexMs      = $Parts[11]
        AvgGuestMs = $Parts[12]
        AvgPresMs  = $Parts[13]
        ArenaP99   = $Parts[14]
        ArenaH50   = $Parts[15]
        DispInfo   = $DispLine
    }
}

$Results = @()
foreach ($r in $Renderers) {
    $DataDir = Join-Path $OutRootPath "data_$r"
    if (-not $WarmOnly) {
        $Results += Run-BenchCase "${r}_720p_cold" $r $DataDir $true $Width $Height $Display $Vsync $FpsCap
    }
    if (-not $ColdOnly) {
        $Results += Run-BenchCase "${r}_720p_warm" $r $DataDir $false $Width $Height $Display $Vsync $FpsCap
    }
}

if ($IncludeNative1080) {
    $DataDir = Join-Path $OutRootPath "data_d3d11"
    $Results += Run-BenchCase "d3d11_1080p_warm" "d3d11" $DataDir $false 1920 1080 $Display $Vsync $FpsCap
}

if ($IncludePrimaryRef) {
    $DataDir = Join-Path $OutRootPath "data_d3d11"
    $Results += Run-BenchCase "d3d11_720p_warm_disp0_155hz" "d3d11" $DataDir $false $Width $Height 0 $Vsync $FpsCap
}

$Results | Export-Csv -NoTypeInformation -Path (Join-Path $OutRootPath "summary.csv")
$Results | Format-Table Tag,Res,Display,ExitCode,WallSec,AvgFps,Low1Fps,P50Ms,P99Ms,MaxMs,SdMs,Hitch50,ShMiss,ShMs,TexMs,ArenaP99,ArenaH50 -AutoSize | Out-String -Width 220
