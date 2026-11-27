#!/bin/bash
# UE MCP (UE5.8 内置, 127.0.0.1:8000) 最小调用脚本 —— 必须在 Windows 侧 Git Bash 运行
# （WSL 里 127.0.0.1 连不到 Windows 宿主端口）。
# 用法:
#   bash Tools/ue_mcp.sh init                      握手并把 session 存到 /tmp/ue_mcp_sid
#   bash Tools/ue_mcp.sh list_toolsets
#   bash Tools/ue_mcp.sh describe <toolset>
#   bash Tools/ue_mcp.sh call <toolset> <tool> '<json-args>'
#   bash Tools/ue_mcp.sh raw '<tool-name>' '<json-args>'   顶层工具
# 会话失效（Unknown session id）时重新 init 即可。

URL="http://127.0.0.1:8000/mcp"
SID_FILE=/tmp/ue_mcp_sid
ACCEPT='Accept: application/json, text/event-stream'
CT='Content-Type: application/json'

post() { # $1=json body
  curl -s --max-time "${MCP_TIMEOUT:-60}" -X POST "$URL" -H "$CT" -H "$ACCEPT" ${SID:+-H "Mcp-Session-Id: $SID"} --data-binary "$1"
}

cmd="$1"; shift
case "$cmd" in
  init)
    HDR=$(mktemp)
    curl -s --max-time 20 -D "$HDR" -o /dev/null -X POST "$URL" -H "$CT" -H "$ACCEPT" \
      --data-binary '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"dsh-agent","version":"1.0"}}}'
    SID=$(grep -i '^Mcp-Session-Id:' "$HDR" | sed 's/^[Mm]cp-[Ss]ession-[Ii]d: *//' | tr -d '\r')
    rm -f "$HDR"
    [ -z "$SID" ] && { echo "INIT FAILED: no session id"; exit 1; }
    echo "$SID" > "$SID_FILE"
    curl -s -X POST "$URL" -H "$CT" -H "$ACCEPT" -H "Mcp-Session-Id: $SID" -d '{"jsonrpc":"2.0","method":"notifications/initialized"}' > /dev/null
    echo "session ok"
    ;;
  list_toolsets)
    SID=$(cat "$SID_FILE")
    post '{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"list_toolsets","arguments":{}}}'
    ;;
  describe)
    SID=$(cat "$SID_FILE")
    post '{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"describe_toolset","arguments":{"toolset_name":"'"$1"'"}}}'
    ;;
  call)
    SID=$(cat "$SID_FILE")
    post '{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"call_tool","arguments":{"toolset_name":"'"$1"'","tool_name":"'"$2"'","arguments":'"${3:-{\}}"'}}}'
    ;;
  raw)
    SID=$(cat "$SID_FILE")
    post '{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"'"$1"'","arguments":'"${2:-{\}}"'}}}'
    ;;
  *) echo "unknown cmd $cmd"; exit 1 ;;
esac
