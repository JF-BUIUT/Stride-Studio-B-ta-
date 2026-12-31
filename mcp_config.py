"""Print configuration for this installation without changing any client files."""
import argparse
import json
import sys
from pathlib import Path

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--toml", action="store_true", help="Print a TOML server table")
args = parser.parse_args()
server = {"command": Path(sys.executable).absolute().as_posix(),
          "args": [(root / "stride_mcp.py").as_posix()]}
if args.toml:
    print("[mcp_servers.stride]")
    for key, value in server.items():
        print(key, "=", json.dumps(value, ensure_ascii=False))
else:
    print(json.dumps({"mcpServers": {"stride": server}}, indent=2, ensure_ascii=False))
