#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# mutate.sh [NAME...]: proves the runners can fail, and why. Each mutation breaks a scratch copy of Darling's
# CoreMedia and CoreVideo sources (the repository is never touched). Both runners must pass on the unmutated tree
# first. Then the runner named for the mutation must fail, the mutant must have built, and the log must hold the
# check that the mutation is meant to break. With no NAME all mutations run, on this Mac's own architecture.
# COREMEDIA_SANITIZE=1 runs them under ASan and UBSan.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

arch=$(uname -m)

# name, runner (tests or diff), file under src/frameworks (- for none), perl substitution (or an environment setting
# when there is no file), the text the log must hold (@ARCH@ is this architecture) and whether the mutant may fail to
# build (only the one that leaves out a source does).
mutations() {
	cat <<'LIST'
time-add-subtracts	tests	CoreMedia/src/CMTime.c	s/(CMTimeAdd\(CMTime addend1, CMTime addend2\)\s*\{\s*return add_or_subtract\(addend1, addend2, )false/${1}true/	FAIL: @ARCH@ coremedia_time: Darling rc=	no
range-end-subtracts	tests	CoreMedia/src/CMTimeRange.c	s/return CMTimeAdd\(range\.start, range\.duration\)/return CMTimeSubtract(range.start, range.duration)/	FAIL: @ARCH@ coremedia_time: Darling rc=	no
chroma-width-rounds-down	tests	CoreVideo/src/CVPixelBuffer.c	s/size_t planeWidth = \(width \+ horizontal - 1\) \/ horizontal;/size_t planeWidth = width \/ horizontal;/	FAIL: @ARCH@ corevideo_iosurface_pixel_buffer: Darling rc=	no
queue-full-one-late	tests	CoreMedia/src/CMSimpleQueue.c	s/if \(next == __atomic_load_n\(&queue->head, __ATOMIC_ACQUIRE\)\)/if (next + 1 == __atomic_load_n(&queue->head, __ATOMIC_ACQUIRE))/	FAIL: @ARCH@ coremedia_simplequeue: Darling rc=	no
gl-stub-left-out	tests	-	COREMEDIA_NO_GL_STUB=1	"_CVOpenGLTextureGetTypeID", referenced from	yes
binds-to-apple	tests	-	COREMEDIA_BIND_APPLE=1	FAIL: @ARCH@ coremedia_attachments links Apple's CoreMedia	no
plane-offset-plus-one	diff	CoreVideo/src/CVPixelBuffer.c	s/size_t start = alignUp\(total, 64\);/size_t start = alignUp(total, 64) + 1;/	DIFFERS .*created 420v 33x19 first base aligned	no
bytes-ignores-stride	diff	CoreVideo/src/CVPixelBuffer.c	s/\{ width, height, bytesPerRow, 0, format->bytesPerElement\[0\] \}/{ width, height, width * format->bytesPerElement[0], 0, format->bytesPerElement[0] }/	DIFFERS .*bytes row: 	no
output-pts-is-dts	diff	CoreMedia/src/CMCore.c	s/(CMSampleBufferGetOutputPresentationTimeStamp\(CMSampleBufferRef sbuf\)\s*\{\s*return CMSampleBufferGet)PresentationTimeStamp/${1}DecodeTimeStamp/	DIFFERS .*sbuf output pts	no
stub-becomes-real	diff	CoreMedia/src/CoreMedia.c	s/void\* CMTimeMultiplyByRatio\(void\)/void* Real_CMTimeMultiplyByRatio(void)/	CMTimeMultiplyByRatio	no
chroma-subsampling-off-by-one	diff	CoreVideo/src/CVPixelFormatDescription.c	s/planes\[i\]\.hSubsampling\)/planes[i].hSubsampling + 1)/	DIFFERS .*HorizontalSubsampling	no
bits-per-component-off-by-one	diff	CoreVideo/src/CVPixelFormatDescription.c	s/kCVPixelFormatBitsPerComponent, spec->bitsPerComponent\)/kCVPixelFormatBitsPerComponent, spec->bitsPerComponent + 1)/	DIFFERS .*BitsPerComponent: 	no
block-width-seven	diff	CoreVideo/src/CVPixelFormatDescription.c	s/kCVPixelFormatBlockWidth, spec->blockWidth\)/kCVPixelFormatBlockWidth, 7)/	DIFFERS .*BlockWidth: 7	no
short-stride-error-code	diff	CoreVideo/src/CVPixelBuffer.c	s/(bytesPerRow \/ format->bytesPerElement\[0\]\)\s*return )kCVReturnInvalidArgument/${1}kCVReturnInvalidSize/	DIFFERS .*bytes short stride	no
planar-data-size-plus-16	diff	CoreVideo/src/CVPixelBuffer.c	s/buffer->dataSize = total;/buffer->dataSize = total + 16;/	DIFFERS .*created 420v 33x19 data size	no
guard-null-base-allowed	tests	CoreVideo/private/CVPixelBufferGuard.h	s/base == NULL \|\| //	FAIL: @ARCH@ corevideo_pixel_buffer_guard: Darling rc=	no
guard-width-claim-ignored	tests	CoreVideo/private/CVPixelBufferGuard.h	s/CVPixelBufferGetWidthOfPlane\(buffer, plane\) < width/0/	FAIL: @ARCH@ corevideo_pixel_buffer_guard: Darling rc=	no
guard-short-stride-allowed	tests	CoreVideo/private/CVPixelBufferGuard.h	s/stride < width \* bytesPerPixel/0/	FAIL: @ARCH@ corevideo_pixel_buffer_guard: Darling rc=	no
guard-pixel-size-overflow-allowed	tests	CoreVideo/private/CVPixelBufferGuard.h	s/width > \(size_t\) PTRDIFF_MAX \/ bytesPerPixel \|\| //	FAIL: @ARCH@ corevideo_pixel_buffer_guard: Darling rc=	no
planar-planes-reversed	tests	CoreVideo/src/CVPixelBuffer.c	s/\.address = planeBaseAddress\[i\]/.address = planeBaseAddress[numberOfPlanes - 1 - i]/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-release-never-runs	tests	CoreVideo/src/CVPixelBuffer.c	s/else if \(buffer->planarReleaseCallback\)/else if (0)/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-count-bound-one-short	tests	CoreVideo/src/CVPixelBuffer.c	s/numberOfPlanes > kMaxPlanes/numberOfPlanes >= kMaxPlanes/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-row-from-plane-stride	tests	CoreVideo/src/CVPixelBuffer.c	s/return buffer->dataSize \/ buffer->height;/return buffer->planes[0].bytesPerRow;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-callback-needs-data-pointer	tests	CoreVideo/src/CVPixelBuffer.c	s/\} else if \(buffer->planarReleaseCallback\) \{/} else if (buffer->planarReleaseCallback \&\& buffer->memory) {/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-third-address-lost	tests	CoreVideo/src/CVPixelBuffer.c	s/planeAddresses\[i\] = buffer->planes\[i\]\.address;/planeAddresses[i] = i < 2 ? buffer->planes[i].address : NULL;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-data-size-32-bits	tests	CoreVideo/src/CVPixelBuffer.c	s/buffer->dataSize = dataSize;/buffer->dataSize = (uint32_t) dataSize;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-callback-after-attachments	tests	CoreVideo/src/CVPixelBuffer.c	s/(\} else if \(buffer->planarReleaseCallback\) \{\n)/$1\t\tif (buffer->localAttachments) { CFRelease(buffer->localAttachments); buffer->localAttachments = NULL; }\n/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-fill-never-known	tests	CoreVideo/src/CVPixelBuffer.c	s/Boolean known = format->planeCount == numberOfPlanes;/Boolean known = 0;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-chroma-margin-not-cut	tests	CoreVideo/src/CVPixelBuffer.c	s/extended\[0\] \/ horizontal;/extended[0];/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-chroma-margin-rounds-up	tests	CoreVideo/src/CVPixelBuffer.c	s/buffer->planes\[i\]\.extendedBottom = extended\[3\] \/ vertical;/buffer->planes[i].extendedBottom = (extended[3] + vertical - 1) \/ vertical;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-storage-counts-caller-memory	tests	CoreVideo/src/CVPixelBuffer.c	s/if \(buffer->ownsMemory\)\n\t\tend = buffer->dataSize \+ PLANE_PADDING;/if (buffer->ownsMemory || buffer->externalPlanes)\n\t\tend = buffer->dataSize + PLANE_PADDING;/	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-format-f420-refused	tests	CoreVideo/src/CVPixelBuffer.c	s/\t\{ 'f420', 3, [^\n]*\n//	FAIL: @ARCH@ corevideo_planar_bytes: Darling rc=	no
planar-empty-plane-filled	diff	CoreVideo/src/CVPixelBuffer.c	s/\tif \(plane->width == 0 \|\| plane->height == 0\)\n\t\treturn;\n//	planar extended empty chroma plane	yes
image-sample-size-plus-one	tests	CoreMedia/src/CMCore.c	s/return CVPixelBufferGetDataSize\(sbuf->imageBuffer\);/return CVPixelBufferGetDataSize(sbuf->imageBuffer) + 1;/	FAIL: @ARCH@ coremedia_sample_buffer_data: Darling rc=	no
image-sample-size-rows-times-height	tests	CoreMedia/src/CMCore.c	s/return CVPixelBufferGetDataSize\(sbuf->imageBuffer\);/return CVPixelBufferGetBytesPerRow(sbuf->imageBuffer) * CVPixelBufferGetHeight(sbuf->imageBuffer);/	FAIL: @ARCH@ coremedia_sample_buffer_data: Darling rc=	no
image-sample-size-zero-when-planar	tests	CoreMedia/src/CMCore.c	s/return CVPixelBufferGetDataSize\(sbuf->imageBuffer\);/return CVPixelBufferIsPlanar(sbuf->imageBuffer) ? 0 : CVPixelBufferGetDataSize(sbuf->imageBuffer);/	FAIL: @ARCH@ coremedia_sample_buffer_data: Darling rc=	no
ci-planar-chroma-unchecked	tests	CoreImage/src/CIPlanarBuffer.m	s/CVPixelBufferGuardPlane\(buffer, 1, 2, \(width \+ 1\) \/ 2, \(height \+ 1\) \/ 2, chroma, chromaStride\)/(*chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1), *chromaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 1), 1)/	FAIL: @ARCH@ coreimage_planar_buffer_guard: Darling rc=	no
ci-planar-write-keeps-lock	tests	CoreImage/src/CIPlanarBuffer.m	s/(!planesOf\(buffer, &luma, &lumaStride, &chroma, &chromaStride\))\) \{\n        CVPixelBufferUnlockBaseAddress\(buffer, 0\);/$1) {/	FAIL: @ARCH@ coreimage_planar_buffer_guard: Darling rc=	no
ci-planar-luma-stride-unchecked	tests	CoreImage/src/CIPlanarBuffer.m	s/CVPixelBufferGuardPlane\(buffer, 0, 1, width, height, luma, lumaStride\)/((*luma = CVPixelBufferGetBaseAddressOfPlane(buffer, 0)) != NULL \&\& (*lumaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 0)) > 0)/	FAIL: @ARCH@ coreimage_planar_buffer_guard: Darling rc=	no
vt-transfer-null-plane-allowed	tests	VideoToolbox/src/VTPixelTransferSession.c	s/if \(!base \|\| stride == 0/if (stride == 0/	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-transfer-short-stride-allowed	tests	VideoToolbox/src/VTPixelTransferSession.c	s/ \|\| offset \+ bytes > stride//	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-transfer-plane-count-unchecked	tests	VideoToolbox/src/VTPixelTransferSession.c	s/if \(CVPixelBufferGetPlaneCount\(buffer\) != \(size_t\)\(count == 1 \? 0 : count\)\)\n\t\treturn false;\n//	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-transfer-stride-over-int-allowed	tests	VideoToolbox/src/VTPixelTransferSession.c	s/ \|\| stride > INT_MAX//	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-encode-null-plane-allowed	tests	VideoToolbox/src/VTCompressionSession.c	s/if \(!planes\[i\] \|\| strides\[i\] < bytes/if (strides[i] < bytes/	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-encode-short-stride-allowed	tests	VideoToolbox/src/VTCompressionSession.c	s/ \|\| strides\[i\] < bytes//	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-transfer-plane-rows-unchecked	tests	VideoToolbox/src/VTPixelTransferSession.c	s/end > CVPixelBufferGetHeightOfPlane\(buffer, i\) \|\|/0 ||/	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-transfer-plane-width-unchecked	tests	VideoToolbox/src/VTPixelTransferSession.c	s/elements\(\(int\)CVPixelBufferGetWidth\(buffer\), p\.horizontal\) > CVPixelBufferGetWidthOfPlane\(buffer, i\)/0/	FAIL: @ARCH@ videotoolbox_pixel_transfer_planes: Darling rc=	no
vt-transfer-storage-of-caller-rows-padded	tests	VideoToolbox/src/VTPixelTransferSession.c	s/storage = \(rows - 1\) \* stride \+ active;/storage = rows * stride + active;/	FAIL: @ARCH@ videotoolbox_pixel_transfer_direct: Darling rc=	no
vt-transfer-storage-of-caller-slack	tests	VideoToolbox/src/VTPixelTransferSession.c	s/storage = \(rows - 1\) \* stride \+ active;/storage = rows * stride + 2 * ROW_BLOCK;/	FAIL: @ARCH@ videotoolbox_pixel_transfer_direct: Darling rc=	no
vt-transfer-direct-end-unchecked	tests	VideoToolbox/src/VTPixelTransferSession.c	s/ \|\| end > storage - start - last//	FAIL: @ARCH@ videotoolbox_pixel_transfer_direct: Darling rc=	no
vt-encode-plane-rows-unchecked	tests	VideoToolbox/src/VTCompressionSession.c	s/ \|\| rows > CVPixelBufferGetHeightOfPlane\(pb, i\)//	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-encode-plane-width-unchecked	tests	VideoToolbox/src/VTCompressionSession.c	s/ \|\|\n\t\t\tCVPixelBufferGetWidthOfPlane\(pb, i\) < \(i == 0 \? \(size_t\)s->width : \(size_t\)width\)//	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-encode-plane-count-unchecked	tests	VideoToolbox/src/VTCompressionSession.c	s/if \(count != \(threePlanes \? 3 : 2\)\)\n\t\tgoto unsupported;\n//	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-encode-layout-by-plane-count	tests	VideoToolbox/src/VTCompressionSession.c	s/count != \(threePlanes \? 3 : 2\)/count != 2 \&\& count != 3/	FAIL: @ARCH@ videotoolbox_encode_planes: Darling rc=	no
vt-transfer-direct-block-past-active	tests	VideoToolbox/src/VTPixelTransferSession.c	s/offset \+ block > active \|\| //	FAIL: @ARCH@ videotoolbox_pixel_transfer_direct: Darling rc=	no
LIST
}

selected() { [ $# -eq 0 ] || [[ " $* " == *" $name "* ]]; }

runner_script() { # runner_script <runner>
	case $1 in tests) echo "$here/run-tests.sh --no-apple" ;; diff) echo "$here/run-diff.sh" ;; esac
}

# The runners must pass as they are, or "fails on the mutant" says nothing.
for runner in tests diff; do
	need=
	while IFS=$'\t' read -r name r _; do
		[ "$r" = $runner ] && selected "$@" && need=1
	done < <(mutations)
	[ -z "$need" ] || COREMEDIA_ARCHS=$arch $(runner_script $runner) >"$work/base_$runner.log" 2>&1 || {
		echo "the unmutated tree fails run-$runner; stopping"
		tail -5 "$work/base_$runner.log"
		exit 1
	}
done

run_mutation() { # run_mutation <name> <runner> <file> <substitution> <expect> <build may fail>
	local name=$1 runner=$2 file=$3 sub=$4 expect=${5//@ARCH@/$arch} may_fail=$6
	local tree=$work/tree_$1 log=$work/$1.log
	if [[ $file == VideoToolbox/* ]] && ! ffmpeg_for "$arch"; then
		echo "skipped: $name needs FFmpeg libraries for $arch (none in $ffmpeg_prefix)"
		return
	fi
	mkdir -p "$tree"
	cp -R "$frameworks/CoreMedia" "$frameworks/CoreVideo" "$tree/"
	mkdir -p "$tree/CoreImage" "$tree/VideoToolbox" && cp -R "$frameworks/CoreImage/src" "$tree/CoreImage/" &&
		cp -R "$frameworks/VideoToolbox/include" "$frameworks/VideoToolbox/src" "$tree/VideoToolbox/"
	local envs=(COREMEDIA_FRAMEWORKS="$tree" COREMEDIA_ARCHS="$arch")
	if [ "$file" = - ]; then
		envs+=("$sub")
	else
		cp "$tree/$file" "$tree/$file.orig"
		perl -0pi -e "$sub" "$tree/$file"
		if cmp -s "$tree/$file" "$tree/$file.orig"; then
			echo "ERROR: mutation $name changed nothing"
			failures=$((failures + 1))
			return
		fi
		rm "$tree/$file.orig"
	fi
	env "${envs[@]}" $(runner_script "$runner") >"$log" 2>&1
	local rc=$?
	if [ $rc -eq 0 ]; then
		fail "$name: run-$runner passed on the mutated tree"
	elif [ "$may_fail" = no ] && grep -E ' error: |do not build|does not link' "$log" >/dev/null; then
		fail "$name: the mutant does not build: $(grep -E ' error: ' "$log" | head -1 | cut -c1-150)"
	elif ! grep -E -- "$expect" "$log" >/dev/null; then
		fail "$name: run-$runner failed, but not with: $expect"
		tail -5 "$log"
	else
		echo "detected: $name: $(grep -E -m1 -- "$expect" "$log" | cut -c1-160)"
	fi
	rm -rf "$tree"
}

while IFS=$'\t' read -r name runner file sub expect may_fail; do
	selected "$@" && run_mutation "$name" "$runner" "$file" "$sub" "$expect" "$may_fail"
done < <(mutations)

[ $failures -eq 0 ] || { echo "mutate FAILED ($failures)"; exit 1; }
echo "mutate OK"
