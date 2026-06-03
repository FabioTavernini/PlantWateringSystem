"""
Pre-build script: converts src/index.html into a C source file
so the web UI can be served from flash without EMBED_TXTFILES.
Run automatically by PlatformIO before compilation.
"""
import os

Import("env")

PROJECT_DIR = env.subst("$PROJECT_DIR")
SRC_HTML    = os.path.join(PROJECT_DIR, "src", "index.html")
OUT_C       = os.path.join(PROJECT_DIR, "src", "web_ui_data.c")


def generate_html_c(source, target, env):
    with open(SRC_HTML, "rb") as f:
        data = f.read()

    lines = ["#include \"web_ui_data.h\"",
             "",
             "/* Auto-generated from index.html — do not edit */",
             "const char WEB_UI_HTML[] = {"]

    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        line = "    " + ", ".join("0x{:02x}".format(b) for b in chunk) + ","
        lines.append(line)

    lines += ["    0x00  /* null terminator */",
              "};",
              "",
              "const int WEB_UI_HTML_LEN = sizeof(WEB_UI_HTML) - 1;",
              ""]

    with open(OUT_C, "w") as f:
        f.write("\n".join(lines))

    print("Generated", OUT_C, f"({len(data)} bytes)")


env.AddPreAction("checkprogsize", generate_html_c)

# Generate immediately at script load time so the file exists for compilation
if not os.path.exists(OUT_C):
    class _FakeEnv:
        pass
    generate_html_c(None, None, _FakeEnv())
else:
    # Regenerate if HTML is newer than the generated C file
    if os.path.getmtime(SRC_HTML) > os.path.getmtime(OUT_C):
        generate_html_c(None, None, None)
