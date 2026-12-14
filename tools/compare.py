from memory import sample
import subprocess, sys

for mode in sys.argv[1:] or ["rich", "noime", "passive", "edit", "window"]:
    print(mode, flush=True)
    with subprocess.Popen(
        ["build/profile-np.exe", mode], stdout=subprocess.PIPE, text=True
    ) as p:
        for line in p.stdout:
            print(line.strip(), flush=True)
            if line.startswith(("bold", "text" if mode == "edit" else "active")):
                sample(p.pid, line.startswith("bold") and mode == "rich")
    if p.returncode:
        raise SystemExit(p.returncode)
