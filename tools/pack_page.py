#!/usr/bin/env python3
"""Turns tools/phone.html into src/phone_page.h. Run it after editing the page."""
import gzip, os
here = os.path.dirname(os.path.abspath(__file__))
z = gzip.compress(open(os.path.join(here, "phone.html"), "rb").read(), 9, mtime=0)
rows = [",".join(str(b) for b in z[i:i + 32]) for i in range(0, len(z), 32)]
with open(os.path.join(here, "..", "src", "phone_page.h"), "w") as f:
    f.write("// Made by tools/pack_page.py from tools/phone.html (gzipped). Edit that, not this.\n#pragma once\nstatic const uint8_t PHONE_PAGE[] = {\n" + ",\n".join(rows) + "};\n")
print(len(z), "bytes")
