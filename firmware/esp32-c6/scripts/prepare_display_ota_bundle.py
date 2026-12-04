Import("env")

from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import sys


project = Path(env.subst("$PROJECT_DIR"))
repo = project.parents[1]
display_project = repo / "firmware" / "mot-display-c6"
display_env = "waveshare-esp32-s3-touch-lcd-185c-v2-ota-test"
source = display_project / ".pio" / "build" / display_env / "firmware.bin"
destination = project / "data" / "mot_display_185c_ota.bin"
generated = project / "src" / "generated" / "mot_display_ota_bundle.h"
version = "MOT-DISPLAY-1.85-0.4.1"
target = "waveshare-esp32-s3-touch-lcd-185c-v2"

# Always invoke the incremental display build. Version-string-only reuse can
# silently embed a stale receiver after shared protocol or library changes.
subprocess.run(
    [sys.executable, "-m", "platformio", "run", "-d", str(display_project),
     "-e", display_env], check=True
)

payload = source.read_bytes()
if version.encode() not in payload:
    raise RuntimeError(f"display OTA image does not contain {version}")
destination.parent.mkdir(parents=True, exist_ok=True)
generated.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(source, destination)
digest = sha256(payload).digest()
digest_cpp = ", ".join(f"0x{value:02x}" for value in digest)
generated.write_text(
    "#pragma once\n"
    "#include <stddef.h>\n#include <stdint.h>\n"
    f'constexpr char kBundledDisplayOtaTarget[] = "{target}";\n'
    f'constexpr char kBundledDisplayOtaVersion[] = "{version}";\n'
    f"constexpr size_t kBundledDisplayOtaSize = {len(payload)}U;\n"
    f"constexpr uint8_t kBundledDisplayOtaSha256[32] = {{{digest_cpp}}};\n",
    encoding="utf-8",
)
