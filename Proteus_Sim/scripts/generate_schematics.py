"""Generate 3 Proteus 8.17 simulation projects for the STM32 LoRa + NB-IoT Agricultural Monitoring System.

Projects generated:
  1. Proteus_Sim/01_Sender_Node/sender_node.pdsprj
  2. Proteus_Sim/02_Receiver_Gateway/receiver_gateway.pdsprj
  3. Proteus_Sim/03_Full_System/full_system.pdsprj
"""
from __future__ import annotations

import os
import shutil
import zipfile
from pathlib import Path

os.environ.setdefault("PROTEUS_HOME", r"F:\Proteus 8 Professional")
os.environ.setdefault("PROTEUS_DATA", r"F:\Proteus 8 Professional\DATA")

from proteus_mcp import server, templates

ROOT = Path(__file__).resolve().parents[2]
SIM_DIR = ROOT / "Proteus_Sim"
FW_DIR = SIM_DIR / "firmware"

PWRRAILS_3V3 = (
    b"{*RAILS}\n"
    b"{GND=0,POWER}\n"
    b"{VCC/VDD=3.3,POWER}\n"
    b"{VEE=-3.3,POWER}\n"
    b"{*BINDINGS}\n"
    b"{VCC=VCC/VDD}\n"
    b"{VDD=VCC/VDD}\n"
    b"{VDDA=VCC/VDD}\n"
    b"{VSS=GND}\n"
    b"{VSSA=GND}\n"
)


def _ok(res: dict, label: str = "") -> dict:
    if not res.get("ok"):
        raise RuntimeError(f"Proteus tool failed ({label}): {res}")
    return res


def ensure_template_cached() -> None:
    cache = templates.cache_dir()
    cache.mkdir(parents=True, exist_ok=True)
    tpl = cache / templates.TEMPLATE_NAME
    if not tpl.exists() or not templates._usable(tpl):
        shutil.copyfile(templates.sample_path(), tpl)


def inject_pwrrails_3v3(pds_path: Path) -> None:
    tmp = pds_path.with_suffix(".pdsprj.tmp")
    with zipfile.ZipFile(pds_path, "r") as zin, zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as zout:
        for item in zin.infolist():
            if item.filename.upper() == "SCRIPTS/PWRRAILS.DAT":
                continue
            zout.writestr(item, zin.read(item.filename))
        zout.writestr("SCRIPTS/PWRRAILS.DAT", PWRRAILS_3V3)
    os.replace(tmp, pds_path)


def add_stm32(ref: str, value: str, x: float, y: float, hex_file: Path,
              osc: str | None = "72M", clock_scale: str = "16 Times") -> None:
    """Place an STM32F103C8 and wire standard power/boot/reset pins (VDD=3.3V, GND)."""
    _ok(server.add_component("STM32F103C8", ref, value, x, y), f"add {ref}")
    props = {"PROGRAM": str(hex_file), "CLOCK_SCALE": clock_scale}
    if osc is not None:
        props["OSC"] = osc
    _ok(server.set_properties(ref, props), f"props {ref}")
    _ok(server.add_terminal("ground", "GND", f"{ref}.BOOT0"), f"{ref}.BOOT0")
    _ok(server.add_terminal("power", "VDD", f"{ref}.NRST"), f"{ref}.NRST")
    _ok(server.add_terminal("power", "VDD", f"{ref}.VBAT"), f"{ref}.VBAT")
    _ok(server.add_terminal("power", "VDD", f"{ref}.VDDA"), f"{ref}.VDDA")
    _ok(server.add_terminal("ground", "GND", f"{ref}.VSSA"), f"{ref}.VSSA")


def add_oled(ref: str, value: str, x: float, y: float,
             mcu_ref: str, scl_net: str, sda_net: str, r_prefix: str) -> None:
    """Place OLED12864I2C + 4.7k I2C pull-ups wired to MCU PB8 (SCL) and PB9 (SDA)."""
    _ok(server.add_component("OLED12864I2C", ref, value, x, y), f"add {ref}")
    _ok(server.add_terminal("ground", "GND", f"{ref}.GND"), f"{ref}.GND")
    _ok(server.add_terminal("power", "VDD", f"{ref}.VCC"), f"{ref}.VCC")
    _ok(server.connect(f"{mcu_ref}.PB8", f"{ref}.SCL", net_name=scl_net), scl_net)
    _ok(server.connect(f"{mcu_ref}.PB9", f"{ref}.SDA", net_name=sda_net), sda_net)

    r_scl = f"{r_prefix}1"
    r_sda = f"{r_prefix}2"
    _ok(server.add_component("PULLUP", r_scl, "PULLUP", x + 15, y + 26, rotation=90), r_scl)
    _ok(server.add_component("PULLUP", r_sda, "PULLUP", x + 26, y + 26, rotation=90), r_sda)
    _ok(server.connect(f"{r_scl}.1", f"{ref}.SCL", net_name=scl_net), f"{r_scl}.1")
    _ok(server.connect(f"{r_sda}.1", f"{ref}.SDA", net_name=sda_net), f"{r_sda}.1")
    _ok(server.add_terminal("power", "VDD", f"{r_scl}.2"), f"{r_scl}.2")
    _ok(server.add_terminal("power", "VDD", f"{r_sda}.2"), f"{r_sda}.2")


def add_pot(ref: str, label: str, x: float, y: float, target_pin: str, net_name: str, pos: int = 50) -> None:
    """Place interactive POT-HG (0~3.3V) with wiper wired to target ADC pin."""
    _ok(server.add_component("POT-HG", ref, "10k", x, y), f"add {ref}")
    _ok(server.set_properties(ref, {"POS": str(pos)}), f"props {ref}")
    _ok(server.add_terminal("power", "VDD", f"{ref}.2"), f"{ref}.2")
    _ok(server.add_terminal("ground", "GND", f"{ref}.1"), f"{ref}.1")
    _ok(server.connect(f"{ref}.3", target_pin, net_name=net_name), net_name)


def add_button_pulldown(sw_ref: str, r_ref: str, label: str, x: float, y: float,
                        target_pin: str, net_name: str) -> None:
    """Place active-HIGH pushbutton (VDD -> SW -> pin + 10k pull-down to GND)."""
    _ok(server.add_component("BUTTON", sw_ref, label, x, y), f"add {sw_ref}")
    _ok(server.add_component("RESISTOR", r_ref, "10k", x + 18, y, rotation=0), f"add {r_ref}")
    _ok(server.add_terminal("power", "VDD", f"{sw_ref}.1"), f"{sw_ref}.1")
    _ok(server.connect(f"{sw_ref}.2", target_pin, net_name=net_name), net_name)
    _ok(server.connect(f"{r_ref}.1", target_pin, net_name=net_name), f"{r_ref}.1")
    _ok(server.add_terminal("ground", "GND", f"{r_ref}.2"), f"{r_ref}.2")


def add_led_active_low(d_ref: str, r_ref: str, label: str, x: float, y: float,
                       target_pin: str, net_name: str) -> None:
    """Place active-LOW LED (VDD -> 330R -> LED_A, LED_K -> MCU pin)."""
    _ok(server.add_component("LED-GREEN", d_ref, label, x, y), f"add {d_ref}")
    _ok(server.set_properties(d_ref, {"VF": "1.8V", "IMAX": "4mA"}), f"props {d_ref}")
    _ok(server.add_component("RESISTOR", r_ref, "330", x, y + 18, rotation=90), f"add {r_ref}")
    _ok(server.add_terminal("power", "VDD", f"{r_ref}.2"), f"{r_ref}.2")
    _ok(server.connect(f"{r_ref}.1", f"{d_ref}.A", net_name=f"{net_name}_A"), f"{d_ref}.A")
    _ok(server.connect(f"{d_ref}.K", target_pin, net_name=net_name), net_name)


def add_buzzer(ls_ref: str, label: str, x: float, y: float, target_pin: str, net_name: str) -> None:
    """Place piezo SOUNDER between MCU PB1 and GND."""
    _ok(server.add_component("SOUNDER", ls_ref, label, x, y), f"add {ls_ref}")
    _ok(server.connect(f"{ls_ref}.1", target_pin, net_name=net_name), net_name)
    _ok(server.add_terminal("ground", "GND", f"{ls_ref}.2"), f"{ls_ref}.2")


def add_vterm(vt_ref: str, label: str, x: float, y: float, baud: int = 115200) -> None:
    _ok(server.add_component("$IVIRTUAL TERMINAL", vt_ref, label, x, y), f"add {vt_ref}")
    _ok(server.set_properties(vt_ref, {"BAUDRATE": str(baud)}), f"baud {vt_ref}")


def add_i2c_pullups(r_scl: str, r_sda: str, x: float, y: float,
                    scl_pin: str, sda_pin: str, scl_net: str, sda_net: str) -> None:
    _ok(server.add_component("PULLUP", r_scl, "PULLUP", x, y, rotation=90), r_scl)
    _ok(server.add_component("PULLUP", r_sda, "PULLUP", x + 12, y, rotation=90), r_sda)
    _ok(server.connect(f"{r_scl}.1", scl_pin, net_name=scl_net), r_scl)
    _ok(server.connect(f"{r_sda}.1", sda_pin, net_name=sda_net), r_sda)
    _ok(server.add_terminal("power", "VDD", f"{r_scl}.2"), f"{r_scl}.2")
    _ok(server.add_terminal("power", "VDD", f"{r_sda}.2"), f"{r_sda}.2")


# ============================================================================
# Project 1: 01_Sender_Node (采集节点独立仿真)
# ============================================================================
def build_sender_project() -> Path:
    out = SIM_DIR / "01_Sender_Node" / "sender_node.pdsprj"
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()

    _ok(server.project_new(str(out)), "new sender")

    # 1. 主控 STM32F103C8 (运行原工程 sender.hex, 72MHz HSE*9)
    add_stm32("U1", "NODE_STM32F103C8", -15, 40, FW_DIR / "sender.hex", osc="72M")

    # 2. OLED 128x64 I2C (PB8=SCL, PB9=SDA)
    add_oled("LCD1", "OLED_NODE", 55, 25, "U1", "NODE_OLED_SCL", "NODE_OLED_SDA", "RO")

    # 3. 本地人机外设: KEY0(PB13), KEY1(PB14), BUZZER(PB1), FAN_LED(PC13)
    add_button_pulldown("SW1", "RK1", "KEY1_PAGE", 55, -20, "U1.PB14", "NODE_KEY1")
    add_button_pulldown("SW2", "RK0", "KEY0_RSVD", 55, -38, "U1.PB13", "NODE_KEY0")
    add_buzzer("LS1", "BUZZER_PB1", 55, -58, "U1.PB1", "NODE_BUZZ")
    add_led_active_low("D1", "RL1", "FAN_LED_PC13", 105, -25, "U1.PC13_RTC", "NODE_FAN_LED")

    # 4. 直接模拟量传感器: pH (PA0) & SH393 土壤湿度 (PA1)
    add_pot("RV1", "PH4052_PA0", -115, 35, "U1.PA0-WKUP", "ADC_PH", pos=51)      # ~1.68V -> pH ~7.0
    add_pot("RV2", "SH393_SOIL_PA1", -115, 5, "U1.PA1", "ADC_SOIL", pos=55)      # ~45% soil humi

    # 5. 虚拟数字传感器仿真芯片 (BH1750 I2C1 + SHT30 I2C2 + JW01 USART2)
    add_stm32("U2", "EMU_SHT30_BH1750_JW01", -185, 40, FW_DIR / "sensor_emu.hex", osc="32M", clock_scale="4 Times")
    # 4 路交互电位器调节 温度/湿度/光照/CO2
    add_pot("RV3", "SHT30_TEMP", -245, 45, "U2.PA0-WKUP", "EMU_TEMP", pos=50)    # 25.0 C
    add_pot("RV4", "SHT30_HUMI", -245, 15, "U2.PA1", "EMU_HUMI", pos=60)         # 60.0 %RH
    add_pot("RV5", "BH1750_LUX", -245, -15, "U2.PA4", "EMU_LUX", pos=25)         # 500 lux
    add_pot("RV6", "JW01_CO2", -245, -45, "U2.PA5", "EMU_CO2", pos=20)           # 800 ppm

    # I2C1 (BH1750: PB6/PB7) + 上拉
    _ok(server.connect("U1.PB6", "U2.PB6", net_name="BH1750_SCL"), "BH1750_SCL")
    _ok(server.connect("U1.PB7", "U2.PB7", net_name="BH1750_SDA"), "BH1750_SDA")
    add_i2c_pullups("RB1", "RB2", -115, -35, "U1.PB6", "U1.PB7", "BH1750_SCL", "BH1750_SDA")

    # I2C2 (SHT30: PB10/PB11) + 上拉
    _ok(server.connect("U1.PB10", "U2.PB10", net_name="SHT30_SCL"), "SHT30_SCL")
    _ok(server.connect("U1.PB11", "U2.PB11", net_name="SHT30_SDA"), "SHT30_SDA")
    add_i2c_pullups("RS1", "RS2", -85, -35, "U1.PB10", "U1.PB11", "SHT30_SCL", "SHT30_SDA")

    # JW01 CO2 UART (U2.PA2 TX -> U1.PA3 RX)
    _ok(server.connect("U2.PA2", "U1.PA3", net_name="JW01_TX_TO_NODE_RX"), "JW01_RX")

    # 6. 虚拟 LoRa 模块 (ATK-LORA-01 协议仿真 + 监视串口终端 + 风扇控制注入按钮)
    add_stm32("U3", "EMU_ATK_LORA_01", 155, 40, FW_DIR / "lora_node_emu.hex", osc="32M", clock_scale="4 Times")
    _ok(server.connect("U1.PA9", "U3.PA10", net_name="LORA_MCU_TX"), "LORA_TX")
    _ok(server.connect("U1.PA10", "U3.PA9", net_name="LORA_MCU_RX"), "LORA_RX")
    _ok(server.connect("U1.PB15", "U3.PA6", net_name="LORA_MD0"), "LORA_MD0")
    _ok(server.connect("U1.PA8", "U3.PA7", net_name="LORA_AUX"), "LORA_AUX")

    add_vterm("VT1", "LORA_MONITOR_115200", 225, 25, baud=115200)
    _ok(server.connect("U3.PA2", "VT1.RXD", net_name="VTERM_RX"), "VTERM_RX")
    _ok(server.connect("U3.PA3", "VT1.TXD", net_name="VTERM_TX"), "VTERM_TX")

    add_button_pulldown("SW3", "RF1", "SIM_FAN_ON", 225, -20, "U3.PB0", "CTRL_FAN_ON")
    add_button_pulldown("SW4", "RF2", "SIM_FAN_OFF", 225, -40, "U3.PB1", "CTRL_FAN_OFF")

    _ok(server.save_project(overwrite=True), "save sender")
    inject_pwrrails_3v3(out)
    print(f"[OK] Generated {out.relative_to(ROOT)}")
    return out


# ============================================================================
# Project 2: 02_Receiver_Gateway (网关节点独立仿真)
# ============================================================================
def build_receiver_project() -> Path:
    out = SIM_DIR / "02_Receiver_Gateway" / "receiver_gateway.pdsprj"
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()

    _ok(server.project_new(str(out)), "new receiver")

    # 1. 网关主控 STM32F103C8 (运行原工程 receiver.hex, 72MHz HSE*9)
    add_stm32("U1", "GW_STM32F103C8", -65, 40, FW_DIR / "receiver.hex", osc="72M")

    # 2. 网关 OLED 128x64 I2C (PB8/PB9)
    add_oled("LCD1", "OLED_GATEWAY", 5, 25, "U1", "GW_OLED_SCL", "GW_OLED_SDA", "RO")

    # 3. 网关按键 KEY1(PB14), KEY0(PB13), 蜂鸣器(PB1)
    add_button_pulldown("SW1", "RK1", "KEY1_PAGE", 5, -20, "U1.PB14", "GW_KEY1")
    add_button_pulldown("SW2", "RK0", "KEY0_RSVD", 5, -38, "U1.PB13", "GW_KEY0")
    add_buzzer("LS1", "BUZZER_PB1", 5, -58, "U1.PB1", "GW_BUZZ")

    # 4. 虚拟 LoRa + GA7 NB-IoT / MQTT 云端仿真芯片
    add_stm32("U2", "EMU_LORA_AND_NBIOT", 95, 40, FW_DIR / "gateway_comm_emu.hex", osc="32M", clock_scale="4 Times")

    # LoRa 连接 (USART1 PA9/PA10 + MD0 PB15 + AUX PA8)
    _ok(server.connect("U1.PA9", "U2.PA10", net_name="GW_LORA_TX"), "GW_LORA_TX")
    _ok(server.connect("U1.PA10", "U2.PA9", net_name="GW_LORA_RX"), "GW_LORA_RX")
    _ok(server.connect("U1.PB15", "U2.PA6", net_name="GW_LORA_MD0"), "GW_LORA_MD0")
    _ok(server.connect("U1.PA8", "U2.PA7", net_name="GW_LORA_AUX"), "GW_LORA_AUX")

    # NB-IoT 连接 (USART3 PB10/PB11 交叉连接)
    _ok(server.connect("U1.PB10", "U2.PB11", net_name="NB_MCU_TX"), "NB_TX")
    _ok(server.connect("U1.PB11", "U2.PB10", net_name="NB_MCU_RX"), "NB_RX")

    # 虚拟云端串口终端 (观察 MQTT 上报/LoRa 转发，键入 1/0 也可发控制指令)
    add_vterm("VT1", "CLOUD_MQTT_CONSOLE", 170, 25, baud=115200)
    _ok(server.connect("U2.PA2", "VT1.RXD", net_name="CLOUD_TERM_RX"), "CLOUD_RX")
    _ok(server.connect("U2.PA3", "VT1.TXD", net_name="CLOUD_TERM_TX"), "CLOUD_TX")

    # 云端控制按钮 + 远端风扇状态指示 LED
    add_button_pulldown("SW3", "RF1", "CLOUD_FAN_ON", 170, -18, "U2.PB0", "CLOUD_FAN_ON")
    add_button_pulldown("SW4", "RF2", "CLOUD_FAN_OFF", 170, -36, "U2.PB1", "CLOUD_FAN_OFF")
    add_led_active_low("D1", "RL1", "REMOTE_FAN_LED", 220, -20, "U2.PC13_RTC", "SIM_REMOTE_FAN")

    _ok(server.save_project(overwrite=True), "save receiver")
    inject_pwrrails_3v3(out)
    print(f"[OK] Generated {out.relative_to(ROOT)}")
    return out


# ============================================================================
# Project 3: 03_Full_System (发送端 + 网关端双机全链路闭环仿真)
# ============================================================================
def build_full_system_project() -> Path:
    out = SIM_DIR / "03_Full_System" / "full_system.pdsprj"
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()

    _ok(server.project_new(str(out)), "new full_system")

    # ─── 左侧：采集节点 (Sender Node) ───
    # U2 = 虚拟传感器 (SHT30+BH1750+JW01)
    add_stm32("U2", "EMU_SHT30_BH1750_JW01", -255, 45, FW_DIR / "sensor_emu.hex", osc="32M", clock_scale="4 Times")
    add_pot("RV3", "SHT30_TEMP", -310, 50, "U2.PA0-WKUP", "EMU_TEMP", pos=50)
    add_pot("RV4", "SHT30_HUMI", -310, 20, "U2.PA1", "EMU_HUMI", pos=60)
    add_pot("RV5", "BH1750_LUX", -310, -10, "U2.PA4", "EMU_LUX", pos=25)
    add_pot("RV6", "JW01_CO2", -310, -40, "U2.PA5", "EMU_CO2", pos=20)

    # U1 = 采集节点主控 (sender.hex)
    add_stm32("U1", "NODE_STM32F103C8", -135, 45, FW_DIR / "sender.hex", osc="72M")
    add_pot("RV1", "PH4052_PA0", -195, -55, "U1.PA0-WKUP", "NODE_ADC_PH", pos=51)
    add_pot("RV2", "SH393_SOIL_PA1", -165, -55, "U1.PA1", "NODE_ADC_SOIL", pos=55)

    # 传感器总线连接 (BH1750 I2C1, SHT30 I2C2, JW01 USART2)
    _ok(server.connect("U1.PB6", "U2.PB6", net_name="BH1750_SCL"), "BH1750_SCL")
    _ok(server.connect("U1.PB7", "U2.PB7", net_name="BH1750_SDA"), "BH1750_SDA")
    add_i2c_pullups("RB1", "RB2", -195, 25, "U1.PB6", "U1.PB7", "BH1750_SCL", "BH1750_SDA")

    _ok(server.connect("U1.PB10", "U2.PB10", net_name="SHT30_SCL"), "SHT30_SCL")
    _ok(server.connect("U1.PB11", "U2.PB11", net_name="SHT30_SDA"), "SHT30_SDA")
    add_i2c_pullups("RS1", "RS2", -195, -10, "U1.PB10", "U1.PB11", "SHT30_SCL", "SHT30_SDA")

    _ok(server.connect("U2.PA2", "U1.PA3", net_name="JW01_TX"), "JW01_TX")

    # 节点 OLED + KEY1 + Buzzer + PC13 风扇 LED
    add_oled("LCD1", "OLED_NODE", -70, 30, "U1", "NODE_OLED_SCL", "NODE_OLED_SDA", "RON")
    add_button_pulldown("SW1", "RN1", "NODE_KEY1", -70, -18, "U1.PB14", "NODE_KEY1")
    add_buzzer("LS1", "NODE_BUZZ", -70, -40, "U1.PB1", "NODE_BUZZ")
    add_led_active_low("D1", "RL1", "NODE_FAN_PC13", -20, -25, "U1.PC13_RTC", "NODE_FAN_LED")

    # ─── 中间：U3 = 虚拟 LoRa 无线桥 + GA7 NB-IoT / MQTT 云端模块 ───
    add_stm32("U3", "EMU_LORA_BRIDGE_NBIOT", 35, 45, FW_DIR / "full_bridge_emu.hex", osc="32M", clock_scale="4 Times")

    # 节点 LoRa <-> Bridge USART1
    _ok(server.connect("U1.PA9", "U3.PA10", net_name="LORA_NODE_TX"), "LORA_NODE_TX")
    _ok(server.connect("U1.PA10", "U3.PA9", net_name="LORA_NODE_RX"), "LORA_NODE_RX")
    _ok(server.connect("U1.PB15", "U3.PA6", net_name="LORA_NODE_MD0"), "LORA_NODE_MD0")
    _ok(server.connect("U1.PA8", "U3.PA7", net_name="LORA_NODE_AUX"), "LORA_NODE_AUX")

    # ─── 右侧：U4 = 网关节点主控 (receiver.hex) ───
    add_stm32("U4", "GW_STM32F103C8", 165, 45, FW_DIR / "receiver.hex", osc="72M")

    # 网关 LoRa <-> Bridge USART2
    _ok(server.connect("U4.PA9", "U3.PA3", net_name="LORA_GW_TX"), "LORA_GW_TX")
    _ok(server.connect("U4.PA10", "U3.PA2", net_name="LORA_GW_RX"), "LORA_GW_RX")
    _ok(server.connect("U4.PB15", "U3.PB12", net_name="LORA_GW_MD0"), "LORA_GW_MD0")
    _ok(server.connect("U4.PA8", "U3.PB13", net_name="LORA_GW_AUX"), "LORA_GW_AUX")

    # 网关 NB-IoT (USART3 PB10/PB11) <-> Bridge USART3
    _ok(server.connect("U4.PB10", "U3.PB11", net_name="NB_GW_TX"), "NB_GW_TX")
    _ok(server.connect("U4.PB11", "U3.PB10", net_name="NB_GW_RX"), "NB_GW_RX")

    # 网关 OLED + KEY1 + Buzzer
    add_oled("LCD2", "OLED_GATEWAY", 235, 30, "U4", "GW_OLED_SCL", "GW_OLED_SDA", "ROG")
    add_button_pulldown("SW2", "RG1", "GW_KEY1", 235, -18, "U4.PB14", "GW_KEY1")
    add_buzzer("LS2", "GW_BUZZ", 235, -40, "U4.PB1", "GW_BUZZ")

    # 云端控制按钮 (按动即通过 NB-IoT +ECMTRECV -> 网关 -> LoRa -> 节点点亮/熄灭 PC13 LED)
    add_button_pulldown("SW3", "RF1", "CLOUD_FAN_ON", 100, -25, "U3.PB0", "CLOUD_FAN_ON")
    add_button_pulldown("SW4", "RF2", "CLOUD_FAN_OFF", 100, -45, "U3.PB1", "CLOUD_FAN_OFF")

    # 两个串口监视终端（只监听 TX，不干扰总线）：LoRa 无线数据包监视 + NB-IoT MQTT 上行监视
    add_vterm("VT1", "MON_LORA_JSON", 35, -75, baud=115200)
    _ok(server.connect("U1.PA9", "VT1.RXD", net_name="LORA_NODE_TX"), "VT1")

    add_vterm("VT2", "MON_NBIOT_MQTT", 115, -75, baud=115200)
    _ok(server.connect("U4.PB10", "VT2.RXD", net_name="NB_GW_TX"), "VT2")

    _ok(server.save_project(overwrite=True), "save full_system")
    inject_pwrrails_3v3(out)
    print(f"[OK] Generated {out.relative_to(ROOT)}")
    return out


def main() -> None:
    ensure_template_cached()
    build_sender_project()
    build_receiver_project()
    build_full_system_project()


if __name__ == "__main__":
    main()
