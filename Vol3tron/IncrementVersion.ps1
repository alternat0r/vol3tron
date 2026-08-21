# Bumps VER_MINOR in Version.h by 1. Runs automatically as a PreBuildEvent
# on every build (Debug or Release, but not Clean), so the version number
# advances without anyone having to remember to edit it by hand.
param(
	[string]$VersionHeaderPath = "$PSScriptRoot\Version.h"
)

$content = Get-Content -Path $VersionHeaderPath -Raw

$pattern = '#define VER_MINOR (\d+)'
$match = [regex]::Match($content, $pattern)
if (-not $match.Success)
{
	Write-Error "[IncrementVersion] Could not find VER_MINOR in $VersionHeaderPath"
	exit 1
}

$current = [int]$match.Groups[1].Value
$next = $current + 1

$newContent = [regex]::Replace($content, $pattern, "#define VER_MINOR $next")
Set-Content -Path $VersionHeaderPath -Value $newContent -NoNewline -Encoding ASCII

Write-Host "[IncrementVersion] VER_MINOR: $current -> $next"
