#!/usr/bin/env python3
import sys
import os
import pty
import select
import subprocess
import shutil
import re
import random
import time
import threading
import urllib.request
import tempfile
import fcntl
import termios
import struct

VERSION = "2.1.3"
GITHUB_RAW_URL = "https://raw.githubusercontent.com/lunaylancat/cats/main/cats"
GITHUB_REPO_URL = "https://github.com/lunaylancat/cats"

# ANSI Colors
CYAN = "\033[96m"
BRIGHT_CYAN = "\033[38;2;37;186;235m"
BLUE = "\033[94m"
GREEN = "\033[92m"
YELLOW = "\033[93m"
MAGENTA = "\033[95m"
RED = "\033[91m"
WHITE = "\033[97m"
BOLD = "\033[1m"
DIM = "\033[2m"
RESET = "\033[0m"

ANSI_ESCAPE = re.compile(r'\x1B(?:[@-Z\\-_]|\[[0-?]*[ -/]*[@-~])')

MEOWS = [
    "Meow!",
    "Mrrp~",
    "Purrrr...",
    "Mew!",
    "Nya~",
    "Mrow? *purr*",
    "Blep! :P"
]

CAT_ARTS = [
    f"""{BRIGHT_CYAN}
       /\\_/\\   
      ( o.o )  < {{meow}}
       > ^ <   
      /  _  \\  
     (__/ \\__){RESET}""",
    f"""{BRIGHT_CYAN}
      |\\      _,,,---,,_
      /,`.-'`'    -.  ;-;;,_   < {{meow}}
     |,4-  ) )-,_..;\\ (  `'-'
    '---''(_/--'  `-'\\_){RESET}""",
    f"""{BRIGHT_CYAN}
        /\\_/\\     /\\
       ( ^.^ )   / /  < {{meow}}
        (")(")__/ /{RESET}""",
    f"""{BRIGHT_CYAN}
       /\\_____/\\
      /  o   o  \\  < {{meow}}
     ( ==  ^  == )
      )         (
     (           )
    ( (  )   (  ) )
   (__(__)___(__)__){RESET}""",
    f"""{BRIGHT_CYAN}
      /\\_/\\  
     ( -.- ) zZ  < {{meow}}
      > ~ <  {RESET}"""
]


def detect_environment():
    os_id = ""
    id_like = ""
    if os.path.exists("/etc/os-release"):
        try:
            with open("/etc/os-release", "r", encoding="utf-8") as f:
                for line in f:
                    line = line.strip()
                    if line.startswith("ID="):
                        os_id = line.split("=", 1)[1].strip('"').strip("'").lower()
                    elif line.startswith("ID_LIKE="):
                        id_like = line.split("=", 1)[1].strip('"').strip("'").lower()
        except OSError:
            pass

    native = "unknown"
    label_distro = os_id or "linux"

    if os_id == "arch" or "arch" in id_like or shutil.which("pacman"):
        native = "arch"
        label_distro = os_id if os_id in ("arch", "endeavouros", "manjaro", "cachyos", "garuda") else "arch"
    elif os_id in ("debian", "ubuntu", "linuxmint", "pop", "kali", "raspbian") or "debian" in id_like or "ubuntu" in id_like or shutil.which("apt-get"):
        native = "debian"
        label_distro = os_id or "debian"
    elif os_id in ("fedora", "rhel", "centos", "rocky", "almalinux", "nobara") or "fedora" in id_like or "rhel" in id_like or shutil.which("dnf"):
        native = "fedora"
        label_distro = os_id or "fedora"
    elif "suse" in os_id or "suse" in id_like or shutil.which("zypper"):
        native = "suse"
        label_distro = "opensuse"
    elif os_id == "alpine" or shutil.which("apk"):
        native = "alpine"
        label_distro = "alpine"
    elif os_id == "void" or shutil.which("xbps-install"):
        native = "void"
        label_distro = "void"
    elif os_id == "gentoo" or shutil.which("emerge"):
        native = "gentoo"
        label_distro = "gentoo"
    elif os_id == "nixos" or shutil.which("nix"):
        native = "nix"
        label_distro = "nixos"

    backends = []
    if native == "arch":
        backends.append("pacman")
        if shutil.which("yay"):
            backends.append("yay")
        elif shutil.which("paru"):
            backends.append("paru")
    elif native == "debian":
        backends.append("apt")
    elif native == "fedora":
        backends.append("dnf" if shutil.which("dnf") else "yum")
    elif native == "suse":
        backends.append("zypper")
    elif native == "alpine":
        backends.append("apk")
    elif native == "void":
        backends.append("xbps")
    elif native == "gentoo":
        backends.append("emerge")
    elif native == "nix":
        backends.append("nix")

    extras = []
    if shutil.which("flatpak"):
        extras.append("flatpak")
    if shutil.which("snap"):
        extras.append("snap")
    if shutil.which("brew"):
        extras.append("brew")

    return {
        "native": native,
        "label": f"for {label_distro}",
        "backends": backends,
        "extras": extras,
        "all": backends + extras
    }


ENV_INFO = detect_environment()


def divider(char="─", length=64, color=DIM):
    print(f"{color}{char * length}{RESET}")


def print_banner():
    art = random.choice(CAT_ARTS).format(meow=random.choice(MEOWS))
    print(art)
    active_str = ", ".join(ENV_INFO["all"]) if ENV_INFO["all"] else "none"
    print(f"  {BOLD}{WHITE}cats{RESET} {BRIGHT_CYAN}v{VERSION}{RESET} {MAGENTA}{BOLD}{ENV_INFO['label']}{RESET} {DIM}│{RESET} {DIM}Clever Alternative Terminal Search{RESET}")
    print(f"  {DIM}Active claws:{RESET} {BRIGHT_CYAN}{active_str}{RESET}")
    print(f"  {DIM}About:{RESET}        {WHITE}Lunay Lancat{RESET} {DIM}│{RESET} {BRIGHT_CYAN}https://lunay.lancat.de{RESET}")
    divider("═", 64, BRIGHT_CYAN)


# =====================================================================
# SELF-UPDATE CHECK & UPDATER
# =====================================================================

def parse_version(ver_str):
    parts = re.findall(r"\d+", ver_str)
    return tuple(int(p) for p in parts) if parts else (0,)


def fetch_remote_script(timeout=3.5):
    url = f"{GITHUB_RAW_URL}?t={int(time.time())}"
    req = urllib.request.Request(
        url,
        headers={
            "User-Agent": f"cats/{VERSION}",
            "Cache-Control": "no-cache, no-store, must-revalidate",
            "Pragma": "no-cache"
        }
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read().decode("utf-8", errors="replace")


def check_for_self_update():
    try:
        content = fetch_remote_script(timeout=3.5)
        match = re.search(r'^VERSION\s*=\s*["\']([^"\']+)["\']', content, re.MULTILINE)
        if match:
            remote_ver = match.group(1).strip()
            if parse_version(remote_ver) > parse_version(VERSION):
                divider("─", 64, YELLOW)
                print(f"  {YELLOW}🐱 Meow! A new version of {BOLD}cats{RESET}{YELLOW} is available ({DIM}v{VERSION}{RESET} {YELLOW}→ {BOLD}{GREEN}v{remote_ver}{RESET}{YELLOW})!{RESET}")
                print(f"  {DIM}Run {RESET}{BRIGHT_CYAN}{BOLD}cats update{RESET}{DIM} to fetch the latest version from GitHub.{RESET}")
                divider("─", 64, YELLOW)
    except Exception:
        pass


def cmd_self_update():
    print()
    loader = CatTaskUI("Sniffing GitHub for the latest cats version")
    loader.start()
    try:
        remote_code = fetch_remote_script(timeout=8.0)
    except Exception as e:
        loader.stop()
        print(f"  {RED}😿 Hiss! Could not reach GitHub ({GITHUB_REPO_URL}): {e}{RESET}\n")
        return
    loader.stop()

    if not remote_code.startswith("#!/usr/bin/env python3") or "VERSION =" not in remote_code:
        print(f"  {RED}😿 Hiss! Downloaded file does not look like a valid cats script. Aborted.{RESET}\n")
        return

    match = re.search(r'^VERSION\s*=\s*["\']([^"\']+)["\']', remote_code, re.MULTILINE)
    remote_ver = match.group(1).strip() if match else "latest"

    target_path = os.path.realpath(__file__)
    divider("═", 64, BRIGHT_CYAN)
    print(f"  {BRIGHT_CYAN}🐱 Purrrr~ Updating {BOLD}cats{RESET}{BRIGHT_CYAN} ({DIM}v{VERSION}{RESET} {BRIGHT_CYAN}→ {BOLD}v{remote_ver}{RESET}{BRIGHT_CYAN})...{RESET}")
    divider("─", 64, DIM)

    tmp_path = None
    try:
        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write(remote_code)
            tmp_path = tmp.name

        os.chmod(tmp_path, 0o755)

        if os.access(target_path, os.W_OK):
            shutil.move(tmp_path, target_path)
            os.chmod(target_path, 0o755)
        else:
            if not ensure_sudo():
                print(f"  {RED}Hiss! Sudo permission is required to update {target_path}.{RESET}\n")
                return
            res = subprocess.run(["sudo", "install", "-m", "755", tmp_path, target_path])
            if res.returncode != 0:
                print(f"  {RED}😿 Hiss! Failed to replace {target_path}.{RESET}\n")
                return

        divider("═", 64, GREEN)
        print(f"  {GREEN}Purrrr~ {BOLD}cats{RESET}{GREEN} has been updated to {BOLD}v{remote_ver}{RESET}{GREEN}, meow! 🐾{RESET}\n")
    except Exception as e:
        print(f"  {RED}😿 Hiss! Self-update failed: {e}{RESET}\n")
    finally:
        if tmp_path and os.path.exists(tmp_path):
            try:
                os.remove(tmp_path)
            except OSError:
                pass


# =====================================================================
# UI & PROCESS EXECUTION
# =====================================================================

class CatTaskUI:
    def __init__(self, initial_status="Preparing paws"):
        self.status = initial_status
        self.detail = ""
        self.running = False
        self.paused = False
        self.thread = None
        self.lock = threading.Lock()
        self.paws = [
            f"{BRIGHT_CYAN}🐾 {DIM}· · · ·{RESET}",
            f"{DIM}· {BRIGHT_CYAN}🐾 {DIM}· · ·{RESET}",
            f"{DIM}· · {BRIGHT_CYAN}🐾 {DIM}· ·{RESET}",
            f"{DIM}· · · {BRIGHT_CYAN}🐾 {DIM}·{RESET}",
            f"{DIM}· · · · {BRIGHT_CYAN}🐾{RESET}",
            f"{DIM}· · · {BRIGHT_CYAN}🐾 {DIM}·{RESET}",
            f"{DIM}· · {BRIGHT_CYAN}🐾 {DIM}· ·{RESET}",
            f"{DIM}· {BRIGHT_CYAN}🐾 {DIM}· · ·{RESET}",
        ]

    def set_status(self, status, detail=""):
        with self.lock:
            self.status = status
            self.detail = detail

    def pause(self):
        with self.lock:
            self.paused = True
        sys.stdout.write("\r\033[2K")
        sys.stdout.flush()

    def resume(self):
        with self.lock:
            self.paused = False

    def _animate(self):
        idx = 0
        while self.running:
            with self.lock:
                paused = self.paused
                status = self.status
                detail = self.detail
            if not paused:
                paw = self.paws[idx % len(self.paws)]
                det_str = f" {DIM}({detail[:32]}){RESET}" if detail else ""
                sys.stdout.write(f"\r\033[2K  {paw}  {WHITE}{status}{RESET}{det_str}")
                sys.stdout.flush()
                idx += 1
            time.sleep(0.11)

    def start(self):
        self.running = True
        self.thread = threading.Thread(target=self._animate, daemon=True)
        self.thread.start()

    def stop(self):
        self.running = False
        if self.thread:
            self.thread.join()
        sys.stdout.write("\r\033[2K")
        sys.stdout.flush()


def detect_phase(clean_line, ui):
    low = clean_line.lower()
    if any(k in low for k in ["synchronisiere", "synchronizing", "hit:", "get:", "holen:", "ok:", "reading package lists", "paketlisten", "metadata", "metadaten", "fetch", "updating repositories"]):
        ui.set_status("Sniffing for fresh package lists...")
    elif any(k in low for k in ["widersprüchen", "conflicts", "resolving dependencies", "löse abhängigkeiten", "dependency tree", "abhängigkeitsbaum", "calculating"]):
        ui.set_status("Sorting dependencies in the basket...")
    elif "pkbuild" in low or ("überprüfe" in low and "source" in low) or ("checking" in low and "sources" in low):
        ui.set_status("Inspecting blueprint (PKGBUILD)...")
    elif any(k in low for k in ["lade", "downloading", "empfange", "retrieving", "cloning", "klone", "pulling"]):
        ui.set_status("Hunting files from the web...", clean_line.strip())
    elif any(k in low for k in ["entpacke", "extracting", "unpacking", "vorbereitung zum entpacken"]):
        ui.set_status("Unpacking the cardboard box...", clean_line.strip())
    elif any(k in low for k in ["starte build()", "starting build()", "compiling", "building", "cmake", "cargo", "make["]):
        ui.set_status("Crafting & compiling package...", "This may take a moment, purrr")
    elif any(k in low for k in ["starte package()", "starting package()", "erzeuge paket", "creating package"]):
        ui.set_status("Bundling up the finished package...")
    elif any(k in low for k in ["installiere", "installing", "aktualisiere", "upgrading", "setting up", "wird eingerichtet", "deploying"]):
        ui.set_status("Placing package into system basket...", clean_line.strip())
    elif any(k in low for k in ["entferne", "removing", "purging", "wird gelöscht", "erasing", "uninstalling"]):
        ui.set_status("Scratching package out of system...", clean_line.strip())
    elif any(k in low for k in ["post-transaction", "processing triggers", "trigger für", "scriptlet"]):
        ui.set_status("Running final grooming hooks...")


def is_prompt(clean_text):
    stripped = clean_text.strip()
    if not stripped:
        return False

    last_line = stripped.splitlines()[-1].strip()

    prompt_patterns = [
        r"\[[JjYy]/[Nn]\]\s*$",
        r"\([JjYy]/[Nn]\)\s*$",
        r"\[y/d/N\]\s*:?\s*$",
        r"\(default=.*\)\s*:?\s*$",
        r"^::\s*.*[?:]\s*$",
        r"^==>\s*.*[?:]\s*$",
        r"Passwort.*:\s*$",
        r"Password.*:\s*$",
        r"\[sudo\].*:\s*$",
        r"Auswahl.*:\s*$",
        r"Enter a selection.*:\s*$",
        r"Enter a number.*:\s*$",
        r"Gib eine Zahl ein.*:\s*$",
        r"Pakete zum bereinigen.*:\s*$",
        r"Packages to cleanBuild.*:\s*$",
        r"Diffs anzeigen.*:\s*$",
        r"Diffs to show.*:\s*$",
        r"Mit Installation fortfahren.*\?\s*$",
        r"Proceed with installation.*\?\s*$",
        r"Möchten Sie fortfahren.*\?\s*$",
        r"Do you want to continue.*\?\s*$",
        r"ersetzen\?\s*\[.*\]\s*$",
        r"Replace .*\?\s*\[.*\]\s*$",
        r"Import PGP key.*\?\s*\[.*\]\s*$",
        r"PGP-Schlüssel.*importieren\?\s*\[.*\]\s*$",
    ]
    return any(re.search(pat, last_line, re.IGNORECASE) for pat in prompt_patterns)


def _set_pty_size(fd):
    try:
        cols, rows = shutil.get_terminal_size((100, 30))
        winsize = struct.pack("HHHH", rows, cols, 0, 0)
        fcntl.ioctl(fd, termios.TIOCSWINSZ, winsize)
    except Exception:
        pass


def ensure_sudo():
    if os.geteuid() == 0:
        return True
    print(f"  {DIM}🔑 Checking claw permissions (sudo)...{RESET}")
    res = subprocess.run(["sudo", "-v"])
    return res.returncode == 0


def _sudo_keepalive(stop_event):
    if os.geteuid() == 0:
        return
    while not stop_event.wait(50):
        subprocess.run(["sudo", "-n", "-v"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def run_with_cat_ui(cmd, initial_status="Working in the background"):
    ui = CatTaskUI(initial_status)
    master_fd, slave_fd = pty.openpty()
    _set_pty_size(slave_fd)

    env = os.environ.copy()
    env["TERM"] = "xterm-256color"
    env["DEBIAN_FRONTEND"] = "noninteractive"
    env["LC_ALL"] = env.get("LC_ALL", "")

    proc = subprocess.Popen(
        cmd,
        stdin=slave_fd,
        stdout=slave_fd,
        stderr=slave_fd,
        env=env,
        start_new_session=True,
        close_fds=True
    )
    os.close(slave_fd)

    sudo_stop = threading.Event()
    sudo_thread = threading.Thread(target=_sudo_keepalive, args=(sudo_stop,), daemon=True)
    sudo_thread.start()

    ui.start()
    buffer = ""
    recent_lines = []
    last_prompt_handled = ""
    idle_ticks = 0

    try:
        while True:
            rlist, _, _ = select.select([master_fd], [], [], 0.15)
            if rlist:
                idle_ticks = 0
                try:
                    data = os.read(master_fd, 4096)
                except OSError:
                    break
                if not data:
                    break

                text = data.decode("utf-8", errors="replace")
                buffer += text

                while "\n" in buffer:
                    line, buffer = buffer.split("\n", 1)
                    clean_line = ANSI_ESCAPE.sub("", line).replace("\r", "").strip()
                    if clean_line:
                        recent_lines.append(clean_line)
                        if len(recent_lines) > 30:
                            recent_lines.pop(0)
                        detect_phase(clean_line, ui)

                        if is_prompt(clean_line) and clean_line != last_prompt_handled:
                            last_prompt_handled = clean_line
                            ui.pause()
                            context = "\n  ".join(recent_lines[-4:-1])
                            if context:
                                print(f"\n  {DIM}{context}{RESET}")
                            print(f"\n  {YELLOW}🐱 Meow! Confirmation required:{RESET}")
                            try:
                                user_reply = input(f"  {BOLD}{WHITE}{clean_line}{RESET} ")
                            except (KeyboardInterrupt, EOFError):
                                user_reply = "n"
                            os.write(master_fd, (user_reply + "\n").encode("utf-8"))
                            print()
                            ui.resume()

                clean_tail = ANSI_ESCAPE.sub("", buffer).replace("\r", "")
                if clean_tail.strip() and is_prompt(clean_tail) and clean_tail.strip() != last_prompt_handled:
                    question = clean_tail.strip()
                    last_prompt_handled = question
                    ui.pause()
                    context = "\n  ".join(recent_lines[-3:])
                    if context:
                        print(f"\n  {DIM}{context}{RESET}")
                    print(f"\n  {YELLOW}🐱 Meow! Confirmation required:{RESET}")
                    try:
                        user_reply = input(f"  {BOLD}{WHITE}{question}{RESET} ")
                    except (KeyboardInterrupt, EOFError):
                        user_reply = "n"
                    os.write(master_fd, (user_reply + "\n").encode("utf-8"))
                    buffer = ""
                    print()
                    ui.resume()
            else:
                idle_ticks += 1
                if idle_ticks == 8:
                    candidate = ANSI_ESCAPE.sub("", buffer).replace("\r", "").strip()
                    if not candidate and recent_lines:
                        candidate = recent_lines[-1]
                    if candidate and candidate != last_prompt_handled and (
                        candidate.endswith("?") or candidate.endswith(":") or "[" in candidate
                    ):
                        last_prompt_handled = candidate
                        ui.pause()
                        context = "\n  ".join(recent_lines[-4:])
                        print(f"\n  {YELLOW}🐱 Meow! Process is waiting for input:{RESET}")
                        if context:
                            print(f"  {DIM}{context}{RESET}")
                        try:
                            user_reply = input(f"  {BOLD}{WHITE}{candidate}{RESET} ")
                        except (KeyboardInterrupt, EOFError):
                            user_reply = ""
                        os.write(master_fd, (user_reply + "\n").encode("utf-8"))
                        buffer = ""
                        print()
                        ui.resume()

            if proc.poll() is not None:
                while True:
                    r, _, _ = select.select([master_fd], [], [], 0.05)
                    if not r:
                        break
                    try:
                        data = os.read(master_fd, 4096)
                        if not data:
                            break
                        for l in ANSI_ESCAPE.sub("", data.decode("utf-8", errors="replace")).splitlines():
                            if l.strip():
                                recent_lines.append(l.strip())
                    except OSError:
                        break
                break
    finally:
        sudo_stop.set()
        ui.stop()
        try:
            os.close(master_fd)
        except OSError:
            pass
        proc.wait()

    return proc.returncode, recent_lines


# =====================================================================
# SEARCH BACKENDS
# =====================================================================

def search_arch(query):
    results = []
    seen = set()

    try:
        pac_out = subprocess.check_output(["pacman", "-Ss", query], text=True, stderr=subprocess.DEVNULL)
        lines = pac_out.strip().split("\n")
        for i in range(0, len(lines), 2):
            if i + 1 < len(lines):
                header = lines[i].strip()
                desc = lines[i + 1].strip()
                match = re.match(r"^([^/]+)/(\S+)\s+(\S+)(.*)$", header)
                if match:
                    repo, name, ver, extra = match.groups()
                    installed = "[installed]" in extra or "[Installiert]" in extra
                    results.append({
                        "repo": repo,
                        "name": name,
                        "pkg_id": name,
                        "version": ver,
                        "desc": desc,
                        "installed": installed,
                        "source": "pacman"
                    })
                    seen.add(name)
    except subprocess.CalledProcessError:
        pass

    aur_helper = "yay" if shutil.which("yay") else ("paru" if shutil.which("paru") else None)
    if aur_helper:
        try:
            aur_out = subprocess.check_output([aur_helper, "-Ssa", query], text=True, stderr=subprocess.DEVNULL)
            lines = aur_out.strip().split("\n")
            for i in range(0, len(lines), 2):
                if i + 1 < len(lines):
                    header = lines[i].strip()
                    desc = lines[i + 1].strip()
                    match = re.match(r"^([^/]+)/(\S+)\s+(\S+)(.*)$", header)
                    if match:
                        repo, name, ver, extra = match.groups()
                        if name not in seen:
                            installed = "[installed]" in extra or "[Installiert]" in extra
                            results.append({
                                "repo": repo,
                                "name": name,
                                "pkg_id": name,
                                "version": ver,
                                "desc": desc,
                                "installed": installed,
                                "source": aur_helper
                            })
                            seen.add(name)
        except subprocess.CalledProcessError:
            pass

    return results


def search_debian(query):
    results = []
    try:
        apt_out = subprocess.check_output(["apt-cache", "search", query], text=True, stderr=subprocess.DEVNULL)
    except subprocess.CalledProcessError:
        return results

    raw_items = []
    for line in apt_out.strip().splitlines():
        if " - " in line:
            name, desc = line.split(" - ", 1)
            raw_items.append((name.strip(), desc.strip()))

    raw_items = raw_items[:45]
    if not raw_items:
        return results

    pkg_names = [name for name, _ in raw_items]
    installed_set = set()
    try:
        dpkg_out = subprocess.check_output(
            ["dpkg-query", "-W", "-f=${Package}\t${Status}\n"] + pkg_names,
            text=True,
            stderr=subprocess.DEVNULL
        )
        for line in dpkg_out.splitlines():
            parts = line.split("\t")
            if len(parts) == 2 and "install ok installed" in parts[1]:
                installed_set.add(parts[0])
    except subprocess.CalledProcessError:
        pass

    versions = {}
    try:
        policy_out = subprocess.check_output(["apt-cache", "policy"] + pkg_names, text=True, stderr=subprocess.DEVNULL)
        current_pkg = None
        for line in policy_out.splitlines():
            if not line.startswith(" ") and line.endswith(":"):
                current_pkg = line[:-1].strip()
            elif current_pkg and ("Candidate:" in line or "Installationskandidat:" in line):
                versions[current_pkg] = line.split(":", 1)[1].strip()
    except subprocess.CalledProcessError:
        pass

    for name, desc in raw_items:
        results.append({
            "repo": "apt",
            "name": name,
            "pkg_id": name,
            "version": versions.get(name, "?"),
            "desc": desc,
            "installed": name in installed_set,
            "source": "apt"
        })
    return results


def search_fedora(query):
    results = []
    tool = "dnf" if shutil.which("dnf") else "yum"
    installed_set = set()
    try:
        rpm_out = subprocess.check_output(["rpm", "-qa", "--qf", "%{NAME}\n"], text=True, stderr=subprocess.DEVNULL)
        installed_set = set(rpm_out.splitlines())
    except subprocess.CalledProcessError:
        pass

    try:
        out = subprocess.check_output([tool, "search", "-q", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            if " : " in line and not line.startswith("="):
                left, desc = line.split(" : ", 1)
                name = left.strip().rsplit(".", 1)[0]
                results.append({
                    "repo": tool,
                    "name": name,
                    "pkg_id": name,
                    "version": "repo",
                    "desc": desc.strip(),
                    "installed": name in installed_set,
                    "source": tool
                })
    except subprocess.CalledProcessError:
        pass
    return results[:45]


def search_suse(query):
    results = []
    try:
        out = subprocess.check_output(["zypper", "--non-interactive", "search", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            parts = [p.strip() for p in line.split("|")]
            if len(parts) >= 4 and parts[0] in ("i", "i+", "v", ""):
                installed = parts[0].startswith("i")
                name = parts[1]
                desc = parts[2]
                results.append({
                    "repo": "zypper",
                    "name": name,
                    "pkg_id": name,
                    "version": "repo",
                    "desc": desc,
                    "installed": installed,
                    "source": "zypper"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:45]


def search_alpine(query):
    results = []
    installed_set = set()
    try:
        inst = subprocess.check_output(["apk", "info"], text=True, stderr=subprocess.DEVNULL)
        installed_set = set(inst.splitlines())
    except subprocess.CalledProcessError:
        pass

    try:
        out = subprocess.check_output(["apk", "search", "-v", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            if " - " in line:
                pkg_full, desc = line.split(" - ", 1)
                m = re.match(r"^(.+?)-([0-9][^-]*-r[0-9]+)$", pkg_full.strip())
                name = m.group(1) if m else pkg_full.strip()
                ver = m.group(2) if m else "?"
                results.append({
                    "repo": "apk",
                    "name": name,
                    "pkg_id": name,
                    "version": ver,
                    "desc": desc.strip(),
                    "installed": name in installed_set,
                    "source": "apk"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:45]


def search_void(query):
    results = []
    try:
        out = subprocess.check_output(["xbps-query", "-Rs", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            m = re.match(r"^\[(.)\]\s+(\S+)\s+(.*)$", line.strip())
            if m:
                state, pkg_ver, desc = m.groups()
                name = pkg_ver.rsplit("-", 1)[0]
                ver = pkg_ver.rsplit("-", 1)[1] if "-" in pkg_ver else "?"
                results.append({
                    "repo": "xbps",
                    "name": name,
                    "pkg_id": name,
                    "version": ver,
                    "desc": desc.strip(),
                    "installed": state == "*",
                    "source": "xbps"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:45]


def search_gentoo(query):
    results = []
    try:
        out = subprocess.check_output(["emerge", "--search", query], text=True, stderr=subprocess.DEVNULL)
        blocks = out.split("\n*  ")
        for b in blocks[1:]:
            lines = b.splitlines()
            if not lines:
                continue
            pkg_id = lines[0].strip()
            name = pkg_id.split("/")[-1]
            ver = "?"
            desc = ""
            installed = False
            for l in lines[1:]:
                l = l.strip()
                if l.startswith("Latest version available:"):
                    ver = l.split(":", 1)[1].strip()
                elif l.startswith("Latest version installed:") and "[ Not Installed ]" not in l:
                    installed = True
                elif l.startswith("Description:"):
                    desc = l.split(":", 1)[1].strip()
            results.append({
                "repo": "portage",
                "name": name,
                "pkg_id": pkg_id,
                "version": ver,
                "desc": desc,
                "installed": installed,
                "source": "emerge"
            })
    except subprocess.CalledProcessError:
        pass
    return results[:30]


def search_nix(query):
    results = []
    try:
        out = subprocess.check_output(["nix", "search", "nixpkgs", query], text=True, stderr=subprocess.DEVNULL)
        lines = out.splitlines()
        for i in range(0, len(lines), 2):
            header = ANSI_ESCAPE.sub("", lines[i]).strip()
            desc = ANSI_ESCAPE.sub("", lines[i + 1]).strip() if i + 1 < len(lines) else ""
            if header.startswith("* "):
                parts = header[2:].split(" ")
                attr = parts[0]
                ver = parts[1].strip("()") if len(parts) > 1 else "nix"
                name = attr.split(".")[-1]
                results.append({
                    "repo": "nixpkgs",
                    "name": name,
                    "pkg_id": f"nixpkgs#{name}",
                    "version": ver,
                    "desc": desc,
                    "installed": False,
                    "source": "nix"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:35]


# --- UNIVERSAL EXTRAS (Flatpak, Snap, Brew) ---

def search_flatpak(query):
    results = []
    installed_ids = set()
    try:
        inst = subprocess.check_output(["flatpak", "list", "--app", "--columns=application"], text=True, stderr=subprocess.DEVNULL)
        installed_ids = set(inst.splitlines())
    except subprocess.CalledProcessError:
        pass

    try:
        out = subprocess.check_output(
            ["flatpak", "search", "--columns=name,description,application,version,remotes", query],
            text=True,
            stderr=subprocess.DEVNULL
        )
        for line in out.splitlines():
            parts = line.split("\t")
            if len(parts) >= 3:
                name = parts[0].strip()
                desc = parts[1].strip()
                app_id = parts[2].strip()
                ver = parts[3].strip() if len(parts) > 3 and parts[3].strip() else "flatpak"
                results.append({
                    "repo": "flatpak",
                    "name": f"{name} ({app_id})",
                    "pkg_id": app_id,
                    "version": ver,
                    "desc": desc,
                    "installed": app_id in installed_ids,
                    "source": "flatpak"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:25]


def search_snap(query):
    results = []
    installed_snaps = set()
    try:
        inst = subprocess.check_output(["snap", "list"], text=True, stderr=subprocess.DEVNULL)
        for line in inst.splitlines()[1:]:
            if line.split():
                installed_snaps.add(line.split()[0])
    except subprocess.CalledProcessError:
        pass

    try:
        out = subprocess.check_output(["snap", "find", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines()[1:]:
            parts = re.split(r"\s{2,}", line.strip())
            if len(parts) >= 5:
                name, ver, _, _, summary = parts[0], parts[1], parts[2], parts[3], parts[4]
                results.append({
                    "repo": "snap",
                    "name": name,
                    "pkg_id": name,
                    "version": ver,
                    "desc": summary,
                    "installed": name in installed_snaps,
                    "source": "snap"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:25]


def search_brew(query):
    results = []
    installed_brew = set()
    try:
        inst = subprocess.check_output(["brew", "list", "-1"], text=True, stderr=subprocess.DEVNULL)
        installed_brew = set(inst.splitlines())
    except subprocess.CalledProcessError:
        pass

    try:
        out = subprocess.check_output(["brew", "search", query], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            name = line.strip()
            if name and not name.startswith("==>"):
                results.append({
                    "repo": "brew",
                    "name": name,
                    "pkg_id": name,
                    "version": "brew",
                    "desc": "Homebrew Formula / Cask",
                    "installed": name in installed_brew,
                    "source": "brew"
                })
    except subprocess.CalledProcessError:
        pass
    return results[:25]


def search_all_sources(query):
    results = []
    native = ENV_INFO["native"]

    if native == "arch":
        results.extend(search_arch(query))
    elif native == "debian":
        results.extend(search_debian(query))
    elif native == "fedora":
        results.extend(search_fedora(query))
    elif native == "suse":
        results.extend(search_suse(query))
    elif native == "alpine":
        results.extend(search_alpine(query))
    elif native == "void":
        results.extend(search_void(query))
    elif native == "gentoo":
        results.extend(search_gentoo(query))
    elif native == "nix":
        results.extend(search_nix(query))

    if "flatpak" in ENV_INFO["extras"]:
        results.extend(search_flatpak(query))
    if "snap" in ENV_INFO["extras"]:
        results.extend(search_snap(query))
    if "brew" in ENV_INFO["extras"]:
        results.extend(search_brew(query))

    return results


# =====================================================================
# COMMANDS: SEARCH, REMOVE, UPDATE
# =====================================================================

def get_repo_color(repo):
    if repo in ("aur", "flatpak"):
        return MAGENTA
    elif repo in ("apt", "dnf", "yum", "zypper", "snap"):
        return YELLOW
    elif repo in ("brew", "nixpkgs", "portage", "apk", "xbps"):
        return BLUE
    return GREEN


def cmd_search(query):
    if not ENV_INFO["all"]:
        print(f"\n  {RED}😿 Hiss! No supported package manager found on this system.{RESET}\n")
        return

    print()
    sources_txt = " & ".join(ENV_INFO["all"])
    loader = CatTaskUI(f"Sniffing ({sources_txt}) for '{query}' *sniff sniff*")
    loader.start()
    results = search_all_sources(query)
    loader.stop()

    if not results:
        print(f"  {RED}😿 Hiss! No prey found for '{query}', meow.{RESET}\n")
        return

    divider("─", 64, BRIGHT_CYAN)
    print(f"  {BRIGHT_CYAN}🐱 Purrrr! Found {BOLD}{len(results)}{RESET}{BRIGHT_CYAN} treats for '{query}':{RESET}")
    divider("─", 64, BRIGHT_CYAN)

    for idx, pkg in enumerate(results, start=1):
        repo_color = get_repo_color(pkg["repo"])
        inst_tag = f" {BRIGHT_CYAN}✔ [In basket]{RESET}" if pkg["installed"] else ""
        print(f"  {BOLD}{YELLOW}{idx:>2}{RESET} {DIM}│{RESET} {repo_color}{pkg['repo']}{RESET}/{BOLD}{WHITE}{pkg['name']}{RESET} {DIM}({pkg['version']}){RESET}{inst_tag}")
        if pkg["desc"]:
            print(f"     {DIM}└─ {pkg['desc']}{RESET}")

    divider("─", 64, DIM)
    try:
        choice = input(f"  {BRIGHT_CYAN}🐾 Meow?{RESET} {BOLD}Which number should I catch?{RESET} {DIM}(0 / Enter = Sneak away):{RESET} ").strip()
    except (KeyboardInterrupt, EOFError):
        print(f"\n  {DIM}*darts under the sofa* Aborted, meow.{RESET}\n")
        return

    if not choice or choice == "0":
        print(f"  {DIM}Purr... curling back up to sleep. Exited.{RESET}\n")
        return

    if not choice.isdigit():
        print(f"  {RED}Hiss! That is not a valid number, meow.{RESET}\n")
        return

    num = int(choice)
    if 1 <= num <= len(results):
        selected = results[num - 1]
        pkg_id = selected["pkg_id"]
        src = selected["source"]
        print()

        needs_sudo = src not in ("yay", "paru", "flatpak", "brew", "nix")
        if needs_sudo and not ensure_sudo():
            print(f"  {RED}Hiss! Without sudo permission I cannot install anything.{RESET}\n")
            return

        divider("═", 64, BRIGHT_CYAN)
        print(f"  {BRIGHT_CYAN}🐱 Mrrp! Installing {BOLD}{selected['name']}{RESET}{BRIGHT_CYAN} via {src}...{RESET}")
        divider("─", 64, DIM)

        cmd_map = {
            "pacman": ["sudo", "pacman", "-S", "--noconfirm", pkg_id],
            "yay": ["yay", "-S", "--answerclean", "None", "--answerdiff", "None", pkg_id],
            "paru": ["paru", "-S", "--answerclean", "None", "--answerdiff", "None", pkg_id],
            "apt": ["sudo", "apt-get", "install", "-y", pkg_id],
            "dnf": ["sudo", "dnf", "install", "-y", pkg_id],
            "yum": ["sudo", "yum", "install", "-y", pkg_id],
            "zypper": ["sudo", "zypper", "--non-interactive", "install", pkg_id],
            "apk": ["sudo", "apk", "add", pkg_id],
            "xbps": ["sudo", "xbps-install", "-y", pkg_id],
            "emerge": ["sudo", "emerge", pkg_id],
            "nix": ["nix", "profile", "install", pkg_id],
            "flatpak": ["flatpak", "install", "-y", pkg_id],
            "snap": ["sudo", "snap", "install", pkg_id],
            "brew": ["brew", "install", pkg_id],
        }

        cmd = cmd_map[src]
        code, logs = run_with_cat_ui(cmd, f"Catching & installing {selected['name']}")
        divider("═", 64, GREEN if code == 0 else RED)
        if code == 0:
            print(f"  {GREEN}Purrrr~ {BOLD}{selected['name']}{RESET}{GREEN} is now cozy in your basket, meow! 🐾{RESET}\n")
        else:
            print(f"  {RED}😿 Hiss! Something went wrong while installing {selected['name']}:{RESET}")
            for err_line in logs[-6:]:
                print(f"     {DIM}{err_line}{RESET}")
            print()
    else:
        print(f"  {RED}Hiss! That number is not on the list.{RESET}\n")


def cmd_remove(pkg_name):
    print()
    native = ENV_INFO["native"]

    src = native
    if "flatpak" in ENV_INFO["extras"]:
        chk = subprocess.run(["flatpak", "info", pkg_name], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if chk.returncode == 0:
            src = "flatpak"
    if src == native and "snap" in ENV_INFO["extras"]:
        chk = subprocess.run(["snap", "list", pkg_name], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if chk.returncode == 0:
            src = "snap"
    if src == native and "brew" in ENV_INFO["extras"]:
        chk = subprocess.run(["brew", "list", pkg_name], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if chk.returncode == 0:
            src = "brew"

    needs_sudo = src not in ("flatpak", "brew")
    if needs_sudo and not ensure_sudo():
        print(f"  {RED}Hiss! Without sudo permission I cannot remove anything.{RESET}\n")
        return

    divider("═", 64, YELLOW)
    print(f"  {YELLOW}😾 *Claws out* Removing {BOLD}{pkg_name}{RESET}{YELLOW} ({src}) in the background...{RESET}")
    divider("─", 64, DIM)

    if src == "arch":
        aur = "yay" if shutil.which("yay") else ("paru" if shutil.which("paru") else None)
        cmd = [aur, "-Rns", pkg_name] if aur else ["sudo", "pacman", "-Rns", pkg_name]
    elif src == "debian":
        cmd = ["sudo", "apt-get", "purge", "--autoremove", "-y", pkg_name]
    elif src == "fedora":
        tool = "dnf" if shutil.which("dnf") else "yum"
        cmd = ["sudo", tool, "remove", "-y", pkg_name]
    elif src == "suse":
        cmd = ["sudo", "zypper", "--non-interactive", "remove", "--clean-deps", pkg_name]
    elif src == "alpine":
        cmd = ["sudo", "apk", "del", pkg_name]
    elif src == "void":
        cmd = ["sudo", "xbps-remove", "-Ry", pkg_name]
    elif src == "gentoo":
        cmd = ["sudo", "emerge", "--depclean", pkg_name]
    elif src == "nix":
        cmd = ["nix", "profile", "remove", pkg_name]
    elif src == "flatpak":
        cmd = ["flatpak", "uninstall", "-y", pkg_name]
    elif src == "snap":
        cmd = ["sudo", "snap", "remove", pkg_name]
    elif src == "brew":
        cmd = ["brew", "uninstall", pkg_name]
    else:
        print(f"  {RED}Hiss! Unknown package manager.{RESET}\n")
        return

    code, logs = run_with_cat_ui(cmd, f"Scratching away {pkg_name}")
    divider("═", 64, BRIGHT_CYAN if code == 0 else RED)
    if code == 0:
        print(f"  {BRIGHT_CYAN}Meow, {pkg_name} is gone and everything is licked clean. 🐾{RESET}\n")
    else:
        print(f"  {RED}😿 Hiss! Could not remove {pkg_name}:{RESET}")
        for err_line in logs[-5:]:
            print(f"     {DIM}{err_line}{RESET}")
        print()


def cmd_update(pkg_name=None):
    print()
    native = ENV_INFO["native"]
    if not ensure_sudo():
        print(f"  {RED}Hiss! Without sudo permission I cannot run updates.{RESET}\n")
        return

    divider("═", 64, BRIGHT_CYAN)
    if pkg_name:
        print(f"  {BRIGHT_CYAN}🐱 Mrrp! Polishing {BOLD}{pkg_name}{RESET}{BRIGHT_CYAN} to a shine...{RESET}")
        divider("─", 64, DIM)

        if native == "arch":
            is_off = subprocess.run(["pacman", "-Si", pkg_name], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
            aur = "yay" if shutil.which("yay") else ("paru" if shutil.which("paru") else None)
            if is_off:
                cmd = ["sudo", "pacman", "-S", "--needed", pkg_name]
            elif aur:
                cmd = [aur, "-S", "--needed", "--answerclean", "None", "--answerdiff", "None", "--answerupgrade", "None", pkg_name]
            else:
                cmd = ["sudo", "pacman", "-S", "--needed", pkg_name]
        elif native == "debian":
            cmd = ["sudo", "sh", "-c", f"apt-get update && apt-get install --only-upgrade -y {pkg_name}"]
        elif native == "fedora":
            tool = "dnf" if shutil.which("dnf") else "yum"
            cmd = ["sudo", tool, "upgrade", "-y", pkg_name]
        elif native == "suse":
            cmd = ["sudo", "zypper", "--non-interactive", "update", pkg_name]
        elif native == "alpine":
            cmd = ["sudo", "apk", "upgrade", pkg_name]
        elif native == "void":
            cmd = ["sudo", "xbps-install", "-u", pkg_name]
        elif native == "gentoo":
            cmd = ["sudo", "emerge", "--update", pkg_name]
        elif native == "nix":
            cmd = ["nix", "profile", "upgrade", pkg_name]
        else:
            print(f"  {RED}Hiss! Unknown system.{RESET}\n")
            return

        code, logs = run_with_cat_ui(cmd, f"Updating {pkg_name}")
    else:
        print(f"  {BRIGHT_CYAN}✨ Purrrr... Full grooming session ({', '.join(ENV_INFO['all'])}) running!{RESET}")
        divider("─", 64, DIM)

        if native == "arch":
            aur = "yay" if shutil.which("yay") else ("paru" if shutil.which("paru") else None)
            cmd = [aur, "-Syu", "--answerclean", "None", "--answerdiff", "None", "--answerupgrade", "None"] if aur else ["sudo", "pacman", "-Syu"]
        elif native == "debian":
            cmd = ["sudo", "sh", "-c", "apt-get update && apt-get upgrade -y"]
        elif native == "fedora":
            tool = "dnf" if shutil.which("dnf") else "yum"
            cmd = ["sudo", tool, "upgrade", "-y"]
        elif native == "suse":
            cmd = ["sudo", "zypper", "--non-interactive", "update"]
        elif native == "alpine":
            cmd = ["sudo", "apk", "upgrade"]
        elif native == "void":
            cmd = ["sudo", "xbps-install", "-Su"]
        elif native == "gentoo":
            cmd = ["sudo", "emerge", "--update", "--deep", "--newuse", "@world"]
        elif native == "nix":
            cmd = ["nix", "profile", "upgrade", ".*"]
        else:
            print(f"  {RED}Hiss! Unknown system.{RESET}\n")
            return

        code, logs = run_with_cat_ui(cmd, "Updating system & packages")

        if code == 0 and "flatpak" in ENV_INFO["extras"]:
            run_with_cat_ui(["flatpak", "update", "-y"], "Grooming Flatpak apps")
        if code == 0 and "snap" in ENV_INFO["extras"]:
            run_with_cat_ui(["sudo", "snap", "refresh"], "Refreshing Snaps")
        if code == 0 and "brew" in ENV_INFO["extras"]:
            run_with_cat_ui(["brew", "upgrade"], "Updating Homebrew")

    divider("═", 64, GREEN if code == 0 else RED)
    if code == 0:
        print(f"  {GREEN}Purrrr~ Everything is sparkling clean and up to date! 🐾{RESET}\n")
    else:
        print(f"  {RED}😿 Hiss! Something went wrong during the update:{RESET}")
        for err_line in logs[-6:]:
            print(f"     {DIM}{err_line}{RESET}")
        print()


def print_help():
    print_banner()
    mgr_hint = " & ".join(ENV_INFO["all"]) if ENV_INFO["all"] else "package managers"
    print(f"  {BOLD}{WHITE}Meow! Here is how to use me ({ENV_INFO['label']}):{RESET}\n")
    print(f"  {BRIGHT_CYAN}cats{RESET}              {DIM}│{RESET} Shows cat art, OS, active backends & version")
    print(f"  {BRIGHT_CYAN}cats -s <NAME>{RESET}    {DIM}│{RESET} Sniffs in {mgr_hint}")
    print(f"  {BRIGHT_CYAN}cats -r <NAME>{RESET}    {DIM}│{RESET} Scratches away a package & unused dependencies")
    print(f"  {BRIGHT_CYAN}cats -u{RESET}           {DIM}│{RESET} Full grooming session for the entire system")
    print(f"  {BRIGHT_CYAN}cats -u <NAME>{RESET}    {DIM}│{RESET} Polishes a single package to the latest version")
    print(f"  {BRIGHT_CYAN}cats update{RESET}       {DIM}│{RESET} Updates cats itself to the latest GitHub release")
    divider("─", 64, DIM)


def main():
    args = sys.argv[1:]

    if not args:
        print_banner()
        check_for_self_update()
        return

    flag = args[0]

    if flag == "update":
        cmd_self_update()
        return
    elif flag in ("-h", "--help"):
        print_help()
    elif flag == "-s":
        if len(args) < 2:
            print(f"\n  {RED}Mew? You need to tell me what to search for! Example: cats -s neovim{RESET}\n")
            check_for_self_update()
            sys.exit(1)
        cmd_search(" ".join(args[1:]))
    elif flag == "-r":
        if len(args) < 2:
            print(f"\n  {RED}Mew? Which package should I scratch away? Example: cats -r neovim{RESET}\n")
            check_for_self_update()
            sys.exit(1)
        cmd_remove(args[1])
    elif flag == "-u":
        if len(args) >= 2:
            cmd_update(args[1])
        else:
            cmd_update()
    else:
        print(f"\n  {RED}Hiss! Unknown option: {flag}{RESET}")
        print_help()
        check_for_self_update()
        sys.exit(1)

    check_for_self_update()


if __name__ == "__main__":
    main()
