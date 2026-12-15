#!/usr/bin/env python3
"""Astryx launcher: find a game install, check it, configure it, and start xoreos.

Run it without arguments to open the launcher window.

  --list          Print the engine, config file and game installs it finds.
  --check FOLDER  Check whether FOLDER is a game install xoreos can start.

Both work without a window. Everything above the "Window" section is plain
Python, so it can be tested and used on machines without Tk.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
from datetime import datetime
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


# -- GAMES --

@dataclass(frozen=True)
class Entry:
    """A file or directory, relative to the game folder."""
    path: str
    is_dir: bool = False
    case_sensitive: bool = False


def F(path: str, case_sensitive: bool = False) -> Entry:
    return Entry(path, False, case_sensitive)


def D(path: str, case_sensitive: bool = False) -> Entry:
    return Entry(path, True, case_sensitive)


@dataclass(frozen=True)
class Variant:
    """One release of a game. The engine recognises it by `identity`; `data`
    lists what else a complete install has."""
    platform: str
    identity: tuple[Entry, ...]
    data: tuple[Entry, ...] = ()


@dataclass(frozen=True)
class Game:
    key: str
    label: str
    short: str
    variants: tuple[Variant, ...]
    main: bool = False


# Mirrors the engine probes in src/engines/*/probes.cpp: without the identity
# files xoreos doesn't recognise the folder. The data entries are what the
# engines index as mandatory at startup (e.g. KotOR::initResources).
GAMES: tuple[Game, ...] = (
    Game("kotor", "Star Wars: Knights of the Old Republic", "KotOR I", main=True, variants=(
        Variant("Windows", (F("swkotor.exe"),), (F("chitin.key"), F("dialog.tlk"), D("data"), D("lips"), D("modules"), D("rims"), D("texturepacks"))),
        Variant("macOS", (D("Knights of the Old Republic.app"),)),
        Variant("macOS", (D("KOTOR.app"),)),
        Variant("Xbox", (D("dataxbox"), F("players.erf"))),
        Variant("Android", (F("data/2da.bzf"),)),
    )),
    Game("kotor2", "Star Wars: Knights of the Old Republic II", "KotOR II", variants=(
        Variant("Windows", (F("swkotor2.exe"),), (F("chitin.key"), F("dialog.tlk"), D("data"), D("lips"), D("modules"), D("texturepacks"))),
        Variant("Linux", (F("KOTOR2", True), D("resources"), D("steamassets"))),
        Variant("macOS", (D("MacOS"), D("Resources"), D("GameData"), F("MacOS/KOTOR2", True))),
        Variant("Xbox", (D("dataxbox"), F("weapons.erf"))),
    )),
    Game("nwn", "Neverwinter Nights", "Neverwinter Nights", variants=(
        Variant("Windows", (F("nwmain.exe"),), (F("chitin.key"), F("dialog.tlk"))),
        Variant("Linux", (F("nwmain"),), (F("chitin.key"), F("dialog.tlk"))),
        Variant("macOS", (D("Neverwinter Nights.app"),)),
        Variant("", (F("nwn.ini"),), (F("chitin.key"), F("dialog.tlk"))),
        Variant("", (F("nwnplayer.ini"),), (F("chitin.key"), F("dialog.tlk"))),
    )),
    Game("jade", "Jade Empire", "Jade Empire", variants=(
        Variant("Windows", (F("JadeEmpire.exe"),)),
        Variant("Xbox", (F("jadedirs.ini"),)),
        Variant("Android", (F("jadeempire.par"),)),
    )),
)

GAMES_BY_KEY = {game.key: game for game in GAMES}


def find_entry(root: Path, entry: Entry) -> Path | None:
    """Find `entry` under `root`, matching names case-insensitively like the
    engine does (unless the entry says otherwise)."""
    current = root
    parts = [part for part in entry.path.split("/") if part]
    for index, part in enumerate(parts):
        last = index == len(parts) - 1
        candidate = current / part
        match = candidate if candidate.exists() else None
        if match is None and not entry.case_sensitive:
            try:
                lowered = part.lower()
                match = next((child for child in current.iterdir() if child.name.lower() == lowered), None)
            except OSError:
                match = None
        if match is None:
            return None
        if last:
            if entry.is_dir != match.is_dir():
                return None
            return match
        current = match
    return None


def match_game(root: Path) -> tuple[Game, Variant, list[str]] | None:
    """The game and release in `root`, plus any missing data entries."""
    try:
        names = {child.name.lower() for child in root.iterdir()}
    except OSError:
        return None
    for game in GAMES:
        for variant in game.variants:
            if any(entry.path.split("/")[0].lower() not in names for entry in variant.identity):
                continue
            if all(find_entry(root, entry) for entry in variant.identity):
                missing = [entry.path + ("/" if entry.is_dir else "") for entry in variant.data if not find_entry(root, entry)]
                return game, variant, missing
    return None


@dataclass
class Check:
    state: str  # "empty", "ready", "warning" or "error"
    title: str
    summary: str
    details: list[str] = field(default_factory=list)
    game: str = ""  # Game key
    suggestion: str = ""  # A better folder to use, if we found one

    @property
    def launchable(self) -> bool:
        return self.state in ("ready", "warning")


def _child_dirs(root: Path, limit: int = 300) -> list[Path]:
    try:
        children = sorted((child for child in root.iterdir() if child.is_dir()), key=lambda p: p.name.lower())
    except OSError:
        return []
    return children[:limit]


def check_game_folder(path_text: str) -> Check:
    """Check whether xoreos can start the game in this folder, and say why not."""
    if not path_text.strip():
        return Check("empty", "No game folder chosen", "Pick a game from the library, or browse to the folder where the game is installed.")

    root = Path(path_text.strip()).expanduser()
    if not root.exists():
        return Check("error", "Folder not found", "This folder doesn't exist. It may have moved, or the drive may not be connected.",
                     [f"Looked for: {display_path(root)}"])

    if not root.is_dir():
        parent_match = match_game(root.parent)
        if parent_match:
            return Check("error", "That's a file, not a folder", "Choose the folder that contains it instead.",
                         [f"You chose: {display_path(root)}"], game=parent_match[0].key, suggestion=str(root.parent))
        return Check("error", "That's a file, not a folder", "Choose the folder the game is installed in.", [f"You chose: {display_path(root)}"])

    found = match_game(root)
    if found:
        game, variant, missing = found
        details = [f"Game: {game.label}" + (f" ({variant.platform} version)" if variant.platform else "")]
        if not game.main:
            details.append("Astryx is built for KotOR I. This game uses older upstream xoreos code and is mostly not playable yet.")
        if missing:
            details.append("Missing: " + ", ".join(missing))
            details.append("The install may be incomplete or damaged. Try verifying the game files in Steam or GOG, or reinstalling.")
            return Check("warning", "Some game files are missing", "xoreos recognises this game, but it may fail to start or crash later.",
                         details, game=game.key)
        return Check("ready", "Ready to play", f"{game.label} was found in this folder.", details, game=game.key)

    # Not a game folder. See if the user picked a folder next to the right one.
    for parent in [root.parent, root.parent.parent]:
        if parent != root and match_game(parent):
            return Check("error", "This is inside the game folder", "Choose the main game folder instead, the one that contains the game's program file.",
                         [f"You chose: {display_path(root)}", f"Game folder: {display_path(parent)}"], game=match_game(parent)[0].key, suggestion=str(parent))

    games_inside = [(child, match_game(child)) for child in _child_dirs(root)]
    games_inside = [(child, match) for child, match in games_inside if match]
    if len(games_inside) == 1:
        child, match = games_inside[0]
        return Check("error", "The game is in a folder inside this one", f"{match[0].label} is in {child.name}.",
                     [f"You chose: {display_path(root)}", f"Game folder: {display_path(child)}"], game=match[0].key, suggestion=str(child))
    if games_inside:
        return Check("error", "Several games are inside this folder", "Choose one of them from the list or with Browse.",
                     [f"You chose: {display_path(root)}"] + [f"{match[0].label}: {display_path(child)}" for child, match in games_inside])

    details = [f"You chose: {display_path(root)}"]
    if find_entry(root, F("chitin.key")):
        details.append("It has game data (chitin.key) but not the game's program file, which xoreos uses to tell the games apart.")
        details.append("KotOR I needs swkotor.exe in this folder; KotOR II needs swkotor2.exe.")
    else:
        details.append("For KotOR I, choose the folder that contains swkotor.exe, chitin.key and the modules folder.")
    return Check("error", "No game found here", "This folder doesn't contain a game xoreos knows.", details)


# -- LOCATIONS --

def display_path(path: str | Path) -> str:
    """A path for people to read: the home folder shown as ~."""
    text = str(path)
    home = str(Path.home())
    if home not in ("", "/") and (text == home or text.startswith(home + os.sep)):
        return "~" + text[len(home):]
    return text


def config_dir() -> Path:
    """The folder xoreos reads xoreos.conf from (Platform::getConfigDirectory)."""
    if os.name == "nt":
        for variable in ["APPDATA", "USERPROFILE"]:
            if os.environ.get(variable):
                return Path(os.environ[variable]) / "xoreos"
        return Path(".")
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Preferences" / "xoreos"
    if os.environ.get("XDG_CONFIG_HOME"):
        return Path(os.environ["XDG_CONFIG_HOME"]) / "xoreos"
    return Path.home() / ".config" / "xoreos"


def data_dir() -> Path:
    """The folder xoreos writes its log to (Platform::getUserDataDirectory)."""
    if os.name == "nt":
        return config_dir()
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "xoreos"
    if os.environ.get("XDG_DATA_HOME"):
        return Path(os.environ["XDG_DATA_HOME"]) / "xoreos"
    return Path.home() / ".local" / "share" / "xoreos"


def config_path() -> Path:
    return config_dir() / "xoreos.conf"


def engine_log_path() -> Path:
    return data_dir() / "xoreos.log"


def run_output_path() -> Path:
    return data_dir() / "launcher-last-run.txt"


def settings_path() -> Path:
    return config_dir() / "launcher.json"


def find_saves_dir(game_path: str) -> Path | None:
    """Locate the saves folder for a KotOR install, if present."""
    if not game_path.strip():
        return None
    root = Path(game_path.strip()).expanduser()
    if not root.is_dir():
        return None
    for name in ("saves", "Saves", "SAVES"):
        candidate = root / name
        if candidate.is_dir():
            return candidate
    return root / "saves"


def load_settings() -> dict[str, str]:
    try:
        data = json.loads(settings_path().read_text(encoding="utf-8"))
        return {str(key): str(value) for key, value in data.items()} if isinstance(data, dict) else {}
    except (OSError, ValueError):
        return {}


def save_settings(settings: dict[str, str]) -> None:
    try:
        settings_path().parent.mkdir(parents=True, exist_ok=True)
        settings_path().write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    except OSError:
        pass  # Only convenience state lives here


# -- XOREOS.CONF --

# The config format has no escaping: '#' starts a comment anywhere, and a value
# can't span lines (ConfigFile::isValidValue).
UNSAVABLE_CHARS = "#\r\n"


def unsavable_chars(value: str) -> str:
    return "".join(sorted({char for char in value if char in UNSAVABLE_CHARS}))


def is_valid_target_name(name: str) -> bool:
    """ConfigFile::isValidName: ASCII letters, digits, '-', '_', '.' and spaces."""
    return bool(name.strip()) and all(not char.isascii() or char.isalnum() or char in "-_. " for char in name)


@dataclass
class Target:
    name: str
    values: dict[str, str]  # Lower-case keys

    @property
    def path(self) -> str:
        return self.values.get("path", "")


def _parse_line(line: str) -> tuple[str | None, str | None, str]:
    """Returns (section name, key, value) for one config line, roughly like
    ConfigFile::parseConfigLine."""
    stripped = line.strip()
    if not stripped or stripped.startswith(";"):
        return None, None, ""
    stripped = stripped.split("#", 1)[0].strip()
    if stripped.startswith("[") and "]" in stripped:
        return stripped[1:stripped.index("]")].strip(), None, ""
    if "=" in stripped:
        key, value = stripped.split("=", 1)
        return None, key.strip(), value.strip()
    return None, None, ""


def read_targets(path: Path) -> list[Target]:
    """The game targets saved in xoreos.conf, in file order."""
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return []
    targets: list[Target] = []
    current: Target | None = None
    for line in text.splitlines():
        section, key, value = _parse_line(line)
        if section is not None:
            current = Target(section, {})
            targets.append(current)
        elif key and current is not None:
            current.values[key.lower()] = value
    return [target for target in targets if target.name.lower() != "xoreos" and target.path]


def _section_span(lines: list[str], name: str) -> tuple[int, int] | None:
    start = None
    for index, line in enumerate(lines):
        section, _key, _value = _parse_line(line)
        if section is None:
            continue
        if start is not None:
            return start, index
        if section.lower() == name.lower():
            start = index
    return (start, len(lines)) if start is not None else None


def _write_config(path: Path, lines: list[str]) -> None:
    """Write atomically, keeping the previous version as xoreos.conf.bak."""
    path.parent.mkdir(parents=True, exist_ok=True)
    text = "\n".join(lines).rstrip() + "\n"
    handle, temp_name = tempfile.mkstemp(prefix=".xoreos.conf.", dir=str(path.parent))
    try:
        with os.fdopen(handle, "w", encoding="utf-8", newline="\n") as temp:
            temp.write(text)
        if path.exists():
            try:
                backup = path.with_name(path.name + ".bak")
                backup.write_bytes(path.read_bytes())
            except OSError:
                pass
        os.replace(temp_name, path)
    except BaseException:
        try:
            os.unlink(temp_name)
        except OSError:
            pass
        raise


def save_target(path: Path, name: str, values: dict[str, str]) -> None:
    """Add or update a target in xoreos.conf. Keys the launcher doesn't set, and
    comments, are kept, so settings the game saved itself survive."""
    if not is_valid_target_name(name) or name.strip().lower() == "xoreos":
        raise ValueError(f'"{name}" can\'t be used as a saved name. Use letters, numbers, spaces, "-", "_" or ".", and not "xoreos".')
    for key, value in values.items():
        bad = unsavable_chars(value)
        if value != value.strip():
            raise ValueError(f"The {'game folder' if key == 'path' else key} starts or ends with a space, which xoreos.conf can't store. "
                             "Rename the folder, or launch without remembering the game.")
        if bad:
            what = "game folder" if key == "path" else key
            raise ValueError(f"The {what} contains {' '.join(repr(char) for char in bad)}, which xoreos.conf can't store. "
                             "Move or rename the folder, or launch without remembering the game.")

    try:
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    except FileNotFoundError:
        lines = []

    span = _section_span(lines, name)
    if span is None:
        while lines and not lines[-1].strip():
            lines.pop()
        if lines:
            lines.append("")
        lines.append(f"[{name}]")
        lines.extend(f"{key}={value}" for key, value in values.items())
        _write_config(path, lines)
        return

    start, end = span
    body = lines[start + 1:end]
    pending = dict(values)
    for index, line in enumerate(body):
        _section, key, _value = _parse_line(line)
        if key and key.lower() in pending:
            body[index] = f"{key}={pending.pop(key.lower())}"
    insert_at = len(body)
    while insert_at > 0 and not body[insert_at - 1].strip():
        insert_at -= 1
    body[insert_at:insert_at] = [f"{key}={value}" for key, value in pending.items()]
    _write_config(path, lines[:start + 1] + body + lines[end:])


def remove_target(path: Path, name: str) -> bool:
    try:
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    except FileNotFoundError:
        return False
    span = _section_span(lines, name)
    if span is None:
        return False
    start, end = span
    lines = lines[:start] + lines[end:]
    _write_config(path, lines)
    return True


def same_path(a: str, b: str) -> bool:
    try:
        return os.path.normcase(os.path.realpath(a)) == os.path.normcase(os.path.realpath(b))
    except (OSError, ValueError):
        return os.path.normcase(os.path.normpath(a)) == os.path.normcase(os.path.normpath(b))


def suggest_target_name(game_key: str, folder: str, targets: list[Target]) -> str:
    """Reuse the name of a target with the same folder, else a short free name."""
    for target in targets:
        if same_path(target.path, folder):
            return target.name
    taken = {target.name.lower() for target in targets}
    base = game_key or re.sub(r"[^A-Za-z0-9]", "", Path(folder).name) or "game"
    if base.lower() not in taken and base.lower() != "xoreos":
        return base
    number = 2
    while f"{base}_{number}".lower() in taken:
        number += 1
    return f"{base}_{number}"


# -- FINDING INSTALLS --

def steam_roots() -> list[Path]:
    home = Path.home()
    roots: list[Path] = []
    if os.name == "nt":
        try:
            import winreg
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
                roots.append(Path(winreg.QueryValueEx(key, "SteamPath")[0]))
        except (ImportError, OSError):
            pass
        for variable in ["ProgramFiles(x86)", "ProgramFiles"]:
            if os.environ.get(variable):
                roots.append(Path(os.environ[variable]) / "Steam")
    elif sys.platform == "darwin":
        roots.append(home / "Library" / "Application Support" / "Steam")
    else:
        roots.extend([
            home / ".local" / "share" / "Steam",
            home / ".steam" / "steam",
            home / ".steam" / "root",
            home / ".var" / "app" / "com.valvesoftware.Steam" / ".local" / "share" / "Steam",
            home / "snap" / "steam" / "common" / ".local" / "share" / "Steam",
        ])
    return [root for root in roots if root.is_dir()]


def steam_library_paths(vdf_text: str) -> list[Path]:
    """Library folders listed in Steam's libraryfolders.vdf."""
    return [Path(match.replace("\\\\", "\\")) for match in re.findall(r'"path"\s+"([^"]+)"', vdf_text)]


def fixed_drives() -> list[str]:
    """Local hard drive letters. Probing an empty CD drive can pop up a
    "no disk" dialog, so only fixed drives are searched."""
    try:
        import ctypes
        kernel32 = ctypes.windll.kernel32  # type: ignore[attr-defined]
        mask = kernel32.GetLogicalDrives()
        return [letter for index, letter in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
                if mask & (1 << index) and kernel32.GetDriveTypeW(f"{letter}:\\") == 3]
    except (ImportError, AttributeError, OSError):
        return ["C"]


def search_roots() -> list[tuple[Path, str]]:
    """Folders whose subfolders may be game installs, with where they come from."""
    found: list[tuple[Path, str]] = []
    for steam in steam_roots():
        libraries = [steam]
        for vdf in [steam / "steamapps" / "libraryfolders.vdf", steam / "config" / "libraryfolders.vdf"]:
            try:
                libraries.extend(steam_library_paths(vdf.read_text(encoding="utf-8", errors="replace")))
            except OSError:
                pass
        found.extend((library / "steamapps" / "common", "Steam") for library in libraries)

    home = Path.home()
    if os.name == "nt":
        for variable in ["ProgramFiles(x86)", "ProgramFiles"]:
            if os.environ.get(variable):
                base = Path(os.environ[variable])
                found.append((base / "GOG Galaxy" / "Games", "GOG"))
                found.append((base / "EA Games", "EA"))
                found.append((base / "LucasArts", "Retail"))
        for drive in fixed_drives():
            found.append((Path(f"{drive}:/GOG Games"), "GOG"))
            found.append((Path(f"{drive}:/Games"), "Games folder"))
    else:
        found.extend([(home / "GOG Games", "GOG"), (home / "Games", "Games folder"), (home / "Games" / "Heroic", "Heroic")])

    unique: list[tuple[Path, str]] = []
    for root, source in found:
        if root.is_dir() and not any(same_path(str(root), str(seen)) for seen, _ in unique):
            unique.append((root, source))
    return unique


@dataclass
class Install:
    name: str      # What the list shows
    path: str
    source: str    # "Saved", "Steam", "GOG", ...
    target: str = ""  # Saved target name, if any


def find_installs(targets: list[Target]) -> list[Install]:
    """Saved targets first, then installs found on disk that aren't saved yet."""
    installs = [Install(target.values.get("description") or target.name, target.path, "Saved", target.name) for target in targets]
    found: list[tuple[Game, Install]] = []
    for root, source in search_roots():
        for child in _child_dirs(root):
            match = match_game(child)
            if match and not any(same_path(str(child), install.path) for install in installs + [i for _, i in found]):
                found.append((match[0], Install(match[0].label, str(child), source)))
    # KotOR I first: it's the game Astryx is for
    found.sort(key=lambda pair: (not pair[0].main, pair[0].label.lower(), pair[1].path.lower()))
    return installs + [install for _game, install in found]


# -- ENGINE --

def _engine_names() -> list[str]:
    return ["xoreos.exe"] if os.name == "nt" else ["xoreos"]


def find_engines(repo_root: Path) -> list[Path]:
    """Every xoreos binary in the usual build folders, newest first. Covers the
    bootstrap/CI scripts, CMake presets and the portable Windows package."""
    bases = [repo_root]
    for pattern in ["build*", "builds/*"]:
        bases.extend(sorted(path for path in repo_root.glob(pattern) if path.is_dir()))
    found: list[Path] = []
    for base in bases:
        for config in ["", "Release", "RelWithDebInfo", "MinSizeRel", "Debug"]:
            for name in _engine_names():
                candidate = base / "bin" / config / name if config else base / "bin" / name
                if candidate.is_file() and (os.name == "nt" or os.access(candidate, os.X_OK)):
                    if not any(same_path(str(candidate), str(seen)) for seen in found):
                        found.append(candidate)

    def mtime(path: Path) -> float:
        try:
            return path.stat().st_mtime
        except OSError:
            return 0.0

    return sorted(found, key=mtime, reverse=True)


def describe_engine(path: Path | None) -> str:
    """Human-readable label for a detected xoreos binary (config + build dir + date)."""
    if not path:
        return "Not built yet"
    parts = [p.lower() for p in path.parts]
    config = "Build"
    for candidate in ("release", "relwithdebinfo", "minsizerel", "debug"):
        if candidate in parts:
            config = candidate.capitalize() if candidate != "relwithdebinfo" else "RelWithDebInfo"
            break
    folder = path.parent.parent.name if path.parent.name.lower() in ("release", "debug", "relwithdebinfo", "minsizerel", "bin") else path.parent.name
    if folder.lower() == "bin" and len(path.parents) >= 3:
        folder = path.parents[2].name
    stamp = ""
    try:
        stamp = datetime.fromtimestamp(path.stat().st_mtime).strftime("%Y-%m-%d %H:%M")
    except OSError:
        pass
    return f"{config} · {folder}" + (f" ({stamp})" if stamp else "")


def choose_engine(repo_root: Path, settings: dict[str, str]) -> Path | None:
    for chosen in [os.environ.get("XOREOS_EXE", ""), settings.get("engine", "")]:
        if chosen and Path(chosen).is_file():
            return Path(chosen)
    engines = find_engines(repo_root)
    return engines[0] if engines else None


def build_instructions() -> str:
    if os.name == "nt":
        return "Build it first:\n  powershell -ExecutionPolicy Bypass -File scripts\\bootstrap_windows.ps1"
    return ("Build it first, from the repository folder:\n"
            "  ./scripts/build_ci_linux.sh     (uses your system's libraries)\n"
            "  ./scripts/bootstrap_linux.sh    (downloads its own libraries)\n"
            "See BUILDDEP.md for what to install.")


def runtime_dll_dirs(repo_root: Path, engine: Path) -> list[Path]:
    """vcpkg DLL folders a Windows build may need on PATH."""
    if os.name != "nt":
        return []
    debug = "debug" in str(engine).lower()
    dirs: list[Path] = []
    for installed in list(repo_root.glob("build*/vcpkg_installed/*")) + list(repo_root.glob("builds/*/vcpkg_installed/*")) + list(repo_root.glob(".deps/vcpkg/installed/*")):
        release_bin, debug_bin = installed / "bin", installed / "debug" / "bin"
        dirs.extend(path for path in ([debug_bin, release_bin] if debug else [release_bin]) if path.is_dir())
    return dirs


@dataclass
class LaunchOptions:
    width: int = 0
    height: int = 0
    fullscreen: bool = False
    skip_videos: bool = False
    vsync: bool = False
    fsaa: int = 0
    texture_pack: int = -1  # -1 = default/unchanged, 0=Low, 1=Medium, 2=High
    show_fps: bool = False
    volume: float | None = None
    volume_music: float | None = None
    volume_sfx: float | None = None
    volume_voice: float | None = None
    extra_args: str = ""


def parse_resolution(text: str) -> tuple[int, int]:
    match = re.fullmatch(r"\s*(\d{2,5})\s*[xX×*]\s*(\d{2,5})\s*", text)
    if not match:
        raise ValueError(f'"{text}" isn\'t a screen size. Use width x height, for example 1280x720.')
    width, height = int(match.group(1)), int(match.group(2))
    if width < 320 or height < 240:
        raise ValueError("The screen size must be at least 320x240.")
    return width, height


def parse_extra_args(text: str) -> list[str]:
    """Split user-supplied extra CLI arguments safely."""
    stripped = text.strip()
    if not stripped:
        return []
    try:
        return shlex.split(stripped, posix=(os.name != "nt"))
    except ValueError as exc:
        raise ValueError(f"Invalid extra arguments: {exc}") from exc


def parse_bool_config(value: str, default: bool = False) -> bool:
    if not value.strip():
        return default
    return value.strip().lower() in ("true", "yes", "y", "on", "1")


def parse_float_config(value: str, default: float = 1.0) -> float:
    try:
        parsed = float(value.strip())
        return max(0.0, min(1.0, parsed))
    except (ValueError, AttributeError):
        return default


def parse_int_config(value: str, default: int = 0) -> int:
    try:
        return int(value.strip())
    except (ValueError, AttributeError):
        return default


def build_command(engine: str, target: str = "", path: str = "", options: LaunchOptions | None = None, remember: bool = True) -> list[str]:
    """The xoreos command line. A saved target carries its own settings; a
    one-off folder launch passes them, and asks xoreos not to save anything.
    The launcher shows errors itself, so xoreos's own error dialog is off."""
    options = options or LaunchOptions()
    extra = parse_extra_args(options.extra_args) if options.extra_args else []
    if target:
        return [engine, target, "--errordialog=false"] + extra
    if not path:
        raise ValueError("Choose a game first.")
    command = [engine, f"--path={path}", "--errordialog=false"]
    if options.width and options.height:
        command += [f"--width={options.width}", f"--height={options.height}"]
    command.append(f"--fullscreen={'true' if options.fullscreen else 'false'}")
    if options.skip_videos:
        command.append("--skipvideos=true")
    if options.vsync:
        command.append("--vsync=true")
    if options.volume is not None:
        command.append(f"--volume={options.volume:.2f}")
    if options.volume_music is not None:
        command.append(f"--volume_music={options.volume_music:.2f}")
    if options.volume_sfx is not None:
        command.append(f"--volume_sfx={options.volume_sfx:.2f}")
    if options.volume_voice is not None:
        command.append(f"--volume_voice={options.volume_voice:.2f}")
    if not remember:
        command.append("--saveconf=false")
    command.extend(extra)
    return command


def quote_command(command: list[str]) -> str:
    def quote(part: str) -> str:
        return f'"{part}"' if not part or any(char.isspace() for char in part) else part
    return " ".join(quote(part) for part in command)


def error_excerpt(output: str, limit: int = 12) -> str:
    """The lines worth showing when xoreos stops with an error."""
    lines = [line.rstrip() for line in output.splitlines() if line.strip()]
    errors = [line for line in lines if line.lstrip().startswith(("ERROR", "FATAL", "terminate called"))]
    if errors:
        first = lines.index(errors[0])
        lines = lines[first:]
    return "\n".join(lines[-limit:])


# -- COMMAND LINE --

def print_list(repo_root: Path) -> int:
    settings = load_settings()
    engine = choose_engine(repo_root, settings)
    print(f"Engine      : {engine or 'not built yet'}")
    print(f"Config file : {config_path()}")
    print(f"Engine log  : {engine_log_path()}")
    installs = find_installs(read_targets(config_path()))
    if not installs:
        print("\nNo saved games and no installs found in the usual Steam and GOG folders.")
        print("Run with --check FOLDER, or open the launcher window and use Browse.")
        return 0
    print()
    for install in installs:
        check = check_game_folder(install.path)
        label = f"{install.name} [{install.target}]" if install.target else install.name
        print(f"{install.source:<12} {check.title:<28} {label}")
        print(f"{'':<12} {install.path}")
    return 0


def print_check(folder: str) -> int:
    check = check_game_folder(folder)
    print(f"{check.title}: {check.summary}")
    for line in check.details:
        print(f"  {line}")
    if check.suggestion:
        print(f"  Try: {check.suggestion}")
    return 0 if check.state == "ready" else 1


# -- WINDOW --

RESOLUTIONS = [
    "1280x720", "1366x768", "1600x900", "1920x1080",
    "2560x1080", "2560x1440", "3440x1440", "3840x2160",
    "1024x768", "800x600",
]
FSAA_CHOICES = [("Off (0x)", 0), ("2x MSAA", 2), ("4x MSAA", 4), ("8x MSAA", 8)]
TEXPACK_CHOICES = [("High (Recommended)", 2), ("Medium", 1), ("Low", 0)]
STATE_MARKS = {"ready": "✔", "warning": "⚠", "error": "✖", "empty": "•"}

# Modern KotOR-inspired dark palette
THEME = {
    "bg": "#0B111E",
    "surface": "#121B2E",
    "surface_alt": "#162238",
    "input": "#0D1525",
    "border": "#223454",
    "border_focus": "#3B82F6",
    "text": "#E8F0FA",
    "text_muted": "#8DA3C1",
    "accent": "#2A7FFF",
    "accent_hover": "#4694FF",
    "accent_active": "#1B64D6",
    "gold": "#E5B552",
    "ready": "#34D399",
    "warning": "#FBBF24",
    "error": "#F87171",
    "empty": "#7E93B0",
    "danger": "#C93B3B",
    "danger_hover": "#DF4B4B",
    "row_even": "#10192B",
    "row_odd": "#142035",
    "row_select": "#1E3A66",
}


def _enable_windows_dpi_awareness() -> None:
    """Ask Windows to render the Tk launcher sharply on high-DPI displays."""
    if os.name != "nt":
        return
    try:
        import ctypes
        ctypes.windll.shcore.SetProcessDpiAwareness(1)  # type: ignore[attr-defined]
    except (ImportError, AttributeError, OSError):
        try:
            import ctypes
            ctypes.windll.user32.SetProcessDPIAware()  # type: ignore[attr-defined]
        except (ImportError, AttributeError, OSError):
            pass


def _enable_windows_dark_titlebar(root: object) -> None:
    """Enable dark window chrome on Windows 10/11 when available."""
    if os.name != "nt":
        return
    try:
        import ctypes
        root.update_idletasks()  # type: ignore[attr-defined]
        hwnd = ctypes.windll.user32.GetParent(root.winfo_id())  # type: ignore[attr-defined]
        if not hwnd:
            hwnd = root.winfo_id()  # type: ignore[attr-defined]
        value = ctypes.c_int(1)
        for attr in (20, 19):  # DWMWA_USE_IMMERSIVE_DARK_MODE (Win11 / Win10 1903+)
            ctypes.windll.dwmapi.DwmSetWindowAttribute(  # type: ignore[attr-defined]
                hwnd, attr, ctypes.byref(value), ctypes.sizeof(value)
            )
    except Exception:
        pass


def run_window(repo_root: Path) -> int:
    _enable_windows_dpi_awareness()
    import tkinter as tk
    from tkinter import filedialog, font as tkfont, messagebox, ttk

    class LauncherWindow:
        def __init__(self, root: tk.Tk) -> None:
            self.root = root
            self.settings = load_settings()
            self.targets: list[Target] = []
            self.installs: list[Install] = []
            self.available_engines: list[Path] = []
            self.engine_choices: dict[str, Path] = {}
            self.check = check_game_folder("")
            self.selected_target = ""  # Saved target the fields came from
            self.process: subprocess.Popen | None = None
            self.process_output = None
            self.validate_job: str | None = None
            self.engine: Path | None = None

            self.native_res = f"{root.winfo_screenwidth()}x{root.winfo_screenheight()}"
            self.res_options = list(RESOLUTIONS)
            if self.native_res not in self.res_options:
                try:
                    parse_resolution(self.native_res)
                    self.res_options.insert(0, self.native_res)
                except ValueError:
                    pass

            # Form variables
            self.path_var = tk.StringVar()
            self.name_var = tk.StringVar()
            self.remember_var = tk.BooleanVar(value=True)
            self.mode_var = tk.StringVar(value="windowed")
            self.resolution_var = tk.StringVar(value=self.native_res if self.native_res in self.res_options else "1920x1080")
            self.fsaa_var = tk.StringVar(value=FSAA_CHOICES[0][0])
            self.texpack_var = tk.StringVar(value=TEXPACK_CHOICES[0][0])
            self.skip_videos_var = tk.BooleanVar(value=False)
            self.vsync_var = tk.BooleanVar(value=True)
            self.show_fps_var = tk.BooleanVar(value=False)
            self.vol_master_var = tk.DoubleVar(value=100.0)
            self.vol_music_var = tk.DoubleVar(value=100.0)
            self.vol_sfx_var = tk.DoubleVar(value=100.0)
            self.vol_voice_var = tk.DoubleVar(value=100.0)
            self.extra_args_var = tk.StringVar(value=self.settings.get("extra_args", ""))

            self.check_title_var = tk.StringVar()
            self.check_summary_var = tk.StringVar()
            self.command_var = tk.StringVar()
            self.engine_combo_var = tk.StringVar()
            self.engine_pill_var = tk.StringVar()
            self.status_var = tk.StringVar()

            root.title("Astryx Launcher — Knights of the Old Republic")
            saved_geom = self.settings.get("window_geometry", "")
            root.geometry(saved_geom if re.fullmatch(r"\d+x\d+(?:[+-]\d+[+-]\d+)?", saved_geom) else "1140x730")
            root.minsize(940, 620)
            root.configure(bg=THEME["bg"])

            self._configure_styles()
            self.build()
            self._bind_shortcuts()
            _enable_windows_dark_titlebar(root)
            self.rescan(select_path=self.settings.get("last_path", ""))
            root.protocol("WM_DELETE_WINDOW", self.on_close)

        # -- Theme & Styles --

        def _configure_styles(self) -> None:
            style = ttk.Style(self.root)
            if "clam" in style.theme_names():
                style.theme_use("clam")

            base = tkfont.nametofont("TkDefaultFont")
            family = "Segoe UI" if os.name == "nt" else base.cget("family")
            size = max(9, base.cget("size"))

            self.ui_font = tkfont.Font(family=family, size=size)
            self.small_font = tkfont.Font(family=family, size=max(8, size - 1))
            self.bold_font = tkfont.Font(family=family, size=size, weight="bold")
            self.section_font = tkfont.Font(family=family, size=size + 1, weight="bold")
            self.heading_font = tkfont.Font(family=family, size=size + 8, weight="bold")
            self.play_font = tkfont.Font(family=family, size=size + 2, weight="bold")
            self.mono_font = tkfont.Font(family="Consolas" if os.name == "nt" else "TkFixedFont", size=max(8, size - 1))

            self.root.option_add("*Font", self.ui_font)
            self.root.option_add("*TCombobox*Listbox.background", THEME["input"])
            self.root.option_add("*TCombobox*Listbox.foreground", THEME["text"])
            self.root.option_add("*TCombobox*Listbox.selectBackground", THEME["accent"])
            self.root.option_add("*TCombobox*Listbox.selectForeground", "#FFFFFF")

            style.configure(".", background=THEME["bg"], foreground=THEME["text"], bordercolor=THEME["border"],
                            lightcolor=THEME["border"], darkcolor=THEME["border"], font=self.ui_font)
            style.configure("TFrame", background=THEME["bg"])
            style.configure("Card.TFrame", background=THEME["surface"])
            style.configure("Banner.TFrame", background=THEME["surface_alt"])
            style.configure("Header.TFrame", background="#080D18")

            style.configure("TLabel", background=THEME["bg"], foreground=THEME["text"])
            style.configure("Header.TLabel", background="#080D18", foreground=THEME["text"])
            style.configure("HeaderSub.TLabel", background="#080D18", foreground=THEME["text_muted"])
            style.configure("Card.TLabel", background=THEME["surface"], foreground=THEME["text"])
            style.configure("CardMuted.TLabel", background=THEME["surface"], foreground=THEME["text_muted"], font=self.small_font)
            style.configure("CardTitle.TLabel", background=THEME["surface"], foreground=THEME["gold"], font=self.section_font)
            style.configure("Banner.TLabel", background=THEME["surface_alt"], foreground=THEME["text"])
            style.configure("BannerMuted.TLabel", background=THEME["surface_alt"], foreground=THEME["text_muted"], font=self.small_font)
            style.configure("Muted.TLabel", background=THEME["bg"], foreground=THEME["text_muted"], font=self.small_font)

            style.configure("Ready.TLabel", background=THEME["surface_alt"], foreground=THEME["ready"], font=self.section_font)
            style.configure("Warning.TLabel", background=THEME["surface_alt"], foreground=THEME["warning"], font=self.section_font)
            style.configure("Error.TLabel", background=THEME["surface_alt"], foreground=THEME["error"], font=self.section_font)
            style.configure("Empty.TLabel", background=THEME["surface_alt"], foreground=THEME["empty"], font=self.section_font)

            style.configure("PillReady.TLabel", background="#102B24", foreground=THEME["ready"], font=self.small_font, padding=(10, 4))
            style.configure("PillMissing.TLabel", background="#33181C", foreground=THEME["error"], font=self.small_font, padding=(10, 4))

            # Buttons
            style.configure("TButton", background=THEME["surface_alt"], foreground=THEME["text"],
                            bordercolor=THEME["border"], lightcolor=THEME["surface_alt"], darkcolor=THEME["surface_alt"],
                            padding=(12, 6), relief="flat")
            style.map("TButton",
                      background=[("disabled", "#0F1726"), ("active", "#1F3050"), ("pressed", "#16243D")],
                      foreground=[("disabled", "#4B5D7A")],
                      bordercolor=[("focus", THEME["border_focus"])])

            style.configure("Ghost.TButton", background="#0F1829", foreground=THEME["text_muted"],
                            bordercolor=THEME["border"], padding=(10, 5), relief="flat", font=self.small_font)
            style.map("Ghost.TButton",
                      background=[("active", "#1A2945"), ("pressed", "#132036")],
                      foreground=[("active", THEME["text"]), ("disabled", "#44546E")])

            style.configure("Play.TButton", background=THEME["accent"], foreground="#FFFFFF",
                            bordercolor=THEME["accent"], lightcolor=THEME["accent"], darkcolor=THEME["accent"],
                            font=self.play_font, padding=(26, 10), relief="flat")
            style.map("Play.TButton",
                      background=[("disabled", "#1B2A44"), ("active", THEME["accent_hover"]), ("pressed", THEME["accent_active"])],
                      foreground=[("disabled", "#5E7294")])

            style.configure("Stop.TButton", background=THEME["danger"], foreground="#FFFFFF",
                            bordercolor=THEME["danger"], font=self.bold_font, padding=(18, 10), relief="flat")
            style.map("Stop.TButton",
                      background=[("active", THEME["danger_hover"]), ("pressed", "#A52E2E")])

            # Inputs
            style.configure("TEntry", fieldbackground=THEME["input"], foreground=THEME["text"],
                            insertcolor=THEME["text"], bordercolor=THEME["border"], lightcolor=THEME["border"],
                            darkcolor=THEME["border"], padding=(8, 6))
            style.map("TEntry",
                      bordercolor=[("focus", THEME["border_focus"])],
                      fieldbackground=[("readonly", "#0A101D"), ("disabled", "#0A101D")],
                      foreground=[("disabled", "#526582"), ("readonly", THEME["text_muted"])])

            style.configure("TCombobox", fieldbackground=THEME["input"], background=THEME["surface_alt"],
                            foreground=THEME["text"], arrowcolor=THEME["text_muted"], bordercolor=THEME["border"],
                            lightcolor=THEME["border"], darkcolor=THEME["border"], padding=(8, 5))
            style.map("TCombobox",
                      fieldbackground=[("readonly", THEME["input"])],
                      bordercolor=[("focus", THEME["border_focus"])],
                      arrowcolor=[("active", THEME["text"])])

            style.configure("Card.TRadiobutton", background=THEME["surface"], foreground=THEME["text"],
                            indicatorcolor=THEME["input"], indicatorrelief="flat", padding=(4, 2))
            style.map("Card.TRadiobutton",
                      background=[("active", THEME["surface"])],
                      indicatorcolor=[("selected", THEME["accent"])])

            style.configure("Card.TCheckbutton", background=THEME["surface"], foreground=THEME["text"],
                            indicatorcolor=THEME["input"], indicatorrelief="flat", padding=(4, 2))
            style.map("Card.TCheckbutton",
                      background=[("active", THEME["surface"])],
                      indicatorcolor=[("selected", THEME["accent"])])

            style.configure("Card.Horizontal.TScale", background=THEME["surface"], troughcolor=THEME["input"],
                            bordercolor=THEME["border"], lightcolor=THEME["accent"], darkcolor=THEME["accent"])

            # Notebook tabs
            style.configure("TNotebook", background=THEME["surface"], bordercolor=THEME["border"],
                            lightcolor=THEME["border"], darkcolor=THEME["border"], borderwidth=1, tabmargins=(0, 0, 0, 0))
            style.configure("TNotebook.Tab", background="#0E1627", foreground=THEME["text_muted"],
                            bordercolor=THEME["border"], lightcolor=THEME["border"], darkcolor=THEME["border"],
                            padding=(14, 7), borderwidth=1, font=self.bold_font)
            style.map("TNotebook.Tab",
                      background=[("selected", THEME["surface_alt"]), ("active", "#15233B")],
                      foreground=[("selected", THEME["text"]), ("active", THEME["text"])])

            # Treeview
            style.configure("Treeview", background=THEME["row_even"], fieldbackground=THEME["row_even"],
                            foreground=THEME["text"], bordercolor=THEME["border"],
                            lightcolor=THEME["border"], darkcolor=THEME["border"], rowheight=32, relief="flat")
            style.configure("Treeview.Heading", background="#0D1628", foreground=THEME["text_muted"],
                            bordercolor=THEME["border"], lightcolor="#0D1628", darkcolor="#0D1628",
                            font=self.small_font, padding=(8, 6), relief="flat")
            style.map("Treeview",
                      background=[("selected", THEME["row_select"])],
                      foreground=[("selected", "#FFFFFF")])
            style.map("Treeview.Heading", background=[("active", "#15233D")])

            style.configure("Vertical.TScrollbar", background="#1C2C49", troughcolor=THEME["input"],
                            bordercolor=THEME["border"], lightcolor="#1C2C49", darkcolor="#1C2C49",
                            arrowcolor=THEME["text_muted"], gripcount=0, relief="flat")
            style.map("Vertical.TScrollbar", background=[("active", "#2A416B"), ("pressed", THEME["accent"])])

            style.configure("TSeparator", background=THEME["border"])

        # -- Layout --

        def build(self) -> None:
            self.root.columnconfigure(0, weight=1)
            self.root.rowconfigure(1, weight=1)

            # === HERO HEADER ===
            header_outer = tk.Frame(self.root, bg="#080D18", highlightthickness=0)
            header_outer.grid(row=0, column=0, sticky="ew")
            header_outer.columnconfigure(1, weight=1)

            # Subtle Astryx emblem canvas
            emblem = tk.Canvas(header_outer, width=42, height=42, bg="#080D18", highlightthickness=0)
            emblem.grid(row=0, column=0, rowspan=2, padx=(18, 12), pady=12)
            emblem.create_oval(3, 3, 39, 39, outline=THEME["accent"], width=2, fill="#0F1D36")
            emblem.create_polygon(21, 7, 25, 17, 35, 21, 25, 25, 21, 35, 17, 25, 7, 21, 17, 17,
                                  fill=THEME["gold"], outline="")

            title_box = ttk.Frame(header_outer, style="Header.TFrame")
            title_box.grid(row=0, column=1, rowspan=2, sticky="w", pady=10)
            ttk.Label(title_box, text="ASTRYX", style="Header.TLabel", font=self.heading_font).pack(anchor="w")
            ttk.Label(title_box, text="Star Wars: Knights of the Old Republic · Engine Launcher", style="HeaderSub.TLabel").pack(anchor="w")

            header_right = ttk.Frame(header_outer, style="Header.TFrame")
            header_right.grid(row=0, column=2, rowspan=2, sticky="e", padx=18, pady=12)
            self.engine_pill = ttk.Label(header_right, textvariable=self.engine_pill_var, style="PillReady.TLabel")
            self.engine_pill.pack(side="left", padx=(0, 10))
            ttk.Button(header_right, text="Saves", style="Ghost.TButton", command=self.open_saves).pack(side="left", padx=(0, 6))
            ttk.Button(header_right, text="Engine Log", style="Ghost.TButton", command=self.open_log).pack(side="left", padx=(0, 6))
            ttk.Button(header_right, text="Config", style="Ghost.TButton", command=lambda: self.open_folder(config_dir())).pack(side="left")

            # Thin holo divider line under header
            tk.Frame(self.root, bg=THEME["border"], height=1).grid(row=0, column=0, sticky="sew")

            # === MAIN BODY ===
            body = ttk.Frame(self.root, padding=(16, 14, 16, 10))
            body.grid(row=1, column=0, sticky="nsew")
            body.columnconfigure(0, weight=5)
            body.columnconfigure(1, weight=6)
            body.rowconfigure(0, weight=1)

            # --- LEFT CARD: GAME LIBRARY ---
            lib_border = tk.Frame(body, bg=THEME["border"], padx=1, pady=1)
            lib_border.grid(row=0, column=0, sticky="nsew", padx=(0, 12))
            lib_border.columnconfigure(0, weight=1)
            lib_border.rowconfigure(0, weight=1)

            lib = ttk.Frame(lib_border, style="Card.TFrame", padding=14)
            lib.grid(row=0, column=0, sticky="nsew")
            lib.columnconfigure(0, weight=1)
            lib.rowconfigure(1, weight=1)

            lib_hdr = ttk.Frame(lib, style="Card.TFrame")
            lib_hdr.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 10))
            ttk.Label(lib_hdr, text="GAME LIBRARY", style="CardTitle.TLabel").pack(side="left")
            self.lib_count_label = ttk.Label(lib_hdr, text="", style="CardMuted.TLabel")
            self.lib_count_label.pack(side="right")

            self.tree = ttk.Treeview(lib, columns=("status", "game", "source", "path"), show="headings", selectmode="browse")
            for column, title, width, stretch in [
                ("status", "", 30, False),
                ("game", "Game", 130, False),
                ("source", "Source", 110, False),
                ("path", "Install Folder", 220, True),
            ]:
                self.tree.heading(column, text=title, anchor="w")
                self.tree.column(column, width=width, minwidth=width if not stretch else 100, stretch=stretch, anchor="w")
            self.tree.tag_configure("even", background=THEME["row_even"])
            self.tree.tag_configure("odd", background=THEME["row_odd"])
            self.tree.grid(row=1, column=0, sticky="nsew")
            self.tree.bind("<<TreeviewSelect>>", self.on_select)
            self.tree.bind("<Double-1>", lambda _e: self.launch() if self.check.launchable else None)

            scroll = ttk.Scrollbar(lib, orient="vertical", command=self.tree.yview)
            scroll.grid(row=1, column=1, sticky="ns")
            self.tree.configure(yscrollcommand=scroll.set)

            self.empty_label = ttk.Label(
                lib,
                text="No games detected yet.\nClick “+ Add Folder” to select your KotOR installation.",
                justify="center",
                style="CardMuted.TLabel",
            )

            lib_btns = ttk.Frame(lib, style="Card.TFrame")
            lib_btns.grid(row=2, column=0, columnspan=2, sticky="ew", pady=(12, 0))
            ttk.Button(lib_btns, text="+ Add Folder…", command=self.browse).pack(side="left")
            ttk.Button(lib_btns, text="Rescan", command=lambda: self.rescan(select_path=self.path_var.get())).pack(side="left", padx=(6, 0))
            self.open_game_dir_btn = ttk.Button(lib_btns, text="Open Folder", command=self.open_selected_game_folder)
            self.open_game_dir_btn.pack(side="left", padx=(6, 0))
            self.forget_button = ttk.Button(lib_btns, text="Forget", command=self.forget)
            self.forget_button.pack(side="right")

            # --- RIGHT CARD: CONFIGURATION & LAUNCH ---
            right_border = tk.Frame(body, bg=THEME["border"], padx=1, pady=1)
            right_border.grid(row=0, column=1, sticky="nsew")
            right_border.columnconfigure(0, weight=1)
            right_border.rowconfigure(0, weight=1)

            panel = ttk.Frame(right_border, style="Card.TFrame", padding=16)
            panel.grid(row=0, column=0, sticky="nsew")
            panel.columnconfigure(0, weight=1)
            panel.rowconfigure(2, weight=1)

            # Folder input row
            path_row = ttk.Frame(panel, style="Card.TFrame")
            path_row.grid(row=0, column=0, sticky="ew")
            path_row.columnconfigure(1, weight=1)
            ttk.Label(path_row, text="Game Folder", style="Card.TLabel", font=self.bold_font).grid(row=0, column=0, sticky="w")
            ttk.Entry(path_row, textvariable=self.path_var).grid(row=0, column=1, sticky="ew", padx=(10, 6))
            ttk.Button(path_row, text="Browse…", command=self.browse).grid(row=0, column=2)

            # Status banner card with colored left accent stripe
            banner_wrap = tk.Frame(panel, bg=THEME["surface_alt"], highlightthickness=1, highlightbackground=THEME["border"])
            banner_wrap.grid(row=1, column=0, sticky="ew", pady=(12, 12))
            banner_wrap.columnconfigure(1, weight=1)

            self.banner_stripe = tk.Frame(banner_wrap, bg=THEME["empty"], width=5)
            self.banner_stripe.grid(row=0, column=0, sticky="ns")

            banner = ttk.Frame(banner_wrap, style="Banner.TFrame", padding=(12, 10))
            banner.grid(row=0, column=1, sticky="nsew")
            banner.columnconfigure(0, weight=1)

            self.check_title = ttk.Label(banner, textvariable=self.check_title_var, style="Empty.TLabel")
            self.check_title.grid(row=0, column=0, sticky="w")
            self.check_summary = ttk.Label(banner, textvariable=self.check_summary_var, style="Banner.TLabel", wraplength=440, justify="left")
            self.check_summary.grid(row=1, column=0, sticky="w", pady=(2, 0))
            self.details = ttk.Label(banner, style="BannerMuted.TLabel", wraplength=440, justify="left")
            self.details.grid(row=2, column=0, sticky="ew", pady=(4, 0))
            self.suggest_button = ttk.Button(banner, text="Use suggested folder", command=self.use_suggestion)
            self.suggest_button.grid(row=3, column=0, sticky="w", pady=(6, 0))

            # === CONFIGURATION TABS ===
            tabs = ttk.Notebook(panel)
            tabs.grid(row=2, column=0, sticky="nsew")

            # Tab 1: Display & Graphics
            tab_gfx = ttk.Frame(tabs, style="Card.TFrame", padding=(12, 14))
            tab_gfx.columnconfigure(1, weight=1)
            tabs.add(tab_gfx, text="  Display & Graphics  ")

            r = 0
            ttk.Label(tab_gfx, text="Window Mode", style="Card.TLabel").grid(row=r, column=0, sticky="w", pady=4)
            mode_box = ttk.Frame(tab_gfx, style="Card.TFrame")
            mode_box.grid(row=r, column=1, sticky="w", padx=(12, 0), pady=4)
            ttk.Radiobutton(mode_box, text="Windowed", variable=self.mode_var, value="windowed",
                            style="Card.TRadiobutton", command=self.refresh_command).pack(side="left")
            ttk.Radiobutton(mode_box, text="Fullscreen", variable=self.mode_var, value="fullscreen",
                            style="Card.TRadiobutton", command=self.refresh_command).pack(side="left", padx=(14, 0))

            r += 1
            ttk.Label(tab_gfx, text="Resolution", style="Card.TLabel").grid(row=r, column=0, sticky="w", pady=6)
            res_box = ttk.Frame(tab_gfx, style="Card.TFrame")
            res_box.grid(row=r, column=1, sticky="w", padx=(12, 0), pady=6)
            ttk.Combobox(res_box, textvariable=self.resolution_var, values=self.res_options, width=14).pack(side="left")
            ttk.Button(res_box, text=f"Native ({self.native_res})", style="Ghost.TButton",
                       command=lambda: self.resolution_var.set(self.native_res)).pack(side="left", padx=(8, 0))

            r += 1
            ttk.Label(tab_gfx, text="Anti-Aliasing", style="Card.TLabel").grid(row=r, column=0, sticky="w", pady=6)
            ttk.Combobox(tab_gfx, textvariable=self.fsaa_var, values=[label for label, _ in FSAA_CHOICES],
                         state="readonly", width=22).grid(row=r, column=1, sticky="w", padx=(12, 0), pady=6)

            r += 1
            ttk.Label(tab_gfx, text="Texture Pack", style="Card.TLabel").grid(row=r, column=0, sticky="w", pady=6)
            ttk.Combobox(tab_gfx, textvariable=self.texpack_var, values=[label for label, _ in TEXPACK_CHOICES],
                         state="readonly", width=22).grid(row=r, column=1, sticky="w", padx=(12, 0), pady=6)

            r += 1
            toggles = ttk.Frame(tab_gfx, style="Card.TFrame")
            toggles.grid(row=r, column=0, columnspan=2, sticky="ew", pady=(10, 0))
            ttk.Checkbutton(toggles, text="Enable VSync (match monitor refresh rate)", variable=self.vsync_var,
                            style="Card.TCheckbutton", command=self.refresh_command).pack(anchor="w", pady=2)
            ttk.Checkbutton(toggles, text="Skip intro movies on startup", variable=self.skip_videos_var,
                            style="Card.TCheckbutton", command=self.refresh_command).pack(anchor="w", pady=2)
            ttk.Checkbutton(toggles, text="Show FPS counter overlay", variable=self.show_fps_var,
                            style="Card.TCheckbutton", command=self.refresh_command).pack(anchor="w", pady=2)

            # Tab 2: Audio
            tab_audio = ttk.Frame(tabs, style="Card.TFrame", padding=(12, 14))
            tab_audio.columnconfigure(1, weight=1)
            tabs.add(tab_audio, text="  Audio  ")

            self._vol_labels: dict[str, ttk.Label] = {}
            audio_rows = [
                ("Master Volume", "master", self.vol_master_var),
                ("Music Volume", "music", self.vol_music_var),
                ("SFX Volume", "sfx", self.vol_sfx_var),
                ("Voice Volume", "voice", self.vol_voice_var),
            ]
            for idx, (label_text, key, var) in enumerate(audio_rows):
                ttk.Label(tab_audio, text=label_text, style="Card.TLabel").grid(row=idx, column=0, sticky="w", pady=8)
                scale = ttk.Scale(tab_audio, from_=0, to=100, orient="horizontal", variable=var,
                                  style="Card.Horizontal.TScale", command=lambda _v, k=key: self._on_volume_change(k))
                scale.grid(row=idx, column=1, sticky="ew", padx=(12, 10), pady=8)
                pct = ttk.Label(tab_audio, text="100%", style="CardMuted.TLabel", width=5, anchor="e")
                pct.grid(row=idx, column=2, sticky="e", pady=8)
                self._vol_labels[key] = pct

            ttk.Button(tab_audio, text="Reset Audio to 100%", style="Ghost.TButton",
                       command=self.reset_audio).grid(row=len(audio_rows), column=1, sticky="w", padx=(12, 0), pady=(10, 0))

            # Tab 3: Profile & Engine
            tab_adv = ttk.Frame(tabs, style="Card.TFrame", padding=(12, 14))
            tab_adv.columnconfigure(1, weight=1)
            tabs.add(tab_adv, text="  Profile & Engine  ")

            ar = 0
            ttk.Checkbutton(tab_adv, text="Remember this game & settings in xoreos.conf", variable=self.remember_var,
                            style="Card.TCheckbutton", command=self.refresh_command).grid(row=ar, column=0, columnspan=3, sticky="w", pady=(0, 8))

            ar += 1
            ttk.Label(tab_adv, text="Profile Name", style="Card.TLabel").grid(row=ar, column=0, sticky="w", pady=6)
            self.name_entry = ttk.Entry(tab_adv, textvariable=self.name_var)
            self.name_entry.grid(row=ar, column=1, columnspan=2, sticky="ew", padx=(10, 0), pady=6)

            ar += 1
            ttk.Label(tab_adv, text="Engine Build", style="Card.TLabel").grid(row=ar, column=0, sticky="w", pady=6)
            self.engine_combo = ttk.Combobox(tab_adv, textvariable=self.engine_combo_var, state="readonly")
            self.engine_combo.grid(row=ar, column=1, sticky="ew", padx=(10, 6), pady=6)
            self.engine_combo.bind("<<ComboboxSelected>>", self.on_engine_combo_select)
            ttk.Button(tab_adv, text="Browse…", command=self.choose_engine).grid(row=ar, column=2, pady=6)

            ar += 1
            ttk.Label(tab_adv, text="Extra Arguments", style="Card.TLabel").grid(row=ar, column=0, sticky="w", pady=6)
            ttk.Entry(tab_adv, textvariable=self.extra_args_var).grid(row=ar, column=1, columnspan=2, sticky="ew", padx=(10, 0), pady=6)

            ar += 1
            ttk.Label(tab_adv, text="Launch Command", style="CardMuted.TLabel").grid(row=ar, column=0, sticky="w", pady=(10, 2))
            cmd_row = ttk.Frame(tab_adv, style="Card.TFrame")
            cmd_row.grid(row=ar + 1, column=0, columnspan=3, sticky="ew")
            cmd_row.columnconfigure(0, weight=1)
            ttk.Entry(cmd_row, textvariable=self.command_var, state="readonly", font=self.mono_font).grid(row=0, column=0, sticky="ew", padx=(0, 6))
            ttk.Button(cmd_row, text="Copy", style="Ghost.TButton", command=self.copy_command).grid(row=0, column=1)

            # === ACTION BAR (SAVE / STOP / PLAY) ===
            actions = ttk.Frame(panel, style="Card.TFrame")
            actions.grid(row=3, column=0, sticky="ew", pady=(14, 0))
            self.save_button = ttk.Button(actions, text="Save Settings", command=self.save_only)
            self.save_button.pack(side="left")
            self.output_button = ttk.Button(actions, text="Last Output", style="Ghost.TButton", command=self.open_last_output)
            self.output_button.pack(side="left", padx=(8, 0))

            self.launch_button = ttk.Button(actions, text="▶   PLAY", style="Play.TButton", command=self.launch)
            self.launch_button.pack(side="right")
            self.stop_button = ttk.Button(actions, text="■  Stop", style="Stop.TButton", command=self.stop_engine)

            # === FOOTER STATUS BAR ===
            footer = ttk.Frame(self.root, padding=(16, 4, 16, 10))
            footer.grid(row=2, column=0, sticky="ew")
            footer.columnconfigure(0, weight=1)
            ttk.Label(footer, textvariable=self.status_var, style="Muted.TLabel").grid(row=0, column=0, sticky="w")
            ttk.Label(footer, text="F5 Rescan  ·  Ctrl+S Save  ·  Ctrl+Enter Play", style="Muted.TLabel").grid(row=0, column=1, sticky="e")

            # Reactive traces
            self.path_var.trace_add("write", lambda *_: self.schedule_check())
            for variable in (self.name_var, self.resolution_var, self.fsaa_var, self.texpack_var, self.extra_args_var):
                variable.trace_add("write", lambda *_: self.refresh_command())

            def rewrap(event: tk.Event) -> None:
                width = max(240, event.width - 70)
                for label in (self.check_summary, self.details):
                    label.configure(wraplength=width)
            panel.bind("<Configure>", rewrap)

        def _bind_shortcuts(self) -> None:
            self.root.bind("<F5>", lambda _e: self.rescan(select_path=self.path_var.get()))
            self.root.bind("<Control-o>", lambda _e: self.browse())
            self.root.bind("<Control-s>", lambda _e: self.save_only() if self.check.launchable else None)
            self.root.bind("<Control-Return>", lambda _e: self.launch() if self.check.launchable else None)

        def _on_volume_change(self, key: str) -> None:
            mapping = {
                "master": self.vol_master_var,
                "music": self.vol_music_var,
                "sfx": self.vol_sfx_var,
                "voice": self.vol_voice_var,
            }
            val = int(round(mapping[key].get()))
            self._vol_labels[key].configure(text=f"{val}%")
            self.refresh_command()

        def reset_audio(self) -> None:
            for key, var in (("master", self.vol_master_var), ("music", self.vol_music_var),
                             ("sfx", self.vol_sfx_var), ("voice", self.vol_voice_var)):
                var.set(100.0)
                self._vol_labels[key].configure(text="100%")
            self.refresh_command()

        # -- Games --

        def rescan(self, select_path: str = "") -> None:
            self.status_var.set("Scanning for game installations…")
            self.root.update_idletasks()
            self.targets = read_targets(config_path())
            self.installs = find_installs(self.targets)
            self.tree.delete(*self.tree.get_children())
            selected = None
            for index, install in enumerate(self.installs):
                check = check_game_folder(install.path)
                game = GAMES_BY_KEY.get(check.game)
                label = game.short if game else install.name
                source = f"Saved · {install.target}" if install.target else install.source
                row_tag = "even" if index % 2 == 0 else "odd"
                self.tree.insert("", "end", iid=str(index),
                                 values=(STATE_MARKS[check.state], label, source, display_path(install.path)),
                                 tags=(row_tag,))
                if selected is None and select_path and same_path(install.path, select_path):
                    selected = str(index)
            if self.installs:
                self.empty_label.grid_forget()
            else:
                self.empty_label.grid(row=1, column=0, columnspan=2)
            self.refresh_engine()
            if selected is None and self.installs:
                selected = "0"
            if selected is not None:
                self.tree.selection_set(selected)
                self.tree.see(selected)
            elif select_path:
                self.load_folder(select_path)
            else:
                self.load_folder("")
            saved = sum(1 for install in self.installs if install.target)
            found = len(self.installs) - saved
            self.lib_count_label.configure(text=f"{len(self.installs)} install{'s' if len(self.installs) != 1 else ''}")
            self.status_var.set(f"Ready — {saved} saved, {found} detected on this computer." if self.installs else "No games found in Steam/GOG folders. Click “+ Add Folder” to browse.")

        def on_select(self, _event: object = None) -> None:
            selection = self.tree.selection()
            if not selection:
                return
            install = self.installs[int(selection[0])]
            if install.target:
                target = next((t for t in self.targets if t.name == install.target), None)
                values = target.values if target else {}
                self.selected_target = install.target
                self.name_var.set(install.target)
                self.mode_var.set("fullscreen" if parse_bool_config(values.get("fullscreen", "")) else "windowed")
                if values.get("width") and values.get("height"):
                    self.resolution_var.set(f"{values['width']}x{values['height']}")
                else:
                    self.resolution_var.set(self.res_options[0])
                self.skip_videos_var.set(parse_bool_config(values.get("skipvideos", "")))
                self.vsync_var.set(parse_bool_config(values.get("vsync", ""), default=True))
                self.show_fps_var.set(parse_bool_config(values.get("showfps", "")))

                fsaa_val = parse_int_config(values.get("fsaa", "0"), 0)
                fsaa_label = next((lbl for lbl, num in FSAA_CHOICES if num == fsaa_val), FSAA_CHOICES[0][0])
                self.fsaa_var.set(fsaa_label)

                tp_val = parse_int_config(values.get("texturepack", "2"), 2)
                tp_label = next((lbl for lbl, num in TEXPACK_CHOICES if num == tp_val), TEXPACK_CHOICES[0][0])
                self.texpack_var.set(tp_label)

                for key, var, cfg_key in (
                    ("master", self.vol_master_var, "volume"),
                    ("music", self.vol_music_var, "volume_music"),
                    ("sfx", self.vol_sfx_var, "volume_sfx"),
                    ("voice", self.vol_voice_var, "volume_voice"),
                ):
                    pct = round(parse_float_config(values.get(cfg_key, "1.0"), 1.0) * 100.0)
                    var.set(pct)
                    self._vol_labels[key].configure(text=f"{int(pct)}%")

                self.remember_var.set(True)
            else:
                self.selected_target = ""
                self.name_var.set("")
            self.path_var.set(install.path)
            self.run_check()

        def load_folder(self, folder: str) -> None:
            self.selected_target = ""
            self.name_var.set("")
            self.path_var.set(folder)
            self.run_check()

        def browse(self) -> None:
            start = self.path_var.get().strip() or str(Path.home())
            folder = filedialog.askdirectory(
                title="Choose the folder where the game is installed",
                initialdir=start if Path(start).is_dir() else str(Path.home()),
                mustexist=True,
            )
            if folder:
                self.tree.selection_remove(*self.tree.selection())
                self.load_folder(str(Path(folder)))

        def use_suggestion(self) -> None:
            if self.check.suggestion:
                self.load_folder(self.check.suggestion)

        def forget(self) -> None:
            name = self.selected_target
            if not name:
                return
            if not messagebox.askyesno("Forget saved game", f"Remove “{name}” from xoreos.conf?\n\nThe game itself and its saved games are not touched.", parent=self.root):
                return
            try:
                remove_target(config_path(), name)
            except OSError as exc:
                messagebox.showerror("Couldn't update xoreos.conf", str(exc), parent=self.root)
                return
            self.rescan(select_path=self.path_var.get())
            self.status_var.set(f"Removed saved profile “{name}”.")

        # -- Checking --

        def schedule_check(self) -> None:
            if self.validate_job:
                self.root.after_cancel(self.validate_job)
            self.validate_job = self.root.after(250, self.run_check)

        def run_check(self) -> None:
            self.validate_job = None
            folder = self.path_var.get().strip()
            if self.selected_target:
                target = next((t for t in self.targets if t.name == self.selected_target), None)
                if not target or not same_path(target.path, folder):
                    self.selected_target = ""
                    self.name_var.set("")
            self.check = check_game_folder(folder)
            if self.check.launchable and not self.name_var.get().strip():
                self.name_var.set(suggest_target_name(self.check.game, folder, self.targets))
            self.check_title_var.set(f"{STATE_MARKS[self.check.state]}  {self.check.title}")
            self.check_title.configure(style=f"{self.check.state.capitalize()}.TLabel")
            self.banner_stripe.configure(bg=THEME[self.check.state])
            self.check_summary_var.set(self.check.summary)
            self.details.configure(text="\n".join(self.check.details))
            if self.check.suggestion:
                self.suggest_button.configure(text=f"Use {Path(self.check.suggestion).name}")
                self.suggest_button.grid()
            else:
                self.suggest_button.grid_remove()
            self.forget_button.state(["!disabled"] if self.selected_target else ["disabled"])
            self.open_game_dir_btn.state(["!disabled"] if folder and Path(folder).is_dir() else ["disabled"])
            self.launch_button.state(["!disabled"] if self.check.launchable else ["disabled"])
            self.save_button.state(["!disabled"] if self.check.launchable else ["disabled"])
            self.refresh_command()

        def refresh_engine(self) -> None:
            self.available_engines = find_engines(repo_root)
            self.engine = choose_engine(repo_root, self.settings)
            if self.engine and not any(same_path(str(self.engine), str(p)) for p in self.available_engines):
                self.available_engines.insert(0, self.engine)

            self.engine_choices = {}
            labels: list[str] = []
            for eng in self.available_engines:
                label = describe_engine(eng)
                if label in self.engine_choices:
                    label = f"{label} [{display_path(eng)}]"
                self.engine_choices[label] = eng
                labels.append(label)

            self.engine_combo.configure(values=labels)
            if self.engine:
                selected_label = next((lbl for lbl, path in self.engine_choices.items() if same_path(str(path), str(self.engine))), describe_engine(self.engine))
                self.engine_combo_var.set(selected_label)
                self.engine_pill_var.set(f"●  {describe_engine(self.engine)}")
                self.engine_pill.configure(style="PillReady.TLabel")
            else:
                self.engine_combo_var.set("No xoreos binary found")
                self.engine_pill_var.set("●  Engine Not Built")
                self.engine_pill.configure(style="PillMissing.TLabel")

        def on_engine_combo_select(self, _event: object = None) -> None:
            chosen = self.engine_choices.get(self.engine_combo_var.get())
            if chosen:
                self.settings["engine"] = str(chosen)
                save_settings(self.settings)
                self.refresh_engine()
                self.refresh_command()

        def _selected_fsaa(self) -> int:
            return next((num for lbl, num in FSAA_CHOICES if lbl == self.fsaa_var.get()), 0)

        def _selected_texpack(self) -> int:
            return next((num for lbl, num in TEXPACK_CHOICES if lbl == self.texpack_var.get()), 2)

        def options(self) -> LaunchOptions:
            width, height = parse_resolution(self.resolution_var.get())
            vm = round(self.vol_master_var.get() / 100.0, 2)
            vmu = round(self.vol_music_var.get() / 100.0, 2)
            vs = round(self.vol_sfx_var.get() / 100.0, 2)
            vv = round(self.vol_voice_var.get() / 100.0, 2)
            return LaunchOptions(
                width=width,
                height=height,
                fullscreen=(self.mode_var.get() == "fullscreen"),
                skip_videos=self.skip_videos_var.get(),
                vsync=self.vsync_var.get(),
                fsaa=self._selected_fsaa(),
                texture_pack=self._selected_texpack(),
                show_fps=self.show_fps_var.get(),
                volume=None if vm >= 0.995 else vm,
                volume_music=None if vmu >= 0.995 else vmu,
                volume_sfx=None if vs >= 0.995 else vs,
                volume_voice=None if vv >= 0.995 else vv,
                extra_args=self.extra_args_var.get().strip(),
            )

        def target_values(self) -> dict[str, str]:
            options = self.options()
            game = GAMES_BY_KEY.get(self.check.game)
            values = {"path": Path(self.path_var.get().strip()).expanduser().resolve().as_posix()}
            if game:
                values["description"] = game.label
            values.update({
                "width": str(options.width),
                "height": str(options.height),
                "fullscreen": "true" if options.fullscreen else "false",
                "skipvideos": "true" if options.skip_videos else "false",
                "vsync": "true" if options.vsync else "false",
                "fsaa": str(options.fsaa),
                "texturepack": str(options.texture_pack if options.texture_pack >= 0 else 2),
                "showfps": "true" if options.show_fps else "false",
                "volume": f"{self.vol_master_var.get() / 100.0:.2f}",
                "volume_music": f"{self.vol_music_var.get() / 100.0:.2f}",
                "volume_sfx": f"{self.vol_sfx_var.get() / 100.0:.2f}",
                "volume_voice": f"{self.vol_voice_var.get() / 100.0:.2f}",
            })
            return values

        def refresh_command(self) -> None:
            self.name_entry.state(["!disabled"] if self.remember_var.get() else ["disabled"])
            try:
                engine = str(self.engine) if self.engine else "xoreos"
                opts = self.options()
                if self.remember_var.get():
                    command = build_command(engine, target=self.name_var.get().strip() or "<name>", options=opts)
                else:
                    command = build_command(engine, path=self.path_var.get().strip(), options=opts, remember=False)
                self.command_var.set(quote_command(command))
            except ValueError as exc:
                self.command_var.set(str(exc))

        def copy_command(self) -> None:
            cmd = self.command_var.get().strip()
            if not cmd:
                return
            self.root.clipboard_clear()
            self.root.clipboard_append(cmd)
            self.status_var.set("Copied launch command to clipboard.")

        # -- Saving and launching --

        def save(self) -> str | None:
            """Save the selected game to xoreos.conf. Returns its name, or None."""
            name = self.name_var.get().strip()
            try:
                if not name:
                    raise ValueError("Enter a name to save the game under.")
                values = self.target_values()
                for target in self.targets:
                    if target.name.lower() == name.lower() and not same_path(target.path, values["path"]) and target.name != self.selected_target:
                        raise ValueError(f"“{target.name}” is already saved for a different folder:\n{target.path}\n\nPick another name.")
                old = next((t for t in self.targets if t.name == self.selected_target), None)
                if old and old.name.lower() != name.lower():
                    # Renamed: carry over what the game saved under the old name
                    values = {**old.values, **values}
                    save_target(config_path(), name, values)
                    remove_target(config_path(), old.name)
                else:
                    save_target(config_path(), name, values)
            except (ValueError, OSError) as exc:
                messagebox.showerror("Couldn't save the game", str(exc), parent=self.root)
                return None
            self.settings["extra_args"] = self.extra_args_var.get().strip()
            save_settings(self.settings)
            self.rescan(select_path=self.path_var.get())
            return name

        def save_only(self) -> None:
            if self.save():
                self.status_var.set(f"Saved settings to {display_path(config_path())}.")

        def launch(self) -> None:
            if not self.check.launchable:
                return
            if not self.engine:
                messagebox.showerror("xoreos isn't built yet", "The launcher couldn't find the xoreos program.\n\n" + build_instructions()
                                     + "\n\nIf you built it somewhere else, choose it under Profile & Engine.", parent=self.root)
                return
            if self.process and self.process.poll() is None:
                if not messagebox.askyesno("Already running", "xoreos is already running. Start another copy?", parent=self.root):
                    return
            if self.check.state == "warning":
                if not messagebox.askyesno("Some game files are missing", self.check.summary + "\n\nStart anyway?", icon="warning", parent=self.root):
                    return
            try:
                opts = self.options()
                if self.remember_var.get():
                    name = self.save()
                    if not name:
                        return
                    command = build_command(str(self.engine), target=name, options=opts)
                else:
                    command = build_command(str(self.engine), path=self.path_var.get().strip(), options=opts, remember=False)
            except ValueError as exc:
                messagebox.showerror("Can't start the game", str(exc), parent=self.root)
                return
            self.start(command)

        def start(self, command: list[str]) -> None:
            self.settings["last_path"] = self.path_var.get().strip()
            self.settings["extra_args"] = self.extra_args_var.get().strip()
            save_settings(self.settings)
            env = os.environ.copy()
            dll_dirs = runtime_dll_dirs(repo_root, Path(command[0]))
            if dll_dirs:
                env["PATH"] = os.pathsep.join(str(path) for path in dll_dirs) + os.pathsep + env.get("PATH", "")
            try:
                run_output_path().parent.mkdir(parents=True, exist_ok=True)
                self.process_output = open(run_output_path(), "w", encoding="utf-8", errors="replace")
                self.process_output.write("Command: " + quote_command(command) + "\n\n")
                self.process_output.flush()
                flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
                self.process = subprocess.Popen(
                    command,
                    cwd=str(Path(command[0]).parent),
                    env=env,
                    stdin=subprocess.DEVNULL,
                    stdout=self.process_output,
                    stderr=subprocess.STDOUT,
                    creationflags=flags,
                )
            except OSError as exc:
                messagebox.showerror("Couldn't start xoreos", f"{exc}\n\nProgram: {command[0]}", parent=self.root)
                self.status_var.set("Couldn't start xoreos.")
                return
            self.launch_button.configure(text="Running…")
            self.stop_button.pack(side="right", padx=(0, 8))
            self.status_var.set("Astryx is running — output saved to " + display_path(run_output_path()))
            self.root.after(500, self.watch)

        def stop_engine(self) -> None:
            if not self.process or self.process.poll() is not None:
                return
            try:
                self.process.terminate()
                self.status_var.set("Stopping xoreos…")
            except OSError:
                pass

        def watch(self) -> None:
            if not self.process:
                return
            code = self.process.poll()
            if code is None:
                self.root.after(500, self.watch)
                return
            if self.process_output:
                self.process_output.close()
                self.process_output = None
            self.process = None
            self.launch_button.configure(text="▶   PLAY")
            self.stop_button.pack_forget()
            if code == 0:
                self.status_var.set("Astryx closed cleanly.")
                return
            try:
                output = run_output_path().read_text(encoding="utf-8", errors="replace")
            except OSError:
                output = ""
            excerpt = error_excerpt(output.split("\n\n", 1)[-1]) or "(xoreos printed nothing.)"
            self.status_var.set(f"Astryx stopped with an error (exit code {code}).")
            self.show_failure(code, excerpt)

        def show_failure(self, code: int, excerpt: str) -> None:
            dialog = tk.Toplevel(self.root)
            dialog.title("Astryx stopped with an error")
            dialog.configure(bg=THEME["bg"])
            dialog.transient(self.root)
            dialog.columnconfigure(0, weight=1)
            dialog.rowconfigure(1, weight=1)
            _enable_windows_dark_titlebar(dialog)

            ttk.Label(dialog, text=f"✖  xoreos exited with code {code}", foreground=THEME["error"],
                      font=self.section_font, padding=(16, 14, 16, 6)).grid(row=0, column=0, sticky="w")

            text = tk.Text(
                dialog,
                height=min(14, sum(len(line) // 88 + 1 for line in excerpt.splitlines()) + 1),
                width=92,
                wrap="word",
                bg=THEME["input"],
                fg=THEME["text"],
                insertbackground=THEME["text"],
                relief="flat",
                highlightthickness=1,
                highlightbackground=THEME["border"],
                font=self.mono_font,
                padx=10,
                pady=8,
            )
            text.insert("1.0", excerpt)
            text.configure(state="disabled")
            text.grid(row=1, column=0, sticky="nsew", padx=16)

            ttk.Label(
                dialog,
                text=(
                    "Full output: " + display_path(run_output_path()) + "\n"
                    "Engine log:  " + display_path(engine_log_path())
                ),
                style="Muted.TLabel",
                padding=(16, 8),
                justify="left",
            ).grid(row=2, column=0, sticky="w")

            buttons = ttk.Frame(dialog, padding=(16, 4, 16, 14))
            buttons.grid(row=3, column=0, sticky="e")

            def copy_err() -> None:
                dialog.clipboard_clear()
                dialog.clipboard_append(excerpt)

            ttk.Button(buttons, text="Copy Error", command=copy_err).pack(side="left")
            ttk.Button(buttons, text="Open Full Output", command=lambda: self.open_file(run_output_path())).pack(side="left", padx=(6, 0))
            ttk.Button(buttons, text="Close", command=dialog.destroy).pack(side="left", padx=(6, 0))
            dialog.bind("<Escape>", lambda _event: dialog.destroy())

        def on_close(self) -> None:
            try:
                self.settings["window_geometry"] = self.root.geometry()
                self.settings["extra_args"] = self.extra_args_var.get().strip()
                save_settings(self.settings)
            except Exception:
                pass
            self.root.destroy()

        # -- Files and folders --

        def choose_engine(self) -> None:
            pattern = [("xoreos", "xoreos.exe"), ("All files", "*.*")] if os.name == "nt" else [("All files", "*")]
            chosen = filedialog.askopenfilename(title="Choose the xoreos program", filetypes=pattern, parent=self.root)
            if not chosen:
                return
            self.settings["engine"] = chosen
            save_settings(self.settings)
            self.refresh_engine()
            self.refresh_command()

        def open_selected_game_folder(self) -> None:
            folder = self.path_var.get().strip()
            if folder and Path(folder).is_dir():
                self.open_file(Path(folder))

        def open_saves(self) -> None:
            saves = find_saves_dir(self.path_var.get())
            if saves and saves.exists():
                self.open_file(saves)
            elif saves:
                self.open_folder(saves)
            else:
                messagebox.showinfo("No game selected", "Select a KotOR installation first to open its saves folder.", parent=self.root)

        def open_last_output(self) -> None:
            if run_output_path().exists():
                self.open_file(run_output_path())
            else:
                messagebox.showinfo("No run output yet", f"Launch the game once to generate:\n{run_output_path()}", parent=self.root)

        def open_log(self) -> None:
            for path in [engine_log_path(), run_output_path()]:
                if path.exists():
                    self.open_file(path)
                    return
            messagebox.showinfo("No log yet", f"xoreos hasn't written a log yet. It will be here:\n{engine_log_path()}", parent=self.root)

        def open_folder(self, folder: Path) -> None:
            try:
                folder.mkdir(parents=True, exist_ok=True)
            except OSError:
                pass
            self.open_file(folder)

        def open_file(self, path: Path) -> None:
            try:
                if os.name == "nt":
                    os.startfile(str(path))  # type: ignore[attr-defined]
                elif sys.platform == "darwin":
                    subprocess.Popen(["open", str(path)])
                else:
                    subprocess.Popen(["xdg-open", str(path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            except OSError as exc:
                messagebox.showerror("Couldn't open it", f"{exc}\n\n{path}", parent=self.root)

    try:
        root = tk.Tk()
    except tk.TclError as exc:
        print(f"The launcher window can't open: {exc}", file=sys.stderr)
        print("Without a display, use: scripts/xoreos_launcher_gui.py --list, or scripts/run_xoreos_linux.sh", file=sys.stderr)
        return 1
    LauncherWindow(root)
    root.mainloop()
    return 0


def missing_tk_message() -> str:
    lines = ["The launcher window needs Python's Tk support (tkinter), which isn't installed."]
    if os.name == "nt":
        lines.append("Reinstall Python from python.org and keep \"tcl/tk and IDLE\" ticked.")
    elif sys.platform == "darwin":
        lines.append("Install it with: brew install python-tk")
    else:
        lines.append("Install it with one of:")
        lines.append("  sudo apt install python3-tk      (Debian, Ubuntu)")
        lines.append("  sudo dnf install python3-tkinter (Fedora)")
        lines.append("  sudo pacman -S tk                (Arch)")
        lines.append("Or start the game from the terminal: scripts/run_xoreos_linux.sh")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Find, check, configure and start games with Astryx / xoreos.")
    parser.add_argument("--list", action="store_true", help="print the engine, config file and game installs found, then exit")
    parser.add_argument("--check", metavar="FOLDER", help="check whether FOLDER is a game install xoreos can start")
    args = parser.parse_args(argv)
    repo_root = Path(__file__).resolve().parent.parent

    if args.check is not None:
        return print_check(args.check)
    if args.list:
        return print_list(repo_root)
    try:
        import tkinter  # noqa: F401
    except ImportError:
        print(missing_tk_message(), file=sys.stderr)
        return 1
    return run_window(repo_root)


if __name__ == "__main__":
    sys.exit(main())
