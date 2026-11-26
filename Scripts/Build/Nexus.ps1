<#
  NEXUS build & verification commands (Windows PowerShell 5.1+).

    .\Scripts\Build\Nexus.ps1 compile            # build NexusEditor (Development)
    .\Scripts\Build\Nexus.ps1 content            # regenerate materials/meshes/audio/data asset
    .\Scripts\Build\Nexus.ps1 levels             # regenerate maps
    .\Scripts\Build\Nexus.ps1 bake               # lightmaps + reflection captures for the district (navmesh is built by "levels")
    .\Scripts\Build\Nexus.ps1 verify             # load every asset, report failures
    .\Scripts\Build\Nexus.ps1 tests              # run automation tests (Nexus.*)
    .\Scripts\Build\Nexus.ps1 autopilot          # play the mission end-to-end headless (PASS/FAIL)
    .\Scripts\Build\Nexus.ps1 autopilot-visual   # same with rendering + screenshots every 6 s
    .\Scripts\Build\Nexus.ps1 showcase [map]     # capture ShowcaseCam screenshots (default L_Showcase; L_PoseStage = attack poses)
    .\Scripts\Build\Nexus.ps1 perfprobe [cams]   # GPU cost per asset group on fixed district cameras
    .\Scripts\Build\Nexus.ps1 package            # Win64 Shipping build into Packaged/
    .\Scripts\Build\Nexus.ps1 package-test [menu] # Shipping end to end: boot, menu, Start Mission, autopilot, end screen

  Logs go to Saved/Logs/Nexus_<step>.log. Exit code 0 = success.
#>
param(
  [Parameter(Mandatory=$true, Position=0)][string]$Step,
  [Parameter(Position=1)][string]$Arg = "",
  [Parameter(Position=2)][string]$Extra = ""
)
$ErrorActionPreference = "Stop"
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$UProject = Join-Path $Project "Nexus.uproject"
$Engine = $env:NEXUS_UE_ROOT; if (-not $Engine) { $Engine = "C:\Program Files\Epic Games\UE_5.8" }
$Editor = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"
$EditorCmd = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$LogDir = Join-Path $Project "Saved\Logs"
New-Item -ItemType Directory -Force $LogDir | Out-Null
$Log = Join-Path $LogDir ("Nexus_" + $Step + ".log")

function Invoke-Editor([string[]]$Arguments, [string]$Exe = $EditorCmd) {
  $sw = [Diagnostics.Stopwatch]::StartNew()
  $p = Start-Process -FilePath $Exe -ArgumentList (@("`"$UProject`"") + $Arguments + @("-abslog=`"$Log`"", "-unattended", "-nosplash")) -PassThru -Wait -NoNewWindow
  Write-Host ("[{0}] exit {1} in {2:N0}s, log: {3}" -f $Step, $p.ExitCode, $sw.Elapsed.TotalSeconds, $Log)
  return $p.ExitCode
}

function Show-Log([string]$Pattern) {
  if (Test-Path $Log) { Select-String -Path $Log -Pattern $Pattern | ForEach-Object { $_.Line } }
}

switch ($Step) {
  "compile" {
    & (Join-Path $Engine "Engine\Build\BatchFiles\Build.bat") NexusEditor Win64 Development "-Project=$UProject" -WaitMutex -NoHotReloadFromIDE
    exit $LASTEXITCODE
  }
  "content" {
    $code = Invoke-Editor @("-run=pythonscript", "-script=`"$Project\Scripts\Editor\build_content.py`"", "-nullrhi", "-NoSound")
    Show-Log "NEXUS_BUILD|LogPython: Error"
    exit $code
  }
  "levels" {
    $code = Invoke-Editor @("-run=pythonscript", "-script=`"$Project\Scripts\Editor\build_levels.py`"", "-nullrhi", "-NoSound")
    Show-Log "NEXUS_LEVEL|LogPython: Error"
    exit $code
  }
  "bake" {
    # The bake regenerates the map's _BuiltData. A stale package left behind by a map rebuild cannot be
    # re-saved by the commandlet ("only partially loaded"), so the generated file is cleared first.
    $built = Join-Path $Project "Content/NEXUS/Maps/L_ResearchDistrict_BuiltData.uasset"
    if (Test-Path $built) { Remove-Item $built -Force; Write-Host "[bake] cleared generated $built" }
    $code = Invoke-Editor @("-run=ResavePackages", "-MAP=/Game/NEXUS/Maps/L_ResearchDistrict", "-BuildLighting", "-BuildReflectionCaptures", "-AllowCommandletRendering", "-IgnoreChangelist", "-ProjectOnly")
    Show-Log "Lighting|Lightmass|Navigation|Error"
    exit $code
  }
  "verify" {
    $code = Invoke-Editor @("-run=pythonscript", "-script=`"$Project\Scripts\Editor\verify_assets.py`"", "-nullrhi", "-NoSound")
    Show-Log "NEXUS_VERIFY"
    exit $code
  }
  "tests" {
    $code = Invoke-Editor @("-ExecCmds=`"Automation RunTests Nexus;Quit`"", "-nullrhi", "-NoSound", "-TestExit=`"Automation Test Queue Empty`"")
    Show-Log "Test Completed|Result=|Error:.*Nexus"
    exit $code
  }
  "autopilot" {
    $code = Invoke-Editor @("/Game/NEXUS/Maps/L_ResearchDistrict", "-game", "-nullrhi", "-NoSound", "-NexusAutopilot", "-NexusAutopilotQuit", "-ExecCmds=`"t.MaxFPS 60`"") $Editor
    Show-Log "NEXUS_AUTOPILOT|MISSION COMPLETE|Objective:|Error"
    exit $code
  }
  "autopilot-visual" {
    $code = Invoke-Editor @("/Game/NEXUS/Maps/L_ResearchDistrict", "-game", "-windowed", "-ResX=1280", "-ResY=720", "-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotShots=6") $Editor
    Show-Log "NEXUS_AUTOPILOT|MISSION COMPLETE"
    exit $code
  }
  "showcase" {
    $map = if ($Arg) { $Arg } else { "L_Showcase" }
    $code = Invoke-Editor @("/Game/NEXUS/Maps/$map", "-game", "-windowed", "-ResX=1600", "-ResY=900", "-NexusShowcase", "-NexusShowcaseQuit") $Editor
    Show-Log "NEXUS_SHOWCASE"
    exit $code
  }
  "perfprobe" {
    # GPU cost per asset group on fixed district cameras, same resolution as autopilot-visual.
    # Optional camera filter and extra switches, e.g.:
    #   perfprobe "Shot_04,Shot_10" "NexusPerfProfile=HubReactor NexusPerfCVars=r.TranslucencyLightingVolume=0"
    # (switches without the leading dash: powershell -File would read "-Name" as a parameter of this script)
    $cams = if ($Arg) { $Arg } else { "Shot_01,Shot_04,Shot_06,Shot_08,Shot_10,Shot_14,Shot_17" }
    $more = if ($Extra) { @($Extra -split " " | Where-Object { $_ } | ForEach-Object { "-" + $_.TrimStart("-") }) } else { @() }
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/L_ResearchDistrict", "-game", "-windowed", "-ResX=1280", "-ResY=720", "-NexusShowcase", "-NexusShowcaseQuit", "-NexusPerfProbe", "-NexusPerfCams=$cams") + $more) $Editor
    Show-Log "NEXUS_PERF"
    exit $code
  }
  "package" {
    $out = Join-Path $Project "Packaged"
    & (Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat") BuildCookRun "-project=$UProject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive "-archivedirectory=$out" -prereqs -utf8output
    exit $LASTEXITCODE
  }
  "package-test" {
    # Runs the packaged Shipping build end to end, the way a player starts it: Shipping ignores a map on the command
    # line (engine rule, ADR-020), so it boots into the main menu and the autopilot presses Start Mission there.
    # Shipping writes no log. The verdict is the exit code (0 only after the end screen, 15 min watchdog otherwise)
    # plus two files the game writes for this: Saved/Autopilot/BootTrace.txt and AutopilotResult.txt.
    # "package-test menu" captures the main menu (ShowcaseCam) instead. Output goes to %LOCALAPPDATA%\Nexus\Saved\.
    $exe = Join-Path $Project "Packaged\Windows\Nexus.exe"
    if (-not (Test-Path $exe)) { Write-Error "No packaged build at $exe (run: package)"; exit 2 }
    $saved = Join-Path $env:LOCALAPPDATA "Nexus\Saved"
    Remove-Item (Join-Path $saved "Autopilot\*.txt") -ErrorAction SilentlyContinue
    $mode = if ($Arg -eq "menu") { @("-NexusShowcase", "-NexusShowcaseQuit") } else { @("-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotShots=6") }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -ArgumentList (@("-windowed", "-ResX=1280", "-ResY=720", "-unattended") + $mode) -PassThru
    if (-not $p.WaitForExit(1000 * 1000)) { Stop-Process -Id $p.Id -Force; Get-Process -Name "Nexus-Win64-Shipping" -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Host "[package-test] timed out"; exit 3 }
    Write-Host ("[package-test] {0}: exit {1} in {2:N0}s" -f $(if ($Arg) { $Arg } else { "autopilot" }), $p.ExitCode, $sw.Elapsed.TotalSeconds)
    foreach ($f in @("BootTrace.txt", "AutopilotResult.txt")) {
      $path = Join-Path $saved "Autopilot\$f"
      if (Test-Path $path) { Write-Host "--- $f"; Get-Content $path | ForEach-Object { Write-Host $_ } }
    }
    exit $p.ExitCode
  }
  default { Write-Error "Unknown step '$Step'"; exit 2 }
}
