# LifeRing static server. Serves this folder on 127.0.0.1 with a wasm MIME type.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $root) { $root = (Get-Location).Path }
$rootFull = [IO.Path]::GetFullPath($root)
if (-not $rootFull.EndsWith([IO.Path]::DirectorySeparatorChar)) {
    $rootFull = $rootFull + [IO.Path]::DirectorySeparatorChar
}

$mime = @{
    ".html" = "text/html; charset=utf-8"
    ".htm"  = "text/html; charset=utf-8"
    ".js"   = "text/javascript; charset=utf-8"
    ".mjs"  = "text/javascript; charset=utf-8"
    ".wasm" = "application/wasm"
    ".json" = "application/json; charset=utf-8"
    ".png"  = "image/png"
    ".gif"  = "image/gif"
    ".svg"  = "image/svg+xml"
    ".css"  = "text/css; charset=utf-8"
    ".ico"  = "image/x-icon"
    ".txt"  = "text/plain; charset=utf-8"
    ".map"  = "application/json"
    ".data" = "application/octet-stream"
}

$listener = $null
$port = 0
foreach ($p in 8080..8090) {
    $tryListener = New-Object System.Net.HttpListener
    $tryListener.Prefixes.Add("http://127.0.0.1:$p/")
    try {
        $tryListener.Start()
        $listener = $tryListener
        $port = $p
        break
    } catch {
        $tryListener.Close()
    }
}
if (-not $listener) {
    [Console]::Error.WriteLine("Could not listen on 127.0.0.1 ports 8080-8090.")
    exit 2
}

$url = "http://127.0.0.1:$port/board.html"
Write-Host "LifeRing emulator"
Write-Host $url
Write-Host "Folder $rootFull"
Write-Host "Press Ctrl+C to stop."
Start-Process $url

try {
    while ($listener.IsListening) {
        $ctx = $listener.GetContext()
        $res = $ctx.Response
        try {
            $rel = [Uri]::UnescapeDataString($ctx.Request.Url.AbsolutePath)
            if ([string]::IsNullOrEmpty($rel) -or $rel -eq "/") { $rel = "/board.html" }
            $rel = $rel.TrimStart("/") -replace "/", [IO.Path]::DirectorySeparatorChar
            $full = [IO.Path]::GetFullPath((Join-Path $rootFull $rel))
            if (-not $full.StartsWith($rootFull, [StringComparison]::OrdinalIgnoreCase)) {
                $res.StatusCode = 403
                $res.Close()
                continue
            }
            if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
                $res.StatusCode = 404
                $missing = [Text.Encoding]::UTF8.GetBytes("Not found")
                $res.ContentType = "text/plain; charset=utf-8"
                $res.ContentLength64 = $missing.Length
                if ($ctx.Request.HttpMethod -ne "HEAD") {
                    $res.OutputStream.Write($missing, 0, $missing.Length)
                }
                $res.Close()
                continue
            }
            $ext = [IO.Path]::GetExtension($full).ToLowerInvariant()
            if ($mime.ContainsKey($ext)) { $res.ContentType = $mime[$ext] }
            else { $res.ContentType = "application/octet-stream" }
            $res.Headers["Cache-Control"] = "no-cache"
            $bytes = [IO.File]::ReadAllBytes($full)
            $res.ContentLength64 = $bytes.Length
            if ($ctx.Request.HttpMethod -ne "HEAD") {
                $res.OutputStream.Write($bytes, 0, $bytes.Length)
            }
            $res.Close()
        } catch {
            try { $res.Abort() } catch {}
        }
    }
} finally {
    if ($listener) {
        $listener.Stop()
        $listener.Close()
    }
}
exit 0
