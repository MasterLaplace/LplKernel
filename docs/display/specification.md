# Presenting a frame: specification

**Status: approved on 2026-12-23, not implemented.**

This document specifies how a frame goes from the engine to the screen in ring 0, and what the processor does until
the next one. The work is tracked in #341 and #81; the choice of a driver at boot in #358, native drivers in #187.

**In one sentence.** The engine writes each shown pixel once per frame, into video memory the screen is not showing;
presenting changes the address the screen reads, and the processor then sleeps until the next frame is due.

Four words are used throughout. A **page** is an area of video memory that holds one whole screen. A **flip** makes
the display read another page. The **resolve pass** is the engine's last step: it turns the 480×300 image it drew
into the pixels of the screen. A **step** advances the simulated world, 60 times a second on the client; a **tick** is
an interrupt of the kernel's timer, 100 times a second.

---

## 1. What happens today

The engine draws a 480×300 image, scales it into the screen's memory, then writes the readout over it
([TerrainWorld.inl L153-L178](https://github.com/MasterLaplace/LplPlugin/blob/19e1890/samples/include/lpl/samples/TerrainWorld.inl#L153-L178)).

| Fact | Consequence |
|---|---|
| the memory written is the memory shown, and `present()` does nothing there ([hal_display.c L72-L76](https://github.com/MasterLaplace/LplKernel/blob/a40876d/kernel/arch/i386/hal/hal_display.c#L72-L76)) | the screen shows frames without their readout (#81): 3 captures of 40 under WHPX on 2026-12-23 |
| scaling divides once per shown pixel ([Overlay.inl L65-L78](https://github.com/MasterLaplace/LplPlugin/blob/19e1890/render/include/lpl/render/Overlay.inl#L65-L78)) | 11.0 instructions per shown pixel at 1024×768, where the split #860 proposes to measure gives about 4 to a pass paid per shown pixel |
| at most 1024 pages of 4 KiB of the framebuffer are mapped ([framebuffer.c L60-L67](https://github.com/MasterLaplace/LplKernel/blob/a40876d/kernel/arch/i386/drivers/framebuffer.c#L60-L67)) | a 1920×1080 screen stops the kernel on a page fault, at the first byte past 4 MiB (#924) |
| the engine's loop never waits ([GameLoop.cpp L57](https://github.com/MasterLaplace/LplPlugin/blob/19e1890/engine/src/GameLoop.cpp#L57)) | a machine that draws faster than it simulates draws the same world again, at full power |

## 2. The contract

`IDisplayBackend` and the HAL gain one operation, `acquireFrame`; `present` keeps its name.

| Operation | Promise |
|---|---|
| `acquireFrame(frame)` | an image of the screen's size, to write only: its content is undefined, and it stays the caller's until `present`. Called again before `present`, it hands the same image; where there is no display, it returns false |
| `present()` | shows the acquired frame; without one, it does what it does today |
| `querySurface`, `clear`, `readPixel` | unchanged: they address the image on screen, which keeps its content. After a flip, that is the page now shown |

- The caller writes every pixel of an acquired frame and reads none: the memory is write-combining, and a read from
  it is slow.
- The address changes from one frame to the next, so a caller acquires each frame and keeps no pointer. The terrain,
  cube pile and chronicle worlds keep one from their start today; the three move to `acquireFrame` and to the resolve
  pass.
- `KernelDisplayRenderer`, the system monitor and the display tests stay on `querySurface`.
- By default `acquireFrame` hands what `querySurface` hands. The Linux oracle and the desktop client build and draw as
  before.

## 3. The resolve pass

It belongs to the engine, so the oracle and the kernel run the same code.

- It writes each shown pixel once: scale and readout today; reprojection (LplPlugin#112), foveation (LplPlugin#111)
  and the letterbox (LplPlugin#574) join this pass, never another one after it.
- It works in bands held in cached memory: a source row is scaled once, the readout's text is written over the band,
  then the band is copied to the screen rows it fills. No screen row is ever shown without its readout, even where
  the display cannot flip.
- An error accumulator replaces the division. A prototype without the bands costs 4.5 instructions per shown pixel
  instead of 11.0 at 1024×768.

## 4. Backends

The kernel takes the first of this list that works, and names it at boot:
`[LPLTLM] display backend=flip pages=4 screen=1024x768`. `lpl.display=<name>` on the boot line forces one. A backend
that finds its device and fails says why before the next is tried.

| Backend | Taken when | Frame | Present | Copies after the resolve pass |
|---|---|---|---|---|
| `native` (#187) | its PCI identifier is found | a page | a flip | 0 |
| `flip` | PCI 1234:1111 is found, the bootloader's framebuffer has 32 bits per pixel and lies in that card's memory, and the interface answers and is enabled | a page | a flip: two port writes | 0 |
| `virtio` | its PCI identifier is found | a resource in guest memory | transfer, flush | 1, by the host |
| `fixed` | the bootloader hands a framebuffer | the memory shown | nothing | 0, and it can tear |

`flip` before `virtio` changes what a machine with both cards does: today virtio-gpu wins. The conditions of `flip`
keep a text-mode server in text mode, since QEMU's default card is the same there.

**`flip`** drives the Bochs display interface of QEMU's standard VGA, of Bochs and of v86, the emulator of the site.
QEMU's window reads the shown page in place, at the address the offset registers give
([vga.c L1637-L1652](https://gitlab.com/qemu-project/qemu/-/blob/v10.2.0/hw/display/vga.c#L1637-1652)).

- The kernel takes up to four pages, as many as video memory holds, once at boot. Below two, it takes `fixed`.
- It draws into the page that left the screen longest ago. With four, a page is redrawn two frames after it left the
  screen. Steps fall 10 or 20 ms apart, since ticks pace them, and two in a row last at least 30 ms: the time QEMU's
  window waits between two reads
  ([console.h L47](https://gitlab.com/qemu-project/qemu/-/blob/v10.2.0/include/ui/console.h#L47)). With two or three
  pages, as at 1920×1080 in QEMU's default 16 MiB, a window can catch a page being redrawn; the boot line shows how
  many there are.
- QEMU puts an offset it refuses back to 0, so the kernel reads back the first one it writes, and takes `fixed` if it
  differs.

**`fixed`** is what UEFI leaves on a real machine: its framebuffer has no flip once the firmware has handed over. The
resolve pass still writes each pixel once, straight into the memory shown. Only a native driver removes tearing there.

**Mapping.** Every page a backend uses is mapped, whatever the screen's size, and combines writes. A framebuffer above
4 GiB is refused (#573), and so is one over memory the boot map calls usable RAM, as Linux's
[`ioremap`](https://github.com/torvalds/linux/blob/v6.12/arch/x86/mm/ioremap.c#L213-L220) does.

## 5. Between two frames

- **One frame per step.** The world only changes on a step, and nothing interpolates between two, so a frame drawn
  before the next step shows the same world again. When no step is due, the loop waits instead of drawing.
- **The loop waits on the tick.** `IClockBackend` gains `waitForTickAfter(tick)`: it returns true once `tickCount()`
  differs from `tick`, the count the loop read before it found no step due. By default it returns false at once: that
  backend does not wait, and its loop draws as today.
- **The periodic tick stays.** `kernel_tickless_enable` refuses a session where a world runs
  ([tickless.h L26-L28](https://github.com/MasterLaplace/LplKernel/blob/a40876d/kernel/include/kernel/power/tickless.h#L26-L28)),
  because parity rests on its cadence. The kernel's backend repeats `processor_sleep_unless`, which any interrupt ends
  and which cannot miss the tick it waits for.
- **Input is read after the wait, before the step.** The terrain world reads it while it draws today, after the step:
  a key would then wait one step more.
- **The simulation does not change.** The same steps, with the same input, give the same world.

## 6. What ACPI brings

ACPI moves no pixel. It decides how the processor waits, and what must not be touched.

| Read from ACPI | Used for |
|---|---|
| the sleep states of `_CST`, with their latency | how deep to sleep until the next tick, 10 ms away at most. `processor_sleep_unless` stays in C1 today; a deeper state is taken when it pays off within the wait and the timer keeps counting in it (#298, #859) |
| the FADT's "VGA Not Present" flag ([§5.2.9.3](https://uefi.org/sites/default/files/resources/ACPI_Spec_6.6.pdf#page=196)) | the VGA registers, ports 3B0h to 3BBh and 3C0h to 3DFh and memory A0000h to BFFFFh, are left alone on a machine that sets it. The kernel does not read this flag yet. The flag says nothing of the ports `flip` uses: finding its card guards them |

`_BCM`, the brightness of a panel, serves energy and belongs to #309. `_DDC`
([§B.6.5](https://uefi.org/sites/default/files/resources/ACPI_Spec_6.6.pdf#page=1195)) describes a laptop's own panel:
its native size and its refresh rates. A backend needs it once it can choose a mode, which starts with the native
drivers; #925 prepares it.

## 7. Done when

| # | Observable | Fails if |
|---|---|---|
| 1 | a test client writes its frame number on the first and the last row; under `flip`, none of 100 captures shows two numbers | one does, or `lpl.display=fixed` shows none either: the bench then proves nothing |
| 2 | no capture of 100 lacks the readout, under `flip` and under `fixed` | one does, or the client of `main` lacks none on the same bench |
| 3 | with four, three and two pages, the page handed is the one that left the screen longest ago, never the one shown | it is another |
| 4 | an `LPL_TEST` resolves a fixed image of 480×300 to 1024×768 in ordinary memory, in at most 5 instructions per shown pixel without text | it takes more |
| 5 | the same test, with a fixed text, folds to the same signature on the Linux oracle and in ring 0 | one bit differs |
| 6 | the client draws at 1920×1080 | it stops, as today |
| 7 | the boot line names `flip`, `virtio` with `-vga none -device virtio-gpu-pci`, and `fixed` with `lpl.display=fixed`; a server without a framebuffer still runs the server | two of the three name the same, or the server becomes a client |
| 8 | the loop, given a clock the test drives, draws 1,000 frames for 1,000 steps and waits between them; given one that does not wait, it draws as today | it draws a frame without a step, or never waits |
| 9 | in ring 0, a world that draws nothing leaves the processor asleep most of the time | it stays awake, as today |

The capture script of 1 and 2 is versioned with the tests. QEMU's TCG showed no defect in 30 captures of today's
client, so 1 and 2 may need an accelerator or a client that only resolves and presents.

## 8. Order

Each step is a pull request that builds and runs with what is merged before it.

1. LplKernel: the mapping covers the whole framebuffer (#924).
2. LplKernel: the HAL's two new entries. The first hands the image on screen, the second sleeps until a tick.
3. LplPlugin: `acquireFrame`, the resolve pass in bands, the three worlds.
4. LplPlugin: the loop waits, and input is read before the step.
5. LplKernel: `flip`, the boot line, `lpl.display`, the captures; `DEPENDENCIES.lock` moves.
6. LplKernel: the depth of the sleep, from ACPI.

## 9. Not here

- **Flips through VBE** (function 4F07h), for real machines that boot through a BIOS. It needs one fact no emulator
  gives: whether their firmware still offers the protected-mode entry (4F0Ah), which QEMU's does not.
- **A present without the host's copy under virtio-gpu.** It takes blob resources, which belong to #188; the
  criterion #341 sets on virtio-gpu stays open until then.
- **Mode setting and VGA registers**, the rest of #81.
- **Vertical synchronisation.** The Bochs interface signals none; it comes with native drivers and fences (#189).
- **Drawing the scene straight into video memory.** The scene has 144,000 pixels, the screen 786,432, and triangles
  that overlap write some pixels several times. The resolve pass is what keeps it to one write per shown pixel.
