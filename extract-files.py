#!/usr/bin/env python3
from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.main import ExtractUtils, ExtractUtilsModule

blob_fixups: blob_fixups_user_type = {
    # Android 16 needs an AIDL-capable libril (device ril/, installed as
    # libril-jf.so so it does not clash with hardware/ril's libril.so).
    'vendor/lib/libril-qc-qmi-1.so': blob_fixup()
        .replace_needed('libril.so', 'libril-jf.so'),
}  # fmt: skip

module = ExtractUtilsModule(
    "jf-common",
    "samsung",
    namespace_imports=["device/samsung/jf-common"],
    blob_fixups=blob_fixups,
)

if __name__ == "__main__":
    ExtractUtils.device(module).run()
