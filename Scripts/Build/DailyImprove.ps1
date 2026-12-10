<#
  Daily improvement session for NEXUS (Windows scheduled task "NEXUS Daily Improvement", owner's request 2026-11-29:
  "develop a small step ... for 10 minutes only every day").

  Runs Claude Code headless (the claude.exe that ships with the VS Code extension) in this project with the
  instructions in DailyImprove_prompt.md, for at most 12 minutes. Guards:
   - skipped when the project already has uncommitted changes or an Unreal Editor / build is running (someone is at work);
   - after the session, anything it left uncommitted is put in a git stash ("daily-improve unverified <date>"), so the
     20:00 daily push never publishes unverified work;
   - the session may not change repository settings, force-push or rewrite history (prompt rules plus a tool deny list).
  Each run writes Saved/Logs/DailyImprove_<date>.log.

  Run by hand:      powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\Build\DailyImprove.ps1
  Check the setup:  ... DailyImprove.ps1 -DryRun   (asks Claude for a one-word reply, no tools, no changes)
  Remove the task:  Unregister-ScheduledTask -TaskName "NEXUS Daily Improvement" -Confirm:$false
#>
param([switch]$DryRun, [int]$Minutes = 12)
$ErrorActionPreference = "Continue"
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$LogDir = Join-Path $Project "Saved\Logs"
New-Item -ItemType Directory -Force $LogDir | Out-Null
$Log = Join-Path $LogDir ("DailyImprove_" + (Get-Date -Format "yyyy-MM-dd") + ".log")

function Write-Log([string]$Line) {
  Add-Content -Path $Log -Value ("[" + (Get-Date -Format "HH:mm:ss") + "] " + $Line) -Encoding utf8
}
function Invoke-Git([string[]]$GitArgs) {
  $lines = & git @GitArgs 2>&1 | ForEach-Object { $_.ToString() }
  return (($lines | Where-Object { $_ }) -join " | ").Trim()
}

Set-Location $Project
Write-Log "---- daily improvement session (dry run: $DryRun) in $Project"

# The newest Claude Code executable shipped with the VS Code extension (the folder name carries the version)
$ext = Get-ChildItem (Join-Path $env:USERPROFILE ".vscode\extensions") -Directory -Filter "anthropic.claude-code-*" -ErrorAction SilentlyContinue |
  Sort-Object LastWriteTime -Descending | Select-Object -First 1
$claude = if ($ext) { Join-Path $ext.FullName "resources\native-binary\claude.exe" } else { $null }
if (-not $claude -or -not (Test-Path $claude)) { Write-Log "no claude.exe found under the VS Code extensions; skipped"; exit 2 }
Write-Log "using $claude"

if (-not $DryRun) {
  $branch = Invoke-Git @("rev-parse", "--abbrev-ref", "HEAD")
  if ($branch -ne "main") { Write-Log "on branch '$branch', not main (a larger piece of work is in progress); skipped today"; exit 0 }
  $dirty = (& git status --porcelain 2>$null | Out-String).Trim()
  if ($dirty) { Write-Log "the project has uncommitted changes (someone is working); skipped today"; exit 0 }
  # Only this project's Unreal processes count: other projects on this PC run their own editors, and on 2026-11-30 one
  # of them made this session skip (ADR-030). The editor, its commandlets and UnrealBuildTool (run by dotnet) all carry
  # the .uproject path on their command line; the packaged game has its own process names.
  $uproject = Join-Path $Project "Nexus.uproject"
  $busy = @(Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Where-Object {
    ($_.Name -in "Nexus-Win64-Shipping.exe", "Nexus.exe") -or
    (($_.Name -match '^(UnrealEditor(-Cmd)?|UnrealBuildTool|dotnet)\.exe$') -and $_.CommandLine -and
     $_.CommandLine.IndexOf($uproject, [StringComparison]::OrdinalIgnoreCase) -ge 0)
  })
  if ($busy.Count -gt 0) { Write-Log ("this project's Unreal or the game is running (" + (($busy | ForEach-Object { $_.Name }) -join ", ") + "); skipped today"); exit 0 }
}

$head = Invoke-Git @("rev-parse", "HEAD")
$prompt = if ($DryRun) { "Reply with the single word READY and nothing else. Do not use any tools." }
          else { (Get-Content (Join-Path $PSScriptRoot "DailyImprove_prompt.md") -Raw) + "`n`nToday's local date: " + (Get-Date -Format "yyyy-MM-dd") + "`n" }
$allowed = "Read Edit Write Glob Grep Bash PowerShell TodoWrite"
$denied = @("Bash(git push --force*)", "Bash(git push -f*)", "Bash(git reset --hard*)", "Bash(git rebase*)", "Bash(git commit --amend*)",
            "Bash(gh *)", "Bash(rm -rf*)", "PowerShell(Remove-Item*-Recurse*)", "WebFetch", "WebSearch")
$promptFile = Join-Path $env:TEMP ("nexus_daily_prompt_" + $PID + ".md")
Set-Content -Path $promptFile -Value $prompt -Encoding utf8
$outFile = Join-Path $env:TEMP ("nexus_daily_out_" + $PID + ".txt")
# The prompt goes in on standard input: no quoting of a long multi-line text on the command line
$argList = @("-p", "--permission-mode", "acceptEdits", "--allowedTools", "`"$allowed`"", "--disallowedTools") + ($denied | ForEach-Object { "`"$_`"" })
$sw = [Diagnostics.Stopwatch]::StartNew()
# The headless session must not trigger the per-reply GitHub sync (SyncHook.ps1): its work is verified first
$env:NEXUS_NO_AUTOSYNC = "1"
$p = Start-Process -FilePath $claude -ArgumentList $argList -WorkingDirectory $Project -NoNewWindow -PassThru -RedirectStandardInput $promptFile -RedirectStandardOutput $outFile
if (-not $p.WaitForExit($Minutes * 60 * 1000)) {
  Write-Log "time box of $Minutes minutes reached: stopping the session"
  & taskkill /PID $p.Id /T /F 2>&1 | Out-Null
}
$p.WaitForExit()   # Windows PowerShell 5.1 leaves ExitCode empty until the parameterless wait has run
Write-Log ("session ended after {0:N0} s, exit {1}" -f $sw.Elapsed.TotalSeconds, $p.ExitCode)
if (Test-Path $outFile) { Get-Content $outFile | ForEach-Object { Write-Log ("claude: " + $_) }; Remove-Item $outFile -Force }
Remove-Item $promptFile -Force -ErrorAction SilentlyContinue
if ($DryRun) { exit 0 }

# Never let the 20:00 push publish unverified leftovers: stash anything the session did not commit
$left = (& git status --porcelain 2>$null | Out-String).Trim()
if ($left) {
  $stash = Invoke-Git @("stash", "push", "--include-untracked", "-m", ("daily-improve unverified " + (Get-Date -Format "yyyy-MM-dd")))
  Write-Log "uncommitted leftovers stashed (not published): $stash"
}
$newHead = Invoke-Git @("rev-parse", "HEAD")
if ($newHead -ne $head) {
  Write-Log ("new commits: " + (Invoke-Git @("log", "--oneline", "$head..$newHead")))
  $push = Invoke-Git @("push", "origin", "main")
  Write-Log "push: $push"
} else {
  Write-Log "no new commit today"
}
exit 0
