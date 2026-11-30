<#
  Daily GitHub sync for NEXUS (run by the Windows scheduled task "NEXUS Daily GitHub Push" at 20:00, owner's request
  2026-11-29; since 2026-11-30 it also exports the Claude Code sessions, ADR-029).

  Runs SyncPush.ps1 -Trigger daily: export the sessions into ClaudeSessions/, commit whatever changed in the project
  (git-ignored folders such as Saved/, Packaged/ and RawCaptures/ stay out), push the current branch and main to the
  private GitHub repository, also on days without changes. The log is Saved/Logs/SyncPush.log.

  Run by hand:   powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\Build\DailyPush.ps1
  Remove task:   Unregister-ScheduledTask -TaskName "NEXUS Daily GitHub Push" -Confirm:$false
#>
& (Join-Path $PSScriptRoot "SyncPush.ps1") -Trigger daily
exit $LASTEXITCODE
