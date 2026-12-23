# tools

Each script prints its usage with `--help`. This page says where each kind of tool lives.

| Where | What |
|---|---|
| `instructions.sh` | counts the instructions a window of a kernel boot executes, and checks them against a budget |
| `compare-functions.py` | compares two kernels function by function, addresses set aside: a refactor that changes no instruction |
| `parity.sh` | compares the KTAP records of two runs: the host against ring 0, or two runs of the same harness |
| `deps.sh` | the sibling checkouts against `DEPENDENCIES.lock` |
| `unbuilt-branches.sh`, `unbuilt-branches.declared` | the sources, branches and macros no gate profile builds, and why |
| `nvme-test-image.py` | the disk image the NVMe driver test reads |
| `boot-usb-stick.sh` | the release images booted as USB sticks, by BIOS and by UEFI, beside disks they must not change |
| `attach-images.sh` | the release images attached to a GitHub release, and how to try them at the top of its notes |
| `budgets/` | the counts `instructions.sh --budget` checks: the ACPI windows and the server's tick |
| `acpi/corpus.sh` | the ACPI layer on the recorded firmware: fetch, check, ring 0 against the host, the oracles |
| `acpi/host/` | the sources of the ACPI host harness, `test-acpi` |
| `acpi/oracles/` | the scripts and the program that compare the layer with ACPICA, uACPI, iasl and Linux |
| `acpi/lists/` | the machine lists, the NVS presets and the decided divergences those runs read |
| `acpi/*.sh` | the checks CI runs: portability, the release objects, the generated fixtures, the iasl sandbox |
| `acpi/boot-cst.sh`, `acpi/boot-cst.asl`, `acpi/boot-cst-ports.asl` | a kernel booted on QEMU with a made-up `_CST`, MWAIT states or AMD's port states (`--ports`), and the C-states and sleep depths it prints |
| `power/rapl_models.py` | the Intel models the energy counter reads, against Linux's `rapl_ids` |
| `pci/against-linux.sh` | each PCI function the kernel reads through ECAM against what Linux reads of it, on the same QEMU q35 |
| `net/linux-peer.sh` | a kernel answering a real Linux peer, ARP, ping and a UDP echo whose payloads both sides hash, through a tap device of an unprivileged network namespace: no root |
| `qemu/` | the QEMU plugin `instructions.sh` counts with |
| `xmake/` | the xmake module that builds the kernel image |
