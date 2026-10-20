#!/bin/sh
set -eu

binary=${1:?terminal binary is required}

check_plan() {
    event=$1
    expected_root=$2
    expected_remove=${3:-false}
    output=$(printf '%s' "$event" | "$binary" --controller)
    python3 - "$output" "$expected_root" "$expected_remove" <<'PY'
import json
import sys

plan = json.loads(sys.argv[1])
expected = sys.argv[2]
expected_remove = sys.argv[3] == "true"
actions = plan["actions"]
ensure = next((action for action in actions if action["type"] == "ensure"), None)
removed = any(action == {"type": "remove", "name": "terminal"} for action in actions)
if expected == "none":
    assert ensure is None, plan
    assert actions == [{"type": "remove_all"}], plan
else:
    assert ensure is not None, plan
    assert ensure["name"] == "terminal", plan
    assert ensure["command"] == ["bin/onekvm-terminal", "--serve"], plan
    assert ensure["environment"]["ONEKVM_TERMINAL_RUN_AS_ROOT"] == expected, plan
    assert ensure["restart"] == "on-failure", plan
    assert removed == expected_remove, plan
PY
}

check_plan '{"event":"enable","enabled":true,"settings":{"run_as_root":false}}' 0
check_plan '{"event":"reconcile","enabled":true,"settings":{"run_as_root":true}}' 1
check_plan '{"event":"config_changed","enabled":true,"settings":{"run_as_root":true},"changed_keys":["run_as_root"]}' 1 true
check_plan '{"changed_keys":["run_as_root"],"enabled":true,"event":"config_changed","settings":{"run_as_root":true}}' 1 true
check_plan '{"event":"config_changed","enabled":true,"settings":{"run_as_root":true,"theme":"one-dark"},"changed_keys":["theme"]}' 1 false
check_plan '{"event":"disable","enabled":false,"settings":{"run_as_root":true}}' none

if printf '%s' '{"event":"invoke","enabled":true,"settings":{}}' |
    "$binary" --controller >/dev/null 2>&1; then
    echo "unsupported controller event unexpectedly succeeded" >&2
    exit 1
fi
