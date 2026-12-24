# Secrets

Where each secret lives. Never put values here.

| Name | Provider and account | What it's for | Scope | Where it lives |
| --- | --- | --- | --- | --- |
| nurb MCP token (`Authorization` header) | nurb, running locally on Ben's Mac (`127.0.0.1:7373`) | Lets Claude Code and Antigravity use the nurb MCP server in this repo | Local nurb server | `~/.claude.json` (under this repo's local MCP servers) and gitignored `.agents/plugins/nurb/mcp_config.json` on Ben's Mac |
