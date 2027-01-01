$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Get-PinnedSource($Folder, $Url, $Tag, $Revision) {
    $target = "deps/$Folder"
    if (!(Test-Path $target)) {
        git clone --depth 1 --branch $Tag $Url $target
        if ($LASTEXITCODE) { throw "Cannot fetch $Folder" }
    }
    $actual = git -C $target rev-parse HEAD
    if ($actual -ne $Revision) { throw "Expected $Folder at $Revision, found $actual" }
}
Get-PinnedSource OpenRGB https://gitlab.com/CalcProgrammer1/OpenRGB.git release_1.1 8e16de27858cf2be6af54a33ce003df74cb9fd3e
Get-PinnedSource hidapi https://github.com/libusb/hidapi.git hidapi-0.15.0 d6b2a974608dec3b76fb1e36c189f22b9cf3650c
