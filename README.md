# STM32F407 without CubeIDE

A starting point for bare-metal firmware on the STM32F407G-DISC1 (STM32F407VGT6) without STM32CubeIDE. It provides the startup code, linker scripts, Makefile, CI pipeline and VS Code debug setup, so you can write your own application on top.

## Contents

- [Repository layout](#repository-layout)
- [How the firmware works](#how-the-firmware-works)
- [Setup](#setup)
- [Build](#build)
- [Writing your application](#writing-your-application)
- [Flash](#flash)
- [Debug in VS Code](#debug-in-vs-code)
- [printf over SWO](#printf-over-swo)
- [Code quality and CI](#code-quality-and-ci)
- [Docker](#docker)
- [Troubleshooting](#troubleshooting)
- [Known limitations](#known-limitations)

## Repository layout

```
.
├── .github/workflows/ci.yml      CI: format check, build, static analysis
├── .vscode/
│   ├── launch.json               Cortex-Debug configuration
│   └── tasks.json                "build" task that runs make
├── cmsis/                        Placeholder for CMSIS headers (empty)
├── codebase/
│   ├── app/
│   │   ├── main.c                Application entry point
│   │   ├── main.h                Application header
│   │   └── swo.c                 Sends printf output over SWO
│   └── drivers/                  Placeholder for peripheral drivers (empty)
├── core/
│   ├── src/syscalls.c            Minimal newlib system calls
│   └── startup/
│       └── startup_stm32f407vgtx.s   Vector table and reset handler
├── docs/                         Placeholder for documentation (empty)
├── external/printf/              Submodule: mpaland/printf (not built yet)
├── tools/dockerfile              Build environment image
├── .clang-format                 Code style (WebKit based, 100 columns)
├── .gitmodules                   Submodule definition
├── Makefile                      Build, flash, analysis and format targets
├── STM32F407VGTX_FLASH.ld        Linker script, run from flash (default)
├── STM32F407VGTX_RAM.ld          Linker script, run from RAM
└── LICENSE                       MIT
```

## How the firmware works

### Boot sequence

`Reset_Handler` in the startup file runs after reset:

1. Sets the stack pointer to `_estack`.
2. Calls `SystemInit`. It is declared weak and not defined, so this call does nothing.
3. Copies `.data` from flash to RAM.
4. Zeroes `.bss`.
5. Runs static constructors (`__libc_init_array`).
6. Calls `main`.

Because nothing configures the clocks, the MCU runs from its default 16 MHz internal oscillator (HSI).

Interrupt handlers that you do not define point to `Default_Handler`, an infinite loop. If the board appears frozen, pause the debugger and check whether it is there.

### Memory map

| Region | Start | Size |
| --- | --- | --- |
| Flash | `0x08000000` | 1 MB |
| SRAM | `0x20000000` | 128 KB |
| CCM RAM | `0x10000000` | 64 KB |

The linker reserves at least 512 bytes of heap and 1 KB of stack.

### System calls

`syscalls.c` provides the stubs that newlib expects. Its `_write` passes each character to `__io_putchar`, which `swo.c` implements, so `printf` output goes to [SWO](#printf-over-swo). `__io_getchar` is not implemented, so there is no console input.

## Setup

These steps are for Ubuntu.

### 1. Clone

```bash
git clone --recursive <repository-url>
cd stm32_without_cubeide
```

If you already cloned without `--recursive`:

```bash
git submodule update --init
```

### 2. Install packages

```bash
sudo apt update
sudo apt install make git wget xz-utils openocd stlink-tools cppcheck
```

### 3. Install the Arm GNU Toolchain 15.3.rel1

```bash
mkdir -p ~/dev/tools
wget https://gitlab.arm.com/api/v4/projects/tooling%2Fgnu-toolchains-for-arm/packages/generic/gnu-toolchain/15.3.rel1/arm-gnu-toolchain-15.3.rel1-x86_64-arm-none-eabi.tar.xz -O /tmp/toolchain.tar.xz
tar -xf /tmp/toolchain.tar.xz -C ~/dev/tools
```

### 4. Point the build at your toolchain

The Makefile defaults to `/home/ubuntu/dev/tools/...`. Unless your user is `ubuntu`, set `TOOLCHAIN`. Add this line to `~/.bashrc`, then log out and in:

```bash
export PATH=$PATH:/home/gingerbread/dev/tools/arm-gnu-toolchain-15.3.rel1-x86_64-arm-none-eabi/bin
```

## Build

```bash
make
```

Outputs:

| Path | Content |
| --- | --- |
| `_builds/_bin/firmware.elf` | Executable with debug symbols |
| `_builds/_bin/firmware.bin` | Raw binary for flashing |
| `_builds/_bin/firmware.map` | Linker map |
| `_builds/_logs/build.log` | Link step output |
| `_builds/_obj/` | Objects, dependency files and stack usage (`.su`) files |

### Make targets

| Target | What it does |
| --- | --- |
| `make` | Builds the `.elf` and `.bin` |
| `make clean` | Deletes `_builds/` |
| `make flash` | Builds, then writes the binary with `st-flash` |
| `make cppcheck` | Runs static analysis |
| `make format` | Formats the C sources in place |
| `make print` | Prints the output file paths |

### Compiler settings

Cortex-M4, Thumb, hard-float ABI (`fpv4-sp-d16`), `gnu11`, `-O0`, `-g3`, `-Wall`, unused-section removal, and `newlib-nano`.

## Writing your application

Put your program in `codebase/app/main.c`; the startup code calls `main()`. In an embedded program, `main()` should normally never return.

- **More source files:** add each `.c` or `.s` file to `SRCS` in the Makefile. Files are not picked up automatically.
- **Drivers:** place them in `codebase/drivers/` and add `-Icodebase/drivers` to `INCLUDES`.
- **Register definitions:** no device headers are included. Write your own, or add the CMSIS headers to `cmsis/` and add their folders to `INCLUDES`.
- **Interrupts:** define a function with the handler name used in the vector table, such as `SysTick_Handler` or `EXTI0_IRQHandler`. It replaces the default one.
- **Clocks:** the MCU starts at 16 MHz. For a higher speed, configure the PLL and flash wait states in your code.

## Flash

```bash
make flash
```

Stop any debug session first, because only one program can use the ST-LINK at a time.

## Debug in VS Code

The debug chain is: Cortex-Debug → GDB → OpenOCD → ST-LINK → STM32F407.

1. Install the extension:

   ```bash
   code --install-extension marus25.cortex-debug
   ```

2. Install the toolchain in `~/dev/tools` (setup step 3). `.vscode/launch.json` looks for it there.
3. Connect the board's ST-LINK (mini-USB) port.
4. Press `F5`.

`F5` runs the `build` task, starts OpenOCD, flashes the firmware and stops at `main()`. You do not need to start OpenOCD yourself. `Ctrl+Shift+B` builds without debugging.

### Debugging features

**Register view.** Download the register description file once, from the project root:

```bash
curl -L -o .vscode/STM32F407.svd https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/main/data/STMicro/STM32F407.svd
```

Then make sure the configuration in `launch.json` contains:

```json
"svdFile": "${workspaceFolder}/.vscode/STM32F407.svd",
"liveWatch": { "enabled": true, "samplesPerSecond": 4 }
```

| Feature | How to use it |
| --- | --- |
| Peripheral registers | Open the **XPERIPHERALS** panel while paused. |
| Live Watch | Add a global or `static` variable to see it change while the program runs. |
| Conditional breakpoint | Right-click the line margin and enter a condition such as `i == 100`. |
| Logpoint | Same menu. Prints a message without changing the code, pausing the CPU briefly. |
| Break on Value Change | Right-click a variable to find what modifies it. |
| Catch crashes | Add a function breakpoint on `Default_Handler` for unhandled faults and interrupts. |

## printf over SWO

SWO sends `printf` text to VS Code through the ST-LINK cable, without a UART.

1. `codebase/app/swo.c` sends each character to ITM port 0. It must be listed in `SRCS` in the Makefile.
2. The configuration in `launch.json` must contain:

   ```json
   "swoConfig": {
       "enabled": true,
       "source": "probe",
       "cpuFrequency": 16000000,
       "swoFrequency": 2000000,
       "decoders": [{ "type": "console", "port": 0, "label": "printf" }]
   }
   ```

3. Print from your code:

   ```c
   #include <stdio.h>

   printf("count = %d\n", count);
   ```

4. Press `F5`, press `F5` again to continue past `main()`, and select **SWO: printf** in the Terminal panel.

| If | Check |
| --- | --- |
| Nothing appears | The program is running, not paused, and the text ends in `\n`. |
| Text is garbled or missing | `cpuFrequency` matches the real clock (16 MHz unless you configure the PLL). |
| Still blank | `PB3` (SWO) is not used by your code and is connected to the ST-LINK on your board revision. |

For floating-point output, enable the FPU and add `-u _printf_float` to the linker flags.

## Code quality and CI

**Formatting** uses `clang-format-21`. If your Ubuntu release does not package it:

```bash
sudo apt install pipx
pipx install clang-format==21.1.8
make format FORMAT=clang-format
```

**Static analysis** runs `cppcheck` twice: warnings, performance and portability findings fail the build; style findings are only reported.

**GitHub Actions** (`.github/workflows/ci.yml`) runs on every push and pull request:

1. `make format`, then fails if any file changed.
2. `make`
3. `make cppcheck`

Run the same three steps before pushing.

## Docker

CI builds inside `gingerbread07/arm-gnu-toolchain-15.3.rel1:latest`, defined in `tools/dockerfile` (Ubuntu 26.04 with the toolchain, Make, cppcheck and clang-format).

Build with the published image:

```bash
docker run --rm -v "$PWD":/work -w /work gingerbread07/arm-gnu-toolchain-15.3.rel1:latest make
```

The container runs as user `ubuntu` (UID 1000), so your project folder must be writable by that UID.

To build the image yourself:

```bash
docker build -t arm-gnu-toolchain-15.3.rel1 -f tools/dockerfile tools
```

## Troubleshooting

| Problem | Fix |
| --- | --- |
| `arm-none-eabi-gcc: No such file or directory` | Set `TOOLCHAIN` (setup step 4). |
| `Connection timed out` when pressing `F5` | Close any OpenOCD you started yourself (`pkill openocd`) and try again. |
| `open failed` | Check the data cable and that `lsusb` lists STMicroelectronics. |
| ST-LINK busy | Stop the debug session, run `pkill openocd`, then try again. |
| `LIBUSB_ERROR_ACCESS` | Unplug and replug the board; check the udev rules. |
| `clang-format-21: No such file or directory` | See [Code quality and CI](#code-quality-and-ci). |

## Known limitations

- **FPU is not enabled.** The build uses the hard-float ABI, but no code enables the FPU at startup. Add a `SystemInit` that enables it before using `float`, or the MCU will fault.
- **Unused HAL settings.** `-DUSE_HAL_DRIVER` and the `Drivers/...` include paths are left over; the project has no HAL.
- **CCM RAM is not initialised.** The startup code does not copy data into `.ccmram`.
- **RAM linker script** is selected with `make clean && make LDSCRIPT=STM32F407VGTX_RAM.ld`. It links, but has not been run on hardware.

## License

MIT © 2026 Sandeep J.