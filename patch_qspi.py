# LilyGO's vendored GFX 1.3.7 (the one examples/GFX/GFX.ino is built with)
# clocks the SH8601 at 8 MHz and bursts 4096 pixels. The registry copy of
# the same library still says 80 MHz and 1024. Patch the installed headers
# before the library is compiled.

Import("env")

from pathlib import Path

header = (
    Path(env["PROJECT_LIBDEPS_DIR"])
    / env["PIOENV"]
    / "GFX Library for Arduino"
    / "src"
    / "databus"
    / "Arduino_ESP32QSPI.h"
)

text = header.read_text(encoding="utf-8")
text = text.replace("#define SPI_MAX_PIXELS_AT_ONCE 1024", "#define SPI_MAX_PIXELS_AT_ONCE 4096")
text = text.replace("#define QSPI_FREQUENCY 80000000", "#define QSPI_FREQUENCY 8000000")
header.write_text(text, encoding="utf-8")
