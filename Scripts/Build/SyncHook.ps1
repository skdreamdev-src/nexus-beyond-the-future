<#
  Claude Code Stop hook for the NEXUS workspace (ADR-029): after every Claude reply, start SyncPush.ps1 -Trigger turn
  in a hidden PowerShell of its own and return at once, so the conversation never waits for the push.
  Registered in "<workspace>\.claude\settings.local.json" (the folder above this repository). See /hooks in Claude Code.
#>
if ($env:NEXUS_NO_AUTOSYNC -eq "1") { exit 0 }
$script = Join-Path $PSScriptRoot "SyncPush.ps1"
Start-Process -FilePath "powershell.exe" -WindowStyle Hidden -ArgumentList @(
  "-NoProfile", "-ExecutionPolicy", "Bypass", "-WindowStyle", "Hidden", "-File", "`"$script`"", "-Trigger", "turn")
exit 0
