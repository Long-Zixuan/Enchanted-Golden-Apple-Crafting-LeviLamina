# ============================================================
#  pack.ps1 - assemble the complete LeviLamina mod folder + zip
#
#  Usage (build first, then pack):
#      xmake f -c -y -p windows -a x64 -m release --target_type=client
#      xmake
#      .\pack.ps1
#
#  This copies data/ (behavior-pack data: recipes, advancements, ...) and
#  resource_packs/ (if present) into bin\<ModName>\, so the mod folder is
#  complete, then zips it to dist\<ModName>-client-windows-x64.zip.
# ============================================================
$ErrorActionPreference = "Stop"

$Root    = $PSScriptRoot
$ModName = "enchanted-golden-apple-crafting"
$BinDir  = Join-Path $Root "bin\$ModName"   # mod folder produced by xmake + @levibuildscript/modpacker
$DistDir = Join-Path $Root "dist"

# 1) Validate
if (-not (Test-Path -LiteralPath (Join-Path $BinDir "$ModName.dll"))) {
    throw "Missing $BinDir\$ModName.dll - run xmake first."
}
if (-not (Test-Path -LiteralPath (Join-Path $BinDir "manifest.json"))) {
    throw "Missing $BinDir\manifest.json - run xmake first."
}

# 2) Copy behavior_packs/ (recipe) into the mod folder
$BpDir = Join-Path $Root "behavior_packs"
if (Test-Path -LiteralPath $BpDir) {
    $DestBp = Join-Path $BinDir "behavior_packs"
    if (Test-Path -LiteralPath $DestBp) { Remove-Item -LiteralPath $DestBp -Recurse -Force }
    Copy-Item -Recurse -Force $BpDir $DestBp
}

# 3) Copy resource_packs/ into the mod folder (if present)
$RpDir = Join-Path $Root "resource_packs"
if (Test-Path -LiteralPath $RpDir) {
    $DestRp = Join-Path $BinDir "resource_packs"
    if (Test-Path -LiteralPath $DestRp) { Remove-Item -LiteralPath $DestRp -Recurse -Force }
    Copy-Item -Recurse -Force $RpDir $DestRp
}

# 3.5) Copy lang/ (i18n translations) into the mod folder
$LangDir = Join-Path $Root "lang"
if (Test-Path -LiteralPath $LangDir) {
    $DestLang = Join-Path $BinDir "lang"
    if (Test-Path -LiteralPath $DestLang) { Remove-Item -LiteralPath $DestLang -Recurse -Force }
    Copy-Item -Recurse -Force $LangDir $DestLang
}

# 4) Zip the complete mod folder
if (-not (Test-Path -LiteralPath $DistDir)) {
    New-Item -ItemType Directory -Path $DistDir -Force | Out-Null
}
$zipPath = Join-Path $DistDir "$ModName-client-windows-x64.zip"
if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -Path $BinDir -DestinationPath $zipPath -CompressionLevel Optimal

# 5) Report
$sizeKB = [math]::Round((Get-Item -LiteralPath $zipPath).Length / 1KB, 1)
Write-Host ""
Write-Host ("Pack done: {0}  ({1} KB)" -f $zipPath, $sizeKB) -ForegroundColor Green
Write-Host "Mod folder structure (bin/$ModName/):"
Write-Host "  $ModName.dll"
Write-Host "  manifest.json"
Write-Host "  data/recipes/craft_enchanted_golden_apple_with_apple.json"
