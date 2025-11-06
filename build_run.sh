#!/usr/bin/env bash
set -euo pipefail

# Mesh404 one-shot setup + build + run (Windows)
# Usage: ./build_run.sh

here="$(cd "$(dirname "$0")" && pwd)"
cd "$here"

say() { echo -e "\033[1;36m[Mesh404]\033[0m $*"; }
warn() { echo -e "\033[1;33m[Mesh404]\033[0m $*"; }
err() { echo -e "\033[1;31m[Mesh404]\033[0m $*"; }

unameOut="$(uname -s || echo unknown)"
case "$unameOut" in
  MINGW*|MSYS*|CYGWIN*) platform=windows;;
  *) platform=other;;
esac

if [[ "$platform" != windows ]]; then
  err "This project targets Windows only (WPF + Direct3D 11). Run this script under Git Bash/MSYS on Windows."
  exit 1
fi

has() { command -v "$1" >/dev/null 2>&1; }

# Attempt to install a package via winget if missing
winget_install() {
  local id="$1"; shift || true
  if ! has winget; then
    warn "winget not found. Please install dependencies manually (CMake, .NET SDK 8, VS Build Tools, WebView2 Runtime)."
    return 1
  fi
  say "Installing (or ensuring) $id via winget..."
  winget install --id "$id" -e --accept-package-agreements --accept-source-agreements "$@" || {
    warn "winget install for $id may have failed or requires elevation. Continue if already installed."
    return 1
  }
}

say "Checking prerequisites..."

# CMake
if ! has cmake; then
  winget_install Kitware.CMake || true
fi

# .NET SDK 8.0
if ! dotnet --list-sdks 2>/dev/null | grep -q "^8\."; then
  winget_install Microsoft.DotNet.SDK.8 || true
fi

# Visual Studio 2022 Build Tools (C++), include VCTools workload
# This may require elevation and time to install
if ! cmake -G "Visual Studio 17 2022" -A x64 -S . -B /tmp/m404_gen 2>/dev/null; then
  winget_install Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended" || true
fi
rm -rf /tmp/m404_gen 2>/dev/null || true

# WebView2 Runtime (for embedded browser)
if ! reg query "HKLM\SOFTWARE\Microsoft\EdgeUpdate\Clients" 2>/dev/null | grep -qi "WebView2"; then
  winget_install Microsoft.EdgeWebView2Runtime || true
fi

# Recheck key tools
for t in cmake dotnet; do
  if ! has "$t"; then err "Missing required tool: $t"; exit 1; fi
done

say "Configuring and building Mesh404.Core (C++)..."
cmake -S Mesh404.Core -B build/core -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build/core --config Release

CORE_DLL="build/core/Release/Mesh404.Core.dll"
if [[ ! -f "$CORE_DLL" ]]; then
  err "Native DLL not found at $CORE_DLL"; exit 1
fi

say "Building Mesh404.App (WPF)..."
dotnet restore Mesh404.App
DOTNET_CFG=Release
dotnet build Mesh404.App -c "$DOTNET_CFG"

OUT_DIR="Mesh404.App/bin/$DOTNET_CFG/net8.0-windows"
mkdir -p "$OUT_DIR"
cp -f "$CORE_DLL" "$OUT_DIR/"

say "Running Mesh404..."
dotnet run --project Mesh404.App -c "$DOTNET_CFG"
