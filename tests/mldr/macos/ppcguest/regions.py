# SPDX-License-Identifier: GPL-3.0-only
# Wrapper forwarding to ../regions.py for callers invoking ppcguest/regions.py directly.
import os, runpy, sys

sys.argv[0] = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'regions.py')
if len(sys.argv) == 4:
    sys.argv.append('ppc')
runpy.run_path(sys.argv[0], run_name='__main__')
