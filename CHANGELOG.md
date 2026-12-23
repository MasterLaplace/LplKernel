# Changelog

What changed in each release, generated from the commit titles on `main`. Regenerate it with
`tools/changelog.sh` from [MasterLaplace/.github](https://github.com/MasterLaplace/.github);
an edit by hand is lost at the next release, whose check refuses a file that differs from
what the history gives.

## [0.2.0] - 2026-12-23

### Breaking

- **ai**: Take a weights module of .lplmind version 1, a version 2 malformed as unknown_version, LplAssistant 0.6.0 locked and required (#871)
- **ai**: Judge a loaded weights module by the reader's own check of its .lplmind version 2 table, any other version malformed, LplAssistant 0.4.0 locked and required (#865)

### Added

- **release**: Attach the images that start a PC to each release (#934)
- **net**: Deliver UDP datagrams to bound ports, lent where they arrived or copied, and send them in place (#906)
- **net**: Answer ARP and ping in ring 0, through a network device interface the e1000 implements first (#891)
- **ai**: Report the fallbacks of the vocabulary's index in the model record, LplAssistant 0.6.2 locked and required (#890)
- **drivers**: Drive the 8254x network card through two rings of descriptors, each frame read and written where it lies (#882)
- **ai**: Boot the mind from a weights module read where it lies, its whole pages read-only, copied when off a word boundary, LplAssistant 0.5.0 locked and required (#867)
- **power,acpi,libc**: Give each sleep the depth its measured energy makes cheapest, the _CST residency rule where none is measured, and replay the session against a fixed depth (#862)
- **power,cpu,diag**: Read Intel's and AMD's package energy counter through a fault-tolerant RDMSR, refused by name where it faults, gives no unit or does not move (#852)
- **acpi,power,diag**: Enter C3-type port states behind the bus-master check, BM_RLD set once and each sleep demoted while a bus master was active (#850)
- **power,cpu,diag**: Park the application processors at their deepest depth, taking the bootstrap processor's verdict on a port (#846)
- **acpi,power**: Enter AMD's C2 by a read of its port, refused at the first stop of the tick where the read does not stop (#841)
- **acpi,power,diag**: Give each MWAIT hint a target residency derived from _CST as intel_idle does, printed at boot (#836)
- **power**: Probe the depth sleeps enter at the first stop of the tick, so that each depth's wake lead is measured rather than assumed (#827)
- **power**: Arm each tickless wake-up a lead early, learned from the timer's own wake-ups, so that a duty is served by its latest instead of a latency after it (#819)
- **cpu**: Arm the tickless sleep's wake-up as a TSC deadline where the processor offers one, so that the timer never fires before the plan's cycle (#815)
- **power**: Plan wake-ups as windows, so that the satellite's capture rides the controller's interrupt instead of a deadline of its own (#812)
- **ioapic**: Route a PCI function behind bridges as Linux looks it up, its pin swizzled through each bridge whose _PRT does not name it (#809)
- **acpi**: Publish the routes of the bridges below each root bridge, read from the _PRT of the Device Linux takes as each one's companion (#808)
- **cpu**: Switch between ring-0 contexts, saving their extended state with the strongest XSAVE the processor offers (#806)
- **cpu**: Start every processor from a known x87, SSE and AVX state, with XSAVE enabled (#805)
- **cpu**: Send a PCI device's pin through its I/O APIC line when it has no MSI (#799)
- **acpi**: Publish where each PCI interrupt pin of a root bus goes, from every root bridge's _PRT (#798)
- **hal**: Deliver audio capture interrupts as MSI to the core that takes the ring (#794)
- **pci**: Aim each NVMe I/O completion queue at a core through MSI-X (#793)
- **pci**: List each function's extended capabilities through ECAM, compared with Linux's (#790)
- **pci**: Read configuration space through ECAM, mapped uncached (#788)
- **acpi**: Read the MCFG's ECAM windows, compared with every recorded machine (#787)
- **memory**: Map a reserved page write-back where the MTRRs say write-back, as Linux maps ACPI memory (#774)
- **acpi**: Run a Mutex or an Event a method declares as a temporary, as §5.1 says of every object a method creates (#772)
- **acpi**: Give the host interface the target() call of §3.3, and carry physical addresses in 64 bits (#766)
- **acpi**: Fold the evaluations and work records of §8.7 and compare them between ring 0 and the host (#765)
- **acpi**: Enforce and report every §6.1 limit with its hits and its peak (#763)
- **tools**: Count ACPI windows W1 to W3 on the release path of three recorded machines and of q35's tables (#758)
- **acpi**: Run the oracles as §8.4 to §8.8 say: sandboxed, with acpiexec's fill, the slack mode and Linux's cpuidle (#756)
- **acpi**: Fail the corpus runs on an opcode the needs path reaches or executes and the interpreter does not run (§4.1) (#750)
- **acpi**: Count the faults §3.8, §3.9 and §4.5 name, under the names they give (#745)
- **acpi**: Log each fault by its table, its offset, its opcode and its method, as §4.5 asks (#744)
- **acpi**: Give the layer its host's log call, at levels a release build compiles out (#740)
- **acpi**: Write the made-up tables in ASL, compiled by the pinned iasl in a sandbox (#725)
- **acpi**: Count a write to a table's bytes and empty the pre-decoded records it makes stale (#666)
- **tools**: Count ACPI windows W1 to W3 on three recorded machines, inside a later call with a Multiboot module (#633)
- **acpi**: Load tables at run time with Load and LoadTable, initialise them late, and wire them into _CST (#623)
- **acpi**: Publish each CPU's C-states from its processor object's _CST, with CST_CNT and Notify 0x81 (§3.8 steps 8 and 9, §3.10) (#620)
- **acpi**: Compare each recorded machine's normalised FADT with the local FADT ACPICA builds (#618)
- **acpi**: Hand firmware the kernel's capabilities: a platform _OSC that claims nothing, and the C-state bits through each bound processor's _OSC or _PDC (#616)
- **acpi**: Initialise the namespace as firmware expects: \_INI, \_SB._INI, the _REG of PCI_Config regions, and the _STA and _INI walk (#613)
- **acpi**: Reach PCI configuration space from AML, its address resolved once through the root bridge and its bridges (#610)
- **acpi**: Answer _OSI as Windows does, and run Sleep, Stall, Timer, Notify and the mutexes (#609)
- **acpi**: Run the OperationRegion and the field lists a method declares (#604)
- **acpi**: AML references, Index, Match and buffer fields, evaluation by path, and uACPI's test cases (#602)
- **acpi**: AML strings, buffers and packages as values, on a counted object heap (#600)
- **acpi**: An evaluation makes at most 2^20 field accesses (#596)
- **acpi**: The kernel switches the platform to ACPI mode (#595)
- **acpi**: Lock fields take the ACPI global lock (#592)
- **acpi**: Read and write fields through SystemMemory and SystemIO regions (#588)
- **acpi**: Run table-level code and the methods it calls: control flow, integers and the limits (#586)
- **acpi**: The needs-path closure decides which opcodes the interpreter executes (#583)
- **acpi**: Build the object of every declaration, and compare the namespace with ACPICA's (#582)
- **acpi**: Decode every AML definition block into its namespace (#579)
- **acpi**: Run the ACPI layer on the host, and walk the tables of 114 recorded machines (#552)
- **acpi**: Walk every table, from the XSDT when the firmware gives one (#530)
- **drivers**: A polled NVM Express driver that reads and writes, 300 commands in flight (#527)
- **clock**: The local timer owns the tick in every profile (#522)
- **tools**: Count a client booted from its ISO (#520)
- **testing**: Lock LplPlugin 0.12.0, and a boot names the tests it must run (#519)
- **tools**: Hold the server's tick to a budget of instructions and memory accesses (#511)
- **tools**: Count what the kernel executes, the same on every run (#510)
- **memory**: One SPSC ring primitive, on the mouse and the dialogue channel (#501)
- **testing**: The kernel checks the state it publishes, as its last tests (#500)
- **diag**: One record names the machine a boot ran on (#496)
- **testing**: Run the tests of the mind and the memory in ring 0, in place of their smokes (#485)
- **testing**: Run the engine's tests in ring 0, in place of its smokes (#482)
- **testing**: Declare each kernel test once and report it in KTAP (#480)
- **tools**: List what the gate never compiles in kernel/ (#478)
- **smp**: Report what the multiprocessor bring-up achieved, and boot two CPUs by default (#469)
- **reconciler**: Hold the power floor's session to a duty-cycle ceiling (#441)

### Fixed

- **display**: Map the whole framebuffer or refuse it (#927)
- **display**: Combine the writes to the framebuffer (#923)
- **build**: Name a test build Debug and ship a light release demo (#917)
- **power**: Judge each probe sleep by its own read, and keep a port depth only when its two longest sleeps stopped (#900)
- **kxx**: Report a contract that fails in ring 0 by name and caller before halting (#885)
- **memory**: Grow the small pool only toward a block all the free memory could hold, one page past its span at most (#876)
- **memory**: Refuse a kmalloc whose block, in whole pages, passes 32 bits, instead of serving it a wrapped block (#873)
- **power,acpi**: Never arm a sleep on a lead of zero at a depth no wake-up taught: probe it at its first sleep, else lead by a shallower lead plus its _CST latency, or the bound (#832)
- **power**: Give MWAIT the hint's C-state in EAX bits 7:4, so that hint h targets C(h+1) rather than a sub-state of C1 (#829)
- **power,cpu**: Enter no C-state past C1 where the local timer may stop in it, since it owns the tick and wakes every tickless sleep (#824)
- **power,acpi,core**: Enter every idle sleep in the step that enables interrupts, so that a wake-up raised after the last check is never lost (#817)
- **ioapic**: Leave out the inputs an I/O APIC declares past entry 0x77, and count them (#804)
- **cpu**: Give each processor the slot its own APIC ID register names (#803)
- **apic**: Stay in xAPIC mode on bare metal unless the firmware handed over x2APIC (#797)
- **isr**: Save each interrupt's FPU state on its own stack (#791)
- **kernel**: Read the boot loader's name and the block's other fields wherever the boot map reaches them (#782)
- **tools**: Let acpi-corpus.sh predecoding go on past a machine whose harness fails (#780)
- **acpi**: Wait AML's Sleep and Stall on PIT channel 2 where no PM timer is usable, not whole ticks (#775)
- **acpi**: Run late the _INI of a device a table declares over an ancestor of the device step 4 is at (#773)
- **acpi**: Run each _INI once when a late walk reaches a device a walk has decided (#769)
- **acpi**: Let name_resolution_loop fail an attach's access, as every other limit of §6.1 does (#767)
- **acpi**: Give a processor a table gives its first _OSC or _PDC behind step 7's walk its capabilities before its _CST (#759)
- **acpi**: Run Unload, Fatal, BreakPoint, Reset, Wait, FindSetLeftBit and FindSetRightBit as the specification says (#757)
- **acpi**: Log the faults #744 left without a line, and count acpi_mode_failed in step 0 (#754)
- **tools**: Say which modes of instructions.sh do not repeat their count, and keep budgets off them (#752)
- **kernel**: Find the boot report's command line where the kernel reads it (#751)
- **tools**: Boot the counted kernel under one name, whatever its path (#738)
- **drivers**: Give HDA's DMA pages one memory type, uncached in the kernel's map too (#701)
- **telemetry**: Let a record carry 64 fields, so that acpi.aml, which holds 32, has room for the next (#700)
- **libc**: Define true and false as the integer constants 1 and 0, as config.h and C99 do (#691)
- **acpi**: Take _REG's two arguments back when its call at a region's creation is refused (#690)
- **acpi**: Refuse an operator whose frame holds fewer values than it takes (#685)
- **acpi**: Tell \_OSI by its node, and refuse a method declared without a body (#684)
- **acpi**: Fold kept data whose table AML rewrote without reading past the table (#679)
- **acpi**: Give CopyObject's result to the operator that takes it, which popped below its operands (#671)
- **acpi**: Measure the power management timer against PIT channel 2, sampled between two reads, not the tick a busy host delivers late (#654)
- **acpi**: Step over the Else after an If of table-level code whose body a fault or the block limit cuts short (#652)
- **acpi**: Make AML's Sleep and a long Stall wait their own time on the PM timer, not whole ticks (#644)
- **acpi**: Give the processors a table loads behind step 7's walk, or during step 9, their capabilities then their _CST (#641)
- **acpi**: Read step 8's _STA once step 4 is over, give the processors a _CST loads their capabilities then their _CST, and count its failure first (#636)
- **acpi**: Skip the whole body of a duplicate declaration at load, as ACPICA does (#631)
- **acpi**: Skip an Alias of a missing object alone instead of the rest of its table (#635)
- **acpi**: Busy-wait AML's Stall on the ACPI power management timer, checked as Linux checks it (#629)
- **memory**: Give every window the memory type its page decides, so that a table and an AML region on one reserved page agree (#626)
- **acpi**: Take a GPE block's length from GPE0_BLK_LEN or GPE1_BLK_LEN alone, as ACPI and ACPICA do (#622)
- **memory**: Keep only RAM past the boot map's first MiB, and give no page two memory types (#619)
- **acpi**: Close what the review of #551 left in the MADT reader (#617)
- **acpi**: Walk a _STA result ACPI 6.6 calls invalid by its present and functioning bits, as its _INI table and ACPICA do (#615)
- **acpi**: Store a String or a Buffer to a field unit in unit-sized chunks, as Windows does (#611)
- **acpi**: Refuse a prefixed element in a method's field list as at table level, and test what the list leaves on the heap (#608)
- **testing**: Select a test by its full name however long, and fail a 33rd required pattern (#598)
- **boot**: Keep a boot line of 1,023 characters, and fail a test run whose line was cut (#594)
- **cpu**: Route device interrupts to the bootstrap processor's APIC ID (#578)
- **virtio-gpu,pci**: Refuse a register window above 4 GiB rather than map its low half (#574)
- **acpi**: Keep 64 I/O APICs and count what the MADT drops (#570)
- **memory**: Refuse a window whose last byte lies past 4 GiB (#566)
- **cpu**: Start processors whose x2APIC ID is 0xFF or more (#564)
- **cpu**: Start the application processors with the bootstrap processor's CR0 and CR4 (#561)
- **acpi**: Read every processor the MADT lists, x2APIC entries included, past 32 (#551)
- **memory**: The physical memory manager stops where the virtual memory manager's range begins (#529)
- **virtio**: The GPU polls with its pin interrupt off (#526)
- **smp**: Start the application processors on waits in time (#506)
- **apic**: Bring the application processors up in x2APIC mode (#498)
- **vmm**: Unmap a freed run with one shootdown, and free its frames after it (#493)
- **pmm**: Poison every freed page before it merges, and check every page handed out (#492)
- **keyboard**: Count the characters the ring will hand out, not its scan codes (#491)
- **satellite**: Leave the tick and the capture as the run found them (#490)
- **build**: A bare iso.sh packs the profile that was built last (#489)
- **build**: Xmake iso, qemu and debug use the kernel of the configured mode (#488)
- **build**: Rebuild a library's objects when its compile flags change (#487)
- **build**: Keep the engine out of a profile that leaves it out (#477)
- **heap**: Write the canary on every allocation path, whatever the build (#470)
- **smoke**: The topology smokes put the topology back as they found it (#468)
- **smp**: An AP loads the kernel's IDT before it takes an interrupt, and acknowledges a shootdown (#467)
- **smp**: Wait long enough for an AP to reach C, and park one that does not (#466)
- **serial**: Write the divisor's high byte into the high latch (#465)

### Performance

- **net**: Compare the frames a poll holds with a bound the interface takes at setup (#910)
- **acpi**: Take 6.8 % off q35's AML load (W1) with the three levers shared with the interpreter (#783)
- **acpi**: Count per opcode the statements records hand back, and take the call out of each hand-back (#776)
- **acpi**: Take 14 % off q35's AML load (W1) with three levers of the declaration pass (#779)
- **acpi**: Take 26 % off the initialisation (W2) by keeping the namespace's nodes in one array the host reserves (#735)
- **acpi**: Take 16 % off q35's AML load (W1) by checking a Name's package at its first read (#709)
- **acpi**: Take 18 % off q35's AML load (W1) by finding or adding a declared name in one probe of the hash (#708)
- **acpi**: Zero the load's fixed-size values and its field-list descriptor by assignment, not through memset (#706)
- **acpi**: Take 3 % off q35's AML load (W1) by deciding table-level code from a table (#705)
- **acpi**: Take 5 % off q35's AML load (W1) in the kept-data check (#704)
- **acpi**: Take 8 % off q35's AML load (W1) in the declaration decoder (#703)
- **acpi**: Decode an OperationRegion that needs no interpreter in the declaration decoder (#697)
- **acpi**: Keep the walk's top construct and its operator stack in the walk, so that a step's code does not change with the load's layout (#696)
- **acpi**: Cut the namespace's share of the load of the boot tables (#694)
- **acpi**: Build kept data without the general data decoder (#692)
- **acpi**: Run from records the statements of loops that read an Integer or a narrow field by name (#682)
- **acpi**: Cut what an AML loop pays for the statements its records refuse (#674)
- **acpi**: Bring each turn of an AML counting loop to 176 instructions, under the 200 of the target (#663)
- **acpi**: Take 38 % off each turn of an AML counting loop by running it from pre-decoded records (#661)
- **acpi**: Take 8 to 11 % off each turn of an AML loop (#658)
- **acpi**: Take another 38 % off q35's release AML load (W1) by keeping a Name's constant data in its table until a name reaches it (#673)
- **acpi**: Take 9 % off the AML load by decoding the frequent declarations without the walk (#668)
- **acpi**: Take 38 % off q35's release AML load (W1) by stepping over the data of a Name once built (#667)
- **libc**: Take 6 % off the AML load by setting memory a word at a time (#662)
- **acpi**: Take a directory table's checksum from the directory, not from a second sum (#657)
- **acpi**: Halve the release kernel's AML load, and take a quarter off each turn of a loop (#647)
- **libc**: Memcpy copies a word at a time when it can (#513)

### Changed

- **cpu,acpi,hal**: Reach every atomic through the kernel C library, each function compiled as before (#855)
- **cpu**: Move the device vector pool out of the MSI module (#796)
- **acpi**: Run a table Load adds in a frame of the evaluation that runs the Load, no level of C deep (#649)
- **acpi**: Run table-level code in the interpreter's loop, which hands the load each run of declarations (#640)
- **acpi**: Read the tables from architecture-free code behind a host interface (#550)
- **memory**: One mapping of a device's register window (#524)
- The keyboard, the audio capture and the boot ring buffer on the SPSC ring primitive (#503)

### Documentation

- **display**: Specify how a frame reaches the screen (#926)
- **acpi**: Draw the loop, the load and the initialisation in the specification (#786)
- **acpi**: Point the specification's per-machine budgets at tools/budgets/ (#785)
- **tools**: Give boot() of acpi-corpus.sh the 1,023-character boot line the kernel keeps (#748)
- **acpi**: Name where the arch tests, the PCI attach, the pre-decoded records and the q35 boot are (#723)
- **acpi**: Take W1's count as its target, since the namespace and the data check alone pass 300 per named object (#698)
- **acpi**: The specification of the ACPI layer and its AML interpreter (#549)
- **tests**: Document the copy test the way the conventions ask (#514)
- Call it the full validation, as the issues do (#463)

### Build

- Poison memory wherever the smoke battery is built (#471)

### Housekeeping

- **ci**: Pin clang-format at 18.1.3 (#919)
- **deps**: Bump parse5, hast-util-from-html and hast-util-raw in /site (#915)
- **deps**: Bump semver from 7.8.5 to 7.8.6 in /site (#914)
- **deps**: Bump vite from 8.3.5 to 8.4.4 in /site (#913)
- **deps**: Lock LplAssistant at its chat turns and its GGUF converter (#912)
- **build**: Name the bit writer and reader among the net/ headers the kernel takes (#895)
- **deps**: Lock LplAssistant at its ranked merges and grouped heads, with LplPlugin 0.14.0 (#909)
- **deps**: Lock LplAssistant 0.4.0 at its tagged release commit, the tree #865 was tested with (#866)
- **deps**: Bump astro from 7.3.5 to 7.4.7 in /site (#856)
- **tools**: Sort tools/ into budgets, the ACPI oracles and their lists (#784)
- **deps**: Bump zod from 4.6.5 to 4.6.7 in /site (#576)
- **deps**: Bump undici from 8.11.2 to 8.12.3 in /site (#575)
- **deps**: Lock LplPlugin 0.13.0 and record the tick's counts (#523)
- **deps**: Bump vite from 8.1.2 to 8.3.5 in /site (#518)
- **deps**: Lock LplPlugin 0.11.0 and record the tick's counts (#517)
- **deps**: Lock LplPlugin 0.10.0 and record the tick's counts (#516)
- **deps**: Lock LplPlugin 0.8.0 and record the tick's counts (#515)
- **deps**: Lock LplPlugin 0.7.0 and record the tick's counts (#512)
- **deps**: Lock LplPlugin 0.6.0 and require it (#509)
- **deps**: Lock the tagged release commits (#507)
- **deps**: Lock LplPlugin 0.5.0, LplKnowledge 0.2.2 and LplAssistant 0.3.0 (#502)
- **build**: Make a stack frame over 16 KiB a build error in the kernel (#494)
- **build**: Write dependency files with -MP, so a removed header never stops make (#486)
- **deps**: Lock LplPlugin 0.3.0, which the kernel now requires (#483)
- **deps**: Bump source-map-js from 1.2.1 to 1.2.2 in /site (#439)
- **deps**: Bump katex from 0.16.47 to 0.18.2 in /site (#440)

## [0.1.0] - 2026-10-06

### Added

- **version**: The version lives in config.h, and the boot says what was built (#433)
- **site**: Build the roadmap page from the GitHub issues (#416)
- **power**: Name each wakeup, sleep deeper, measure the delivered clock
- Add new elements to the roadmap and update the details of existing elements.
- **kernel**: Gate P20 folds a road planned coarse and refined fine
- **kernel**: Gate P20 folds a closed world and the roads it shortens
- **vesuvius**: Balayage du rouleau entier par BANDES, au niveau 2
- **kernel**: W^X, structured telemetry, a reconciler, and declared backpressure
- **arch**: Declare what a target has, so portable code stops assuming
- Link the cave warren into ring 0 and add the P19 parity gate
- Libassistant, libknowledge, le plancher energie et les gates P14 a P18
- Enhance interrupt handling and add support for IOAPIC line ownership
- Add key state tracking for PS/2 keyboard and expose API for input layer
- Add PS/2 mouse support and implement endless world generation
- Add support for multiple cartridges in ISO build and enhance client app functionality
- Update client app to support TerrainWorld and enhance world profile descriptions
- Implement boot module support for procedural generation and living simulation
- Enhance kernel memory management and real-time allocation rules
- Implement kernel server entry point and adjust project dependencies
- Enhance accessibility and SEO across the site
- **site**: Online book — render LplKernel_Book as a multi-chapter section
- **site**: Laplace project portfolio with in-browser v86 kernel demo
- Game-agnostic in-kernel client app + CubePile sim payload
- **p6**: In-kernel P6 smoke + bit-identical cross-target verification
- **p5**: In-kernel multi-viewport + render-to-texture, bit-identical
- **p5**: In-kernel classical lighting, bit-identical to oracle
- **p5**: In-kernel textures + textured cube present, bit-identical
- **p5**: In-kernel instancing/frustum-cull, bit-identical to oracle
- **p5**: In-kernel 3D cube present, bit-identical to oracle
- **p5**: In-kernel 3D projection smoke, bit-identical to oracle
- **p4**: Compile lpl::scene into libengine + cross-target scene smoke
- **p4**: Compile PPM codec into libengine + cross-target round-trip
- **p4**: Present a painted 2D scene to the scanout (image present smoke)
- **p4**: Compile Painter into libengine + cross-target paint signature
- **p4**: Compile lpl::image into libengine + cross-target image smoke
- **p4**: Route hal_display through a persistent virtio-gpu scanout
- **p4**: VirtIO-GPU 2D display lifecycle — first GPU present
- **p4**: VirtIO-GPU first control round-trip (GET_DISPLAY_INFO)
- **p4**: VirtIO-GPU split virtqueue setup + DRIVER_OK
- **p4**: VirtIO-GPU device bring-up handshake + queue sizing
- **p4**: VirtIO-GPU virtio-pci capability walk + MMIO mapping
- **p4**: VirtIO-GPU PCI discovery in the HAL
- **p4**: Pull the render portable-core into libengine
- **p3**: Drive the boot facade with the freestanding GameLoop
- **p3**: Lplplugin_initialize extern "C" engine boot facade
- **p3**: FXSAVE/FXRSTOR in ISR + KernelDisplayRenderer smoke
- Bring up the platform HAL seam in-kernel (clock/display/input/gpu-mem) — P2
- Run a deterministic ECS+physics tick headless in-kernel — P1 gate
- Run the ECS DAG scheduler headless in-kernel; SSE stack realign — P1
- Run engine memory-DI + ECS storage core headless in-kernel — P1
- Bring up freestanding C++ engine module (libengine) — P0
- Parse PCI base address registers
- Add AZERTY keyboard layout and fix TLB-shootdown ACK infinite spin
- Implement destination APIC ID handling in IOAPIC routing
- Implement NUMA policy support and enhance memory allocation strategies
- Implement stack allocator, TLSF memory allocator, and virtual memory manager
- Implement Buddy Allocator with Coalescing and Page Table Reclamation
- Implement APIC and IOAPIC support for interrupt handling and memory management
- Implement advanced APIC timer backend and enhance exception handling
- Add handlers for debug, breakpoint, and invalid opcode exceptions
- Implement clock subsystem with timer and RTC support, update roadmap
- Add PIT and RTC support, enhance IRQ handling and status reporting
- Add spurious IRQ handling for IRQ7 and IRQ15, update progress in roadmap
- Add exception handling and keyboard interrupt support
- Nhance interrupt handling and memory management
- Implement Interrupt Descriptor Table (IDT) and associated ISR handling
- Refactor and implement Physical Memory Manager (PMM)
- Add types and functions for manipulating fixed-point numbers in q16.16 format
- Add mathematical functions for processing floats and fixed type definitions
- Implement plasma shader effect and related graphics functionality
- **graphics**: Implement framebuffer driver and graphics mode support
- **cpu**: Implement TSS initialization, add TSS module to build configuration and correct NULL definition to use 0UL for compatibility in stddef
- **kernel**: Implement Task State Segment (TSS) initialization and loading
- **config**: Add LPL_LIKELY, LPL_UNLIKELY, and LPL_TODO macros for better TODO management
- **debug**: Add GDB and QEMU debugging configuration with custom commands and VSCode integration
- **paging**: Implement runtime paging management and related assembly functions
- **gdt**: Implement GDT helper functions for printing and writing entries
- **serial**: Add functions for writing hexadecimal and binary values
- **cpu**: Implement Global Descriptor Table and associated functions
- **gdt**: Add the structure of the global descriptor table (GDT) and its entries
- **string**: Add a string management library with utility functions
- **multiboot**: Add functions to write multiboot info to serial output
- **graphics**: Add graphics mode support (not implemented) and enhance multiboot info display
- **multiboot**: Add multiboot_info structure, related types for bootloader integration and integrate it into kernel initialization
- **kernel**: Implement serial character reading in kernel_main and call global destructor
- **serial**: Add serial communication functions and integrate with kernel initialization
- **libc**: Compile with -nostdinc
- Only process graphical and whitespace for printing (#3)
- **makefile**: Add stack protector flags to CFLAGS and LDFLAGS
- **arm**: Add the crti.c, crtn.c and linker.ld files to manage the initialisation and finalisation tables
- **kernel**: Add x86_64 initialization and finalization sections in assembly files
- **docs**: Add a ROADMAP.md file with the project stages
- **build**: Allow specifying the number of jobs for parallel builds and update scripts to pass arguments
- **tty**: Add vga.h for color constants and update terminal functions
- **build**: Add .clang-format for code style and update .gitignore to include kernel files
- **src**: Add number printing function
- **LplKernel**: Build a complete bootable iso using config, libc and terminal header
- **LplKernel**: Add initial setup, generate iso and emulate on Qemu

### Fixed

- **deps**: Lock the siblings at the mains that carry their config.h (#435)
- **site**: Move to astro 7 and keep the pages as they are (#23)
- **ci**: The linter formats C++ and pushes to its own branch, and the commit check reaches every branch and pull request (#10)
- Grab the pointer on hover, so a relative mouse reaches the guest at all
- Correct conditional compilation for LPL_PLUGIN_UNAVAILABLE in kernel_main
- Conditionally include C++ runtime support based on LplPlugin availability
- Update simulation initialization to use lazy construction for ActiveSim
- **ci**: Update cache key for GCC 14 toolchain and improve source tree handling
- **ci**: Update cross-toolchain paths and cache keys in deploy workflow
- **ci**: Build freestanding libstdc++ in cross-toolchain (fixes <cstddef>)
- **ci**: Build GCC 14 cross-toolchain in portfolio deploy for gnu++23
- **ci**: Build kernel C++ runtime with gnu++17 so older cross toolchains work
- **p4**: Run engine render + boot facade on a virtio-gpu-only display
- Resolve #PF from VA collision between framebuffer and pinned-memory allocator
- Update installation instructions; enhance build scripts and update terminal_buffer address
- **build_lplkernel**: Correct echo syntax for PATH variable in GitHub Actions
- **tty**: Correct terminal backspace behavior to handle edge cases
- **tty**: Improve terminal buffer management by correcting column and row overflow checks
- **tty**: Correct index calculations for the terminal buffer and improve line management
- **ctype**: Update isspace to recognize DEL character
- **tty**: Enhance terminal_putchar to handle backspace
- **env**: Prevent clangd lsp from finding system headers
- **ctype.h**: Add missing is{upper,lower} macros
- **iso**: Ensure the iso folder is ignored
- **ci**: Remove push trigger from LplKernel build workflow
- **boot**: Update terminal buffer address to correct memory location in a Higher Half x86 kernel
- **i3686**: Rename i686 folder to i386 and add building documentation

### Performance

- Put ccache in front of the cross compiler, and name the compiler behind the wrapper

### Changed

- **asm**: Keep every assembly instruction out of C sources
- Say it in names and Doxygen, never in stray comments
- Move smoke testing framework for kernel components
- Move freestanding C++ runtime support and kstd container implementations
- Move smoke tests for memory allocation, HAL, rendering, and image processing
- **p4**: Simplify VirtIO-GPU driver (cleanup pass)
- Update memory management headers and add helper functions
- Update code structure and remove redundant code blocks for improved readability and maintainability
- Update CPU and I/O operations to use asmutils
- Rename ISR stubs and exception names for clarity
- Rename global variables for consistency and clarity
- **linker**: Replace hardcoded address with global_kernel_start for better maintainability
- Ensure proper files organization
- **string**: Unify loop index initialization to use unsigned type across string manipulation functions
- **libc**: Improve the readability of the loop in the memset function
- Provide global_kernel_start symbol in linker script and use it instead of hardcoded address for KERNEL_START define
- **multiboot**: Rename multiboot info variable and add helper functions for multiboot info management
- **config**: Improve the clarity and structure of configuration definitions
- **boot**: Reorganise constant definitions for graphic configuration
- **boot**: Simplify graphics mode configuration in boot.s
- **boot**: Remove unnecessary push of multiboot info for compatibility
- **tty**: Enhance terminal_write_number to support negative values and zero
- **serial**: Standardize struct naming and enhance serial output functions
- **iso**: Simplify directory creation in iso.sh
- **boot**: Replace hardcoded kernel address with constant for better maintainability
- Update Makefile suffixes and improve error messages in tty.h; enhance welcome message visibility in kernel.c
- **kernel**: Improve code consistency and formatting
- **kernel**: Remove framebuffer and VBE related code, update kernel main function

### Documentation

- **contributing**: Say where a change goes and what the kernel code follows (#426)
- LplKernel shows the shared code of conduct (#12)
- **site**: Enhance roadmap details and statuses for kernel and assistant projects
- Add sections on interest rate management and latency compensation to the LplKernel book
- Add roadmap page and update navigation links
- Update LplKernel_Book
- Update benchmarks for the Laplace Engine with methodology and results
- **site**: Add links to Engine-3D and Flakkari GitHub repositories
- Translate the technical content of LplKernel_Book mermaid into English and keep it up to date
- Update lplkernel book and fix some errors
- Delete extra space
- Update ROADMAP and add sequence diagram in LplKernel_Book
- Add sequence diagram
- Update chapter 10's diagram
- **books**: Consolidate 12 scattered research reports into LplKernel_Book and ROADMAP
- Add diagram
- Update
- Add comprehensive architectural vision documentation and update repository ignore and roadmap files
- Diagram
- Add Chapter 9 on energy management and update the recommended courses
- Upload LplKernel book
- Format note about VSCode snap package in README
- Add some discussions I had with copilot
- Update and expand the LplKernel development roadmap with detailed phases and progress
- Reorganise the Roadmap section in the README for better readability
- Update README and ROADMAP with project objectives and progress
- Replace image.png with image.gif in README and update file references
- **roadmap**: Update roadmap to reflect completion of serial ports and global constructors
- **ROADMAP**: Mark Stack Smash Protector and Call Global Constructors as completed in ROADMAP.md
- **ROADMAP**: Update links and mark Meaty Skeleton as completed
- **image**: Update the example image in the documentation
- **README**: Remove obsolete sections and update the licence to GPL-3.0 and add an example image
- **README**: Add instructions to navigate to LplKernel directory before building
- **LplKernel**: Add readme file with usage and references

### Build

- Add native xmake build for the kernel (alongside the .sh scripts)
- **root**: Setup a flag to generate compilation database
- **nix**: Add a nix-based build-system (#2)

### Housekeeping

- **build**: Siblings and a lock file instead of the LplPlugin submodule (#432)
- **license**: Move to MIT and add a citation file (#430)
- **docs**: Archive ROADMAP.md, the issues carry the roadmap (#427)
- Experimental.c leaves the repository (#192)
- Bump the kernel version to 0.0.0.5
- **license**: State the repository's GPLv3 in every file header
- Bump LplPlugin — the release build is clean
- Bump LplPlugin — screen placement flags for the desktop client
- Bump LplPlugin — windows open on the primary monitor
- Bump LplPlugin — X11 windows declare WM_CLASS
- Bump LplPlugin — glclient checks what the window received
- Bump LplPlugin — the desktop client and the chronicle sample
- Update the LplPlugin submodule to commit db6e309
- Update the LplPlugin submodule to commit d7b164a
- Update the LplPlugin submodule to commit b07df4a
- Bump LplPlugin for the AZERTY cave-warp key
- Bump LplPlugin for the carried lamp and the cave warp
- Bump LplPlugin onto the linter's formatting commit
- Bump LplPlugin sur le commit de formatage du linter
- Update the LplPlugin submodule
- Update the LplPlugin submodule
- Update the commit for the LplPlugin submodule
- Update the commit for the LplPlugin submodule
- Update subproject commit for LplPlugin
- Update the commit reference for the LplPlugin sub-project
- Update subproject commit reference for LplPlugin
- Update the LplPlugin commit pointer
- Update LplPlugin commit pointer and update ROADMAP.md
- Re-pin LplPlugin (Mesh-driven KernelDisplayRenderer)
- Re-pin LplPlugin (clang-format pass on the P2b platform DI)
- Re-pin LplPlugin to P2b engine-side platform DI
- Retire the plasma graphics POC — P2b
- Consolidate .gitignore entries by removing redundant files from kernel and libc directories
- **.github**: Add documentation, templates and workflows
- **kernel**: Update kernel main function to display loading message and kernel config
- **LplKernel**: Add new files and update existing files for the kernel and libc directories
- **src**: Clean up build script and terminal header and add auto scrolling in terminal

### Other

- **.Test**: Delete all experimentation
- **root**: Add build options and linker script
