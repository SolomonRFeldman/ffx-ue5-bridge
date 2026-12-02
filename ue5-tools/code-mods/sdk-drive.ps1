# Bot: lib.exe and link.exe can't open paths of 260 characters or more, and UBT's library paths under the SDK run long,
# so the SDK is reached through a drive letter of its own while a step uses it.
function Invoke-WithSdkDrive([string] $sdkDir, [scriptblock] $step) {
    New-Item -ItemType Directory -Force $sdkDir | Out-Null
    $used = [IO.DriveInfo]::GetDrives() | ForEach-Object { $_.Name.Substring(0, 1) }
    $letter = [char[]]"ZYXWVUTSRQPONMLKJIHGF" | Where-Object { "$_" -notin $used } | Select-Object -First 1
    if (-not $letter) { throw "no free drive letter to reach the SDK through" }
    subst "${letter}:" $sdkDir
    if ($LASTEXITCODE -ne 0) { throw "couldn't map ${letter}: to $sdkDir" }
    try { & $step "${letter}:\" }
    finally { subst "${letter}:" /D | Out-Null }
}
