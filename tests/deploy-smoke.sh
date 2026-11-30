#!/usr/bin/env bash
# Exercise the real operator script with a fake Docker CLI. No SSH, Docker or real menu required.
set -eu
op=$(cd "$(dirname "$0")/../manager" && pwd)/operate.sh
box=$(mktemp -d);trap 'rm -rf -- "$box"' EXIT
export HOME="$box/home" TRACE="$box/trace";mkdir -p "$HOME/fandian" "$box/bin";touch "$HOME/fandian/.env" "$HOME/fandian/compose.yaml"
cat > "$box/bin/sudo" <<'SH'
#!/bin/sh
printf '%s\n' "$*" >> "$TRACE"
case "$*" in *'config --services') printf '%s\n' api admin db;; *'ps --status running -q'*) echo container;; *'build api admin') exit "${BUILD_FAIL:-0}";; esac
SH
cat > "$box/bin/curl" <<'SH'
#!/bin/sh
case "$*" in */api/menu) echo '{"items":[]}' ;; */catalog) printf 401 ;; *) exit 1;; esac
SH
printf '#!/bin/sh\nexit 0\n' > "$box/bin/flock";chmod +x "$box/bin/"*;export PATH="$box/bin:$PATH"
if ! python3 -c "import sys" >/dev/null 2>&1; then printf '#!/bin/sh\nexec python "$@"\n' > "$box/bin/python3"; chmod +x "$box/bin/python3"; fi
sh "$op" check; ! grep -Eq 'compose (up|build) ' "$TRACE" || exit 1
sh "$op" apply; grep -Fq 'up -d --no-build --no-deps api admin' "$TRACE"
: > "$TRACE";if BUILD_FAIL=1 sh "$op" apply;then exit 1;fi
if grep -Fq 'compose up ' "$TRACE";then exit 1;fi
echo 'Deployment contract passed.'
