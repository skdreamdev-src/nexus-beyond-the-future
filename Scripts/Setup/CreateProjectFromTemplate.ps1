<#
  Recreates what the UE 5.8 Project Browser does for "Games > Third Person > C++",
  following Templates/TP_ThirdPerson/Config/TemplateDefs.ini:
    - copy template files (minus FoldersToIgnore / FilesToIgnore)
    - rename TP_ThirdPerson -> Nexus in folder names, file names and file contents (cpp/h/ini/cs)
    - copy the "High" shared content packs (Characters, Input, LevelPrototyping) to Content/<Mount>
  Usage: powershell -ExecutionPolicy Bypass -File CreateProjectFromTemplate.ps1 -ProjectRoot <dir>
  Safe: refuses to run if <dir>/Source or <dir>/Content already exist.
#>
param(
  [Parameter(Mandatory=$true)][string]$ProjectRoot,
  [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8",
  [string]$ProjectName = "Nexus"
)
$ErrorActionPreference = "Stop"
$Template = Join-Path $EngineRoot "Templates\TP_ThirdPerson"
$Packs    = Join-Path $EngineRoot "Templates\TemplateResources\High"
$TName    = "TP_ThirdPerson"

if ((Test-Path (Join-Path $ProjectRoot "Source")) -or (Test-Path (Join-Path $ProjectRoot "Content"))) {
  throw "Refusing to overwrite: $ProjectRoot already contains Source/ or Content/."
}
New-Item -ItemType Directory -Force $ProjectRoot | Out-Null

# 1. Copy template (robocopy exit codes < 8 are success)
$xd = @("Binaries","Build","Intermediate","Saved","Media") | ForEach-Object { Join-Path $Template $_ }
$xd += (Join-Path $Template "Content\ThirdPerson\Animations"), (Join-Path $Template "Content\ThirdPerson\Character")
$xf = @("$TName.uproject","$TName.png","TemplateDefs.ini","config.ini","Manifest.json","contents.txt","*.sln","*.sdf","*.opensdf","*.suo")
robocopy $Template $ProjectRoot /E /NFL /NDL /NJH /NJS /NP /XD $xd /XF $xf | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy template failed ($LASTEXITCODE)" }

# 2. Folder renames
$src = Join-Path $ProjectRoot "Source"
if (Test-Path "$src\$TName") { Rename-Item "$src\$TName" $ProjectName }
if (Test-Path "$src\${TName}Editor") { Rename-Item "$src\${TName}Editor" "${ProjectName}Editor" }

# 3. File name + content replacements for code/config
$exts = @(".cpp",".h",".ini",".cs")
Get-ChildItem $ProjectRoot -Recurse -File | Where-Object { $exts -contains $_.Extension } | ForEach-Object {
  $f = $_
  $text = [IO.File]::ReadAllText($f.FullName)
  $new = $text.Replace($TName.ToUpper(), $ProjectName.ToUpper()).Replace($TName.ToLower(), $ProjectName.ToLower())
  $new = [regex]::Replace($new, [regex]::Escape($TName), $ProjectName, "IgnoreCase")
  if ($new -ne $text) { [IO.File]::WriteAllText($f.FullName, $new, (New-Object Text.UTF8Encoding($false))) }
  if ($f.Name -match [regex]::Escape($TName)) {
    $nn = [regex]::Replace($f.Name, [regex]::Escape($TName), $ProjectName, "IgnoreCase")
    Rename-Item $f.FullName $nn
  }
}

# 4. Shared content packs -> Content/<MountName>
foreach ($m in "Characters","Input","LevelPrototyping") {
  robocopy (Join-Path $Packs "$m\Content") (Join-Path $ProjectRoot "Content\$m") /E /NFL /NDL /NJH /NJS /NP | Out-Null
  if ($LASTEXITCODE -ge 8) { throw "robocopy pack $m failed ($LASTEXITCODE)" }
}
Write-Output "Template copied to $ProjectRoot"
