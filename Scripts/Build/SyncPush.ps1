<#
  Sync NEXUS to its private GitHub repository (owner's requests 2026-11-29 and 2026-11-30, ADR-027 and ADR-029).

  1. Exports the project's Claude Code sessions into ClaudeSessions/ (Scripts/Build/export_claude_sessions.py:
     images to LFS blobs, emails and token-shaped strings redacted, stable 10 MB parts).
  2. Commits everything that changed in the project (git-ignored folders such as Saved/, Packaged/ and RawCaptures/
     stay out).
  3. Pushes the current branch, and main as well when working on another branch, then checks GitHub = local.

  Triggers:
    turn    after every Claude reply in the VS Code workspace (Stop hook -> SyncHook.ps1 starts this hidden)
    daily   the scheduled task "NEXUS Daily GitHub Push" at 20:00 (DailyPush.ps1), also on days without changes
    manual  by hand: powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\Build\SyncPush.ps1

  It pushes with the repository's own credential helper (account skdreamdev-src, the one signed in to VS Code); the
  PC's active gh account is not touched. Only one sync runs at a time. Each run appends to Saved/Logs/SyncPush.log.
  Skipped while the daily improvement session runs, during a merge or rebase, and when NEXUS_NO_AUTOSYNC=1.
#>
param([ValidateSet("turn", "daily", "manual")][string]$Trigger = "manual")
$ErrorActionPreference = "Continue"
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$LogDir = Join-Path $Project "Saved\Logs"
New-Item -ItemType Directory -Force $LogDir | Out-Null
$Log = Join-Path $LogDir "SyncPush.log"

function Write-Log([string]$Line) {
  Add-Content -Path $Log -Value ("[" + (Get-Date -Format "yyyy-MM-dd HH:mm:ss") + "] [$Trigger] " + $Line) -Encoding utf8
}
# Windows PowerShell 5.1 wraps a native command's stderr (git writes progress there) in error records; plain text instead
function Invoke-Git([string[]]$GitArgs) {
  $lines = & git @GitArgs 2>&1 | ForEach-Object { $_.ToString() }
  return (($lines | Where-Object { $_ }) -join " | ").Trim()
}

if ($env:NEXUS_NO_AUTOSYNC -eq "1") { exit 0 }
Set-Location $Project

# One sync at a time: a later trigger waits for the running one, then exports whatever is new by then
$mutex = New-Object System.Threading.Mutex($false, "Global\NexusSyncPush")
$waitMinutes = if ($Trigger -eq "turn") { 15 } else { 60 }
try { $owned = $mutex.WaitOne([TimeSpan]::FromMinutes($waitMinutes)) } catch [System.Threading.AbandonedMutexException] { $owned = $true }
if (-not $owned) { Write-Log "another sync still running after $waitMinutes min; skipped"; exit 0 }

try {
  $improve = Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" -ErrorAction SilentlyContinue |
    Where-Object { $_.CommandLine -match "DailyImprove\.ps1" -and $_.CommandLine -notmatch "-DryRun" }
  if ($improve) { Write-Log "the daily improvement session is running; skipped (its work is verified before it is kept)"; exit 0 }
  foreach ($marker in @(".git\MERGE_HEAD", ".git\rebase-merge", ".git\rebase-apply", ".git\CHERRY_PICK_HEAD")) {
    if (Test-Path (Join-Path $Project $marker)) { Write-Log "a merge, rebase or cherry-pick is in progress ($marker); skipped"; exit 1 }
  }
  for ($i = 0; (Test-Path (Join-Path $Project ".git\index.lock")) -and $i -lt 24; $i++) { Start-Sleep -Seconds 5 }
  if (Test-Path (Join-Path $Project ".git\index.lock")) { Write-Log "git is busy (.git\index.lock held for 2 min); skipped"; exit 1 }

  # 1. Claude Code sessions -> ClaudeSessions/
  $python = (Get-Command python -ErrorAction SilentlyContinue).Source
  if (-not $python) { $python = (Get-Command py -ErrorAction SilentlyContinue).Source }
  if ($python) {
    $exportOut = & $python -I (Join-Path $PSScriptRoot "export_claude_sessions.py") 2>&1 | ForEach-Object { $_.ToString() }
    $exportCode = $LASTEXITCODE
    Write-Log ("session export exit {0}: {1}" -f $exportCode, (($exportOut | Where-Object { $_ }) -join " | "))
    if ($exportCode -eq 3) { Write-Log "STOPPED: a token pattern was found in the session export; nothing committed or pushed"; exit 3 }
  } else {
    Write-Log "no python found; sessions not exported this time"
  }

  # 2. Commit
  $branch = Invoke-Git @("rev-parse", "--abbrev-ref", "HEAD")
  $changes = (& git status --porcelain 2>$null | Out-String).Trim()
  if ($changes) {
    $count = ($changes -split "`n").Count
    Invoke-Git @("add", "-A") | Out-Null
    $message = if ($Trigger -eq "daily") { "Daily sync " + (Get-Date -Format "yyyy-MM-dd") + " ($count changed files)" }
               else { "Auto-sync " + (Get-Date -Format "yyyy-MM-dd HH:mm") + " ($count changed files, Claude session included)" }
    $out = Invoke-Git @("commit", "-m", $message)
    if ($LASTEXITCODE -ne 0) { Write-Log "commit failed: $out"; exit 1 }
    Write-Log "committed on ${branch}: $message"
  } else {
    Write-Log "no local changes on $branch"
  }
  # Per-turn commits leave many loose objects (each new version of the last session part); pack them once a day
  if ($Trigger -eq "daily") { Invoke-Git @("repack", "-d", "-q") | Out-Null }

  # 3. Push the current branch (and main when on another branch), then compare with GitHub
  $refs = @($branch); if ($branch -ne "main") { $refs += "main" }
  $code = 0
  foreach ($ref in $refs) {
    $push = Invoke-Git @("push", "origin", "${ref}:refs/heads/$ref")
    if ($LASTEXITCODE -ne 0) { $code = $LASTEXITCODE }
    Write-Log ("push $ref exit {0}: {1}" -f $LASTEXITCODE, $push)
    $remote = Invoke-Git @("ls-remote", "origin", "refs/heads/$ref")
    $local = Invoke-Git @("rev-parse", $ref)
    if ($remote.StartsWith($local)) { Write-Log "GitHub $ref = local $($local.Substring(0, 12))" }
    else { Write-Log "WARNING: GitHub $ref ($remote) does not match local ($local)"; if ($code -eq 0) { $code = 1 } }
  }
  exit $code
} finally {
  if ($owned) { $mutex.ReleaseMutex() }
}
