"""Build Node (sender) and Gateway (receiver) STM32F103C8T6 firmwares (plus Proteus emulator firmwares) using Keil AC5."""
from __future__ import annotations

import concurrent.futures
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SIM_DIR = ROOT / "Proteus_Sim"
FW_DIR = SIM_DIR / "firmware"
OBJ_ROOT = SIM_DIR / "build_obj"
ARMCC_BIN = Path(r"F:\Software\Keil_v5\C51_STM32\ARM\ARMCC\bin")
ARMCC = ARMCC_BIN / "armcc.exe"
ARMASM = ARMCC_BIN / "armasm.exe"
ARMLINK = ARMCC_BIN / "armlink.exe"
FROMELF = ARMCC_BIN / "fromelf.exe"

SCATTER_TEXT = """LR_IROM1 0x08000000 0x00010000 {
\tER_IROM1 0x08000000 0x00010000 {
\t\t*.o (RESET, +First)
\t\t*(InRoot$$Sections)
\t\t.ANY (+RO)
\t\t.ANY (+XO)
\t}
\tRW_IRAM1 0x20000000 0x00005000 {
\t\t.ANY (+RW +ZI)
\t}
}
"""

COMMON_INC_DIRS = [
    ".",
    ".cmsis/include",
    "RTE/_default",
    "common/app",
    "common/protocol",
    "common/transmission",
    "common/Driver/CMSIS",
    "common/Driver/std_periph_driver/inc",
    "common/Driver/BSP/adc",
    "common/Driver/BSP/delay",
    "common/Driver/BSP/hi2c",
    "common/Driver/BSP/si2c",
    "common/Driver/BSP/sys",
    "common/Driver/BSP/uart",
    "common/Components/buzzer",
    "common/Components/key",
    "common/Components/led",
    "common/Components/oled",
    "common/Middleware/lora",
]

NODE_INC_DIRS = COMMON_INC_DIRS + [
    "apps/node/inc",
    "apps/node/sensors/bh1750",
    "apps/node/sensors/jw01",
    "apps/node/sensors/ph4052",
    "apps/node/sensors/sh393",
    "apps/node/sensors/sht30",
]

GATEWAY_INC_DIRS = COMMON_INC_DIRS + [
    "apps/gateway/inc",
    "apps/gateway/transmission",
    "apps/gateway/Middleware/nbiot",
]

COMMON_SOURCES = [
    "common/app/display.c",
    "common/app/stm32f10x_it.c",
    "common/app/system_init.c",
    "common/protocol/control_protocol.c",
    "common/protocol/sensor_protocol.c",
    "common/transmission/lora_transmission.c",
    "common/Components/buzzer/buzzer.c",
    "common/Components/key/key.c",
    "common/Components/led/led.c",
    "common/Components/oled/oled.c",
    "common/Driver/BSP/delay/delay.c",
    "common/Driver/BSP/si2c/si2c.c",
    "common/Driver/BSP/sys/sys.c",
    "common/Driver/BSP/uart/usart.c",
    "common/Driver/CMSIS/startup_stm32f10x_md.s",
    "common/Driver/CMSIS/system_stm32f10x.c",
    "common/Driver/std_periph_driver/src/misc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_flash.c",
    "common/Driver/std_periph_driver/src/stm32f10x_gpio.c",
    "common/Driver/std_periph_driver/src/stm32f10x_pwr.c",
    "common/Driver/std_periph_driver/src/stm32f10x_rcc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_tim.c",
    "common/Driver/std_periph_driver/src/stm32f10x_usart.c",
    "common/Middleware/lora/lora.c",
    "common/Middleware/lora/lora_usart.c",
]

NODE_SOURCES = COMMON_SOURCES + [
    "common/Driver/BSP/adc/adc.c",
    "common/Driver/BSP/hi2c/i2c.c",
    "apps/node/sensors/bh1750/bh1750.c",
    "apps/node/sensors/bh1750/bh1750_i2c.c",
    "apps/node/sensors/jw01/jw01.c",
    "apps/node/sensors/jw01/jw01_usart.c",
    "apps/node/sensors/ph4052/ph4052.c",
    "apps/node/sensors/ph4052/ph4052_adc.c",
    "apps/node/sensors/sh393/sh393.c",
    "apps/node/sensors/sh393/sh393_adc.c",
    "apps/node/sensors/sht30/sht30.c",
    "apps/node/sensors/sht30/sht30_i2c.c",
    "apps/node/src/acquisition.c",
    "apps/node/src/control_node.c",
    "apps/node/src/main_node.c",
    "common/Driver/std_periph_driver/src/stm32f10x_adc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_dma.c",
    "common/Driver/std_periph_driver/src/stm32f10x_i2c.c",
]

GATEWAY_SOURCES = COMMON_SOURCES + [
    "apps/gateway/Middleware/nbiot/nbiot.c",
    "apps/gateway/Middleware/nbiot/nbiot_usart.c",
    "apps/gateway/src/control_gateway.c",
    "apps/gateway/src/main_gateway.c",
    "apps/gateway/src/transmission.c",
    "apps/gateway/transmission/nbiot_transmission.c",
]

EMU_BASE_SOURCES = [
    "common/Driver/CMSIS/startup_stm32f10x_md.s",
    "common/Driver/std_periph_driver/src/misc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_adc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_gpio.c",
    "common/Driver/std_periph_driver/src/stm32f10x_i2c.c",
    "common/Driver/std_periph_driver/src/stm32f10x_rcc.c",
    "common/Driver/std_periph_driver/src/stm32f10x_tim.c",
    "common/Driver/std_periph_driver/src/stm32f10x_usart.c",
]


def _run(cmd: list[str], cwd: Path) -> None:
    res = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True, errors="replace")
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {' '.join(cmd)}\n{res.stdout}\n{res.stderr}")


def build_target(name: str, sources: list[str], defines: list[str],
                 inc_dirs: list[str], opt: str = "-O0",
                 use_microlib: bool = True) -> Path:
    FW_DIR.mkdir(parents=True, exist_ok=True)
    obj_dir = OBJ_ROOT / name
    obj_dir.mkdir(parents=True, exist_ok=True)
    sct_path = obj_dir / "target.sct"
    sct_path.write_text(SCATTER_TEXT, encoding="utf-8")

    incs = [f"-I{d}" for d in inc_dirs]
    defs = [f"-D{d}" for d in defines]
    all_sources = list(sources)
    all_sources.append("Proteus_Sim/sim_models/proteus_stdio_fix.c")

    def compile_one(rel: str) -> Path:
        src = ROOT / rel
        obj = obj_dir / (Path(rel).with_suffix(".o").as_posix().replace("/", "__"))
        if src.suffix.lower() == ".s":
            cmd = [
                str(ARMASM), "--apcs=interwork", *incs,
                "--cpu", "Cortex-M3", "--li",
                *(["--pd", "__MICROLIB SETA 1"] if use_microlib else []),
                "-g", "-o", str(obj), str(src),
            ]
        else:
            cmd = [
                str(ARMCC), "-c", "--apcs=interwork", *incs, *defs,
                "--cpu", "Cortex-M3", "--li", "--c99",
                *(["-D__MICROLIB"] if use_microlib else []),
                opt, "--split_sections", "--gnu", "--no-multibyte-chars",
                "-g", "-o", str(obj), str(src),
            ]
        _run(cmd, ROOT)
        return obj

    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        objs = list(pool.map(compile_one, all_sources))

    axf = FW_DIR / f"{name}.axf"
    hex_path = FW_DIR / f"{name}.hex"
    map_path = obj_dir / f"{name}.map"
    link_cmd = [
        str(ARMLINK), "--cpu", "Cortex-M3",
        *(["--library_type=microlib"] if use_microlib else []),
        "--scatter", str(sct_path), "--strict", "--summary_stderr",
        "--info", "summarysizes", "--map", "--list", str(map_path),
        *[str(o) for o in objs], "-o", str(axf),
    ]
    _run(link_cmd, ROOT)
    _run([str(FROMELF), "--i32", "--output", str(hex_path), str(axf)], ROOT)
    print(f"[OK] Built {hex_path.relative_to(ROOT)} ({hex_path.stat().st_size} bytes)")
    return hex_path


def main() -> None:
    targets = sys.argv[1:] or [
        "sender",
        "receiver",
        "sensor_emu",
        "lora_node_emu",
        "gateway_comm_emu",
        "full_bridge_emu",
    ]
    for t in targets:
        if t in ("sender", "node"):
            build_target("sender", NODE_SOURCES, ["STM32F10X_MD", "DEVICE_NODE"], NODE_INC_DIRS)
        elif t in ("receiver", "gateway"):
            build_target("receiver", GATEWAY_SOURCES, ["STM32F10X_MD", "DEVICE_GATEWAY"], GATEWAY_INC_DIRS)
        elif t == "sensor_emu":
            build_target(
                "sensor_emu",
                EMU_BASE_SOURCES + ["Proteus_Sim/sim_models/sensor_emu.c"],
                ["STM32F10X_MD"],
                COMMON_INC_DIRS,
                opt="-O2",
            )
        elif t == "lora_node_emu":
            build_target(
                "lora_node_emu",
                EMU_BASE_SOURCES + ["Proteus_Sim/sim_models/comm_emu.c"],
                ["STM32F10X_MD", "EMU_MODE_SENDER_ONLY"],
                COMMON_INC_DIRS,
                opt="-O2",
            )
        elif t == "gateway_comm_emu":
            build_target(
                "gateway_comm_emu",
                EMU_BASE_SOURCES + ["Proteus_Sim/sim_models/comm_emu.c"],
                ["STM32F10X_MD", "EMU_MODE_RECEIVER_ONLY"],
                COMMON_INC_DIRS,
                opt="-O2",
            )
        elif t == "full_bridge_emu":
            build_target(
                "full_bridge_emu",
                EMU_BASE_SOURCES + ["Proteus_Sim/sim_models/comm_emu.c"],
                ["STM32F10X_MD", "EMU_MODE_FULL_BRIDGE"],
                COMMON_INC_DIRS,
                opt="-O2",
            )
        else:
            raise SystemExit(f"Unknown target: {t}")


if __name__ == "__main__":
    main()
