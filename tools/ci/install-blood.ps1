# Installs the pinned Windows Blood release after checking the archive against
# the release's SHA256SUMS.txt, then puts blood.exe on PATH for later GitHub
# Actions steps. The version comes from BLOOD_VERSION, as in install-blood.sh.
$ErrorActionPreference = 'Stop'

if (-not $env:BLOOD_VERSION) { throw 'set BLOOD_VERSION, for example 0.0.30' }
$root = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }

$archive = "blood-$env:BLOOD_VERSION-windows-x86_64.zip"
$base = "https://github.com/anomalyco/blood/releases/download/v$env:BLOOD_VERSION"
$tmp = New-Item -ItemType Directory -Path (Join-Path $root 'blood-dl')
Invoke-WebRequest "$base/$archive" -OutFile (Join-Path $tmp $archive)
Invoke-WebRequest "$base/SHA256SUMS.txt" -OutFile (Join-Path $tmp 'SHA256SUMS.txt')
$line = Select-String -Path (Join-Path $tmp 'SHA256SUMS.txt') -Pattern "  $archive$"
if ($null -eq $line) { throw "$archive is not listed in SHA256SUMS.txt" }
$want = ($line.Line -split '\s+')[0].ToLower()
$got = (Get-FileHash (Join-Path $tmp $archive) -Algorithm SHA256).Hash.ToLower()
if ($want -ne $got) { throw "SHA-256 mismatch for $archive" }

$dest = Join-Path $root 'blood'
Expand-Archive (Join-Path $tmp $archive) -DestinationPath $dest
# The zip may wrap the toolchain in a folder, so locate blood.exe.
$exe = Get-ChildItem -Path $dest -Recurse -Filter 'blood.exe' | Select-Object -First 1
if ($null -eq $exe) { throw "blood.exe not found in $archive" }
Get-ChildItem -Path $dest -Recurse -Depth 2 | Select-Object -ExpandProperty FullName
if ($env:GITHUB_PATH) { Add-Content -Path $env:GITHUB_PATH -Value $exe.DirectoryName }
& $exe.FullName --version
if ($LASTEXITCODE -ne 0) { throw "blood --version exited with $LASTEXITCODE" }
