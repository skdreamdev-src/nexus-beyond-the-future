<#
  Daily GitHub sync for NEXUS (run by the Windows scheduled task "NEXUS Daily GitHub Push", owner's request 2026-11-29).

  Every day: commit whatever changed in the project (git-ignored folders such as Saved/, Packaged/ and RawCaptures/
  stay out), then push main to GitHub, also on days without changes (the push then reports "Everything up-to-date").
  It pushes with the repository's own credential helper (account sudedreamdev-source); the PC's active gh account is
  not touched. Each run appends to Saved/Logs/DailyPush.log.

  Run by hand:   powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\Build\DailyPush.ps1
  Remove task:   Unregister-ScheduledTask -TaskName "NEXUS Daily GitHub Push" -Confirm:$false
#>
$ErrorActionPreference = "Continue"
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$LogDir = Join-Path $Project "Saved\Logs"
New-Item -ItemType Directory -Force $LogDir | Out-Null
$Log = Join-Path $LogDir "DailyPush.log"

function Write-Log([string]$Line) {
  $stamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
  Add-Content -Path $Log -Value "[$stamp] $Line" -Encoding utf8
}

Set-Location $Project
Write-Log "---- daily push started in $Project"

# Do not commit in the middle of a merge or rebase someone else started
foreach ($marker in @(".git\MERGE_HEAD", ".git\rebase-merge", ".git\rebase-apply")) {
  if (Test-Path (Join-Path $Project $marker)) {
    Write-Log "a merge or rebase is in progress ($marker); nothing committed or pushed today"
    exit 1
  }
}

$branch = (git rev-parse --abbrev-ref HEAD 2>&1 | Out-String).Trim()
if ($branch -ne "main") {
  Write-Log "on branch '$branch', not main; nothing committed or pushed today"
  exit 1
}

$changes = (git status --porcelain 2>&1 | Out-String).Trim()
if ($changes) {
  $count = ($changes -split "`n").Count
  git add -A 2>&1 | Out-Null
  $message = "Daily sync " + (Get-Date -Format "yyyy-MM-dd") + " ($count changed files)"
  $out = (git commit -m $message 2>&1 | Out-String).Trim()
  Write-Log "committed: $message"
  if ($LASTEXITCODE -ne 0) { Write-Log "commit failed: $out"; exit 1 }
} else {
  Write-Log "no local changes"
}

$push = (git push origin main 2>&1 | Out-String).Trim()
$code = $LASTEXITCODE
Write-Log ("push exit {0}: {1}" -f $code, ($push -replace "`r?`n", " | "))
$remote = (git ls-remote origin refs/heads/main 2>&1 | Out-String).Trim()
$local = (git rev-parse HEAD 2>&1 | Out-String).Trim()
if ($code -eq 0 -and $remote.StartsWith($local)) {
  Write-Log "GitHub main = local HEAD $($local.Substring(0, 12))"
} else {
  Write-Log "WARNING: GitHub main ($remote) does not match local HEAD ($local)"
}
exit $code
