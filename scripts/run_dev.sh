#!/usr/bin/env bash
# Start all services for the web dashboard. Run each section in its own terminal,
# or use: ./scripts/run_dev.sh --help
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD_DIR:-$HOME/network-sim-build}"
PY="$BUILD/vcpkg_installed/arm64-osx/tools/python3/python3"

case "${1:-help}" in
  server)
    echo "Starting C++ REST server on :8080 ..."
    cd "$ROOT"
    exec "$BUILD/cpp/sim_server" configs/default.yaml
    ;;
  api)
    echo "Starting FastAPI on :8000 (optional — dashboard can use C++ :8080 directly) ..."
    cd "$ROOT/python"
    # Python 3.10+ required for type hints in main.py
    if command -v python3.12 &>/dev/null; then
      PY=python3.12
    elif command -v python3.11 &>/dev/null; then
      PY=python3.11
    else
      PY=python3
    fi
    "$PY" -m pip install -q fastapi uvicorn httpx pydantic pyyaml 2>/dev/null || true
    export PYTHONPATH="$ROOT/python/bindings:$PYTHONPATH"
    exec "$PY" -m uvicorn api.main:app --reload --host 127.0.0.1 --port 8000
    ;;
  ui)
    echo "Starting dashboard on :3000 ..."
    cd "$ROOT/web/dashboard"
    exec npm run dev
    ;;
  help|*)
    cat <<EOF
Usage: $0 {server|api|ui}

Open TWO terminals (FastAPI optional if using C++ server directly):

  Terminal 1:  $0 server    # C++ API  → http://localhost:8080  (required)
  Terminal 2:  $0 ui        # React UI → http://localhost:3000

Optional third terminal:
  Terminal 3:  $0 api       # FastAPI  → http://localhost:8000

The dashboard proxies /api to the C++ server on port 8080.
Restart the UI (npm run dev) after pulling changes.
EOF
    ;;
esac
