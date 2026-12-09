param([string]$SdkArchive = '', [switch]$PlanOnly)
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$project = $PSScriptRoot
$deps = Join-Path $project 'deps'
if ($PlanOnly) {
 Write-Output 'Portable install under project/deps: Node 22.16.0; LLVM-MinGW 20261202; PS5 SDK Windows release (GitHub API); Opus 1.5.2 source. No administrator or system PATH changes.'
 return
}
New-Item -ItemType Directory -Force -Path $deps | Out-Null
$downloads = Join-Path $deps 'downloads'
New-Item -ItemType Directory -Force -Path $downloads | Out-Null
$records = @()
function Fetch([string]$Url,[string]$Name,[string]$Expected='') {
 $p = Join-Path $downloads $Name
 if (!(Test-Path -LiteralPath $p)) { Invoke-WebRequest -Uri $Url -OutFile $p -UseBasicParsing }
 $hash = (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant()
 if ($Expected -and $hash -ne $Expected.ToLowerInvariant()) { throw "SHA256 mismatch: $Name. Remove failed download before retrying." }
 $script:records += [pscustomobject]@{url=$Url;file=$Name;sha256=$hash;expectedVerified=[bool]$Expected}
 return $p
}
function Extract([string]$Archive,[string]$Name,[string]$Anchor) {
 $dest = Join-Path $deps $Name
 if (Test-Path -LiteralPath (Join-Path $dest $Anchor)) { return }
 if (Test-Path -LiteralPath $dest) { throw "Incomplete destination exists: $dest. Move it aside before retrying." }
 $stage = Join-Path $downloads ($Name + '-extract-' + [guid]::NewGuid().ToString('N'))
 New-Item -ItemType Directory -Path $stage | Out-Null
 & tar.exe -xf $Archive -C $stage
 if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $Archive" }
 $candidates = @($stage) + @(Get-ChildItem -LiteralPath $stage -Directory -Recurse | ForEach-Object FullName)
 $roots = @($candidates | Where-Object { Test-Path -LiteralPath (Join-Path $_ $Anchor) })
 if ($roots.Count -ne 1) { throw "Archive layout unsupported: $Archive; expected one root containing $Anchor" }
 Move-Item -LiteralPath $roots[0] -Destination $dest
}
$nodeName = 'node-v22.16.0-win-x64.zip'
$sums = (Invoke-WebRequest -Uri 'https://nodejs.org/dist/v22.16.0/SHASUMS256.txt' -UseBasicParsing).Content
$nodeHash = (($sums -split "`n" | Where-Object { $_ -match [regex]::Escape($nodeName) }) -split '\s+')[0]
if (!$nodeHash) { throw 'Node checksum missing' }
Extract (Fetch "https://nodejs.org/dist/v22.16.0/$nodeName" $nodeName $nodeHash) 'node' 'node.exe'
$llvmRelease = Invoke-RestMethod 'https://api.github.com/repos/mstorsjo/llvm-mingw/releases/tags/20261202'
$llvm = @($llvmRelease.assets | Where-Object { $_.name -eq 'llvm-mingw-20261202-ucrt-x86_64.zip' })
if ($llvm.Count -ne 1) { throw 'Pinned LLVM release unavailable; install compiler manually and configure compilerBin.' }
$expected = '';if ($llvm[0].digest -like 'sha256:*') { $expected=$llvm[0].digest.Substring(7) }
Extract (Fetch $llvm[0].browser_download_url $llvm[0].name $expected) 'llvm' 'bin/clang.exe'
if ($SdkArchive) {
 $sdkZip = (Resolve-Path -LiteralPath $SdkArchive).Path
} else {
 $sdkRelease = Invoke-RestMethod 'https://api.github.com/repos/ps5-payload-dev/sdk/releases/tags/v0.50'
 $sdk = @($sdkRelease.assets | Where-Object { $_.name -match '(win|sdk).*\.zip$' })
 if ($sdk.Count -ne 1) { throw 'SDK Windows asset is ambiguous or unavailable. Download Windows SDK and rerun with -SdkArchive path.zip.' }
 $expected = '';if ($sdk[0].digest -like 'sha256:*') { $expected=$sdk[0].digest.Substring(7) }
 $sdkZip = Fetch $sdk[0].browser_download_url $sdk[0].name $expected
}
Extract $sdkZip 'sdk' 'target/include/ps5/kernel.h'
if (!(Test-Path -LiteralPath (Join-Path $deps 'sdk/win'))) { throw 'SDK is not the expected Windows build; configure a Windows SDK manually.' }
Extract (Fetch 'https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz' 'opus-1.5.2.tar.gz') 'opus' 'opus_sources.mk'
$records | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $deps 'installed-downloads.json') -Encoding UTF8
$local = Join-Path $project 'config.local.json'
if (!(Test-Path -LiteralPath $local)) { Copy-Item -LiteralPath (Join-Path $project 'config.example.json') -Destination $local }
Write-Output 'Dependencies ready. Edit config.local.json for your source files; then run Make_Pack.cmd and Build.cmd. Downloads are recorded in deps/installed-downloads.json.'
