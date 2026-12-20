# Read-only checks. Never launch or extract the public archive.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$r = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'release.json') | ConvertFrom-Json
function Get-VerifiedResponse([string]$Uri) {
    if ($Uri -cnotmatch '^https://(github.com|api.github.com|raw.githubusercontent.com)/') { throw 'Unexpected origin' }
    $response = Invoke-WebRequest -UseBasicParsing -Uri $Uri -MaximumRedirection 5 -TimeoutSec 20
    if ($response.StatusCode -ne 200) { throw "HTTP error for $Uri" }
    return $response
}
$filename = ([uri]$r.zip).Segments[-1]
$metadata = (Get-VerifiedResponse "https://api.github.com/repos/Defients/FyxCams/releases/tags/v$($r.version)").Content | ConvertFrom-Json
if ($metadata.draft -or $metadata.prerelease -or $metadata.tag_name -cne "v$($r.version)" -or $metadata.html_url -ne $r.notes) { throw 'Release state mismatch' }
$asset = @($metadata.assets | Where-Object name -CEQ $filename)
if ($asset.Count -ne 1 -or $asset[0].size -ne $r.bytes -or $asset[0].digest -cne "sha256:$($r.sha256)") { throw 'Release asset mismatch' }
$notes = Get-VerifiedResponse $r.notes
if ($notes.Content -notmatch [regex]::Escape($metadata.tag_name)) { throw 'Missing release notes' }
$sidecarBody = (Get-VerifiedResponse $r.checksum).Content
$sidecar = $(if ($sidecarBody -is [byte[]]) { [Text.Encoding]::UTF8.GetString($sidecarBody) } else { [string]$sidecarBody }).Trim()
if ($sidecar -cne "$($r.sha256)  $filename") { throw 'Checksum file mismatch' }
$zip = Get-VerifiedResponse $r.zip
$stream = $zip.RawContentStream
$stream.Position = 0
$hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash.ToLowerInvariant()
if ($zip.RawContentLength -ne $r.bytes -or $hash -cne $r.sha256) { throw 'Download mismatch' }
$stream.Position = 0
Add-Type -AssemblyName System.IO.Compression
$archive = [IO.Compression.ZipArchive]::new($stream)
try {
    $expected = 'Create desktop shortcut.cmd','FyXcams.Capture.exe','FyXcams.Controller.exe','FyXcams.Install.exe','FyXcams.MFSource.dll','QUICKSTART.txt'
    if (Compare-Object -CaseSensitive $expected $archive.Entries.FullName) { throw 'Archive contents changed' }
    "Verified $filename, $($stream.Length) bytes, SHA-256 $hash, six expected entries."
} finally { $archive.Dispose() }
