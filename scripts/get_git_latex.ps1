$GitRemoteURL = git config --get remote.origin.url
$GitBranch = git branch --show-current
Write-Host "GIT Url   : $GitRemoteURL"
Write-Host "GIT Branch: $GitBranch"

# --- Git state ---
$GitModified = ""
if (git diff --stat origin/$GitBranch) {
    $GitModified = "M-"
}
$GitHash = git rev-parse --short HEAD
$GitModifiedHash = "$GitModified$GitHash"

$GitDate = git show -s --format="%cd" --date=format:"%Y-%m-%d %H:%M:%S" HEAD

Write-Host "GIT Date  : $GitDate"
Write-Host "GIT Hash  : $GitModifiedHash"

# --- Source URL ---
$GitUrl = git ls-remote --get-url
if (-not $GitUrl) {
    throw "SOURCE_URL not found (git not available?)"
}

# --- Write LaTeX files as UTF-8 without BOM ---
$Utf8NoBOM = New-Object System.Text.UTF8Encoding $false

[System.IO.File]::WriteAllText("git_url.tex",    $GitUrl,          $Utf8NoBOM)
[System.IO.File]::WriteAllText("git_date.tex",   $GitDate,         $Utf8NoBOM)
[System.IO.File]::WriteAllText("git_hash.tex",   $GitModifiedHash, $Utf8NoBOM)
[System.IO.File]::WriteAllText("git_branch.tex", $GitBranch,       $Utf8NoBOM)
