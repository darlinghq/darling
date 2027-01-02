#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# mutate.sh [NAME...]: proves that seam.sh can see what it is for. Each mutation breaks a scratch copy of
# VideoToolbox/src/VTSessions.c (the repository is never touched), seam.sh records the copy on the clips of the
# unmutated tree, and the difference must be there and must be the one the mutation causes. The clips are made once.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

export VT_CLIPS=$work/clips
record_tree() { VT_FRAMEWORKS=$1 "$here/seam.sh" run "$2" >"$work/rec.log" 2>&1 || { tail -3 "$work/rec.log"; return 1; }; }

# name, perl substitution on VTSessions.c, how many of the changed lines must match (any or all) and the pattern. The
# mode crash is for what the record cannot show: the recording is made with the sanitizers and must fail, with the
# pattern in its message.
mutations() {
	cat <<'LIST'
drop-frame	s/(static void deliver_frame\([^)]*\)\s*\{)/$1 if (pf->sourceFrameRefCon == (void *)1003) { free_pending_frame(pf); return; }/	any	^< .* cb #[0-9]+ ref=1003 
fifo-instead-of-token	s/curr->opaqueId == opaqueId/1/	any	^> avcc/[a-z0-9]+ cb #
wrong-pts	s/image, pf->pts, pf->duration\);/image, CMTimeAdd(pf->pts, CMTimeMake(1, 1000)), pf->duration);/g	all	^[<>] .* cb #[0-9]+ .* pts=
wrong-status	s/deliver_frame\(session, pf, status, 0, status == noErr/deliver_frame(session, pf, status == noErr ? kVTVideoDecoderBadDataErr : status, 0, status == noErr/	any	^> .* cb #[0-9]+ ref=[0-9]+ st=-[1-9]
wrong-colour-band	s/source->data\[1\] \+ \(size_t\)\(y0 \/ 2\) \*/source->data[1] + (size_t)(y0 \/ 2 + (band ? 1 : 0)) */	all	^[<>] tall/(bgra|list) cb #[0-9]+ .* fmt=42475241 
skip-drain	s/(DrainFrames_locked\([^)]*\)\s*\{.*?)avcodec_send_packet\(session->avctx, NULL\);/$1/s	any	^< .* cb #
ignore-do-not-output	s/if \(pf->decodeFlags & kVTDecodeFrame_DoNotOutputFrame\)/if (0)/	any	^> [a-z0-9]+/skip3 cb #
skip-format-propagation	s/(static void propagate_format_attachments_to_pixel_buffer\([^)]*\)\s*\{)/$1 return;/	any	^> avcc/smptec cb #
missed-release	s/(deliver_frame\(session, pf, status, 0, status == noErr \? image : NULL\);\s*if \(image\)\s*)CVPixelBufferRelease\(image\);/$1;/	any	^> .* live=[1-9]
doubled-release	s/(deliver_frame\(session, pf, status, 0, status == noErr \? image : NULL\);\s*if \(image\)\s*)CVPixelBufferRelease\(image\);/${1}{ CVPixelBufferRelease(image); CVPixelBufferRelease(image); }/	crash	AddressSanitizer: (SEGV|heap-use-after-free|attempting double-free)
LIST
}
selected() { [ $# -eq 0 ] || [[ " $* " == *" $name "* ]]; }

record_tree "$frameworks" "$work/base.txt" || { echo "the unmutated tree does not record"; exit 1; }
seen=0
while IFS=$'\t' read -r name sub mode pattern; do
	selected "$@" || continue
	seen=$((seen + 1))
	tree=$work/tree_$name
	mkdir -p "$tree"
	cp -R "$frameworks/VideoToolbox" "$tree/"
	ln -s "$frameworks/CoreVideo" "$tree/CoreVideo" # a private header that VideoToolbox includes
	perl -0pi -e "$sub" "$tree/VideoToolbox/src/VTSessions.c"
	if cmp -s "$frameworks/VideoToolbox/src/VTSessions.c" "$tree/VideoToolbox/src/VTSessions.c"; then
		fail "$name: the substitution matched nothing"
		continue
	fi
	if [ "$mode" = crash ]; then
		if VT_SEAM_SANITIZE=1 VT_FRAMEWORKS=$tree "$here/seam.sh" run "$work/$name.txt" >"$work/$name.log" 2>&1; then
			fail "$name: not seen, the sanitizer run passes"
		elif grep -qE -- "$pattern" "$work/$name.log"; then
			echo "seen: $name (the sanitizer run fails: $(grep -m1 -E -- "$pattern" "$work/$name.log" | cut -c1-90))"
		else
			fail "$name: the sanitizer run fails, but not with $pattern"
			tail -3 "$work/$name.log"
		fi
		rm -rf "$tree"
		continue
	fi
	record_tree "$tree" "$work/$name.txt" || { fail "$name: the mutant does not record"; continue; }
	diff "$work/base.txt" "$work/$name.txt" | grep '^[<>] ' >"$work/$name.diff"
	total=$(wc -l <"$work/$name.diff")
	hits=$(grep -cE -- "$pattern" "$work/$name.diff")
	if [ "$total" -eq 0 ]; then
		fail "$name: not seen, the recording is identical"
	elif [ "$mode" = all ] && [ "$hits" -ne "$total" ] || [ "$hits" -eq 0 ]; then
		fail "$name: seen, but not as expected ($hits of $total changed lines match $pattern)"
		head -4 "$work/$name.diff"
	else
		echo "seen: $name ($total changed lines, $hits as expected)"
	fi
	rm -rf "$tree"
done < <(mutations)
[ $seen -gt 0 ] || fail "no such mutation"
finish mutate
