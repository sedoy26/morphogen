# SPDX-License-Identifier: MPL-2.0
"""fm1.toml ir_pass: the IR unchanged. fm1-base writes each unit's optimised IR (which its stack check reads,
stack_check = true) only on the IR route, which an ir_pass turns on; MORPHOGEN needs no change to its IR."""
import shutil
import sys

shutil.copyfile(sys.argv[1], sys.argv[2])
