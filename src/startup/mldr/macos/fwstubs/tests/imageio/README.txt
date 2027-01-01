g_imageio.c: guest test (arm64, run through GUEST_RUNNER, which gives it its own home and temp folder): a top-down 24-bit BMP 2x2 decodes to red, green, blue, white (RGBA);
broken, empty and NULL data give no image; source types list png, jpeg and gif; destinations for png, jpeg and gif exist.
img_dump.c: [-fixed] OUTDIR FILE...; with -fixed every page goes to OUTDIR/cur.<page>.rgba (no disk grows; cmp_fixed.py and jdiff.py use it). Runs on the Mac (-framework ImageIO CoreGraphics CoreFoundation) and in a guest, dumps every page of each file drawn into an 8-bit premultiplied-last DeviceRGB context;
cmp_dump.py MAC.txt GUEST.txt MACDIR GUESTDIR compares (equal, within one step, different, status, size, dpi; the DPI columns are DPIWidth and DPIHeight).

Build (the guest programs g_imageio, g_wj and img_dump_guest have no headers and link the guest's libraries by their install names; ROOT is the private guest root that holds them):
  Mac:   clang -o img_dump_mac img_dump.c -framework ImageIO -framework CoreGraphics -framework CoreFoundation
  guest: F=ROOT/System/Library/Frameworks; clang -w -arch arm64 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -o img_dump_guest img_dump.c ROOT/usr/lib/libSystem.B.dylib \
           $F/ImageIO.framework/Versions/A/ImageIO $F/CoreGraphics.framework/Versions/A/CoreGraphics $F/CoreFoundation.framework/Versions/A/CoreFoundation
  The guest program is then copied into ROOT and started by GUEST_RUNNER; for a link that needs the re-exports by install path, linkroot.sh LIBDIR LINKROOT makes a folder for -isysroot.

jdiff.py FILE.jpg...: guest ImageIO, Homebrew djpeg and the Mac's ImageIO on the same jpeg; makes 4:4:4, 4:2:0 and grey files with cjpeg from any ppm/pgm of your own:
  result for one 162x150 picture: guest equals djpeg exactly; Mac differs from both by max 3 (4:4:4), max 43 (4:2:0), max 1 (grey).
g_wj.c: guest program that writes a gradient as public.jpeg through CGImageDestination (W H GREY QUALITY OUT; QUALITY -1: none given).
phys_variants.py: makes pHYs variants of a png of your own.
cmp_fixed.py and jdiff.py start the guest with GUEST_RUNNER (sandboxed, the root is the only folder it sees): the picture is copied to FW_ROOT/in/pic and the output goes to FW_ROOT/fgout.
Environment: FW_ROOT (private guest root), ENGINES (guest launcher folder), GUEST_RUNNER (script: --no-window --engines E --root R --limit S PROGRAM ARGS), WORK (folder of the built img_dump_mac and img_dump_guest).
