"""Read-only x64 Windows working-set breakdown for Notepad--. Does not read document data."""

import ctypes as c
import collections
import os
import psutil

k = c.WinDLL("kernel32", use_last_error=True)
ptr = c.c_void_p
num = c.c_size_t
k.OpenProcess.restype = ptr


class Region(c.Structure):
    _fields_ = [
        ("base", num),
        ("alloc", num),
        ("prot", c.c_ulong),
        ("partition", c.c_ushort),
        ("size", num),
        ("state", c.c_ulong),
        ("flags", c.c_ulong),
        ("kind", c.c_ulong),
    ]


def sample(pid, verbose=True):
    proc = psutil.Process(pid)
    if proc.name().lower() not in ("notepad--.exe", "profile-np.exe"):
        raise ValueError("Unexpected process")
    assert c.sizeof(ptr) == 8
    h = ptr(k.OpenProcess(0x410, False, pid))
    if not h:
        raise c.WinError(c.get_last_error())
    pages = (num * 524288)()
    buckets = collections.defaultdict(lambda: [0, 0])
    names = collections.Counter()
    cache = {}
    try:
        if not k.K32QueryWorkingSet(h, pages, c.sizeof(pages)):
            raise c.WinError(c.get_last_error())
        end = 0
        for page in sorted(pages[1 : pages[0] + 1]):
            va = page & ~4095
            if va >= end:
                info = Region()
                if not k.VirtualQueryEx(h, ptr(va), c.byref(info), c.sizeof(info)):
                    raise c.WinError(c.get_last_error())
                end = info.base + info.size
                if info.kind == 0x20000:
                    group = "heap, stacks, other private"
                    name = "[private]"
                else:
                    if info.alloc not in cache:
                        path = c.create_unicode_buffer(2048)
                        k.K32GetMappedFileNameW(h, ptr(va), path, len(path))
                        cache[info.alloc] = path.value.lower()
                    path = cache[info.alloc]
                    name = os.path.basename(path) or "[mapped]"
                    if name.endswith(".exe"):
                        group = "exe"
                    elif name == "msftedit.dll":
                        group = "RichEdit"
                    elif "sogou" in path or "sogou" in name:
                        group = "Sogou"
                    elif name.endswith((".ttf", ".ttc", ".otf")):
                        group = "fonts"
                    elif info.kind == 0x40000:
                        group = "other mappings"
                    elif "\\windows\\" in path:
                        group = "Windows DLL"
                    else:
                        group = "other DLL"
            buckets[group][int(bool(page & 256))] += 1
            names[name] += 1
    finally:
        k.CloseHandle(h)
    data = {s: [x / 256 for x in v] for s, v in buckets.items()}
    private = sum(v[0] for v in data.values())
    total = pages[0] / 256
    mem = proc.memory_info()
    print(
        f"{pid}: WS {total:.2f}, private WS {private:.2f}, private commit {mem.private/1048576:.2f} MiB"
    )
    if verbose:
        for s, (a, b) in sorted(data.items(), key=lambda row: -sum(row[1])):
            print(f"  {s:28} {a+b:6.2f} = {a:5.2f} private + {b:5.2f} shareable")
        print("  ", ", ".join(f"{s} {n/256:.2f}" for s, n in names.most_common(14)))
    return data


if __name__ == "__main__":
    for p in psutil.process_iter(["name"]):
        if (p.info["name"] or "").lower() == "notepad--.exe":
            try:
                sample(p.pid)
            except (psutil.NoSuchProcess, OSError) as e:
                print(e)
