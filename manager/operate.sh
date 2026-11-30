#!/bin/sh
# Sent to sh over authenticated SSH. Never print the expanded Compose configuration.
set -eu
export LC_ALL=C
cd "$HOME/fandian" || { echo 'Missing ~/fandian'; exit 1; }
test -f compose.yaml && test -f .env || { echo 'Missing compose.yaml or .env'; exit 1; }
dc(){ sudo -n docker compose "$@"; }
sudo -n docker compose version
services=$(dc config --services)
for service in api admin db; do printf '%s\n' "$services" | grep -Fxq "$service" || { echo "Missing service: $service (check COMPOSE_FILE)"; exit 1; }; done
case "${1:-}" in
 check) dc ps; echo 'Compose configuration OK.';;
 apply)
  # Existing installations only. Never bootstrap or migrate a database here.
  test -n "$(dc ps --status running -q db)" || { echo 'Database not running. Aborted.'; exit 1; }
  exec 9> .fandian-manager-apply.lock; flock -n 9 || { echo 'Another deployment is running.'; exit 1; }
  dc build api admin
  dc up -d --no-build --no-deps api admin
  ;;
 *) exit 2;;
esac
# Probe both services rather than interpreting successful container creation as readiness.
for i in $(seq 1 12); do
 if curl --noproxy '*' -fsS --max-time 3 http://127.0.0.1:8080/api/menu | python3 -c 'import json,sys;assert isinstance(json.load(sys.stdin)["items"],list)' 2>/dev/null && test -n "$(dc ps --status running -q admin)" && [ "$(curl --noproxy '*' -s -o /dev/null -w '%{http_code}' --max-time 3 http://127.0.0.1:18768/catalog)" = 401 ]; then echo 'Menu API ready; admin authentication active.'; exit 0; fi
 sleep 2
done
echo 'Health checks failed. Inspect api/admin on the server; do not deploy again blindly.';exit 1
