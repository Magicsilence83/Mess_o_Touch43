# PlatformIO pre-build script: bettet 4SD/index.html als PROGMEM-String in die
# Firmware ein (include/web_page.h). So gibt es die Webseite nur einmal im Repo.
Import("env")  # noqa: F821  (von PlatformIO bereitgestellt)

import os

project_dir = env["PROJECT_DIR"]  # noqa: F821
src = os.path.join(project_dir, "4SD", "index.html")
dst = os.path.join(project_dir, "include", "web_page.h")

with open(src, "r", encoding="utf-8") as f:
    html = f.read()

if ")rawliteral\"" in html:
    raise SystemExit("index.html darf die Zeichenfolge )rawliteral\" nicht enthalten")

content = (
    "// AUTOMATISCH ERZEUGT aus 4SD/index.html durch tools/embed_html.py - nicht bearbeiten.\n"
    "#pragma once\n"
    "#include <pgmspace.h>\n\n"
    "static const char INDEX_HTML[] PROGMEM = R\"rawliteral(" + html + ")rawliteral\";\n"
)

old = None
if os.path.exists(dst):
    with open(dst, "r", encoding="utf-8") as f:
        old = f.read()
if old != content:
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write(content)
    print("web_page.h aus 4SD/index.html erzeugt")
