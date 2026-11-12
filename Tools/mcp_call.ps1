param(
    [Parameter(Mandatory=$true)][string]$ToolName,
    [string]$ToolsetName,
    [string]$ArgumentsJson = '{}'
)
$dir = "C:\Users\linsh\Documents\Unreal Projects\ActionDemo\Tools"
$sessionId = Get-Content "$dir\mcp_session.txt" -Raw
$payload = @{ jsonrpc = "2.0"; id = 99; method = "tools/call"; params = @{
    name = $ToolName
    arguments = @{ }
} }
if ($ToolsetName) { $payload.params.arguments.toolset_name = $ToolsetName }
if ($ArgumentsJson -ne '{}') {
    $payload.params.arguments.arguments = ($ArgumentsJson | ConvertFrom-Json)
}
if ($ToolsetName) {
    $payload.params.arguments.tool_name = $ToolName
    $payload.params.arguments.toolset_name = $ToolsetName
    # call_tool semantics: name stays "call_tool"? No - top-level tool name is call_tool
    $payload.params.name = "call_tool"
} else {
    $payload.params.name = $ToolName
}
$json = $payload | ConvertTo-Json -Depth 10 -Compress
Set-Content -Path "$dir\mcp_call.json" -Value $json -Encoding utf8 -NoNewline
curl.exe -s --max-time 120 -X POST "http://127.0.0.1:8000/mcp" `
  -H "Content-Type: application/json" `
  -H "Accept: application/json, text/event-stream" `
  -H "Mcp-Session-Id: $sessionId" `
  --data-binary "@$dir\mcp_call.json"
