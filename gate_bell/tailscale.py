"""Ask Tailscale whose device an address is."""
import json
import subprocess


def who(ip, port):
    try:
        r = subprocess.run(["tailscale", "whois", "--json", f"{ip}:{port}"],
                           capture_output=True, text=True, encoding="utf-8", timeout=2)
        d = json.loads(r.stdout) if r.returncode == 0 else {}
        return f'{d["UserProfile"]["DisplayName"]} ({d["Node"]["ComputedName"]})'
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError):
        return ip
