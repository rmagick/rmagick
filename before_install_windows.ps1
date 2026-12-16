$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
$ProgressPreference = "SilentlyContinue"

if (-not $env:IMAGEMAGICK_VERSION) {
  Write-Host "you must specify an ImageMagick version."
  Write-Host "example: '`$env:IMAGEMAGICK_VERSION = `"7.1.2-37`"; ./before_install_windows.ps1'"
  exit 1
}

$imagemagick_dir = "C:\ImageMagick"
$ghostscript_dir = "C:\Ghostscript"

$runner_arch = if ($env:RUNNER_ARCH) { $env:RUNNER_ARCH } else { $env:PROCESSOR_ARCHITECTURE }
$arch = switch ($runner_arch) {
  { $_ -in "X64", "AMD64" } { "x64"; break }
  "ARM64" { "arm64"; break }
  default { throw "unsupported architecture: $runner_arch" }
}

$gs_installer = "$env:TEMP\gs_installer.exe"
Invoke-WebRequest -Uri "https://github.com/ArtifexSoftware/ghostpdl-downloads/releases/download/gs10080/gs10080w64.exe" -OutFile $gs_installer
7z x $gs_installer "-o$ghostscript_dir" -y

$repo = "ImageMagick/ImageMagick"
if ($env:IMAGEMAGICK_VERSION -like "6.*") {
  $repo = "ImageMagick/ImageMagick6"
}
$installer = "ImageMagick-$env:IMAGEMAGICK_VERSION-Q16-$arch-dll.exe"
gh release download $env:IMAGEMAGICK_VERSION -R $repo -p $installer -D $env:TEMP --clobber

# remove the ImageMagick of the runner image, which has no C/C++ library and dll that RMagick needs
$uninstall_keys = @(
  "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
  "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*"
)
$installed = Get-ItemProperty $uninstall_keys -ErrorAction SilentlyContinue |
  Where-Object { $_.DisplayName -like "*ImageMagick*" } |
  Select-Object -First 1
if ($installed) {
  Write-Host "Found installed ImageMagick: $($installed.DisplayName)"
  $uninstaller = $installed.UninstallString -replace '"', ''
  if (-not (Test-Path $uninstaller)) {
    Write-Error "Uninstaller file not found at: $uninstaller"
  }
  Start-Process -FilePath $uninstaller -ArgumentList "/VERYSILENT", "/NORESTART" -Wait
} else {
  Write-Host "ImageMagick is not installed. Skipping."
}

$process = Start-Process -FilePath (Join-Path $env:TEMP $installer) -ArgumentList "/DIR=$imagemagick_dir /VERYSILENT /NORESTART /TASKS=install_Devel" -Wait -PassThru
if ($process.ExitCode -ne 0) {
  throw "ImageMagick installer failed with exit code $($process.ExitCode)"
}

if ($env:GITHUB_PATH) {
  Add-Content $env:GITHUB_PATH $imagemagick_dir
  Add-Content $env:GITHUB_PATH "$ghostscript_dir\bin"
}
