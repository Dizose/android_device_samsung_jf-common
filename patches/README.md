# AOSP / LineageOS 23.2 patches for jflte (Galaxy S4, kernel 3.4)

Uncommitted changes from the source tree that the jf Android 16 port depends on.
Each file is `git diff HEAD` of one project; the name is the project path with
`/` replaced by `_` (e.g. `system_memory_libmeminfo.patch` -> `system/memory/libmeminfo`).

Apply from the root of the source tree:

    for p in device/samsung/jf-common/patches/*.patch; do
        proj=$(basename "$p" .patch | tr _ /)   # check the path, some names contain '_'
        echo "$proj"
    done

Apply each with `git -C <project> apply <patch>`.
Most of them work around the old 3.4 kernel (no eBPF, no userfaultfd, old
cgroups/SELinux) or bring back legacy HAL support.
