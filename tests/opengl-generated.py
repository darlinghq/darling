#!/usr/bin/env python3
# Checks that the generated OpenGL.framework files in the tree are what their
# generators write today. Usage: opengl-generated.py <source dir>
import filecmp, os, shutil, subprocess, sys, tempfile

framework = os.path.join(sys.argv[1], 'src/frameworks/OpenGL')
outputs = {
    'generate.py': ['include/OpenGL/gliDispatch.h', 'include/OpenGL/CGLMacro.h', 'gli_thunks.inc'],
    'generate-gl-exports.py': ['gl_exports.c'],
    'generate-gl-trampolines.py': ['gl_trampolines.c'],
}
stale = []
with tempfile.TemporaryDirectory() as scratch:
    copy = os.path.join(scratch, 'OpenGL')
    # the modes of a read-only source tree are not copied: the generators write here
    shutil.copytree(framework, copy, copy_function=shutil.copyfile)
    for generator, files in outputs.items():
        script = os.path.join(copy, 'gen', generator)
        subprocess.run([sys.executable, '-I', '-B', script, copy], check=True)
        stale += ['%s (run gen/%s)' % (name, generator) for name in files
                  if not filecmp.cmp(os.path.join(framework, name), os.path.join(copy, name), shallow=False)]
if stale:
    sys.exit('stale generated files: ' + ', '.join(stale))
