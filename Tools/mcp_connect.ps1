$ErrorActionPreference = 'Stop'
$dir = "C:\Users\linsh\Documents\Unreal Projects\ActionDemo\Tools"

# 1) initialize
$resp = curl.exe -s -i --max-time 10 -X POST "http://127.0.0.1:8000/mcp" `
  -H "Content-Type: application/json" `
  -H "Accept: application/json, text/event-stream" `
  --data-binary "@$dir\mcp_init.json"

Write-Output "=== INITIALIZE RESPONSE ==="
Write-Output $resp

# extract session id
$sessionId = ($resp | Select-String -Pattern 'Mcp-Session-Id:\s*(\S+)' -AllMatches).Matches |
  ForEach-Object { $_.Groups[1].Value } | Select-Object -First 1
Write-Output ""
Write-Output "SESSION_ID=$sessionId"
Set-Content -Path "$dir\mcp_session.txt" -Value $sessionId -NoNewline

if (-not $sessionId) { Write-Error "No session id returned"; exit 1 }

# 2) initialized notification
curl.exe -s --max-time 10 -X POST "http://127.0.0.1:8000/mcp" `
  -H "Content-Type: application/json" `
  -H "Accept: application/json, text/event-stream" `
  -H "Mcp-Session-Id: $sessionId" `
  --data '{"jsonrpc":"2.0","method":"notifications/initialized"}' | Out-Null

Write-Output ""
Write-Output "=== TOOLS LIST (names only) ==="
$tools = curl.exe -s --max-time 15 -X POST "http://127.0.0.1:8000/mcp" `
  -H "Content-Type: application/json" `
  -H "Accept: application/json, text/event-stream" `
  -H "Mcp-Session-Id: $sessionId" `
  --data '{"jsonrpc":"2.0","id":2,"method":"tools/list"}'
$tools | Out-File "$dir\mcp_tools.json" -Encoding utf8
$tools
