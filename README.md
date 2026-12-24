<p align="center">
  <img src="assets/playbook-cube.png" alt="slickOS" width="136" />
</p>

<h1 align="center">slickOS</h1>

<p align="center">
  Low-latency Windows optimization playbook and native C++20 post-install utility.<br/>
  Built for competitive gaming, consistent 1% / 0.2% lows, and rock-solid anti-cheat stability.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v2.0.0-111114?style=flat-square&labelColor=09090B" alt="Version v2.0.0" />
  <img src="https://img.shields.io/badge/Windows-10%2022H2%20%7C%2011%2022H2--26H2-111114?style=flat-square&labelColor=09090B" alt="Windows 10/11" />
  <img src="https://img.shields.io/badge/toolbox-C%2B%2B20%20Native-111114?style=flat-square&labelColor=09090B" alt="C++20 Native" />
  <img src="https://img.shields.io/badge/AME%20Wizard-playbook-111114?style=flat-square&labelColor=09090B" alt="AME Wizard" />
  <img src="https://img.shields.io/badge/Anti--Cheat-FACEIT%20%26%20Vanguard%20Safe-111114?style=flat-square&labelColor=09090B" alt="FACEIT & Vanguard Safe" />
</p>

---

## Overview

**slickOS** consists of two tightly integrated, fully reversible components:

- **`dist/slickOS.apbx`** — An [AME Wizard](https://amelabs.net/) playbook targeting **Windows 10 22H2 (`19045`)** and **Windows 11 22H2–26H2 (`22621`–`28000`)**.
- **`dist/slick toolbox.exe`** — A standalone native **C++20** desktop utility (**Dear ImGui + DirectX 11 + Win32 API**) bundled automatically by the playbook with an elevated desktop shortcut.

Zero Electron, zero WebView2, zero Winget, zero Chocolatey, and zero background console popups.

---

## Playbook Presets

| Preset | Scope | VBS / HVCI | Best For |
| --- | --- | --- | --- |
| **Daily Use** | Light debloat, ~18 safe telemetry/legacy services | Kept on | Everyday use with full compatibility |
| **Competitive** *(Recommended)* | Full debloat, tiered service & task cleanup, low-latency tuning | Kept on | FACEIT AC, Riot Vanguard, EAC, BattlEye |
| **Extreme (No VBS)** | Everything in Competitive + aggressive service/task trimming | Disabled | Dedicated gaming rigs chasing minimum latency |

### Applied Automatically Across Presets

- **Windows Update:** Paused until 2038 with automatic OS/driver updates disabled.
- **OneDrive:** Cleanly uninstalled via `/uninstall` without deleting user files.
- **Power Plan (`slickOS`):** Hardware-aware `powercfg` profile that keeps CPU Idle and CPPC/HWP boost intact while disabling PCIe ASPM, USB Selective Suspend, NVMe Idle Timeouts, and Fast Startup. Preserves Balanced core parking on **AMD Dual-CCD X3D** CPUs and laptops.
- **Scheduling, Input & Display:** `Win32PrioritySeparation = 0x26`, MMCSS 90/10, HAGS enabled, FTH disabled, `NetworkThrottlingIndex = 0xffffffff`, physical NIC power-saving disabled, Game Mode + Game Bar preserved (capture off), raw mouse input (`MouseSpeed=0`, `Threshold1/2=0`, `Sensitivity=10`, `(None)` scheme, shadow off), and automatic maximum monitor refresh rate (`Hz`).
- **Privacy Lockdown:** Disables telemetry, CEIP, WMI diagnostic autologgers, WPBT, UCPD, Windows AI/Recall/Copilot policies, and unnecessary app permissions — keeping **Microphone enabled**.
- **Interface:** Official dark `#000000` `SLICK` wallpaper, dark mode, classic right-click context menu on Windows 11, and a clean centered taskbar (`TaskbarAl=1`) with only **File Explorer + your chosen browser** pinned.
- **Direct Official Runtimes & Apps (Zero Winget):** Always installs **VC++ 2015–2022 (x64 & x86)**, **DirectX Runtime**, **7-Zip 24.04** (with clean context menu & associations), and **`slick toolbox`**. Optional Chrome, Brave (with `DefaultBrowserSettingEnabled=0`), Firefox, and Discord (kills running instances, cleans `SquirrelTemp`, and launches unelevated via `explorer.exe`).

---

## slick toolbox (Native C++20)

A lightweight, static single-file executable (`~2.65 MB`, `/MT` `/DNDEBUG`) with embedded **Inter** and **JetBrains Mono** fonts, native DPI scaling, **Segoe Fluent Icons**, System Tray support, and smart idle frame pacing (`~0%` CPU when idle).

| Tab | Description |
| --- | --- |
| **Início** | Live `CPU`, `GPU`, `Memória`, and `Latência` monitors, system summary, optimization status, and quick shortcuts |
| **Ajustes** | Balanced 2-column layout with `Safe / Balanced / Full` presets, backup/revert support, `Win32PrioritySeparation` selector, and compatibility fixes (`Localização`, `VBS/HVCI`, `Notificações`) |
| **Limpeza** | Async scanner and safe cleaner for temp files, Windows Update cache, browser caches (preserving passwords/cookies), Recycle Bin, thumbnails, and Prefetch |
| **GPU** | Auto NVIDIA/AMD detection, `Power Savings` / `Power Gating` toggles, 7 safe driver profiles, and `Auto NVIDIA Debloat` modal |
| **Instaladores** | Categorized direct-download catalog with search, multi-select batch install queue, and zero Winget |
| **BIOS** | Real SMBIOS/WMI specs, `SCEWIN_64.exe` export/import helpers, checklist, logs, and confirmed UEFI reboot (`shutdown /r /fw /t 0`) |
| **Affinity** | Hardware topology inspection and PCI interrupt affinity mapping (`GPU`, `NIC`, `USB`) avoiding Core 0 |
| **Configurações** | Start with Windows, minimize to tray, and close to tray persistence |

---

## Installation

1. Install **Windows 10 22H2** or **Windows 11 (22H2–26H2)** and ensure there are no pending Windows updates.
2. Temporarily disable Windows Defender real-time protection and tamper protection (as required by AME Wizard).
3. Download **[AME Wizard](https://amelabs.net/)** and **`dist/slickOS.apbx`**.
4. Open AME Wizard, load **`slickOS.apbx`**, select your preset and optional items, and follow the prompts until your PC restarts.

---

## Build from Source

**Requirements:** Visual Studio 2022/2026 C++ Build Tools (`cl.exe` x64 + Windows SDK), Git, and [7-Zip](https://www.7-zip.org/).

```powershell
# 1. Build native C++20 slick toolbox -> dist\slick toolbox.exe
.\build-toolbox.ps1

# 2. Bundle updated toolbox executable into playbook
Copy-Item "dist\slick toolbox.exe" "playbook\Executables\slick toolbox.exe" -Force

# 3. Validate, package, and verify -> dist\slickOS.apbx
.\build-apbx.ps1
```

> `build-toolbox.ps1` automatically fetches **Dear ImGui** and **nlohmann/json** into `toolbox/third_party/` (gitignored). A standard `toolbox/CMakeLists.txt` is also included.

---

## Security & Compatibility

- **Anti-Cheats:** Compatible with **FACEIT AC**, **Riot Vanguard**, **Easy Anti-Cheat**, and **BattlEye** under the default **Competitive** preset (`VBS/HVCI` preserved).
- **CPU Scheduling:** Safe for **AMD Dual-CCD X3D** (`7900X3D` / `7950X3D` / `9900X3D` / `9950X3D`) and **Intel Hybrid** (P/E-core) CPUs.
- **Backups & Reversal:** Original registry, BCD, power scheme, and service states are captured automatically before changes in `C:\ProgramData\slickOS\backups\`.
- **Recommendation:** Always test playbook changes on a clean VM snapshot before applying to a primary workstation.

---

## Repository Structure

```text
slickOS/
├── assets/                 # Official logo, 3D cube icon, toolbox icon, and wallpaper
├── dist/                   # Pre-built release artifacts (slickOS.apbx, slick toolbox.exe)
├── playbook/               # AME Wizard playbook sources (playbook.conf, Tasks, Executables)
├── toolbox/                # Native C++20 slick toolbox source, resources, and CMakeLists.txt
├── build-toolbox.ps1       # MSVC x64 Release (/MT /DNDEBUG) build script
└── build-apbx.ps1          # XML/YAML validation, 7-Zip packaging, and integrity check
```
