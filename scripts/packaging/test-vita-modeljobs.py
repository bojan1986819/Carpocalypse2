#!/usr/bin/env python3
"""Host-only production FIFO test. Requires Linux gcc/pthreads; no Vita build."""
from pathlib import Path
import os
import subprocess
import tempfile
import shutil
import sys

root = Path(__file__).resolve().parents[2]
platform = root / "src/carma2/platform/sdl3"
if sys.platform != "linux" or shutil.which("gcc") is None:
    raise SystemExit("This host test requires Linux with gcc/pthreads (no Vita compiler is used).")
kernel = """
#pragma once
int sceKernelGetThreadId(void);
#define SCE_KERNEL_CPU_MASK_USER_0 0x10000
#define SCE_KERNEL_CPU_MASK_USER_1 0x20000
int sceKernelChangeThreadCpuAffinityMask(int, int);
int sceKernelGetThreadCpuAffinityMask(int);
int sceKernelChangeThreadPriority(int, int);
int sceKernelGetThreadCurrentPriority(void);
int sceKernelDelayThread(unsigned);
int sceKernelCreateCallback(const char*, unsigned, int (*)(int,int,int,void*), void*);
int sceKernelDeleteCallback(int);
int sceKernelCheckCallback(void);
"""
power = """
#pragma once
#define SCE_POWER_CB_SYSTEM_SUSPEND 0x10000
#define SCE_POWER_CB_SYSTEM_RESUMING 0x20000
#define SCE_POWER_CB_SYSTEM_RESUME 0x40000
#define SCE_POWER_CB_APP_RESUME 0x200000
#define SCE_POWER_CB_APP_SUSPEND 0x400000
#define SCE_POWER_CB_APP_RESUMING 0x800000
int scePowerRegisterCallback(int);
"""
with tempfile.TemporaryDirectory(prefix=".mj-test-", dir=root) as directory:
    p = Path(directory)
    (p / "SDL3").mkdir()
    (p / "SDL3/SDL.h").write_bytes((root / "difftest/vita_modeljobs_sdl_mock.h").read_bytes())
    (p / "psp2/kernel").mkdir(parents=True)
    (p / "psp2/kernel/threadmgr.h").write_text(kernel)
    (p / "psp2/power.h").write_text(power)
    base = {k: v for k, v in os.environ.items() if k not in
            ("C2_TEST_MODELJOBS", "C2_TEST_MODELJOBS_CHECK", "C2_TEST_AB", "MJ_MOCK_GLQUEUE")}
    for sanitizer in ("address,undefined", "thread"):
        binary = p / ("test-" + sanitizer.split(",")[0])
        subprocess.run(["gcc", "-std=c11", "-D_GNU_SOURCE", "-D__vita__", "-D_Thread_local=",
                        "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fsanitize=" + sanitizer,
                        "-I" + str(p), "-I" + str(platform),
                        str(platform / "vita_modeljobs.c"), str(root / "difftest/vita_modeljobs_main.c"),
                        "-lpthread", "-o", str(binary)], check=True)
        run = [str(binary)]
        if sanitizer == "thread":
            arch = subprocess.run(["uname", "-m"], check=True, capture_output=True, text=True).stdout.strip()
            run = ["setarch", arch, "-R", str(binary)]
        for mode in (None, "0", "5", "1 ", "01"):
            env = dict(base)
            if mode is not None:
                env["C2_TEST_MODELJOBS"] = mode
            subprocess.run([*run, "off"], cwd=p, env=env, check=True, timeout=30)
        env = dict(base, C2_TEST_MODELJOBS="1", C2_TEST_MODELJOBS_CHECK="1")
        for mode in ("1", "2", "3", "4"):
            subprocess.run(run, cwd=p, env=dict(env, C2_TEST_MODELJOBS=mode), check=True, timeout=30)
        for flag in ("MJ_MOCK_GLQUEUE", "C2_TEST_AB"):
            rejected = dict(env, **{flag: "glthread" if flag == "C2_TEST_AB" else "1"})
            subprocess.run([*run, "off"], cwd=p, env=rejected, check=True, timeout=30)
        on = p / "ux0:/data/c2port/GLTHREAD.ON"
        on.parent.mkdir(parents=True, exist_ok=True)
        on.write_bytes(b"1")
        subprocess.run([*run, "off"], cwd=p, env=env, check=True, timeout=30)
