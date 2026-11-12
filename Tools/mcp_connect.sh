#!/bin/bash
# UE MCP 连接测试: initialize -> initialized -> tools/list
URL="http://127.0.0.1:8000/mcp"

INIT='{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"dsh-agent","version":"1.0"}}}'

RESP=$(curl -s -i -X POST "$URL" \
  -H 'Content-Type: application/json' \
  -H 'Accept: application/json, text/event-stream' \
  -d "$INIT")

echo "=== INITIALIZE RESPONSE ==="
echo "$RESP"

SESSION_ID=$(echo "$RESP" | grep -i '^Mcp-Session-Id:' | sed 's/^[Mm]cp-[Ss]ession-[Ii]d: *//' | tr -d '\r')
echo ""
echo "SESSION_ID=$SESSION_ID"
echo "$SESSION_ID" > /tmp/mcp_session_id.txt

curl -s -X POST "$URL" \
  -H 'Content-Type: application/json' \
  -H 'Accept: application/json, text/event-stream' \
  -H "Mcp-Session-Id: $SESSION_ID" \
  -d '{"jsonrpc":"2.0","method":"notifications/initialized"}' > /dev/null

echo ""
echo "=== TOOLS LIST ==="
curl -s -X POST "$URL" \
  -H 'Content-Type: application/json' \
  -H 'Accept: application/json, text/event-stream' \
  -H "Mcp-Session-Id: $SESSION_ID" \
  -d '{"jsonrpc":"2.0","id":2,"method":"tools/list"}' | head -c 3000
