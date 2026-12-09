# Copyright (C) 2012 The Android Open Source Project
# Copyright (C) 2013-2016 The CyanogenMod Project
# Copyright (C) 2017-2019 The LineageOS Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

import common


def FullOTA_PostValidate(info):
    # The installer runs before Android boots and needs a standalone executable.
    common.ZipWriteStr(info.output_zip, "install/bin/resize2fs_static",
                       info.input_zip.read("SYSTEM/bin/resize2fs_static"), perms=0o755)
    info.script.AppendExtra(
        'run_program("/tmp/install/bin/resize2fs_static", "-f", '
        '"/dev/block/platform/msm_sdcc.1/by-name/system");')
