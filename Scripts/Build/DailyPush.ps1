<#
  Daily GitHub sync for NEXUS (run by the Windows scheduled task "NEXUS Daily GitHub Push" at 20:00, owner's request
  2026-11-29; since 2026-11-30 it also pushes the Claude Code sessions to their private repository, ADR-029).

  Runs SyncPush.ps1 -Trigger daily: export the sessions into ..\NexusClaudeSessions and push them to the private
  repository, then commit whatever changed in this project (git-ignored folders such as Saved/, Packaged/ and
  RawCaptures/ stay out) and push the current branch and main to the public repository, also on days without
  changes. The log is Saved/Logs/SyncPush.log.

  Run by hand:   powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\Build\DailyPush.ps1
  Remove task:   Unregister-ScheduledTask -TaskName "NEXUS Daily GitHub Push" -Confirm:$false
#>
& (Join-Path $PSScriptRoot "SyncPush.ps1") -Trigger daily
exit $LASTEXITCODE
