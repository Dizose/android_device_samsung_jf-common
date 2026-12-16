#!/bin/sh
# Build minigbm's generic gralloc (used by the AIDL allocator service and
# mapper.minigbm) with the msm backend, so it can allocate on the msm DRM
# driver of the mainline kernel. Run from the root of the source tree.
set -eu
bp=external/minigbm/Android.bp
grep -q 'generic_cflags = \["-DHAS_DMABUF_SYSTEM_HEAP"\]' "$bp" || {
	echo "$bp: generic_cflags not as expected, patch by hand:" >&2
	echo '  generic_cflags = ["-DHAS_DMABUF_SYSTEM_HEAP", "-DDRV_MSM", "-DQCOM_DISABLE_COMPRESSED_NV12"]' >&2
	exit 1
}
sed -i 's/generic_cflags = \["-DHAS_DMABUF_SYSTEM_HEAP"\]/generic_cflags = ["-DHAS_DMABUF_SYSTEM_HEAP", "-DDRV_MSM", "-DQCOM_DISABLE_COMPRESSED_NV12"]/' "$bp"
echo "minigbm: msm backend enabled in the generic gralloc"
