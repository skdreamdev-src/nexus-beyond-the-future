<#
  NEXUS build & verification commands (Windows PowerShell 5.1+).

    .\Scripts\Build\Nexus.ps1 compile            # build NexusEditor (Development)
    .\Scripts\Build\Nexus.ps1 content            # regenerate materials/meshes/audio/data asset
    .\Scripts\Build\Nexus.ps1 levels [maps]      # regenerate maps (all, or a comma list such as L_FoundryYards,L_NexusCore)
    .\Scripts\Build\Nexus.ps1 bake [maps] [quality]  # lightmaps + reflection captures (default or "campaign" = every
                                                 # gameplay map; quality Preview|Medium|High|Production, default Production)
    .\Scripts\Build\Nexus.ps1 verify             # load every asset, report failures
    .\Scripts\Build\Nexus.ps1 tests              # run automation tests (Nexus.*)
    .\Scripts\Build\Nexus.ps1 autopilot [map|campaign]  # one level (default the district) or the whole campaign, headless (PASS/FAIL)
    .\Scripts\Build\Nexus.ps1 autopilot-visual   # same with rendering + screenshots every 6 s
    .\Scripts\Build\Nexus.ps1 showcase [map] [switches]  # capture ShowcaseCam screenshots (default L_Showcase; L_PoseStage = attack poses)
    .\Scripts\Build\Nexus.ps1 py <script.py> [rhi|editor]  # any editor script in Scripts/Editor (editor = inside the full editor)
    .\Scripts\Build\Nexus.ps1 blender <script.py> ["args"]  # a Blender script in Scripts/Blender, background mode (ADR-028)
    .\Scripts\Build\Nexus.ps1 perfprobe [cams]   # GPU cost per asset group on fixed district cameras
    .\Scripts\Build\Nexus.ps1 uitest [menus|replay|gameplay] [WxH|fullscreen]  # press every menu button (mouse, keyboard, gamepad), check each result
    .\Scripts\Build\Nexus.ps1 gameplaytest [visual]  # live gameplay checks in the district: prompt, patrols, detection, search (ADR-023)
    .\Scripts\Build\Nexus.ps1 record [folder] [WxH|switches]  # trailer capture: every frame of an autopilot playthrough at a fixed 30 fps step (ADR-023)
    .\Scripts\Build\Nexus.ps1 photos [WxH]         # portfolio stills: photo mode at story moments of an autopilot playthrough (ADR-023)
    .\Scripts\Build\Nexus.ps1 package            # Win64 Shipping build into Packaged/
    .\Scripts\Build\Nexus.ps1 package-test [mode] [WxH|fullscreen] # Shipping build; mode: autopilot (default), menus, replay, gameplay, showcase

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

# UI flow verdict (ADR-021): the final step clicks a Quit button, so a pass needs exit code 0 from that click,
# "result=PASS" in UIFlowResult.txt (soft failures make it FAIL) and the clean-shutdown line the game writes last.
function Get-UIFlowVerdict([string]$SavedDir, [int]$ExitCode) {
  $file = Join-Path $SavedDir "Autopilot\UIFlowResult.txt"
  if (-not (Test-Path $file)) { Write-Host "[uiflow] no UIFlowResult.txt"; return 2 }
  $text = Get-Content $file -Raw
  Write-Host $text
  $pass = ($ExitCode -eq 0) -and ($text -match "(?m)^result=PASS") -and ($text -match "shut down cleanly after the Quit click")
  Write-Host ("[uiflow] verdict: {0} (exit code {1})" -f $(if ($pass) { "PASS" } else { "FAIL" }), $ExitCode)
  if ($pass) { return 0 } elseif ($ExitCode -ne 0) { return $ExitCode } else { return 1 }
}

# Window arguments: "WxH" (default 1280x720) opens a window of that size; "fullscreen" passes none, so the game
# starts in its saved display mode like a player's launch (windowed fullscreen by default).
function Get-WindowArgs([string]$Value) {
  if ($Value -eq "fullscreen") { return @() }
  $res = if ($Value) { $Value } else { "1280x720" }
  $parts = $res -split "x"
  # (parentheses matter: PowerShell's comma binds tighter than +)
  return @("-windowed", ("-ResX=" + $parts[0]), ("-ResY=" + $parts[1]))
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
  "py" {
    # Any editor script in Scripts/Editor, headless (e.g. export_mannequin.py, import_characters.py)
    # Extra "rhi" keeps the renderer: the skeletal-mesh FBX exporter asserts without one (MeshObject, 5.8)
    if (-not $Arg) { Write-Host "usage: Nexus.ps1 py <script.py in Scripts/Editor> [rhi]"; exit 2 }
    # Extra "editor" runs the script inside the full editor (a window opens; the script must call quit_editor)
    $script = if ([IO.Path]::IsPathRooted($Arg)) { $Arg } else { "$Project\Scripts\Editor\$Arg" }
    if ($Extra -eq "editor") {
      $code = Invoke-Editor @("-ExecutePythonScript=`"$script`"", "-NoSound") $Editor
    } else {
      $rhi = if ($Extra -eq "rhi") { @() } else { @("-nullrhi") }
      $code = Invoke-Editor (@("-run=pythonscript", "-script=`"$script`"", "-NoSound") + $rhi)
    }
    Show-Log "NEXUS_[A-Z]+ |LogPython: Error"
    exit $code
  }
  "blender" {
    # A Blender script in Scripts/Blender, run in background mode (ADR-028). Blender is the portable 5.2 LTS next to
    # the project (..\Tools\blender-5.2.5-windows-x64), or the one NEXUS_BLENDER names. Extra = arguments after "--".
    $blender = $env:NEXUS_BLENDER
    if (-not $blender) { $blender = Join-Path (Split-Path $Project -Parent) "Tools\blender-5.2.5-windows-x64\blender.exe" }
    if (-not (Test-Path $blender)) { Write-Host "Blender not found at $blender (set NEXUS_BLENDER)"; exit 2 }
    if (-not $Arg) { Write-Host "usage: Nexus.ps1 blender <script.py in Scripts/Blender> [args]"; exit 2 }
    $more = if ($Extra) { @("--") + @($Extra -split " " | Where-Object { $_ }) } else { @() }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $Log = Join-Path $LogDir ("Blender_" + [IO.Path]::GetFileNameWithoutExtension($Arg) + ".log")
    # Start-Process keeps Blender's UTF-8 output as is (a PowerShell 5.1 redirect would write UTF-16)
    $bargs = @("-b", "--factory-startup", "--python-exit-code", "1", "-P", "`"$(Join-Path $Project "Scripts\Blender\$Arg")`"") + $more
    $p = Start-Process -FilePath $blender -ArgumentList $bargs -NoNewWindow -Wait -PassThru -RedirectStandardOutput $Log -RedirectStandardError "$Log.err"
    $code = $p.ExitCode
    if ((Test-Path "$Log.err") -and (Get-Item "$Log.err").Length -gt 0) { Get-Content "$Log.err" | Add-Content $Log }
    Remove-Item "$Log.err" -ErrorAction SilentlyContinue
    Write-Host ("[blender] {0}: exit {1} in {2:N0}s, log: {3}" -f $Arg, $code, $sw.Elapsed.TotalSeconds, $Log)
    Select-String -Path $Log -Pattern "NEXUS_|Error|Traceback" | ForEach-Object { $_.Line }
    exit $code
  }
  "levels" {
    # NEXUS_LEVELS picks the maps (build_levels.main); every rebuilt map loses its bake
    $env:NEXUS_LEVELS = if ($Arg) { $Arg } else { "all" }
    $code = Invoke-Editor @("-run=pythonscript", "-script=`"$Project\Scripts\Editor\build_levels.py`"", "-nullrhi", "-NoSound")
    Show-Log "NEXUS_LEVEL|LogPython: Error"
    exit $code
  }
  "bake" {
    # The bake regenerates each map's _BuiltData. A stale package left behind by a map rebuild cannot be
    # re-saved by the commandlet ("only partially loaded"), so the generated file is cleared first.
    $Campaign = @("L_ResearchDistrict", "L_FoundryYards", "L_SkybridgeTransit", "L_CryoArchive", "L_NexusCore")
    # No argument bakes every gameplay map, the same set a plain `levels` rebuilds (code review)
    $maps = if (-not $Arg -or $Arg -in "campaign", "all") { $Campaign } else { $Arg.Split(",") | ForEach-Object { $_.Trim() } }
    $quality = if ($Extra) { $Extra } else { "Production" }
    $code = 0
    $baseLog = $Log
    foreach ($map in $maps) {
      $built = Join-Path $Project "Content/NEXUS/Maps/$($map)_BuiltData.uasset"
      if (Test-Path $built) { Remove-Item $built -Force; Write-Host "[bake] cleared generated $built" }
      $Log = $baseLog -replace "\.log$", ("_" + $map + ".log")
      $c = Invoke-Editor @("-run=ResavePackages", "-MAP=/Game/NEXUS/Maps/$map", "-BuildLighting", "-Quality=$quality", "-BuildReflectionCaptures",
                           "-AllowCommandletRendering", "-IgnoreChangelist", "-ProjectOnly")
      Show-Log "Lighting|Lightmass|Navigation|Error"
      if ($c -ne 0) { $code = $c }
    }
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
    # [map] = one level (default L_ResearchDistrict); "campaign" = every sector in order through NEXT SECTOR (ADR-024);
    # an optional second argument easy | medium | hard picks the difficulty (default Medium)
    $map = if ($Arg -and $Arg -ne "campaign") { $Arg } else { "L_ResearchDistrict" }
    # A list from the start: "$x = if (..) { @(one) }" unrolls to a string, and += then glued the next switch onto it
    $extraArgs = @()
    if ($Arg -eq "campaign") { $extraArgs += "-NexusAutopilotCampaign" }
    # Optional difficulty (ADR-032): autopilot campaign hard. Automated runs play Medium otherwise.
    if ($Extra -match '^(easy|medium|hard)$') { $extraArgs += "-NexusDifficulty=$Extra" }
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/$map", "-game", "-nullrhi", "-NoSound", "-NexusAutopilot", "-NexusAutopilotQuit", "-ExecCmds=`"t.MaxFPS 60`"") + $extraArgs) $Editor
    Show-Log "NEXUS_AUTOPILOT|MISSION COMPLETE|Objective:|Error"
    exit $code
  }
  "autopilot-visual" {
    $code = Invoke-Editor @("/Game/NEXUS/Maps/L_ResearchDistrict", "-game", "-windowed", "-ResX=1280", "-ResY=720", "-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotShots=6") $Editor
    Show-Log "NEXUS_AUTOPILOT|MISSION COMPLETE"
    exit $code
  }
  "showcase" {
    # Optional extra switches without the leading dash, e.g. the menu warm-up backdrop (ADR-022):
    #   showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"
    $map = if ($Arg) { $Arg } else { "L_Showcase" }
    $more = if ($Extra) { @($Extra -split " " | Where-Object { $_ } | ForEach-Object { "-" + $_.TrimStart("-") }) } else { @() }
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/$map", "-game", "-windowed", "-ResX=1600", "-ResY=900", "-NexusShowcase", "-NexusShowcaseQuit") + $more) $Editor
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
  "uitest" {
    # Menu and flow QA (ADR-021) in the editor's game mode, starting at the main menu like a player:
    # real presses through Slate (mouse clicks, keys, gamepad buttons), each checked against the game state.
    #   uitest [menus|replay] [WxH|fullscreen]     defaults: menus, 1280x720 window
    $flow = if ($Arg) { $Arg } else { "menus" }
    $saved = Join-Path $Project "Saved"
    Remove-Item (Join-Path $saved "Autopilot\UIFlowResult.txt") -ErrorAction SilentlyContinue
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/L_MainMenu", "-game") + (Get-WindowArgs $Extra) + @("-NexusUIFlow=$flow")) $Editor
    exit (Get-UIFlowVerdict $saved $code)
  }
  "gameplaytest" {
    # Live gameplay acceptance checks in the district (ADR-023): T05 interaction prompt, T06/T07 E key, T11 patrols and
    # stall recovery, T12 detection and fairness, T13 search and return. Headless by default; "visual" renders a
    # 1280x720 window and saves QA_*.png screenshots. Result: Saved/Autopilot/GameplayQAResult.txt (exit code 0 = PASS).
    $saved = Join-Path $Project "Saved"
    Remove-Item (Join-Path $saved "Autopilot\GameplayQAResult.txt") -ErrorAction SilentlyContinue
    $render = if ($Arg -eq "visual") { @("-windowed", "-ResX=1280", "-ResY=720", "-NexusGameplayQAShots") } else { @("-nullrhi", "-NoSound", "-ExecCmds=`"t.MaxFPS 60`"") }
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/L_ResearchDistrict", "-game") + $render + @("-NexusGameplayQA", "-NexusGameplayQAQuit")) $Editor
    $file = Join-Path $saved "Autopilot\GameplayQAResult.txt"
    if (Test-Path $file) { Get-Content $file | ForEach-Object { Write-Host $_ } } else { Write-Host "[gameplaytest] no GameplayQAResult.txt" }
    exit $code
  }
  "record" {
    # Trailer capture (ADR-023), editor game mode: the autopilot plays from the main menu to the end screen with an eased
    # camera, and every frame is saved with its UI at a fixed 30 fps game step (Dev/NexusCaptureSubsystem), plus
    # frames.csv / sounds.csv for the soundtrack. Then: python Scripts/Video/make_trailer.py <folder> <out.mp4>
    # Native 1080p needs DPI awareness for this run only: the switch below overrides the ini setting for this process
    # (Shipping builds ignore such overrides). The project setting is unchanged; it stays the user's decision.
    # Windowed fullscreen (the saved display mode) renders at the desktop size. The optional second argument is "WxH"
    # for a window of that size, or extra switches without the leading dash (e.g. "NexusRecordMaxFrames=150").
    # Absolute and quoted: the project path holds spaces and parentheses, where an unquoted value would be cut off.
    # A relative folder is taken from PowerShell's current location; a trailing backslash would escape the closing quote.
    $out = if ($Arg) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Arg) } else { Join-Path $Project "Saved\Capture" }
    $out = $out.TrimEnd('\', '/')
    $dpi = "-ini:Engine:[/Script/Engine.UserInterfaceSettings]:bAllowHighDPIInGameMode=True,[/Script/Engine.UserInterfaceSettings]:bAllowHighDpiWhenUnattended=True"
    $window = @(); $more = @()
    if ($Extra -match '^\d+x\d+$') { $window = Get-WindowArgs $Extra }
    elseif ($Extra) { $more = @($Extra -split " " | Where-Object { $_ } | ForEach-Object { "-" + $_.TrimStart("-") }) }
    $code = Invoke-Editor (@("/Game/NEXUS/Maps/L_MainMenu", "-game", $dpi) + $window + $more + @("-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotCinematic", "-NexusAutopilotQuitDelay=7", "-NexusRecord=`"$out`"", "-NexusRecordPngEvery=15", "-ExecCmds=`"DisableAllScreenMessages`"")) $Editor
    Show-Log "NEXUS_RECORD|NEXUS_AUTOPILOT RESULT"
    $summary = Join-Path $out "summary.txt"
    if (Test-Path $summary) { Get-Content $summary | ForEach-Object { Write-Host $_ } }
    elseif ($code -eq 0) { Write-Host "[record] the recording did not finish (no summary.txt in ${out})"; exit 5 }
    exit $code
  }
  "photos" {
    # Portfolio stills (ADR-023): the autopilot plays the mission; at story moments the photo director freezes time,
    # frames the player and the subject, and renders the view at a fixed size with HighResShot (scene only, no HUD).
    # Files: Saved/Screenshots/WindowsEditor/Photo_<nn>_<tag>.png
    $size = if ($Arg) { $Arg } else { "1920x1080" }
    $code = Invoke-Editor @("/Game/NEXUS/Maps/L_ResearchDistrict", "-game", "-windowed", "-ResX=1280", "-ResY=720", "-NexusAutopilot", "-NexusAutopilotQuit", "-NexusPhotos=$size", "-ExecCmds=`"DisableAllScreenMessages`"") $Editor
    Show-Log "NEXUS_PHOTO|NEXUS_AUTOPILOT RESULT"
    exit $code
  }
  "package" {
    # Other projects on this PC build with the same engine, and AutomationTool and UnrealBuildTool each run one instance
    # at a time (2026-12-01). BuildCookRun's own editor build ignores -ubtargs and failed at once with "ConflictingInstance"
    # (exit 10) while another project built, ten retries in a row. So the editor is compiled here first with -WaitMutex
    # (the "compile" step), BuildCookRun skips it (-nocompileeditor), and its Shipping build waits via -ubtargs=-WaitMutex.
    & (Join-Path $Engine "Engine\Build\BatchFiles\Build.bat") NexusEditor Win64 Development "-Project=$UProject" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { Write-Host "[package] the editor build failed"; exit $LASTEXITCODE }
    $out = Join-Path $Project "Packaged"
    for ($try = 1; $try -le 10; $try++) {
      & (Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat") -WaitForUATMutex BuildCookRun "-project=$UProject" -noP4 -platform=Win64 -clientconfig=Shipping -build -nocompileeditor -cook -stage -pak -iostore -archive "-archivedirectory=$out" -prereqs -utf8output "-ubtargs=-WaitMutex"
      $code = $LASTEXITCODE
      if ($code -ne 10) { break }
      Write-Host "[package] UnrealBuildTool is busy with another build (exit 10); retry $try of 10 in 45 s"
      Start-Sleep -Seconds 45
    }
    exit $code
  }
  "package-test" {
    # Runs the packaged Shipping build end to end, the way a player starts it: Shipping ignores a map on the command
    # line (engine rule, ADR-020), so it boots into the main menu and the autopilot presses Start Mission there.
    # Shipping writes no log. The verdict is the exit code (0 only after the end screen, 15 min watchdog otherwise)
    # plus two files the game writes for this: Saved/Autopilot/BootTrace.txt and AutopilotResult.txt.
    # Modes: "menus" / "replay" run the UI flow QA (ADR-021); "gameplay" starts a mission from the menu and runs the live
    # gameplay checks (ADR-023); "showcase" captures the main menu (ShowcaseCam); "campaign" plays all five sectors in a row
    # through NEXT SECTOR (ADR-024; per-level results in AutopilotResult_Level<n>.txt, 40 min watchdog).
    # Optional window as the second argument: WxH (default 1280x720) or fullscreen. Output: %LOCALAPPDATA%\Nexus\Saved\.
    $exe = Join-Path $Project "Packaged\Windows\Nexus.exe"
    if (-not (Test-Path $exe)) { Write-Error "No packaged build at $exe (run: package)"; exit 2 }
    $saved = Join-Path $env:LOCALAPPDATA "Nexus\Saved"
    Remove-Item (Join-Path $saved "Autopilot\*.txt") -ErrorAction SilentlyContinue
    $modeName = if ($Arg) { $Arg } else { "autopilot" }
    $mode = switch ($modeName) {
      { $_ -in "showcase", "menu" } { @("-NexusShowcase", "-NexusShowcaseQuit") }
      { $_ -in "menus", "replay", "gameplay" } { @("-NexusUIFlow=$modeName") }
      "campaign" { @("-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotCampaign", "-NexusAutopilotShots=12") }
      default { @("-NexusAutopilot", "-NexusAutopilotQuit", "-NexusAutopilotShots=6") }
    }
    $watchdog = if ($modeName -eq "campaign") { 2400 } else { 1000 }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -ArgumentList ((Get-WindowArgs $Extra) + @("-unattended") + $mode) -PassThru
    if (-not $p.WaitForExit($watchdog * 1000)) { Stop-Process -Id $p.Id -Force; Get-Process -Name "Nexus-Win64-Shipping" -ErrorAction SilentlyContinue | Stop-Process -Force; Write-Host "[package-test] timed out"; exit 3 }
    Write-Host ("[package-test] {0}: exit {1} in {2:N0}s" -f $modeName, $p.ExitCode, $sw.Elapsed.TotalSeconds)
    if ($modeName -eq "gameplay") {
      $qa = Join-Path $saved "Autopilot\GameplayQAResult.txt"
      if (Test-Path $qa) { Write-Host "--- GameplayQAResult.txt"; Get-Content $qa | ForEach-Object { Write-Host $_ } }
    }
    if ($modeName -in "menus", "replay", "gameplay") { exit (Get-UIFlowVerdict $saved $p.ExitCode) }
    $files = @("BootTrace.txt") + @(Get-ChildItem (Join-Path $saved "Autopilot") -Filter "AutopilotResult*.txt" -ErrorAction SilentlyContinue | Sort-Object Name | ForEach-Object { $_.Name })
    foreach ($f in $files) {
      $path = Join-Path $saved "Autopilot\$f"
      if (Test-Path $path) { Write-Host "--- $f"; Get-Content $path | ForEach-Object { Write-Host $_ } }
    }
    # The exit code alone is not the verdict: a game window closed on the desktop also exits with 0. On 2026-12-09 a
    # packaged campaign stopped in sector 4 with exit 0 and no result (ADR-033). A pass needs the autopilot's own PASS.
    $result = Join-Path $saved "Autopilot\AutopilotResult.txt"
    $final = if (Test-Path $result) { (Select-String -Path $result -Pattern "^result=(.*)$" | Select-Object -First 1).Matches.Groups[1].Value } else { "" }
    if ($p.ExitCode -eq 0 -and $final -ne "PASS") {
      Write-Host "[package-test] the game exited with 0 but the autopilot result is '$final', not PASS: the run did not finish (was the window closed?)"
      exit 6
    }
    exit $p.ExitCode
  }
  default { Write-Error "Unknown step '$Step'"; exit 2 }
}
