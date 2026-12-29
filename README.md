# Prusa Buddy Firmware – READY API + Chamber Telemetry

This is the `chamber-telemetry` development branch of an unofficial fork of [Prusa Firmware Buddy](https://github.com/prusa3d/Prusa-Firmware-Buddy), maintained for local printer control and integration.

It builds on the [`ready-api` branch](https://github.com/sbernd78/Prusa-Firmware-Buddy-READY/tree/ready-api), which provides the READY control API for xBuddy-based printers, and adds optional chamber-temperature reporting.

## Fork-specific extensions

### READY control API

The firmware exposes the printer's READY state through the local REST API, allowing an external controller to use the READY signal as an explicit release condition for queued jobs.

The implementation is intended for xBuddy-based printers and is independent of chamber-temperature sensor availability.

### Chamber temperature in the status API

**Chamber-temperature reporting is intended exclusively for the Prusa CORE One.** The CORE One has an integrated, enclosed build chamber with chamber-temperature sensing and control. The other printer models listed below do not have this integrated chamber design; chamber-temperature telemetry is therefore not a supported feature for them.

On CORE One builds with chamber API support enabled, `GET /api/v1/status` additionally reports:

| Field | Meaning |
|---|---|
| `temp_chamber` | Actual chamber temperature, using the firmware's corrected temperature value |
| `target_chamber` | Stored chamber temperature target |

These fields are conditionally compiled and depend on the CORE One hardware and firmware configuration. They have been built and tested on a Prusa CORE One+ (GEN2). No chamber-temperature support is claimed for the other printer models.

The extensions are additions to the existing local API. This repository does not publish a separate firmware release for each source change; build the firmware for the intended printer and hardware configuration.

## Upstream firmware and supported models

This fork is based on Prusa's Buddy firmware for 32-bit ARM-based printers. The upstream project currently lists these models:

- Original Prusa MINI/MINI+
- Original Prusa MK3.5
- Original Prusa MK3.9
- Original Prusa MK4
- Original Prusa XL
- Prusa CORE One

The presence of an upstream printer target does not by itself mean that every fork-specific extension is supported on that printer. The READY control API is intended for xBuddy-based printers; **chamber-temperature telemetry is CORE One-only**.

## Getting Started

### Requirements

- Python 3.8 or newer
- system installation of Python's `requests` package (use either pip or your system package manager)

### Cloning this repository

To build this combined firmware, clone this repository and check out the `chamber-telemetry` branch:

```bash
git clone https://github.com/sbernd78/Prusa-Firmware-Buddy-READY.git
cd Prusa-Firmware-Buddy-READY
git switch chamber-telemetry
```

### Building (on all platforms, without an IDE)

Run `python utils/build.py`. The binaries are then going to be stored under `./build/products`.

- Without any arguments, it will build a release version of the firmware for all supported printers and bootloader settings.
- Use `--build-type` to select build configurations to be built (`debug`, `release`).
- Use `--preset` to select for which printers the firmware should be built.
- By default, it will build the firmware in "prerelease mode" set to `beta`. You can change the prerelease using `--prerelease alpha`, or use `--final` to build a final version of the firmware.
- Use `--host-tools` to include host tools in the build.
- Find more options using the `--help` flag.

#### Example

Build the CORE One release firmware with bootloader:

```bash
python utils/build.py --preset coreone --build-type release --bootloader yes
```

### Development

The build process of this project is driven by CMake and `build.py` is a high-level wrapper around it. As most modern IDEs support some kind of CMake integration, it should be possible to use almost any editor for development. Below are documents describing how to set up some popular text editors.

- [Visual Studio Code](doc/editor/vscode.md)
- [Vim](doc/editor/vim.md)
- [Eclipse, STM32CubeIDE](doc/editor/stm32cubeide.md)
- [Other LSP-based IDEs (Atom, Sublime Text, ...)](doc/editor/lsp-based-ides.md)

#### Contributing

If you want to contribute to the codebase, please read the [Contribution Guidelines](doc/contributing.md).

#### XL and Puppies

With the XL, the situation gets a bit more complex. The firmware of XLBuddy contains firmwares for the puppies (Dwarf, Modularbed and the HT controller of the 5-tool XL) to flash them when necessary. We support several ways of dealing with those firmwares when developing:

1. Build Dwarf/Modularbed/HT controller firmware automatically and flash it on startup by XLBuddy (the default)
   - The Dwarf, ModularBed & HT controller firmware will be built from this repo.
   - The puppies are going to be flashed on startup by the XLBuddy. The puppies have to be running the [Puppy Bootloader](http://github.com/prusa3d/Prusa-Bootloader-Puppy).
   - The HT controller lives in the sixth dwarf dock (reset line `dwarf6Reset`, bootloader address 0x10, Modbus address 0x20) and its bootloader reports hardware type 47. It is optional: an empty dock is simply skipped.

2. Use pre-built Dwarf/Modularbed/HT controller firmware and flash it on startup by xlBuddy
   - Specify the location of the .bin file with `DWARF_BINARY_PATH`/`MODULARBED_BINARY_PATH`/`HTCONTROLLER_BINARY_PATH`.
   - For example:
   ```bash
   cmake .. --preset xl_release_boot -DDWARF_BINARY_PATH=/Downloads/dwarf-4.4.0-boot.bin
   ```

3. Do not include any puppy firmware, and do not flash the puppies by XLBuddy:
   ```bash
   -DENABLE_PUPPY_BOOTLOAD=NO
   ```
   - With `ENABLE_PUPPY_BOOTLOAD` set to false, the project will disable Puppy flashing and interaction with Puppy bootloaders.
   - It is up to you to flash the correct firmware to the puppies (noboot variant).

4. Keep bootloaders but do not write firmware on boot:
   ```bash
   -DPUPPY_SKIP_FLASH_FW=YES
   ```
   - With `PUPPY_SKIP_FLASH_FW` set to true, the project will disable Puppy flashing on boot.
   - You can keep other puppies that are not debugged in the same state as before.
   - Use puppy build config with bootloaders (e.g. `xl-dwarf_debug_boot`) on one or more puppies.
   - A breakpoint at the end of `puppy_task_body()` is recommended to prevent Buddy from resetting the puppy immediately when it stops on a breakpoint.

See `ProjectOptions.cmake` for more information about those cache variables.

#### Running tests

See the [comprehensive testing guide](tests/unit/README.md).

## Flashing Custom Firmware

To install custom firmware, follow Prusa's guide: [Flashing custom firmware](https://help.prusa3d.com/article/zoiw36imrs-flashing-custom-firmware).

## Upstream project

- [Prusa Firmware Buddy](https://github.com/prusa3d/Prusa-Firmware-Buddy)
- [Prusa Firmware Buddy feature requests](https://github.com/prusa3d/Prusa-Firmware-Buddy/labels/feature%20request)

## Credits

- [Marlin](https://marlinfw.org/) – 3D printing core driver
- [Klipper](https://www.klipper3d.org/) – input shaper code based on Klipper

## License

The firmware source code is licensed under the GNU General Public License v3.0 and the graphics and design are licensed under Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0). Fonts are licensed under different licenses (see [LICENSE](LICENSE.md)).
