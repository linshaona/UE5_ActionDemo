param(
    [Parameter(Mandatory=$true)][string]$ToolsetName,   # e.g. "editor_toolset.toolsets.asset.AssetTools"
    [Parameter(Mandatory=$true)][string]$ToolName,      # e.g. "editor_toolset.toolsets.asset.AssetTools.find_assets"
    [string]$ArgumentsJson = '{}'
)
$dir = "C:\Users\linsh\Documents\Unreal Projects\ActionDemo\Tools"
$sessionId = Get-Content "$dir\mcp_session.txt" -Raw

$inner = if ($ArgumentsJson -ne '{}') { $ArgumentsJson | ConvertFrom-Json } else { @{} }

$payload = @{
    jsonrpc = "2.0"; id = 99; method = "tools/call"
    params = @{
        name = "call_tool"
        arguments = @{
            toolset_name = $ToolsetName
            tool_name = $ToolName
            arguments = $inner
        }
    }
}
$json = $payload | ConvertTo-Json -Depth 10 -Compress
Set-Content -Path "$dir\mcp_call.json" -Value $json -Encoding utf8 -NoNewline
curl.exe -s --max-time 120 -X POST "http://127.0.0.1:8000/mcp" `
  -H "Content-Type: application/json" `
  -H "Accept: application/json, text/event-stream" `
  -H "Mcp-Session-Id: $sessionId" `
  --data-binary "@$dir\mcp_call.json"
