#!/usr/bin/env python3
"""Turn the output of "make -nB" into a compile_commands.json for clang.

CodeChecker's own build logging replaces the compiler name with "cc" and
would analyze the driver for the build host. Reading the commands from make
keeps m68k-amigaos-gcc, which CodeChecker asks for its target and includes.

Usage: make -nB | compile_commands.py clang-amiga.h > compile_commands.json
"""
import json
import os
import shlex
import sys

GCC_ONLY = {'-fanalyzer', '-msmall-code', '-noixemul'}


def main():
    compat = os.path.abspath(sys.argv[1])
    commands = []
    for line in sys.stdin:
        if not line.startswith('m68k-amigaos-gcc ') or ' -c ' not in line:
            continue
        args = [arg for arg in shlex.split(line) if arg not in GCC_ONLY]
        # Sources of sub-makes are relative to another directory. Skip them.
        for src in args:
            if src.endswith('.c') and os.path.exists(src):
                commands.append({
                    'directory': os.getcwd(),
                    'file': src,
                    'command': shlex.join(args + ['-include', compat]),
                })
    if not commands:
        sys.exit('no compile commands found')
    json.dump(commands, sys.stdout, indent=1)


if __name__ == '__main__':
    main()
