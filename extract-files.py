#!/usr/bin/env python3
from extract_utils.main import ExtractUtils, ExtractUtilsModule

module = ExtractUtilsModule(
    "jf-common",
    "samsung",
    namespace_imports=["device/samsung/jf-common"],
)

if __name__ == "__main__":
    ExtractUtils.device(module).run()
