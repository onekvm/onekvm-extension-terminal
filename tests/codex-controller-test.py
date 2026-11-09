"""The Codex launcher must never expose Terminal's optional root shell."""
import json
import subprocess
import sys

binary = sys.argv[1]
for event in ("enable", "reconcile", "config_changed", "disable"):
    result = subprocess.run(
        [binary, "--controller"],
        input=json.dumps({
            "event": event, "enabled": True,
            "settings": {"run_as_root": True, "command": "/bin/sh"},
            "changed_keys": ["run_as_root", "command"],
        }),
        text=True, capture_output=True, check=True,
    )
    actions = json.loads(result.stdout)["actions"]
    if event == "disable":
        assert actions == [{"type": "remove_all"}], actions
    else:
        assert len(actions) == 1, actions
        action = actions[0]
        assert action["type"] == "ensure" and action["name"] == "codex", action
        assert action["command"] == ["bin/onekvm-codex", "--serve"], action
        assert "environment" not in action, action
