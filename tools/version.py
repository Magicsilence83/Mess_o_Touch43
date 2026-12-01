# PlatformIO pre-build script: schreibt den Git-Stand und das Build-Datum nach
# include/version_info.h. Die Firmware zeigt beides unter Einstellungen -> Info & Version.
# Die Datei wird nur neu geschrieben, wenn sich etwas ändert (sonst unnötiges Neu-Übersetzen).
Import("env")  # noqa: F821  (von PlatformIO bereitgestellt)

import datetime
import os
import subprocess

project_dir = env["PROJECT_DIR"]  # noqa: F821
dst = os.path.join(project_dir, "include", "version_info.h")


def git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=project_dir, stderr=subprocess.DEVNULL, text=True).strip()
    except Exception:
        return ""


rev = git("rev-parse", "--short=7", "HEAD") or "unbekannt"
# nicht eingecheckte Änderungen kennzeichnen (Build aus einem veränderten Arbeitsstand)
if rev != "unbekannt" and git("status", "--porcelain", "--untracked-files=no"):
    rev += "+"
branch = git("rev-parse", "--abbrev-ref", "HEAD")
if branch in ("", "HEAD"):
    branch = os.environ.get("GITHUB_REF_NAME", "")
date = datetime.datetime.now().strftime("%d.%m.%Y")

content = (
    "// AUTOMATISCH ERZEUGT durch tools/version.py - nicht bearbeiten.\n"
    "#pragma once\n"
    f"#define GIT_REV \"{rev}\"\n"
    f"#define GIT_BRANCH \"{branch}\"\n"
    f"#define BUILD_DATE \"{date}\"\n"
)

old = None
if os.path.exists(dst):
    with open(dst, "r", encoding="utf-8") as f:
        old = f.read()
if old != content:
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write(content)
