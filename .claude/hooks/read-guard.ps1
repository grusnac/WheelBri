# PreToolUse hook for Read: refuses a whole read of a text file over $maxLines lines, so Claude finds the section
# first (grep -n) and reads that range with offset/limit. A read with offset or limit, images, PDFs, notebooks and
# missing files always pass. Exit 2 blocks the read and Claude gets the message on stderr; exit 0 lets it through.
$maxLines = 400
$skip = '\.(png|jpe?g|gif|bmp|webp|ico|pdf|ipynb)$'

try {
    $call = [Console]::In.ReadToEnd() | ConvertFrom-Json
    $in = $call.tool_input
    if ($null -ne $in.offset -or $null -ne $in.limit) { exit 0 }
    $path = [string]$in.file_path
    if (-not $path -or $path -match $skip -or -not (Test-Path -LiteralPath $path -PathType Leaf)) { exit 0 }

    $lines = 0
    $reader = [System.IO.File]::OpenText($path)
    try {
        while ($null -ne $reader.ReadLine()) {
            $lines++
            if ($lines -gt $maxLines) { break }
        }
    } finally { $reader.Dispose() }

    if ($lines -gt $maxLines) {
        [Console]::Error.WriteLine("$path has over $maxLines lines: grep -n for the section first (or '^#' for " +
            "headings), then Read it with offset and limit.")
        exit 2
    }
} catch {
    exit 0   # never stop a read because the hook itself failed
}
exit 0
