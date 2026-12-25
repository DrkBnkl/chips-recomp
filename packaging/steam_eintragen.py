"""Traegt das Spiel mit Bildern in die Steam-Bibliothek ein. Von jeder geaenderten
shortcuts.vdf bleibt eine Sicherung (shortcuts.vdf.vor-chips) im selben Ordner."""
import glob, os, shutil, struct, subprocess, sys, tempfile, zlib
NAME = "Chip's Challenge"
HOME = os.path.expanduser("~")
INSIDE = os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "..", "bin", "chips")   # makes the pictures
EXE = os.environ.get("APPIMAGE") or os.path.realpath(os.path.join(os.path.dirname(INSIDE), "..", "..", "AppRun"))   # what Steam starts
HERE = os.path.dirname(EXE)
ICON = os.path.join(os.environ.get("XDG_DATA_HOME") or os.path.join(HOME, ".local/share"), "chips-decomp", "chips", "steam-symbol.png")

def parse(data):
    """Binaeres VDF -> verschachtelte Liste [(Typ, Name, Wert)]."""
    pos = 0
    def text():
        nonlocal pos
        end = data.index(b"\0", pos); s = data[pos:end]; pos = end + 1; return s
    def block():
        nonlocal pos; out = []
        while True:
            kind = data[pos]; pos += 1
            if kind == 8: return out
            name = text()
            if kind == 0: out.append((0, name, block()))
            elif kind == 1: out.append((1, name, text()))
            elif kind == 2: out.append((2, name, data[pos:pos + 4])); pos += 4
            else: raise ValueError("unbekannter Eintrag")
    tree = block()
    if data[pos:].strip(b"\0\x08"): raise ValueError("unerwartetes Ende")
    return tree
def build(tree):
    out = b""
    for kind, name, value in tree:
        out += bytes([kind]) + name + b"\0"
        out += build(value) if kind == 0 else value + b"\0" if kind == 1 else value
    return out + b"\x08"

def entry(appid):
    s = lambda k, v: (1, k, v.encode()); n = lambda k, v: (2, k, struct.pack("<I", v))
    return [n(b"appid", appid), s(b"AppName", NAME), s(b"Exe", '"%s"' % EXE), s(b"StartDir", '"%s"' % HERE), s(b"icon", ICON),
            s(b"ShortcutPath", ""), s(b"LaunchOptions", "--fullscreen"), n(b"IsHidden", 0), n(b"AllowDesktopConfig", 1), n(b"AllowOverlay", 1), n(b"OpenVR", 0),
            n(b"Devkit", 0), s(b"DevkitGameID", ""), n(b"DevkitOverrideAppID", 0), n(b"LastPlayTime", 0), s(b"FlatpakAppID", ""), (0, b"tags", [])]

def main():
    users = {}
    for base in (".steam/steam", ".local/share/Steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam", ".steam/root"):
        for d in glob.glob(os.path.join(HOME, base, "userdata", "[1-9]*", "config")): users[os.path.realpath(d)] = 1
    if not users: print("Steam wurde nicht gefunden. / Steam not found."); return 1
    if not os.environ.get("CHIPS_TEST_STEAM") and shutil.which("pgrep") and subprocess.run(["pgrep", "-x", "steam"], stdout=subprocess.DEVNULL).returncode == 0:
        print("Bitte Steam zuerst ganz beenden (Steam > Beenden) und dann noch einmal starten.\nPlease quit Steam completely first, then run this again."); return 1
    with tempfile.TemporaryDirectory() as tmp:
        rom = [os.path.abspath(a) for a in sys.argv[1:2]]
        if subprocess.run([INSIDE, "--bilder", tmp] + rom).returncode:
            print("Das ROM fehlt noch: Leg es als game.lnx neben das AppImage oder starte das Spiel einmal\nund zieh die Datei ins Fenster. / Put the ROM next to the AppImage as game.lnx first."); return 1
        os.makedirs(os.path.dirname(ICON), exist_ok=True); shutil.copy(os.path.join(tmp, "symbol.png"), ICON)
        for config in users:
            path = os.path.join(config, "shortcuts.vdf"); old = open(path, "rb").read() if os.path.exists(path) else b""
            try:
                tree = parse(old) if old else [(0, b"shortcuts", [])]
                if old and build(tree) != old.rstrip(b"\0"): raise ValueError("anderes Format")
                games = next(v for k, n, v in tree if k == 0 and n.lower() == b"shortcuts")
            except (ValueError, IndexError, StopIteration) as e:
                print("Uebersprungen, Datei nicht verstanden: %s (%s)" % (path, e)); continue
            appid = None
            for _, _, g in games:
                f = {n.lower(): v for _, n, v in g}
                if f.get(b"appname") == NAME.encode() and f.get(b"exe", b"").strip(b'"') == EXE.encode() and len(f.get(b"appid", b"")) == 4: appid = struct.unpack("<I", f[b"appid"])[0]
            if appid is None:
                appid = zlib.crc32(('"%s"%s' % (EXE, NAME)).encode()) | 0x80000000
                number = 1 + max([int(n) for _, n, _ in games if n.isdigit()] or [-1])
                games.append((0, str(number).encode(), entry(appid)))
                if old: shutil.copy(path, path + ".vor-chips")
                with open(path + ".neu", "wb") as f: f.write(build(tree))
                os.replace(path + ".neu", path)
            grid = os.path.join(config, "grid"); os.makedirs(grid, exist_ok=True)
            for name, end in (("hochformat", "p"), ("querformat", ""), ("hintergrund", "_hero"), ("schriftzug", "_logo"), ("symbol", "_icon")):
                shutil.copy(os.path.join(tmp, name + ".png"), os.path.join(grid, "%d%s.png" % (appid, end)))
            print("Eingetragen / added:", NAME)
    print("Fertig. Steam jetzt wieder starten. / Done, start Steam again."); return 0
sys.exit(main())
