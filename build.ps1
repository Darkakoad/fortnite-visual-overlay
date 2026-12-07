param(
  [switch]$SkipTests
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path

$wv2Lib = Join-Path $Root 'third_party\webview2\pkg\build\native\x64\WebView2LoaderStatic.lib'
if (-not (Test-Path $wv2Lib)) {
  $pkgDir = Join-Path $Root 'third_party\webview2\pkg'
  $zipPath = Join-Path $env:TEMP 'Microsoft.Web.WebView2.1.0.4370.26.zip'
  Write-Host "Restoring Microsoft.Web.WebView2 1.0.4370.26 NuGet package..."
  Invoke-WebRequest -Uri 'https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.4370.26' -OutFile $zipPath
  New-Item -ItemType Directory -Force -Path $pkgDir | Out-Null
  Expand-Archive -Path $zipPath -DestinationPath $pkgDir -Force
  Remove-Item -Force $zipPath
}

Push-Location (Join-Path $Root 'ui')
try {
  if (-not (Test-Path 'node_modules')) {
    & npm.cmd ci
    if ($LASTEXITCODE -ne 0) { throw "npm ci failed." }
  }
  if (-not $SkipTests) {
    & npm.cmd test
    if ($LASTEXITCODE -ne 0) { throw "UI Vitest suite failed." }
  }
  & npx.cmd tsc --noEmit
  if ($LASTEXITCODE -ne 0) { throw "TypeScript check failed." }
  & npm.cmd run build
  if ($LASTEXITCODE -ne 0) { throw "Vite UI bundle build failed." }
} finally {
  Pop-Location
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vcvars = $null
if (Test-Path $vswhere) {
  $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
  if ($vsPath) {
    $candidate = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
    if (Test-Path $candidate) { $vcvars = $candidate }
  }
}
if (-not $vcvars) {
  $vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
}
if (-not (Test-Path $vcvars)) {
  throw "Visual Studio vcvars64.bat not found."
}

$buildDir = Join-Path $Root 'build'
$testStep = if ($SkipTests) { "" } else { " && ctest --test-dir `"$buildDir`" --output-on-failure" }
cmd.exe /c "`"$vcvars`" > nul && cmake -S `"$Root`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build `"$buildDir`" --parallel$testStep"
if ($LASTEXITCODE -ne 0) { throw "Build or CTest failed." }

Write-Host "Build succeeded: $(Join-Path $buildDir 'FortniteOverlay.exe')"
